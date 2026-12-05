/* xnote - XN.contentSync: the content languages and the default author of a base live in the base (docs/dev/api/M4-4A.md section 4), not in the browser.
   GET /b/{b}/settings/content fills the preferences (content.langs, content.defaultLang, content.fallback, content.untranslatedTags, author.default) when the
   Notebook is loaded; a change of one of them is sent back with PUT and If-Match (a stale revision: the server's version is taken). The names the pages
   mention (known) feed the author completion.
     XN.contentSync.load(base) -> Promise     asks the server and applies it (no echo)
     XN.contentSync.rev(), known(), active()  the revision of the record, the names, whether a base is followed
     XN.contentSync.flush() -> Promise        sends a pending change now (tests, lock)
     XN.contentSync.forget()                  stops following the base (lock, wipe) */
(function () {
    "use strict";

    const XN = window.XN;
    const sync = (XN.contentSync = {});
    const KEYS = ["content.langs", "content.defaultLang", "content.fallback", "content.untranslatedTags", "author.default"];
    let base = null;
    let rev = 0;
    let known = [];
    let applying = false;
    let timer = null;
    let dirty = false;
    let chain = Promise.resolve();

    function path() { return "/b/" + encodeURIComponent(base) + "/settings/content"; }
    function apply(data) {
        const c = data.content;
        applying = true;
        try {
            XN.state.set({ "content.langs": c.langs.slice(), "content.defaultLang": c.defaultLang, "content.fallback": c.fallback, "content.untranslatedTags": c.untranslatedTags, "author.default": data.author.name });
        } finally { applying = false; }
        known = (data.known || []).slice();
    }
    sync.rev = function () { return rev; };
    sync.known = function () { return known.slice(); };
    sync.active = function () { return !!base; };
    sync.load = function (id) {
        base = id;
        return XN.api.get(path()).then(function (res) { rev = res.rev; apply(res.data); }, function () { /* a base without the route (older server): the preferences stay local */ base = null; });
    };
    sync.forget = function () { base = null; rev = 0; known = []; dirty = false; if (timer) { clearTimeout(timer); timer = null; } };

    function send() {
        timer = null;
        if (!base || !dirty) { return Promise.resolve(); }
        dirty = false;
        const body = { author: XN.author.get(), data: {
            content: { langs: XN.state.get("content.langs"), defaultLang: XN.state.get("content.defaultLang"), fallback: XN.state.get("content.fallback"), untranslatedTags: XN.state.get("content.untranslatedTags") },
            author: { name: XN.author.get() } } };
        return XN.api.put(path(), body, rev).then(function (res) { rev = res.rev; apply(res.data); }, function (err) {
            // stale or refused: the base is right, the page takes its version
            return XN.api.get(path()).then(function (res) { rev = res.rev; apply(res.data); XN.bus.emit("store-error", { mode: "notebook", kind: "settings", id: "content", op: "update", code: err.code, message: err.message, conflict: err.status === 409 }); });
        });
    }
    sync.flush = function () {
        if (timer) { clearTimeout(timer); }
        chain = chain.then(send);
        return chain;
    };
    XN.bus.on("pref", function (ev) {
        if (applying || !base || !ev || !ev.changed || !ev.changed.some(function (k) { return KEYS.indexOf(k) >= 0; })) { return; }
        dirty = true;
        if (timer) { clearTimeout(timer); }
        timer = setTimeout(function () { chain = chain.then(send); }, 400);
    });
    XN.bus.on("api-event", function (ev) {
        if (!ev) { return; }
        if (ev.type === "lock" || ev.type === "wipe") { sync.forget(); }
    });
    XN.author.addSource(function () { return known; });
})();
