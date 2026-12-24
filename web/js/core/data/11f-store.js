/* xnote - XN.store: the records of a mode, kept in memory and in step with the server (docs/dev/ARCHITECTURE.md, section 8).
   The data set of a mode (XN.data.get(mode)) is the cache: one array per kind. The views edit the records in place, then
   announce it (XN.bus "data"): the store finds what changed against the last state the server confirmed and sends it
   (create, update with If-Match, delete). An error or a conflict puts the record back as the server has it.
     XN.store.load(mode) -> Promise<data set>   fetches every kind of the mode, once (the router waits for it before a render)
     XN.store.ready(mode) -> boolean            the data set is there (always true for a mode that does not use the API)
     XN.store.save(kind, record) -> Promise<record>   adds the record when it is new, then sends what changed
     XN.store.remove(kind, id) -> Promise<void>
     XN.store.sync(mode) -> Promise<[{kind, id, op, ok, error}]>   sends the pending changes (one at a time, in order)
     XN.store.attach(mode, set, {base, revs}) adopts a data set already in memory (the demo base)
     XN.store.data(mode) -> data set            the loaded data set, or an empty one: what the app views (TTY, formats) read
     XN.store.loadAll() -> Promise<null>        loads every API mode that has an open base, skips the others
     XN.store.forget(mode)                      drops the cache and the event stream (lock, wipe)
   XN.bus: "data" {mode, remote: true} after the store changed the records itself; "store-error" {mode, kind, id, op, code,
   message, conflict} when the server refused a change (the record is already restored); "api-event" for lock, wipe, job.
   XN.demo.set(mode, set) / get(mode): the fake data sets, used by the demo backend (demo/fake-api.js) and the node tests. */
