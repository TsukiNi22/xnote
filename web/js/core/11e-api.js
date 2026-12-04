/* xnote - XN.api: the client of the JSON API of the server (docs/dev/ARCHITECTURE.md, section 6).
     XN.api.request(method, path, {body, rev, query}) -> Promise<{status, data, rev, ...}> or rejects with an XN.api.Error
     XN.api.get(path, query), post(path, body), put(path, body, rev), patch(path, body, rev), del(path, rev, query)  (query: {author} on a DELETE)
     XN.api.Error: Error with status (0 = no answer), code ("storage.conflict", "storage.read_only", "net.unreachable"...), message, info
     XN.api.use(transport), XN.api.transport(): who really talks (fetch to the server, or the fake backend of demo/)
       transport = { name, request({method, path, headers, body}) -> Promise<{status, body}>, events(onEvent) -> close() }
     XN.api.setE2E({seal(text) -> Promise<text>, open(text) -> Promise<text>}) | null: server mode, every body is {"e2e": text}
     XN.api.events(onEvent) -> close(): the SSE stream (/events) as onEvent({type, data}) */
(function () {
    "use strict";

    const XN = window.XN;
    const BASE = "/api/v1"; // Prefix of every route
    const EVENT_TYPES = ["change", "job", "lock", "wipe", "heartbeat"]; // Names of the SSE events
    const api = (XN.api = { BASE: BASE });
    let transport = null;
    let e2e = null;

    /* ---------- Error ---------- */
    function ApiError(status, code, message, info) {
        const err = new Error(message || code);
        err.name = "ApiError";
        err.status = status;
        err.code = code;
        err.info = info === undefined ? null : info;
        return err;
    }
    api.Error = ApiError;
    api.isError = function (err, code) { return !!err && err.name === "ApiError" && (!code || err.code === code); };

    /* ---------- Transport ---------- */
    api.use = function (next) { transport = next || null; };
    api.transport = function () { return transport; };
    api.setE2E = function (hook) { e2e = hook || null; };
    api.e2e = function () { return e2e; };

    function queryString(query) {
        const parts = Object.keys(query || {}).filter(function (k) { return query[k] !== undefined && query[k] !== null && query[k] !== ""; })
            .map(function (k) { return encodeURIComponent(k) + "=" + encodeURIComponent(query[k]); });
        return parts.length ? "?" + parts.join("&") : "";
    }

    /* the answer of the server as the caller sees it: the envelope or an XN.api.Error */
    function answer(res) {
        const body = res && res.body && typeof res.body === "object" ? res.body : {};
        if (res.status >= 400 || body.error) {
            const e = body.error || {};
            throw ApiError(res.status, e.code || "api.error", e.message || "HTTP " + res.status, e.info);
        }
        return Object.assign({ status: res.status }, body);
    }

    api.request = function (method, path, opts) {
        opts = opts || {};
        if (!transport) { return Promise.reject(ApiError(0, "net.no_transport", "No API transport")); }
        const headers = { Accept: "application/json" };
        if (opts.rev !== undefined && opts.rev !== null) { headers["If-Match"] = String(opts.rev); }
        const url = BASE + path + queryString(opts.query);
        return Promise.resolve().then(function () {
            if (opts.body === undefined || !e2e) { return opts.body; }
            return e2e.seal(JSON.stringify(opts.body)).then(function (sealed) { return { e2e: sealed }; });
        }).then(function (payload) {
            return transport.request({ method: method, path: url, headers: headers, body: payload });
        }, function (err) { throw ApiError(0, "net.e2e", "Sealing failed: " + (err && err.message)); }).then(function (res) {
            if (e2e && res.body && typeof res.body.e2e === "string") {
                return e2e.open(res.body.e2e).then(function (text) { return { status: res.status, body: JSON.parse(text) }; });
            }
            return res;
        }).then(answer, function (err) {
            if (api.isError(err)) { throw err; }
            throw ApiError(0, "net.unreachable", err && err.message ? err.message : "The server does not answer");
        });
    };
    api.get = function (path, query) { return api.request("GET", path, { query: query }); };
    api.post = function (path, body) { return api.request("POST", path, { body: body }); };
    api.put = function (path, body, rev) { return api.request("PUT", path, { body: body, rev: rev }); };
    api.patch = function (path, body, rev) { return api.request("PATCH", path, { body: body, rev: rev }); };
    api.del = function (path, rev, query) { return api.request("DELETE", path, { rev: rev, query: query }); };
    api.events = function (onEvent) {
        return transport && transport.events ? transport.events(onEvent) : function () {};
    };

    /* ---------- The real transport: fetch (cookie of the window ticket) and EventSource ---------- */
    api.fetchTransport = function () {
        return {
            name: "http",
            request: function (req) {
                const headers = Object.assign({}, req.headers);
                const init = { method: req.method, headers: headers, credentials: "same-origin", cache: "no-store" };
                if (req.body !== undefined) {
                    headers["Content-Type"] = "application/json";
                    init.body = JSON.stringify(req.body);
                }
                return fetch(req.path, init).then(function (res) {
                    return res.text().then(function (text) {
                        let body = null;
                        try { body = text ? JSON.parse(text) : {}; } catch (e) { body = { error: { code: "net.bad_response", message: "The answer of the server is not JSON" } }; }
                        return { status: res.status, body: body };
                    });
                });
            },
            events: function (onEvent) {
                if (typeof EventSource !== "function") { return function () {}; }
                const source = new EventSource(BASE + "/events");
                EVENT_TYPES.forEach(function (type) {
                    source.addEventListener(type, function (ev) {
                        let data = null;
                        try { data = ev.data ? JSON.parse(ev.data) : null; } catch (e) { data = null; }
                        onEvent({ type: type, data: data });
                    });
                });
                return function () { source.close(); };
            },
        };
    };
})();
