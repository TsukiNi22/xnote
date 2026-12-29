/* xnote - XN.api: the client of the JSON API of the server (docs/dev/ARCHITECTURE.md, section 6).
     XN.api.request(method, path, {body, rev, query}) -> Promise<{status, data, rev, ...}> or rejects with an XN.api.Error
     XN.api.get(path, query), post(path, body), put(path, body, rev), patch(path, body, rev), del(path, rev, query)  (query: {author} on a DELETE)
     XN.api.Error: Error with status (0 = no answer), code ("storage.conflict", "storage.read_only", "net.unreachable"...), message, info
     XN.api.use(transport), XN.api.transport(): who really talks (fetch to the server, or the fake backend of demo/)
       transport = { name, request({method, path, headers, body}) -> Promise<{status, body}>, events(onEvent) -> close() }
     server mode: XN.remote (11k-e2e.js) seals what goes through fetch(), and carries the upload and the events of this transport
     XN.api.events(onEvent) -> close(): the SSE stream (/events) as onEvent({type, data})
     XN.api.upload(path, file, {onProgress(sent, total), signal}) -> Promise<{status, data, rev}>: the binary variant (M4, POST /b/{b}/blobs):
       the raw bytes of a File, Content-Type of the file, no JSON wrap, progress; the same error mapping. transport.upload does it
     XN.api.url(path) -> the URL of a route (what <img>, <video>, <audio> and the viewers point at: never a blob: URL) */
(function () {
    "use strict";

    const XN = window.XN;
    const BASE = "/api/v1"; // Prefix of every route
    const EVENT_TYPES = ["change", "job", "table", "lock", "wipe", "heartbeat"]; // Names of the SSE events
    const DENIED = { "server.right_tools": "web.srv.denied_tools", "server.right_route": "web.srv.denied_route", "server.protection_host_only": "web.srv.denied_protection" }; // strings: 07b-server-live.js
    const api = (XN.api = { BASE: BASE });
    let transport = null;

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
            /* a right this paired device does not have: said in the language of the page, with where to allow it */
            const denied = DENIED[e.code] && XN.t ? XN.t(DENIED[e.code]) : "";
            const large = res.status === 413 && XN.t ? XN.t("store.err.too_large") : "";
            throw ApiError(res.status, e.code || "api.error", large || denied || e.message || "HTTP " + res.status, e.info);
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
            return transport.request({ method: method, path: url, headers: headers, body: opts.body, timeout: opts.timeout });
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
    /* the binary variant: no JSON, the file is streamed by the browser (server mode: read whole and sealed) */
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
    const ANSWER_MS = 120000; // Longest wait for an answer (an unlock, a long listing)
    const SLOWEST = 20; // Bytes per ms of the slowest link a body is given time for
    const STALL_MS = 120000; // An upload without progress nor answer this long is over
    const EVENTS_FIRST = 1000; // ms before a closed event stream is opened again, doubled up to EVENTS_MAX
    const EVENTS_MAX = 30000;

    /* fetch with a limit: a silent network never leaves the caller waiting (the sealed tunnel of 11k ignores signal: the race covers it) */
    function limited(url, init, ms) {
        const abort = typeof AbortController === "function" ? new AbortController() : null;
        let timer = null;
        if (abort) { init.signal = abort.signal; }
        const late = new Promise(function (resolve, reject) {
            timer = window.setTimeout(function () {
                if (abort) { abort.abort(); }
                reject(ApiError(0, "net.timeout", XN.t ? XN.t("store.err.timeout") : "The server did not answer in time"));
            }, ms);
        });
        const answered = fetch(url, init).then(function (res) {
            return res.text().then(function (text) {
                let body = null;
                try { body = text ? JSON.parse(text) : {}; } catch (e) { body = { error: { code: "net.bad_response", message: "The answer of the server is not JSON" } }; }
                return { status: res.status, body: body };
            });
        });
        return Promise.race([answered, late]).then(
            function (res) { window.clearTimeout(timer); return res; },
            function (err) { window.clearTimeout(timer); throw err; });
    }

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
                return limited(req.path, init, (req.timeout || ANSWER_MS) + Math.ceil((init.body || "").length / SLOWEST));
            },
            /* XMLHttpRequest, not fetch: only it reports the upload progress; the file is sent as it is (no multipart) */
            upload: function (req) {
                if (XN.remote && XN.remote.active) { return XN.remote.upload(req); }
                return new Promise(function (resolve, reject) {
                    const xhr = new XMLHttpRequest();
                    xhr.open(req.method, req.path, true);
                    xhr.withCredentials = true;
                    Object.keys(req.headers).forEach(function (k) { xhr.setRequestHeader(k, req.headers[k]); });
                    let stall = null;
                    const alive = function () {
                        window.clearTimeout(stall);
                        stall = window.setTimeout(function () { reject(ApiError(0, "net.timeout", XN.t ? XN.t("store.err.timeout") : "The server did not answer in time")); xhr.abort(); }, STALL_MS);
                    };
                    if (xhr.upload) { xhr.upload.onprogress = function (ev) { alive(); if (req.onProgress && ev.lengthComputable) { req.onProgress(ev.loaded, ev.total); } }; }
                    xhr.onloadend = function () { window.clearTimeout(stall); };
                    alive();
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
                if (XN.remote && XN.remote.active) { return XN.remote.events(onEvent); }
                if (typeof EventSource !== "function") { return function () {}; }
                let source = null;
                let closed = false;
                let dropped = false;
                let delay = 0;
                const open = function () {
                    source = new EventSource(BASE + "/events");
                    source.onopen = function () {
                        delay = 0;
                        if (!dropped) { return; }
                        dropped = false;
                        onEvent({ type: "link", data: { up: true } });
                        onEvent({ type: "reconnect", data: null });
                    };
                    source.onerror = function () {
                        if (!dropped) { dropped = true; onEvent({ type: "link", data: { up: false } }); }
                        if (source.readyState !== 2) { return; } // the browser tries again by itself
                        delay = delay ? Math.min(EVENTS_MAX, delay * 2) : EVENTS_FIRST;
                        window.setTimeout(function () { if (!closed) { open(); } }, delay);
                    };
                    EVENT_TYPES.forEach(function (type) {
                        source.addEventListener(type, function (ev) {
                            let data = null;
                            try { data = ev.data ? JSON.parse(ev.data) : null; } catch (e) { data = null; }
                            onEvent({ type: type, data: data });
                        });
                    });
                };
                open();
                return function () { closed = true; source.close(); };
            },
        };
    };
})();
