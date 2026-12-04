/* xnote - FAKE BACKEND of the JSON API, in memory: the same routes, envelopes, revisions and errors as the server
   (docs/dev/ARCHITECTURE.md, section 6: the contract), so the UI and its node tests run without the server (file:// page, ?api=fake, tests).
     const server = XN.fakeApi.create({ notebook: dataSet }, { e2e: {seal, open} });
     server.transport                          what XN.api.use() takes
     server.records(base, kind) / server.rev(base, kind, id)   what the "server" holds (tests)
     server.external(base, kind, id, data|null, author)        a change made elsewhere (MCP, another device): data null deletes it
     server.failNext(status, code, message)    the next request answers this error (tests)
     server.readOnly = true                    every write answers 403 base.read_only
     server.log                                [{method, path, ifMatch, body}] of the requests received
   The page uses it when it is not served over http(s), or with ?api=fake; served by the real server it talks to the real API. */
(function () {
    "use strict";

    const XN = window.XN;
    const ID_FIELD = { journal: "date" }; // Kinds whose key is a field of the record, not "id"
    const SET_KEY = { calendar: "events" }; // Same map as XN.store.SET_KEY: the kind "calendar" is the data set list "events"
    const API = "/api/v1";
    const ID_RE = /^[A-Za-z0-9._-]{1,128}$/; // Record ids
    const MAX_STREAMS = 3; // Open /events streams
    const HEARTBEAT_MS = 15000; // Between two heartbeat frames
    const fakeApi = (XN.fakeApi = {});

    function clone(value) { return JSON.parse(JSON.stringify(value)); }
    function reply(status, body) { return Promise.resolve({ status: status, body: body }); }
    function fail(status, code, message, info) { return reply(status, { error: { code: code, message: message, info: info === undefined ? null : info } }); }

    fakeApi.create = function (sets, opts) {
        opts = opts || {};
        const server = { log: [], readOnly: false, e2e: opts.e2e || null };
        const bases = {}; // id -> {info, kinds: {kind: [{id, rev, created, updated, data}]}}
        const listeners = [];
        let failure = null;
        let clock = 0;

        Object.keys(sets).forEach(function (mode) {
            const set = sets[mode];
            const kinds = {};
            const stamp = now();
            Object.keys(XN.store.KINDS).forEach(function (m) { if (m === mode) { XN.store.KINDS[m].forEach(function (kind) { kinds[kind] = []; }); } });
            Object.keys(kinds).forEach(function (kind) {
                kinds[kind] = (set[SET_KEY[kind] || kind] || []).map(function (rec) {
                    const data = clone(rec);
                    const id = ID_FIELD[kind] ? String(rec[ID_FIELD[kind]]) : String(data.id);
                    if (!ID_FIELD[kind]) { delete data.id; }
                    return { id: id, rev: 1, created: stamp, updated: stamp, data: data };
                });
            });
            bases[mode] = { info: { id: mode, alias: mode, mode: mode, name: set.base ? set.base.name : mode, owner: set.base ? set.base.owner : "", created: set.base ? set.base.created : "", kind: "open", level: 0, locked: false, open: true }, kinds: kinds, changes: 0 };
        });

        function emit(base, kind, id, op, rev, author) {
            bases[base].changes += 1;
            listeners.slice().forEach(function (fn) { fn({ type: "change", data: { base: base, kind: kind, id: id, op: op, rev: rev, author: author || null } }); });
        }
        function find(base, kind, id) {
            const list = bases[base].kinds[kind];
            for (let i = 0; i < list.length; i += 1) { if (list[i].id === id) { return i; } }
            return -1;
        }
        function item(rec) { return clone(rec); }
        function now() { return new Date().toISOString(); }
        function mergePatch(target, patch) { // RFC 7386
            if (patch === null || typeof patch !== "object" || Array.isArray(patch)) { return clone(patch); }
            const out = target && typeof target === "object" && !Array.isArray(target) ? target : {};
            Object.keys(patch).forEach(function (k) {
                if (patch[k] === null) { delete out[k]; } else { out[k] = mergePatch(out[k], patch[k]); }
            });
            return out;
        }
        function bad(message) { return fail(400, "api.bad_request", message, { detail: message }); }

        /* ---------- Routes ---------- */
        function route(req) {
            const url = req.path.indexOf(API) === 0 ? req.path.slice(API.length) : req.path;
            const cut = url.indexOf("?");
            const parts = (cut >= 0 ? url.slice(0, cut) : url).split("/").filter(Boolean).map(decodeURIComponent);
            const query = {};
            if (cut >= 0) { url.slice(cut + 1).split("&").forEach(function (kv) { const p = kv.split("="); query[decodeURIComponent(p[0])] = decodeURIComponent(p[1] || ""); }); }
            const write = req.method !== "GET";
            if (["GET", "POST", "PUT", "PATCH", "DELETE"].indexOf(req.method) < 0) { return fail(405, "server.method_not_allowed", req.method + " is not allowed"); }
            if (parts[0] === "session" && parts.length === 1) { return reply(200, { data: { role: "owner", version: "demo", lang: XN.state.get("lang"), route: "", readOnly: server.readOnly }, rev: 0 }); }
            if (parts[0] === "bases" && parts.length === 1 && req.method === "GET") { return reply(200, { data: Object.keys(bases).map(function (id) { return clone(bases[id].info); }), rev: 0 }); }
            if (parts[0] !== "b" || !parts[1] || !parts[2] || parts.length > 4) { return fail(404, "server.not_found", "Unknown route " + req.method + " " + url); }
            const base = parts[1];
            const kind = parts[2];
            if (!bases[base]) { return fail(404, "api.base_not_found", "Unknown base " + base); }
            if (bases[base].info.locked) { return fail(423, "api.base_locked", "The base is locked"); }
            if (!/^[a-z0-9_]{1,32}$/.test(kind)) { return fail(400, "storage.invalid_kind", "Invalid kind", { detail: kind }); }
            if (kind === "events") { return fail(404, "server.not_found", "/b/{b}/events is the change stream, not a record list"); }
            if (!bases[base].kinds[kind]) { bases[base].kinds[kind] = []; }
            if (write && server.readOnly) { return fail(403, "storage.read_only", "The base is open read-only"); }
            const list = bases[base].kinds[kind];
            const author = (req.body && req.body.author) || query.author;
            if (parts.length === 3 && req.method === "GET") { return listRoute(base, list, query); }
            if (parts.length === 3 && req.method === "POST") { return createRoute(base, kind, list, req.body, author); }
            if (parts.length === 3) { return fail(405, "server.method_not_allowed", req.method + " is not allowed here"); }
            if (!ID_RE.test(parts[3]) || parts[3][0] === ".") { return fail(400, "storage.invalid_id", "Invalid id", { detail: parts[3] }); }
            const i = find(base, kind, parts[3]);
            if (i < 0) { return fail(404, "storage.not_found", "No " + kind + " record " + parts[3]); }
            if (req.method === "GET") { return reply(200, { data: item(list[i]), rev: list[i].rev }); }
            if (req.method === "POST") { return fail(405, "server.method_not_allowed", "POST is not allowed here"); }
            const raw = req.headers["If-Match"];
            if (raw === undefined) { return fail(428, "api.precondition_required", "If-Match is required"); }
            const match = /^"?(\d+)"?$/.exec(String(raw));
            if (!match) { return bad("If-Match is not a revision"); }
            if (String(list[i].rev) !== match[1]) { return fail(409, "storage.conflict", "The record changed since revision " + match[1], { rev: list[i].rev }); }
            if (req.method === "DELETE") {
                list.splice(i, 1);
                emit(base, kind, parts[3], "delete", 0, author);
                return reply(200, { data: null, rev: bases[base].changes });
            }
            if (!req.body || typeof req.body.data !== "object" || req.body.data === null || Array.isArray(req.body.data)) { return bad("data is required"); }
            list[i].data = req.method === "PUT" ? clone(req.body.data) : mergePatch(list[i].data, req.body.data);
            list[i].rev += 1;
            list[i].updated = now();
            emit(base, kind, parts[3], "update", list[i].rev, author);
            return reply(200, { data: item(list[i]), rev: list[i].rev });
        }
        function listRoute(base, list, query) {
            const from = query.cursor ? Number(query.cursor) : 0;
            if (!Number.isInteger(from) || from < 0) { return bad("Invalid cursor"); }
            let limit = query.limit === undefined ? 100 : Number(query.limit);
            if (!Number.isInteger(limit) || limit < 0) { return bad("Invalid limit"); }
            if (limit === 0 || limit > 1000) { limit = 1000; }
            const fields = query.fields ? query.fields.split(",") : null;
            const page = list.slice(from, from + limit).map(function (rec) {
                const out = item(rec);
                if (fields) { Object.keys(out.data).forEach(function (k) { if (fields.indexOf(k) < 0) { delete out.data[k]; } }); }
                return out;
            });
            return reply(200, { data: page, rev: bases[base].changes, next: from + limit < list.length ? String(from + limit) : null });
        }
        function createRoute(base, kind, list, body, author) {
            if (!body || typeof body.data !== "object" || body.data === null || Array.isArray(body.data)) { return bad("data is required"); }
            const natural = ID_FIELD[kind];
            let id = body.id ? String(body.id) : (natural ? String(body.data[natural] || "") : "");
            if (id && (!ID_RE.test(id) || id[0] === ".")) { return fail(400, "storage.invalid_id", "Invalid id", { detail: id }); }
            if (!id) { clock += 1; id = "r" + clock; }
            if (find(base, kind, id) >= 0) { return fail(409, "storage.conflict", "The " + kind + " record " + id + " exists"); }
            const stamp = now();
            const rec = { id: id, rev: 1, created: stamp, updated: stamp, data: clone(body.data) };
            list.push(rec);
            emit(base, kind, id, "create", 1, author);
            return reply(201, { data: item(rec), rev: 1 });
        }

        /* ---------- Transport ---------- */
        function handle(req) {
            let body = req.body;
            const wrapped = server.e2e && body && typeof body.e2e === "string";
            return Promise.resolve().then(function () {
                if (wrapped) { return server.e2e.open(body.e2e).then(function (text) { body = JSON.parse(text); }); }
                return null;
            }).then(function () {
                server.log.push({ method: req.method, path: req.path, ifMatch: req.headers["If-Match"], body: body === undefined ? undefined : clone(body) });
                if (failure) { const f = failure; failure = null; return fail(f.status, f.code, f.message); }
                return route({ method: req.method, path: req.path, headers: req.headers, body: body });
            }).then(function (res) {
                if (!server.e2e) { return res; }
                return server.e2e.seal(JSON.stringify(res.body)).then(function (sealed) { return { status: res.status, body: { e2e: sealed } }; });
            });
        }
        server.transport = {
            name: "fake",
            request: handle,
            events: function (onEvent) {
                if (listeners.length >= MAX_STREAMS) {
                    server.log.push({ method: "GET", path: API + "/events", status: 503, code: "server.too_many_streams" });
                    return function () {};
                }
                listeners.push(onEvent);
                const beat = setInterval(function () { onEvent({ type: "heartbeat", data: {} }); }, HEARTBEAT_MS);
                if (beat && typeof beat.unref === "function") { beat.unref(); }
                return function () { clearInterval(beat); const i = listeners.indexOf(onEvent); if (i >= 0) { listeners.splice(i, 1); } };
            },
        };

        /* ---------- Helpers of the tests ---------- */
        server.records = function (base, kind) { return clone(bases[base].kinds[kind]); };
        server.rev = function (base, kind, id) { const i = find(base, kind, String(id)); return i < 0 ? 0 : bases[base].kinds[kind][i].rev; };
        server.failNext = function (status, code, message) { failure = { status: status, code: code || "api.error", message: message || "Failure injected" }; };
        server.external = function (base, kind, id, data, author) {
            const list = bases[base].kinds[kind];
            const i = find(base, kind, String(id));
            if (data === null) { if (i >= 0) { list.splice(i, 1); emit(base, kind, String(id), "delete", 0, author); } return; }
            if (i < 0) { list.push({ id: String(id), rev: 1, created: now(), updated: now(), data: clone(data) }); emit(base, kind, String(id), "create", 1, author); return; }
            list[i].data = clone(data);
            list[i].rev += 1;
            emit(base, kind, String(id), "update", list[i].rev, author);
        };
        return server;
    };

    /* ---------- Which backend the page uses ---------- */
    const search = location.search || "";
    const forced = /[?&]api=(fake|real)(&|#|$)/.exec(search);
    const served = typeof fetch === "function" && /^https?:$/.test(location.protocol || "");
    fakeApi.active = forced ? forced[1] === "fake" : !served;
    if (fakeApi.active) {
        const sets = {};
        XN.store.modes().forEach(function (mode) { if (XN.demo.get(mode)) { sets[mode] = XN.demo.get(mode); } });
        fakeApi.server = fakeApi.create(sets);
        XN.api.use(fakeApi.server.transport);
        Object.keys(sets).forEach(function (mode) { XN.store.attach(mode, sets[mode], { base: mode }); });
    } else {
        XN.api.use(XN.api.fetchTransport());
    }
})();
