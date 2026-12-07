/* xnote - XN.searchApi: the search engine of the server (docs/dev/api/M5-5A.md, M5-5B.md) for the palette, the completion popups and
   the list filters. A mode whose records come from the API (XN.store) is searched on the server; the other modes (the demo data of
   the modes that have no API yet) keep the client engine (10-search.js, 10a-match.js). The demo backend (demo/fake-api-m5.js) serves
   the same routes and shapes.
     XN.searchApi.base(mode) -> base id | ""                the base a mode is searched on ("" = client engine)
     XN.searchApi.search(base, q, {kinds, group, limit, cursor, lang}) -> Promise<{data, rev, next}>     GET /b/{b}/search
     XN.searchApi.cross(from, q, {kinds, limit, lang}) -> Promise<{data}>                                GET /search
     XN.searchApi.complete(base, q, {field, kinds, table, prop, limit}) -> Promise<[item]>               GET /b/{b}/complete
     XN.searchApi.related(base, kind, id, limit) -> Promise<[related]>                                  GET /b/{b}/search/related
     XN.searchApi.classify(base, text, title) -> Promise<classified>                                    POST /b/{b}/search/classify
     XN.searchApi.recents(base) -> Promise<[key]>, XN.searchApi.saveRecents(base, keys) -> Promise<[key]>    RAM of the server
     XN.searchApi.keyOf(kind, id) -> "page:p1"              the key of the record in the client index (10-search.js providers)
     XN.searchApi.parseKey("page:p1") -> {kind, id} | null  its reverse
     XN.searchApi.route(kind, id) -> href                   the view of a record kind
     XN.searchApi.rank({id, mode, kinds, q, list, idOf, local, redraw, keepOrder}) -> rows
       a list filter: the rows the server ranked for q (cached), else local() while the answer comes, then redraw() once it is there */
