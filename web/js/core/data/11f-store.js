/* xnote - XN.store: the records of a mode, kept in memory and in step with the server (docs/dev/ARCHITECTURE.md, section 8).
   The data set of a mode (XN.data.get(mode)) is the cache: one array per kind. The views edit the records in place, then
   announce it (XN.bus "data"): the store finds what changed against the last state the server confirmed and sends it
   (create, update with If-Match, delete).
     No answer (network, timeout, 401, 5xx): the change stays here and is sent again, after 1 s, 2 s... 30 s, when the network
     comes back and when the events reconnect. A write whose answer was lost is recognised and never applied twice.
     Refused (read only, invalid, changed elsewhere): the record is put back as the server has it.
     XN.store.load(mode) -> Promise<data set>   fetches every kind of the mode, once (the router waits for it before a render)
     XN.store.ready(mode) -> boolean            the data set is there (always true for a mode that does not use the API)
     XN.store.save(kind, record) -> Promise<record>   adds the record when it is new, then sends what changed
     XN.store.remove(kind, id) -> Promise<void>
     XN.store.sync(mode) -> Promise<[{kind, id, op, ok, pending, error}]>   sends the pending changes (one at a time, in order)
     XN.store.pending() -> number of changes the server has not confirmed yet;  XN.store.retry() sends them now
     XN.store.attach(mode, set, {base, revs}) adopts a data set already in memory (the demo base)
     XN.store.data(mode) -> data set            the loaded data set, or an empty one: what the app views (TTY, formats) read
     XN.store.loadAll() -> Promise<null>        loads every API mode that has an open base, skips the others
     XN.store.forget(mode)                      drops the cache and the event stream (lock, wipe)
   XN.bus: "data" {mode, remote: true} after the store changed the records itself; "store-error" {mode, kind, id, op, code,
   message, conflict, pending} when a change was refused (the record is already restored) or waits (pending: true, once);
   "sync" {pending, up} when the number of waiting changes or the state of the event stream moves; "api-event" for lock, wipe, job.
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
    const RETRY_FIRST = 1000; // ms before the first new try of a change without answer
    const RETRY_MAX = 30000; // ms between two tries, at most
    const TRIED_MAX = 8; // Payloads without answer remembered per record
    const store = (XN.store = { KINDS: KINDS, SET_KEY: SET_KEY });
    /* mode -> {from(rec, item), to(rec), loaded(base), synced(base)}: the modes whose records the views hold in another shape than the server */
    const shapes = (store.shapes = {});
    /* a real server answers (not the demo one): the Vault and Profiler bases are read from it too */
    store.live = function () {
        KINDS.vault = ["entries"];
        KINDS.profiler = ["entities", "relations", "events", "sources", "findings"];
        store.isLive = true;
    };
    const states = {}; // mode -> {mode, base, set, meta, chain, queued, close, unsent, tried, delay, turn, busy}; meta[kind][id] = {rev, snap}
    let up = true; // the event stream is connected
    let shown = 0; // waiting changes last announced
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
        const st = { mode: mode, base: opts.base || mode, set: set, meta: {}, chain: Promise.resolve(), queued: false, close: null, unsent: {}, tried: {}, delay: 0, turn: 0, busy: false };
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
    /* a real server: a mode the demo files filled directly (vault, profiler) is empty until one of its bases is loaded */
    store.emptyDemo = function () {
        ["vault", "profiler"].forEach(function (mode) {
            const demoSet = XN.data.get(mode);
            if (!store.isLive || states[mode] || !demoSet) { return; }
            const set = {};
            Object.keys(demoSet).forEach(function (key) { set[key] = Array.isArray(demoSet[key]) ? [] : demoSet[key]; });
            set.base = { id: "", name: "", owner: "", created: "" };
            XN.data.register(mode, set);
        });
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
        announce();
        if (mode === "notebook") { // nothing of the base stays in the page: the content settings, the media elements and their sizes
            if (kept) { kept.dialog.close(); }
            if (XN.contentSync) { XN.contentSync.forget(); }
            if (XN.media) { XN.media.release(); }
            if (XN.drafts) { XN.drafts.clear(); }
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
    function keyOf(op) { return op.kind + "/" + op.id; }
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
            /* created without answer, then removed here: the server may hold it */
            Object.keys(st.tried).forEach(function (key) {
                const id = key.slice(kind.length + 1);
                if (key.indexOf(kind + "/") === 0 && !seen[id] && !meta[id]) { ops.push({ op: "orphan", kind: kind, id: id }); }
            });
        });
        return ops;
    }
    function result(op, error) { return { kind: op.kind, id: op.id, op: op.op, ok: !error, pending: !!(error && error.pending), error: error || null }; }
    /* no answer, or one that another try can change: the edit is kept */
    function transient(err) { return (err.status === 0 && err.code !== "net.aborted") || err.status >= 500 || err.status === 401 || err.status === 408 || err.status === 429; }
    function absent(v) { return v === undefined || v === null || v === "" || (Array.isArray(v) && !v.length); }
    /* the same document whatever the order of its keys; an empty optional member counts as absent */
    function canonical(v) {
        if (Array.isArray(v)) { return "[" + v.map(canonical).join(",") + "]"; }
        if (v && typeof v === "object") {
            return "{" + Object.keys(v).filter(function (k) { return !absent(v[k]); }).sort().map(function (k) { return JSON.stringify(k) + ":" + canonical(v[k]); }).join(",") + "}";
        }
        return JSON.stringify(v === undefined ? null : v);
    }
    /* every member of sent is in got: a shaped record gains members on the server (history, dates) */
    function holds(got, sent) {
        if (sent && typeof sent === "object" && !Array.isArray(sent)) {
            return !!got && typeof got === "object" && Object.keys(sent).every(function (k) { return absent(sent[k]) ? absent(got[k]) : holds(got[k], sent[k]); });
        }
        return canonical(got) === canonical(sent);
    }
    /* what the server holds is what was sent (a JSON text) */
    function same(st, got, sent) {
        const want = JSON.parse(sent);
        return shapes[st.mode] ? holds(got, want) : canonical(got) === canonical(want);
    }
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
            } else if (transient(err)) { throw err; }
            else { restore(st, op); }
        });
    }
    function write(method, url, body, rev) {
        return api.request(method, url, { body: body, rev: rev, timeout: 30000 });
    }
    /* sent: the JSON text of the document of a create or an update */
    function send(st, op, sent) {
        const kind = op.kind;
        if (op.op === "create") {
            const snap = snapshot(kind, op.rec);
            return write("POST", path(st, kind), { author: author(), id: op.id, data: JSON.parse(sent) }).then(function (res) {
                if (!ID_FIELD[kind] && res.data.id !== op.id) { op.rec.id = res.data.id; }
                st.meta[kind][res.data.id] = { rev: res.data.rev, snap: snap };
            });
        }
        if (op.op === "update") {
            const snap = snapshot(kind, op.rec);
            return write("PUT", path(st, kind, op.id), { author: author(), data: JSON.parse(sent) }, st.meta[kind][op.id].rev).then(function (res) {
                st.meta[kind][op.id] = { rev: res.data.rev, snap: snap };
            });
        }
        if (op.op === "orphan") {
            return api.get(path(st, kind, op.id)).then(function (res) {
                const ours = st.tried[keyOf(op)].some(function (text) { return same(st, res.data.data, text); });
                return ours ? api.del(path(st, kind, op.id), res.data.rev, { author: author() }) : null;
            }, function (err) { if (err.status !== 404) { throw err; } });
        }
        return api.del(path(st, kind, op.id), st.meta[kind][op.id].rev, { author: author() }).then(function () { delete st.meta[kind][op.id]; });
    }
    function done(st, op) {
        delete st.unsent[keyOf(op)];
        delete st.tried[keyOf(op)];
        return result(op);
    }
    function report(st, op, err, conflict, text) {
        XN.bus.emit("store-error", { mode: st.mode, kind: op.kind, id: op.id, op: op.op, code: err.code, message: err.message, conflict: conflict, pending: !!err.pending, text: text || "" });
    }
    /* the change waits; sent: what left without an answer, null when nothing was sent */
    function keep(st, op, err, sent) {
        const key = keyOf(op);
        const first = !st.unsent[key];
        if (sent !== null) {
            const list = (st.tried[key] = st.tried[key] || []);
            if (list.indexOf(sent) < 0) { list.push(sent); }
            if (list.length > TRIED_MAX) { list.shift(); }
        }
        err.pending = true;
        st.unsent[key] = true;
        if (first) { report(st, op, err, false); }
        return result(op, err);
    }
    function textsOf(v) {
        if (typeof v === "string") { return v; }
        return v && typeof v === "object" ? Object.keys(v).map(function (k) { return textsOf(v[k]); }).filter(Boolean).join("\n") : "";
    }
    /* the texts of a refused write that the record does not hold: what the user typed and would lose */
    function lost(st, op) {
        if (!op.sent) { return ""; }
        const i = findIndex(st.set[setKey(op.kind)], op.kind, op.id);
        const now = i >= 0 ? outbound(st.mode, op.kind, st.set[setKey(op.kind)][i]) : {};
        const sent = JSON.parse(op.sent);
        return Object.keys(sent).filter(function (k) { return canonical(sent[k]) !== canonical(now[k]); })
            .map(function (k) { return textsOf(sent[k]); }).filter(Boolean).join("\n\n");
    }
    function refused(st, op, err) {
        const conflict = err.status === 409 || err.code === "storage.conflict";
        let undo = Promise.resolve();
        if (err.status === 404 && op.op !== "create") {
            const i = findIndex(st.set[setKey(op.kind)], op.kind, op.id);
            if (op.op === "update" && i >= 0) { st.set[setKey(op.kind)].splice(i, 1); }
            delete st.meta[op.kind][op.id];
        } else if (conflict && op.op !== "delete") { undo = takeServerVersion(st, op); }
        else if (shapes[st.mode] && op.op !== "create") { undo = takeServerVersion(st, op); } // a shaped record cannot be rebuilt from its snapshot
        else { restore(st, op); }
        return undo.then(function () {
            delete st.unsent[keyOf(op)];
            delete st.tried[keyOf(op)];
            report(st, op, err, conflict, lost(st, op));
            return result(op, err);
        }, function (lost) { return keep(st, op, lost, null); });
    }
    /* a conflict: our own write whose answer was lost, or a change made elsewhere */
    function reconcile(st, op, err, sent) {
        return api.get(path(st, op.kind, op.id)).then(function (res) {
            if (same(st, res.data.data, sent)) {
                st.meta[op.kind][op.id] = { rev: res.data.rev, snap: snapshot(op.kind, op.rec) };
                return done(st, op);
            }
            if ((st.tried[keyOf(op)] || []).some(function (text) { return same(st, res.data.data, text); })) { // an earlier try arrived: send what changed since
                st.meta[op.kind][op.id] = { rev: res.data.rev, snap: snapshot(op.kind, fromItem(op.kind, res.data)) };
                return run(st, { op: "update", kind: op.kind, id: op.id, rec: op.rec }, true);
            }
            return refused(st, op, err);
        }, function (lost) {
            return transient(lost) ? keep(st, op, lost, sent) : refused(st, op, err);
        });
    }
    function run(st, op, again) {
        const sent = op.op === "create" || op.op === "update" ? JSON.stringify(outbound(st.mode, op.kind, op.rec)) : null;
        op.sent = sent;
        return send(st, op, sent).then(function () { return done(st, op); }, function (err) {
            if (op.op === "delete" && err.status === 404) { delete st.meta[op.kind][op.id]; return done(st, op); } // already gone
            if (transient(err)) { return keep(st, op, err, sent); }
            if (!again && sent !== null && (err.status === 409 || err.code === "storage.conflict")) { return reconcile(st, op, err, sent); }
            return refused(st, op, err);
        });
    }
    function announce() {
        const pending = store.pending();
        if (pending === shown) { return; }
        shown = pending;
        XN.bus.emit("sync", { pending: pending, up: up });
    }
    function later(st) {
        st.delay = st.delay ? Math.min(RETRY_MAX, st.delay * 2) : RETRY_FIRST;
        const turn = (st.turn += 1);
        window.setTimeout(function () { if (turn === st.turn && states[st.mode] === st) { store.sync(st.mode); } }, st.delay);
    }
    function runAll(st) {
        const results = [];
        const ops = plan(st);
        const planned = {};
        let offline = null;
        ops.forEach(function (op) { planned[keyOf(op)] = true; });
        Object.keys(st.unsent).forEach(function (key) { if (!planned[key]) { delete st.unsent[key]; } });
        st.busy = ops.length > 0;
        return ops.reduce(function (chain, op) {
            return chain.then(function () {
                /* without network the others would only wait for their own timeout */
                const next = offline ? Promise.resolve(keep(st, op, offline, null)) : run(st, op);
                return next.then(function (r) { if (r.pending && r.error.status === 0) { offline = r.error; } results.push(r); });
            });
        }, Promise.resolve()).then(function () {
            st.busy = false;
            st.turn += 1;
            if (Object.keys(st.unsent).length) { later(st); } else { st.delay = 0; }
            announce();
            if (results.some(function (r) { return !r.ok && !r.pending; })) { touched(st); }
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
    store.pending = function () {
        return Object.keys(states).reduce(function (n, mode) { return n + Object.keys(states[mode].unsent).length; }, 0);
    };
    /* a change sent or waiting: closing the page now would lose it */
    store.unsaved = function () {
        return Object.keys(states).some(function (mode) { return states[mode].busy || Object.keys(states[mode].unsent).length > 0; });
    };
    store.retry = function () {
        return Promise.all(Object.keys(states).filter(function (mode) { return Object.keys(states[mode].unsent).length; }).map(function (mode) {
            states[mode].delay = 0;
            return store.sync(mode);
        }));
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
        if (!meta && i >= 0) { return Promise.resolve(); } // Created here, not confirmed yet: the send sorts it out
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
            if (meta && at >= 0 && snapshot(kind, list[at]) !== meta.snap) { return; } // Edited while it was fetched
            if (at >= 0) { replaceContents(list[at], rec); } else { list.push(rec); }
            st.meta[kind][id] = { rev: res.data.rev, snap: snapshot(kind, rec) };
            touched(st);
        }, function () { /* gone since: its delete event follows */ });
    }
    /* after a cut the missed events are gone: list again, keep what was edited here */
    function refresh(st) {
        return Promise.all(KINDS[st.mode].map(function (kind) { return listAll(st.base, kind); })).then(function (lists) {
            let changed = false;
            KINDS[st.mode].forEach(function (kind, k) {
                const meta = st.meta[kind];
                const list = st.set[setKey(kind)];
                const seen = {};
                lists[k].forEach(function (item) {
                    const id = String(item.id);
                    const i = findIndex(list, kind, id);
                    const m = meta[id];
                    seen[id] = true;
                    if (m ? m.rev >= item.rev || i < 0 || snapshot(kind, list[i]) !== m.snap : i >= 0) { return; }
                    const rec = fromItem(kind, item);
                    if (i >= 0) { replaceContents(list[i], rec); } else { list.push(rec); }
                    meta[id] = { rev: item.rev, snap: snapshot(kind, rec) };
                    changed = true;
                });
                Object.keys(meta).forEach(function (id) {
                    const i = findIndex(list, kind, id);
                    if (seen[id] || (i >= 0 && snapshot(kind, list[i]) !== meta[id].snap)) { return; }
                    if (i >= 0) { list.splice(i, 1); changed = true; }
                    delete meta[id];
                });
            });
            if (changed) { touched(st); }
        }, function () { /* cut again: the next reconnection lists once more */ });
    }
    function onEvent(st, ev) {
        if (!ev) { return; }
        if (ev.type === "link") { up = !!(ev.data && ev.data.up); XN.bus.emit("sync", { pending: store.pending(), up: up }); return; }
        if (ev.type === "reconnect") {
            st.delay = 0;
            st.chain = st.chain.then(function () { return refresh(st); });
            store.sync(st.mode);
            return;
        }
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
    /* for the writes that do not go through the records (table rows, settings) */
    store.transient = transient;
    store.lostText = function (value) { const text = textsOf(value); if (text && XN.ui && XN.ui.modal) { offer(text); } };
    XN.bus.on("data", function (ev) {
        if (ev && !ev.remote && ev.mode && states[ev.mode]) { schedule(states[ev.mode]); }
    });
    XN.bus.on("store-error", function (ev) {
        if (!XN.ui || !XN.ui.toast || ev.pending) { return; } // a waiting change: the banner says it
        XN.ui.toast(ev.conflict ? XN.t("store.err.conflict") : XN.t("store.err.failed", { message: ev.message }), "err");
        if (ev.text && XN.ui.modal && !(XN.drafts && XN.drafts.holds(ev.kind, ev.id))) { offer(ev.text); }
    });

    /* ---------- What a refused write carried: kept on screen until the user closes it ---------- */
    let kept = null;
    function offer(text) {
        if (kept) { kept.area.value += "\n\n----\n\n" + text; return; }
        const area = XN.h("textarea.mono", { rows: 10, readonly: true, "aria-label": XN.t("store.lost.title") });
        area.value = text;
        kept = { area: area, dialog: null };
        kept.dialog = XN.ui.modal({ title: XN.t("store.lost.title"), width: 560, sticky: true, onClose: function () { kept = null; },
            body: XN.h("div.stack", XN.h("p", XN.t("store.lost.text")), area, XN.ui.copyButton(function () { return area.value; }, XN.t("store.lost.what"))),
            actions: [{ label: XN.t("ui.close") }] });
    }

    /* ---------- The banner: what is not saved, and the lost connection ---------- */
    let banner = null;
    let waited = 0;
    XN.bus.on("sync", function (ev) {
        if (waited && !ev.pending && XN.ui && XN.ui.toast) { XN.ui.toast(XN.t("store.sent")); }
        waited = ev.pending;
        if (ev.pending || !ev.up) {
            if (!banner) {
                banner = XN.h("div.sync-banner", { role: "status" });
                document.body.appendChild(banner);
            }
            banner.textContent = "";
            banner.appendChild(XN.h("span", ev.pending ? XN.t("store.pending", { count: ev.pending }) : XN.t("store.offline")));
            if (ev.pending) { banner.appendChild(XN.h("button.btn", { type: "button", onclick: function () { store.retry(); } }, XN.t("store.retry_now"))); }
        } else if (banner) {
            banner.remove();
            banner = null;
        }
    });
    if (window.addEventListener) {
        window.addEventListener("online", function () { store.retry(); });
        window.addEventListener("beforeunload", function (ev) {
            if (!store.unsaved() && !(XN.drafts && XN.drafts.dirty())) { return; }
            ev.preventDefault();
            ev.returnValue = "";
        });
    }
})();