(function () {
    "use strict";

    const XN = window.XN;
    const api = XN.api;
    const KINDS = {
        notebook: ["pages", "journal", "tasks", "media", "bookmarks", "snippets", "tables", "templates", "calendar"],
    }; // Kinds served by the API, by mode (ARCHITECTURE section 6)
    const SET_KEY = { calendar: "events", events: "timeline" }; // Kinds kept in the data set under another name: {kind: key of the set}
    const ID_FIELD = { journal: "date" }; // Kinds whose natural key is not "id": one entry per day
    const LOCAL = {}; // Lists of the data set that the API does not serve: kept in memory, fed by the demo data only
    const PAGE = 500; // Records asked per list request
    const store = (XN.store = { KINDS: KINDS, SET_KEY: SET_KEY });
    /* mode -> {from(rec, item), to(rec), loaded(base), synced(base)}: the modes whose records the views hold in another shape than the server */
    const shapes = (store.shapes = {});
    /* a real server answers (not the demo one): the Vault and Profiler bases are read from it too */
    store.live = function () {
        KINDS.vault = ["entries"];
        KINDS.profiler = ["entities", "relations", "events", "sources", "findings"];
        store.isLive = true;
    };
    const states = {}; // mode -> {mode, base, set, meta, chain, queued, close}; meta[kind][id] = {rev, snap}
    const loading = {};
    const tried = {}; // mode -> a load was attempted (loadAll), whatever the result
    const demo = {};

    XN.demo = {
        set: function (mode, set) { demo[mode] = set; },
        get: function (mode) { return demo[mode] || null; },
    };

    /* ---------- Records <-> wire ---------- */
    function setKey(kind) { return SET_KEY[kind] || kind; }
    function idOf(kind, rec) { return String(rec[ID_FIELD[kind] || "id"]); }
    /* the JSON document of the record: the id is the key of the record, not a field of it (except the natural key) */
    function strip(kind, rec) {
        const copy = Object.assign({}, rec);
        if (!ID_FIELD[kind]) { delete copy.id; }
        return copy;
    }
    function snapshot(kind, rec) { return JSON.stringify(strip(kind, rec)); }
    /* the server drops an empty optional member (a record without tag has no `tags`): the views read these lists as they are */
    const LISTS = { pages: ["tags", "authors"], tasks: ["tags"], journal: ["tags", "tasks", "events"], calendar: ["tags"], bookmarks: ["tags"], snippets: ["tags"], media: ["tags"], entities: ["aliases", "tags", "attrs"], events: ["entities"], sources: ["tags"] };
    function fromItem(kind, item) {
        const out = ID_FIELD[kind] ? Object.assign({}, item.data) : Object.assign({ id: item.id }, item.data);
        (LISTS[kind] || []).forEach(function (key) { if (!Array.isArray(out[key])) { out[key] = []; } });
        const shape = shapes[modeOf(kind)];
        return shape ? shape.from(out, item) : out;
    }
    /* what a write carries: the record as the server stores it */
    function outbound(mode, kind, rec) { return shapes[mode] ? shapes[mode].to(rec) : strip(kind, rec); }
    function replaceContents(target, source) {
        Object.keys(target).forEach(function (k) { delete target[k]; });
        Object.assign(target, source);
    }
    function modeOf(kind) {
        return Object.keys(KINDS).filter(function (m) { return KINDS[m].indexOf(kind) >= 0; })[0] || null;
    }
    function findIndex(list, kind, id) {
        for (let i = 0; i < list.length; i += 1) { if (idOf(kind, list[i]) === id) { return i; } }
        return -1;
    }
    function path(st, kind, id) {
        return "/b/" + encodeURIComponent(st.base) + "/" + kind + (id === undefined ? "" : "/" + encodeURIComponent(id));
    }
    function author() { return XN.author ? XN.author.get() : undefined; }
    function touched(st) {
        if (XN.search && XN.search.invalidate) { XN.search.invalidate(st.mode); }
        XN.bus.emit("data", { mode: st.mode, remote: true });
    }

    /* the lists derived from the records, since the API serves records only (the demo sets them by hand) */
    function derive(set) {
        if (!Object.prototype.hasOwnProperty.call(set, "sections")) {
            Object.defineProperty(set, "sections", { enumerable: true, configurable: true, get: function () {
                return (set.pages || []).reduce(function (all, p) { if (p.folder && all.indexOf(p.folder) < 0) { all.push(p.folder); } return all; }, []);
            } });
        }
        if (!Object.prototype.hasOwnProperty.call(set, "people")) {
            Object.defineProperty(set, "people", { enumerable: true, configurable: true, get: function () {
                return (set.pages || []).reduce(function (all, p) {
                    (p.authors || []).forEach(function (n) { if (all.indexOf(n) < 0) { all.push(n); } });
                    return all;
                }, []);
            } });
        }
    }

    /* ---------- State of a mode ---------- */
    store.attach = function (mode, set, opts) {
        opts = opts || {};
        const st = { mode: mode, base: opts.base || mode, set: set, meta: {}, chain: Promise.resolve(), queued: false, close: null };
        (KINDS[mode] || []).forEach(function (kind) {
            const revs = (opts.revs || {})[kind] || {};
            st.meta[kind] = {};
            set[setKey(kind)] = set[setKey(kind)] || [];
            set[setKey(kind)].forEach(function (rec) { st.meta[kind][idOf(kind, rec)] = { rev: revs[idOf(kind, rec)] || 1, snap: snapshot(kind, rec) }; });
        });
        (LOCAL[mode] || []).forEach(function (key) { set[key] = set[key] || []; });
        derive(set);
        if (states[mode] && states[mode].close) { states[mode].close(); }
        states[mode] = st;
        st.close = api.events(function (ev) { onEvent(st, ev); });
        XN.data.register(mode, set);
        return st;
    };
    /* the id of the base a mode is read from (the demo base is named after its mode) */
    store.baseId = function (mode) { return states[mode] ? states[mode].base : ""; };
    store.modes = function () { return Object.keys(KINDS); };
    store.ready = function (mode) {
        if (mode === "app") { return store.modes().every(function (m) { return !!states[m] || tried[m]; }); }
        return !KINDS[mode] || !!states[mode];
    };
    /* the data set of an API mode as the store holds it; an empty one (every list there) while the base is not loaded or not open */
    store.data = function (mode) {
        if (states[mode]) { return states[mode].set; }
        const empty = { base: { id: "", name: "", owner: "", created: "" } };
        (KINDS[mode] || []).forEach(function (kind) { empty[setKey(kind)] = []; });
        return empty;
    };
    /* loads every API mode that has an open base (the app views read them); a mode without one is skipped, never an error */
    store.loadAll = function () {
        return Promise.all(store.modes().map(function (m) {
            return store.load(m).catch(function () { return null; }).then(function () { tried[m] = true; });
        })).then(function () { return null; });
    };
    store.forget = function (mode) {
        const st = states[mode];
        if (st && st.close) { st.close(); }
        delete states[mode];
        delete tried[mode];
        if (mode === "notebook") { // nothing of the base stays in the page: the content settings, the media elements and their sizes
            if (XN.contentSync) { XN.contentSync.forget(); }
            if (XN.media) { XN.media.release(); }
        }
        if (KINDS[mode]) { XN.data.register(mode, null); }
    };
    /* resolves when every change sent so far is answered */
    store.idle = function (mode) { return states[mode] ? states[mode].chain : Promise.resolve(); };

    /* ---------- Load ---------- */
    function findBase(mode) {
        return api.get("/bases").then(function (res) {
            const bases = (res.data || []).filter(function (b) { return b.mode === mode && !b.locked; });
            bases.sort(function (a, b) { return (b.open ? 1 : 0) - (a.open ? 1 : 0); });
            if (!bases.length) { throw new api.Error(404, "storage.no_base", "No open " + mode + " base"); }
            return bases[0];
        });
    }
    function listAll(base, kind) {
        const items = [];
        const next = function (cursor) {
            return api.get("/b/" + encodeURIComponent(base) + "/" + kind, { limit: PAGE, cursor: cursor }).then(function (res) {
                items.push.apply(items, res.data || []);
                return res.next ? next(res.next) : items;
            });
        };
        return next(null);
    }
    store.load = function (mode) {
        if (states[mode]) { return Promise.resolve(states[mode].set); }
        if (!KINDS[mode]) { return Promise.resolve(XN.data.get(mode)); }
        if (loading[mode]) { return loading[mode]; }
        loading[mode] = findBase(mode).then(function (base) {
            return Promise.all(KINDS[mode].map(function (kind) { return listAll(base.id, kind); })).then(function (lists) {
                const set = { base: { id: base.id, name: base.name, owner: base.owner, created: base.created } }; // no duress here: the listing of the bases never carries it
                const revs = {};
                KINDS[mode].forEach(function (kind, i) {
                    revs[kind] = {};
                    set[setKey(kind)] = lists[i].map(function (item) { revs[kind][item.id] = item.rev; return fromItem(kind, item); });
                });
                if (shapes[mode] && shapes[mode].prepare) { shapes[mode].prepare(set); } // what is not a record (icons, folders)
                const st = store.attach(mode, set, { base: base.id, revs: revs });
                if (shapes[mode] && shapes[mode].loaded) { return shapes[mode].loaded(base.id).then(function () { return set; }); }
                if (mode === "notebook" && XN.contentSync) { return XN.contentSync.load(base.id).then(function () { return set; }); } // the content languages and the author live in the base
                return set;
            });
        }).then(function (set) { delete loading[mode]; return set; }, function (err) { delete loading[mode]; throw err; });
        return loading[mode];
    };

    /* ---------- Sending the changes ---------- */
    /* what differs from the last confirmed state: new records, edited records, missing records */
    function plan(st) {
        const ops = [];
        KINDS[st.mode].forEach(function (kind) {
            const meta = st.meta[kind];
            const seen = {};
            st.set[setKey(kind)].forEach(function (rec) {
                const id = idOf(kind, rec);
                seen[id] = true;
                if (!meta[id]) { ops.push({ op: "create", kind: kind, id: id, rec: rec }); }
                else if (snapshot(kind, rec) !== meta[id].snap) { ops.push({ op: "update", kind: kind, id: id, rec: rec }); }
            });
            Object.keys(meta).forEach(function (id) { if (!seen[id]) { ops.push({ op: "delete", kind: kind, id: id }); } });
        });
        return ops;
    }
    function result(op, error) { return { kind: op.kind, id: op.id, op: op.op, ok: !error, error: error || null }; }
    function restore(st, op) {
        const meta = st.meta[op.kind][op.id];
        const list = st.set[setKey(op.kind)];
        const i = findIndex(list, op.kind, op.id);
        const back = meta ? Object.assign(ID_FIELD[op.kind] ? {} : { id: op.id }, JSON.parse(meta.snap)) : null;
        if (op.op === "create" && i >= 0) { list.splice(i, 1); }
        else if (op.op === "update" && i >= 0 && back) { replaceContents(list[i], back); }
        else if (op.op === "delete" && back) { list.push(back); }
    }
    /* the server is right: take its version of the record (404: it is gone) */
    function takeServerVersion(st, op) {
        return api.get(path(st, op.kind, op.id)).then(function (res) {
            const list = st.set[setKey(op.kind)];
            const i = findIndex(list, op.kind, op.id);
            const rec = fromItem(op.kind, res.data);
            if (i >= 0) { replaceContents(list[i], rec); } else { list.push(rec); }
            st.meta[op.kind][op.id] = { rev: res.data.rev, snap: snapshot(op.kind, rec) };
        }, function (err) {
            if (err.status === 404) {
                const i = findIndex(st.set[setKey(op.kind)], op.kind, op.id);
                if (i >= 0) { st.set[setKey(op.kind)].splice(i, 1); }
                delete st.meta[op.kind][op.id];
            } else { restore(st, op); }
        });
    }
    function send(st, op) {
        const kind = op.kind;
        if (op.op === "create") {
            const snap = snapshot(kind, op.rec);
            return api.post(path(st, kind), { author: author(), id: op.id, data: outbound(st.mode, kind, op.rec) }).then(function (res) {
                if (!ID_FIELD[kind] && res.data.id !== op.id) { op.rec.id = res.data.id; }
                st.meta[kind][res.data.id] = { rev: res.data.rev, snap: snap };
            });
        }
        if (op.op === "update") {
            const snap = snapshot(kind, op.rec);
            return api.put(path(st, kind, op.id), { author: author(), data: outbound(st.mode, kind, op.rec) }, st.meta[kind][op.id].rev).then(function (res) {
                st.meta[kind][op.id] = { rev: res.data.rev, snap: snap };
            });
        }
        return api.del(path(st, kind, op.id), st.meta[kind][op.id].rev, { author: author() }).then(function () { delete st.meta[kind][op.id]; });
    }
    function run(st, op) {
        return send(st, op).then(function () { return result(op); }, function (err) {
            const conflict = err.status === 409 || err.code === "storage.conflict";
            let undo;
            if (op.op === "create") { restore(st, op); undo = Promise.resolve(); }
            else if (err.status === 404) {
                const i = findIndex(st.set[setKey(op.kind)], op.kind, op.id);
                if (op.op === "update" && i >= 0) { st.set[setKey(op.kind)].splice(i, 1); }
                delete st.meta[op.kind][op.id];
                undo = Promise.resolve();
            } else if (shapes[st.mode] || (conflict && op.op === "update")) { undo = takeServerVersion(st, op); } // a shaped record cannot be rebuilt from its snapshot
            else { restore(st, op); undo = Promise.resolve(); }
            return undo.then(function () {
                XN.bus.emit("store-error", { mode: st.mode, kind: op.kind, id: op.id, op: op.op, code: err.code, message: err.message, conflict: conflict });
                return result(op, err);
            });
        });
    }
    function runAll(st) {
        const results = [];
        return plan(st).reduce(function (chain, op) {
            return chain.then(function () { return run(st, op).then(function (r) { results.push(r); }); });
        }, Promise.resolve()).then(function () {
            if (results.some(function (r) { return !r.ok; })) { touched(st); }
            if (results.length && shapes[st.mode] && shapes[st.mode].synced) { shapes[st.mode].synced(st.base); }
            return results;
        });
    }
    store.sync = function (mode) {
        const st = states[mode];
        if (!st) { return Promise.resolve([]); }
        st.chain = st.chain.then(function () { return runAll(st); });
        return st.chain;
    };
    function schedule(st) {
        if (st.queued) { return; }
        st.queued = true;
        Promise.resolve().then(function () { st.queued = false; store.sync(st.mode); });
    }
    function outcome(results, kind, id) {
        const bad = results.filter(function (r) { return !r.ok && r.kind === kind && r.id === id; })[0];
        if (bad) { throw bad.error; }
    }
    store.save = function (kind, record) {
        const mode = modeOf(kind);
        const st = mode ? states[mode] : null;
        if (!st) { return Promise.reject(new api.Error(0, "store.not_loaded", "The " + kind + " are not loaded")); }
        const list = st.set[setKey(kind)];
        const id = idOf(kind, record);
        const i = findIndex(list, kind, id);
        if (i < 0) { list.push(record); } else if (list[i] !== record) { list[i] = record; }
        if (XN.search && XN.search.invalidate) { XN.search.invalidate(mode); }
        return store.sync(mode).then(function (results) { outcome(results, kind, id); return record; });
    };
    /* the revision of a record as the server confirmed it (what an If-Match of a route outside the store carries), undefined when unknown */
    store.rev = function (kind, id) {
        const mode = modeOf(kind);
        const st = mode ? states[mode] : null;
        const m = st && st.meta[kind] ? st.meta[kind][String(id)] : null;
        return m ? m.rev : undefined;
    };
    /* a record the server answered by another route (a bulk column write): put it in the data set as the server has it, and announce it */
    store.adopt = function (kind, item) {
        const mode = modeOf(kind);
        const st = mode ? states[mode] : null;
        if (!st || !item) { return; }
        const list = st.set[setKey(kind)];
        const rec = fromItem(kind, item);
        const at = findIndex(list, kind, String(item.id));
        if (at >= 0) { replaceContents(list[at], rec); } else { list.push(rec); }
        st.meta[kind][String(item.id)] = { rev: item.rev, snap: snapshot(kind, rec) };
        touched(st);
    };
    store.remove = function (kind, id) {
        const mode = modeOf(kind);
        const st = mode ? states[mode] : null;
        if (!st) { return Promise.reject(new api.Error(0, "store.not_loaded", "The " + kind + " are not loaded")); }
        const i = findIndex(st.set[setKey(kind)], kind, String(id));
        if (i >= 0) { st.set[setKey(kind)].splice(i, 1); }
        if (XN.search && XN.search.invalidate) { XN.search.invalidate(mode); }
        return store.sync(mode).then(function (results) { outcome(results, kind, String(id)); });
    };

    /* ---------- The events of the server: the changes made elsewhere (MCP, another window, another device) ---------- */
    function applyChange(st, change) {
        const kind = change.kind;
        if (!KINDS[st.mode] || KINDS[st.mode].indexOf(kind) < 0 || (change.base && change.base !== st.base)) { return Promise.resolve(); }
        const id = String(change.id);
        const meta = st.meta[kind][id];
        const list = st.set[setKey(kind)];
        const i = findIndex(list, kind, id);
        if (change.op === "delete") {
            if (i >= 0) { list.splice(i, 1); }
            delete st.meta[kind][id];
            touched(st);
            return Promise.resolve();
        }
        if (meta && change.rev !== undefined && meta.rev >= change.rev) { return Promise.resolve(); } // Our own write, or an old echo
        if (meta && i >= 0 && snapshot(kind, list[i]) !== meta.snap) { return Promise.resolve(); } // Edited here too: the next send answers with a conflict
        return api.get(path(st, kind, id)).then(function (res) {
            const rec = fromItem(kind, res.data);
            const at = findIndex(list, kind, id);
            if (at >= 0) { replaceContents(list[at], rec); } else { list.push(rec); }
            st.meta[kind][id] = { rev: res.data.rev, snap: snapshot(kind, rec) };
            touched(st);
        }, function () { /* gone since: its delete event follows */ });
    }
    function onEvent(st, ev) {
        if (!ev) { return; }
        if (ev.type === "table" && ev.data && ev.data.table) { // a bulk write of the rows of a table: the table record moved too, the rows are asked again by the view
            XN.bus.emit("api-event", ev);
            st.chain = st.chain.then(function () { return applyChange(st, { kind: "tables", id: ev.data.table, op: "update", rev: ev.data.rev, base: ev.data.base }); });
            return;
        }
        if (ev.type === "change" && ev.data && ev.data.kind === "settings" && ev.data.id === "content" && XN.contentSync && XN.contentSync.active()) { XN.contentSync.load(st.base); return; }
        if (ev.type !== "change") { XN.bus.emit("api-event", ev); return; }
        if (ev.data) { st.chain = st.chain.then(function () { return applyChange(st, ev.data); }); }
    }

    /* ---------- Wiring ---------- */
    XN.bus.on("data", function (ev) {
        if (ev && !ev.remote && ev.mode && states[ev.mode]) { schedule(states[ev.mode]); }
    });
    XN.bus.on("store-error", function (ev) {
        if (!XN.ui || !XN.ui.toast) { return; }
        XN.ui.toast(ev.conflict ? XN.t("store.err.conflict") : XN.t("store.err.failed", { message: ev.message }));
    });
})();