(function () {
    "use strict";

    const XN = window.XN;
    const sa = (XN.searchApi = {});
    const KEY_PREFIX = { pages: "page", journal: "journal", tasks: "task", media: "media", bookmarks: "bm", snippets: "snip", tables: "table" }; // Ids of 00-model.js
    const VIEW = { pages: "notebook.wiki", journal: "notebook.journal", tasks: "notebook.tasks", media: "notebook.media", bookmarks: "notebook.bookmarks",
        snippets: "notebook.snippets", tables: "notebook.tables", rows: "notebook.tables", calendar: "notebook.calendar", templates: "notebook.templates" }; // View of a kind
    const ICON = { pages: "wiki", journal: "journal", tasks: "tasks", media: "image", bookmarks: "bookmark", snippets: "code", tables: "table", rows: "table", calendar: "calendar", templates: "copy" };
    const DEBOUNCE_MS = 120; // Between the last key and the request of a list filter
    const MAX_PAGES = 5; // Pages of 100 read for a list filter (500 rows ranked by the server, the rest stays out)
    const MAX_CACHE = 64; // Queries kept per list
    const cache = {}; // "base kinds q" -> {ids: [id] | null}
    const timers = {};
    let cached = [];

    function enc(id) { return encodeURIComponent(id); }
    sa.base = function (mode) {
        const store = XN.store;
        if (!XN.api || !XN.api.transport() || !store || store.modes().indexOf(mode) < 0 || !store.ready(mode)) { return ""; }
        return store.baseId(mode) || "";
    };
    sa.search = function (base, q, opts) {
        opts = opts || {};
        return XN.api.get("/b/" + enc(base) + "/search", { q: q, kinds: opts.kinds, group: opts.group, limit: opts.limit, cursor: opts.cursor, lang: opts.lang || XN.state.get("lang") });
    };
    sa.cross = function (from, q, opts) {
        opts = opts || {};
        return XN.api.get("/search", { from: from, q: q, kinds: opts.kinds, limit: opts.limit, lang: opts.lang || XN.state.get("lang") });
    };
    sa.complete = function (base, q, opts) {
        opts = opts || {};
        return XN.api.get("/b/" + enc(base) + "/complete", { q: q, field: opts.field, kinds: opts.kinds, table: opts.table, prop: opts.prop, limit: opts.limit })
            .then(function (res) { return res.data.items || []; });
    };
    sa.related = function (base, kind, id, limit) {
        return XN.api.get("/b/" + enc(base) + "/search/related", { kind: kind, id: id, limit: limit || 5 }).then(function (res) { return res.data.results || []; });
    };
    sa.classify = function (base, text, title) {
        return XN.api.post("/b/" + enc(base) + "/search/classify", title ? { text: text, title: title } : { text: text }).then(function (res) { return res.data; });
    };
    sa.recents = function (base) { return XN.api.get("/b/" + enc(base) + "/palette/recents").then(function (res) { return res.data.items || []; }); };
    sa.saveRecents = function (base, keys) { return XN.api.put("/b/" + enc(base) + "/palette/recents", { items: keys }).then(function (res) { return res.data.items || []; }); };
    sa.keyOf = function (kind, id) { return KEY_PREFIX[kind] ? KEY_PREFIX[kind] + ":" + id : kind + ":" + id; };
    /* {kind, id} of a key of the client index ("page:p1"), null for a key that is not a record (views, rows) */
    sa.parseKey = function (key) {
        const at = String(key).indexOf(":");
        const prefix = String(key).slice(0, at);
        const kind = Object.keys(KEY_PREFIX).filter(function (k) { return KEY_PREFIX[k] === prefix; })[0];
        return at > 0 && kind ? { kind: kind, id: String(key).slice(at + 1) } : null;
    };
    sa.icon = function (kind) { return ICON[kind] || "text"; };
    sa.route = function (kind, id) {
        const view = VIEW[kind];
        if (!view || !XN.views.get(view)) { return XN.router.href("notebook." + XN.modes.get("notebook").defaultView); }
        return kind === "rows" ? XN.router.href(view) : XN.router.href(view, id);
    };

    /* ---------- List filters ---------- */
    function remember(key, value) {
        cache[key] = value;
        cached = cached.filter(function (k) { return k !== key; }).concat([key]);
        while (cached.length > MAX_CACHE) { delete cache[cached.shift()]; }
    }
    /* every id the server ranks for q, best first (up to MAX_PAGES pages) */
    function fetchIds(base, q, kinds) {
        const ids = [];
        function page(cursor, n) {
            return sa.search(base, q, { kinds: kinds, limit: 100, cursor: cursor }).then(function (res) {
                res.data.results.forEach(function (r) { ids.push(r.id); });
                return res.next && n + 1 < MAX_PAGES ? page(res.next, n + 1) : ids;
            });
        }
        return page(undefined, 0);
    }
    sa.rank = function (o) {
        const q = String(o.q || "").trim();
        const base = q ? sa.base(o.mode || "notebook") : "";
        if (!base) { return o.local(); }
        const key = base + "\u0000" + o.kinds + "\u0000" + q;
        const hit = cache[key];
        if (hit && hit.ids) {
            const pos = {};
            hit.ids.forEach(function (id, i) { pos[id] = i; });
            const rows = o.list.filter(function (r) { return pos[o.idOf(r)] !== undefined; });
            return o.keepOrder ? rows : rows.sort(function (a, b) { return pos[o.idOf(a)] - pos[o.idOf(b)]; });
        }
        if (!hit) {
            if (timers[o.id]) { clearTimeout(timers[o.id]); }
            timers[o.id] = setTimeout(function () {
                timers[o.id] = null;
                if (cache[key]) { return; }
                remember(key, { ids: null });
                fetchIds(base, q, o.kinds).then(function (ids) {
                    remember(key, { ids: ids });
                    if (o.redraw) { o.redraw(); }
                }, function () { /* the server refused (invalid query, closed base): the client result stays */ });
            }, DEBOUNCE_MS);
        }
        return o.local();
    };
    sa.forget = function () { Object.keys(cache).forEach(function (k) { delete cache[k]; }); cached = []; };
    /* a record changed: the cached rankings are stale */
    if (!XN.bus) { return; } // the component frames of styles/ have no API
    XN.bus.on("data", sa.forget);
    XN.bus.on("api-event", function (ev) { if (ev && (ev.type === "lock" || ev.type === "wipe" || ev.type === "change")) { sa.forget(); } });
})();
