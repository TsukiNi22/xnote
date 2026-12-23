/* xnote - XN.api: the client of the JSON API of the server (docs/dev/ARCHITECTURE.md, section 6).
     XN.api.request(method, path, {body, rev, query}) -> Promise<{status, data, rev, ...}> or rejects with an XN.api.Error
     XN.api.get(path, query), post(path, body), put(path, body, rev), patch(path, body, rev), del(path, rev, query)  (query: {author} on a DELETE)
     XN.api.Error: Error with status (0 = no answer), code ("storage.conflict", "storage.read_only", "net.unreachable"...), message, info
     XN.api.use(transport), XN.api.transport(): who really talks (fetch to the server, or the fake backend of demo/)
       transport = { name, request({method, path, headers, body}) -> Promise<{status, body}>, events(onEvent) -> close() }
     XN.api.setE2E({seal(text) -> Promise<text>, open(text) -> Promise<text>}) | null: server mode, every body is {"e2e": text}
     XN.api.events(onEvent) -> close(): the SSE stream (/events) as onEvent({type, data})
     XN.api.upload(path, file, {onProgress(sent, total), signal}) -> Promise<{status, data, rev}>: the binary variant (M4, POST /b/{b}/blobs):
       the raw bytes of a File, Content-Type of the file, no JSON wrap, progress; the same error mapping. transport.upload does it
     XN.api.url(path) -> the URL of a route (what <img>, <video>, <audio> and the viewers point at: never a blob: URL) */
(function () {
    "use strict";

    const XN = window.XN;
    const BASE = "/api/v1"; // Prefix of every route
    const EVENT_TYPES = ["change", "job", "table", "lock", "wipe", "heartbeat"]; // Names of the SSE events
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

    /* ?a=1&b=2 ; an array repeats its key (filter=...&filter=...), an empty value is left out */
    function queryString(query) {
        const parts = [];
        Object.keys(query || {}).forEach(function (k) {
            [].concat(query[k]).forEach(function (v) {
                if (v !== undefined && v !== null && v !== "") { parts.push(encodeURIComponent(k) + "=" + encodeURIComponent(v)); }
            });
        });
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
    api.url = function (path, query) { return BASE + path + queryString(query); };
    /* a browser gives no type to the 3D files (.glb .gltf .obj .stl): the server, which has no magic number for the text ones, needs it declared */
    const BY_NAME = { glb: "model/gltf-binary", gltf: "model/gltf+json", obj: "model/obj", stl: "model/stl" };
    api.typeOfName = function (name) { const m = /\.([a-z0-9]+)$/i.exec(name || ""); return (m && BY_NAME[m[1].toLowerCase()]) || "application/octet-stream"; };
    /* the binary variant: no JSON, no E2E (server mode wraps it later), the file is streamed by the browser */
    api.upload = function (path, file, opts) {
        opts = opts || {};
        if (!transport || typeof transport.upload !== "function") { return Promise.reject(ApiError(0, "net.no_transport", "No API transport")); }
        const req = { method: "POST", path: BASE + path + queryString(opts.query), headers: { Accept: "application/json", "Content-Type": file.type || api.typeOfName(file.name) }, file: file, onProgress: opts.onProgress || null, signal: opts.signal || null };
        return transport.upload(req).then(answer, function (err) {
            if (api.isError(err)) { throw err; }
            throw ApiError(0, "net.unreachable", err && err.message ? err.message : "The server does not answer");
        });
    };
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
            /* XMLHttpRequest, not fetch: only it reports the upload progress; the file is sent as it is (no multipart) */
            upload: function (req) {
                return new Promise(function (resolve, reject) {
                    const xhr = new XMLHttpRequest();
                    xhr.open(req.method, req.path, true);
                    xhr.withCredentials = true;
                    Object.keys(req.headers).forEach(function (k) { xhr.setRequestHeader(k, req.headers[k]); });
                    if (req.onProgress && xhr.upload) { xhr.upload.onprogress = function (ev) { if (ev.lengthComputable) { req.onProgress(ev.loaded, ev.total); } }; }
                    xhr.onload = function () {
                        let body = null;
                        try { body = xhr.responseText ? JSON.parse(xhr.responseText) : {}; } catch (e) { body = { error: { code: "net.bad_response", message: "The answer of the server is not JSON" } }; }
                        resolve({ status: xhr.status, body: body });
                    };
                    xhr.onerror = function () { reject(new Error("The server does not answer")); };
                    xhr.onabort = function () { reject(ApiError(0, "net.aborted", "Upload cancelled")); };
                    if (req.signal) { req.signal.addEventListener("abort", function () { xhr.abort(); }); }
                    xhr.send(req.file);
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
