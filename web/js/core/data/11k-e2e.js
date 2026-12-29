/* xnote - XN.remote: the page in server mode (LAN / Tailscale), docs/dev/api/M10.md.
   Active on a page served over plain HTTP by another address than loopback. The server gives nothing but the page until CPace pairing with the code that
   xnote shows; then every request, download, upload and event goes through one sealed tunnel (XChaCha20-Poly1305). The keys stay in memory only: a reload
   pairs again, and a closed page removes itself from the devices. The primitives are noble (vendor/noble/): crypto.subtle does not exist on plain HTTP.
     XN.remote.active                     server mode
     XN.remote.upload(req), events(fn)    the two calls of XN.api that fetch() cannot carry (fetch itself is patched)
     XN.remote.crypto                     the primitives, for the tests */
(function () {
    "use strict";

    const XN = window.XN;
    const LOOPBACK = /^(127\.\d+\.\d+\.\d+|localhost|\[::1\])$/;
    const HMAC_BLOCK = 128; // of SHA-512
    const NONCE = 24;
    const IN_FLIGHT = 6; // sealed requests sent at once: their numbers arrive in order, within the replay window of the server
    const EVENTS_LOST = 35000; // the server sends a heartbeat every 15 s
    XN.i18n.register({
        en: {
            "web.pair.title": "Pair this device", "web.pair.text": "Type the pairing code shown by xnote on the computer.", "web.pair.code": "Pairing code",
            "web.pair.go": "Pair", "web.pair.busy": "Pairing…", "web.pair.wrong": "Pairing failed: check the code shown by xnote now.", "web.pair.full": "Too many paired devices: revoke one in the settings of xnote.",
        },
        fr: {
            "web.pair.title": "Appairer cet appareil", "web.pair.text": "Saisissez le code d'appairage affiché par xnote sur l'ordinateur.", "web.pair.code": "Code d'appairage",
            "web.pair.go": "Appairer", "web.pair.busy": "Appairage…", "web.pair.wrong": "Échec de l'appairage : vérifiez le code affiché par xnote maintenant.", "web.pair.full": "Trop d'appareils appairés : révoquez-en un dans les réglages de xnote.",
        },
    });

    const at = window.location || {};
    const remote = (XN.remote = { active: at.protocol === "http:" && !!at.hostname && !LOOPBACK.test(at.hostname) });

    /* ---------- Bytes ---------- */
    const primitives = (remote.crypto = {});
    function utf8(text) { return new TextEncoder().encode(text); }
    function text(bytes) { return new TextDecoder().decode(bytes); }
    function concat(parts) {
        const out = new Uint8Array(parts.reduce(function (n, p) { return n + p.length; }, 0));
        parts.reduce(function (at, p) { out.set(p, at); return at + p.length; }, 0);
        return out;
    }
    function b64(bytes) {
        let binary = "";
        for (let i = 0; i < bytes.length; i += 0x8000) { binary += String.fromCharCode.apply(null, bytes.subarray(i, i + 0x8000)); }
        return btoa(binary);
    }
    function unb64(value) {
        const binary = atob(value);
        const out = new Uint8Array(binary.length);
        for (let i = 0; i < binary.length; i += 1) { out[i] = binary.charCodeAt(i); }
        return out;
    }
    function random(size) { return window.crypto.getRandomValues(new Uint8Array(size)); }

    /* ---------- CPace (draft-irtf-cfrg-cpace, X25519 and SHA-512), as src/xnote/server/e2e/Pake.cpp ---------- */
    function sha512(bytes) { return window.nobleCurves.ed25519.CURVE.hash(bytes); }
    function hmac(key, bytes) {
        const block = new Uint8Array(HMAC_BLOCK);
        block.set(key.length > HMAC_BLOCK ? sha512(key) : key);
        const pad = function (byte) { return block.map(function (b) { return b ^ byte; }); };
        return sha512(concat([pad(0x5c), sha512(concat([pad(0x36), bytes]))]));
    }
    /* each part behind its length (unsigned LEB128) */
    function lv(parts) {
        return concat(parts.map(function (part) {
            const bytes = typeof part === "string" ? utf8(part) : part;
            const head = [];
            let length = bytes.length;
            do {
                const low = length & 0x7f;
                length >>>= 7;
                head.push(length > 0 ? low | 0x80 : low);
            } while (length > 0);
            return concat([new Uint8Array(head), bytes]);
        }));
    }
    /* RFC 7748 decoding then Elligator 2 (RFC 9380) over the field of noble */
    function mapToCurve(bytes) {
        const F = window.nobleCurves.mod.Field(2n ** 255n - 19n);
        const A = 486662n;
        let r = 0n;
        for (let i = 31; i >= 0; i -= 1) { r = (r << 8n) | BigInt(bytes[i]); }
        r &= (1n << 255n) - 1n;
        let d = F.add(1n, F.create(2n * F.sqr(F.create(r))));
        if (F.is0(d)) { d = 1n; }
        const x1 = F.div(F.neg(A), d);
        const gx = F.mul(x1, F.add(F.add(F.sqr(x1), F.mul(A, x1)), 1n));
        const e = F.pow(gx, (F.ORDER - 1n) / 2n);
        let x = e === 1n || e === 0n ? x1 : F.sub(F.neg(x1), A);
        const out = new Uint8Array(32);
        for (let i = 0; i < 32; i += 1) { out[i] = Number(x & 255n); x >>= 8n; }
        return out;
    }
    primitives.hmac = hmac;
    primitives.generator = function (password, ci, sid) {
        const dsi = lv(["CPace255"]);
        const head = lv([password]);
        const zeros = new Uint8Array(Math.max(0, HMAC_BLOCK - 1 - head.length - dsi.length));
        return mapToCurve(sha512(concat([dsi, head, lv([zeros, ci, sid])])).subarray(0, 32));
    };
    primitives.share = function (scalar, generator) { return window.nobleCurves.x25519.scalarMult(scalar, generator); };
    /* noble throws on a low order point: the pairing stops there */
    primitives.secret = primitives.share;
    primitives.key = function (sid, secret, ya, ada, yb, adb) {
        return sha512(concat([lv(["CPace255_ISK", sid, secret]), lv([ya, ada]), lv([yb, adb])]));
    };
    primitives.tag = function (isk, sid, share, ad) { return hmac(sha512(concat([utf8("CPaceMac"), sid, isk])), lv([share, ad])); };
    primitives.linkKeys = function (isk) { return { send: hmac(isk, utf8("xnote c2s")).slice(0, 32), receive: hmac(isk, utf8("xnote s2c")).slice(0, 32) }; };
    primitives.seal = function (key, aad, plain, nonce) {
        const n = nonce || random(NONCE);
        return concat([n, window.nobleCiphers.xchacha20poly1305(key, n, utf8(aad)).encrypt(plain)]);
    };
    primitives.open = function (key, aad, wire) { return window.nobleCiphers.xchacha20poly1305(key, wire.subarray(0, NONCE), utf8(aad)).decrypt(wire.subarray(NONCE)); };
    /* the code as typed: the look-alikes of its alphabet (no O, I, L) */
    primitives.normalize = function (code) { return String(code).toUpperCase().replace(/[\s-]/g, "").replace(/O/g, "0").replace(/[IL]/g, "1"); };

    if (!remote.active) { return; }

    const plainFetch = window.fetch.bind(window);
    const urls = {}; // API URL -> Promise<{url, name}> of the downloaded blob
    const subscribers = [];
    const waiting = [];
    let link = null; // {id, send, receive, sequence}
    let paired;
    const ready = new Promise(function (resolve) { paired = resolve; });
    let running = 0;
    let lost = false;
    let source = null;
    let watch = null;
    let lastFrame = 0;

    /* the code of the invitation (#pair=CODE) is read before the router, and leaves the address */
    const invited = /[#&]pair=([^&]*)/.exec(location.hash || "");
    if (invited) { history.replaceState(null, "", "#/"); }

    function lose(why) {
        if (lost) { return; }
        lost = true;
        link = null;
        if (source) { source.close(); source = null; }
        window.clearInterval(watch);
        Object.keys(urls).forEach(function (key) { urls[key].then(function (b) { URL.revokeObjectURL(b.url); }, function () {}); delete urls[key]; });
        if (XN.guard) { XN.guard.lost(why); }
    }

    /* ---------- Tunnel ---------- */
    function sealed(method, path, headers, body) {
        link.sequence += 1;
        const head = utf8(JSON.stringify({ seq: link.sequence, method: method, path: path, headers: headers }) + "\n");
        const wire = primitives.seal(link.send, "xnote req\n" + link.id, concat([head, body]));
        return { sequence: link.sequence, body: JSON.stringify({ d: link.id, e2e: b64(wire) }) };
    }

    function post(path, body, extra) { return plainFetch(path, Object.assign({ method: "POST", headers: { "Content-Type": "application/json" }, body: body, cache: "no-store" }, extra)); }

    function exchange(method, path, headers, body) {
        if (!link) { return Promise.reject(new TypeError("Not paired")); }
        const keys = link;
        const request = sealed(method, path, headers, body);
        return post("/api/v1/e2e", request.body).then(function (res) {
            return res.json().then(function (answer) {
                if (!res.ok) { // the tunnel itself refused: a revoked device or a restarted server ends the page
                    if (res.status === 401) { lose("revoked"); }
                    return new Response(JSON.stringify(answer), { status: res.status, headers: { "Content-Type": "application/json" } });
                }
                const plain = primitives.open(keys.receive, "xnote res\n" + keys.id + "\n" + request.sequence, unb64(answer.e2e));
                const end = plain.indexOf(10);
                const head = JSON.parse(text(plain.subarray(0, end)));
                const out = new Headers(head.headers || {});
                if (head.type) { out.set("Content-Type", head.type); }
                return new Response(head.status === 204 || head.status === 304 ? null : plain.slice(end + 1), { status: head.status, headers: out });
            });
        });
    }

    function pump() {
        while (running < IN_FLIGHT && waiting.length) {
            const job = waiting.shift();
            running += 1;
            const done = function () { running -= 1; pump(); };
            job.run().then(function (res) { done(); job.resolve(res); }, function (err) { done(); job.reject(err); });
        }
    }

    /* -> Promise<Response>, once paired */
    function tunnel(method, url, headers, body) {
        const target = new URL(url, location.href);
        const content = body === undefined || body === null ? Promise.resolve(new Uint8Array(0))
            : typeof body === "string" ? Promise.resolve(utf8(body))
                : new Response(body).arrayBuffer().then(function (buffer) { return new Uint8Array(buffer); });
        const kept = {};
        new Headers(headers || {}).forEach(function (value, name) {
            if (name === "content-type" || name === "if-match") { kept[name] = value; }
        });
        return Promise.all([content, ready]).then(function (got) {
            return new Promise(function (resolve, reject) {
                waiting.push({ run: function () { return exchange(method, target.pathname + target.search, kept, got[0]); }, resolve: resolve, reject: reject });
                pump();
            });
        });
    }

    window.fetch = function (input, init) {
        const url = new URL(typeof input === "string" ? input : input.url || String(input), location.href);
        if (url.origin !== location.origin || url.pathname.indexOf("/api/v1/") !== 0) { return plainFetch(input, init); }
        const opts = init || {};
        return tunnel(opts.method || "GET", url.href, opts.headers, opts.body);
    };

    remote.upload = function (req) {
        if (req.signal && req.signal.aborted) { return Promise.reject(XN.api.Error(0, "net.aborted", "Upload cancelled")); }
        return tunnel(req.method, req.path, req.headers, req.file).then(function (res) {
            return res.json().then(function (body) {
                if (req.onProgress) { req.onProgress(req.file.size, req.file.size); }
                return { status: res.status, body: body };
            });
        });
    };

    /* ---------- Events: one stream for the page, a new proof at each connection ---------- */
    function dispatch(frames) {
        frames.split("\n\n").forEach(function (frame) {
            const type = /^event: (.*)$/m.exec(frame);
            if (!type) { return; }
            const data = /^data: (.*)$/m.exec(frame);
            let value = null;
            try { value = data ? JSON.parse(data[1]) : null; } catch (e) { value = null; }
            if (type[1] === "wipe" && XN.guard) { XN.guard.wipe(); }
            subscribers.forEach(function (fn) { fn({ type: type[1], data: value }); });
        });
    }

    let dropped = false; // the event stream was cut and has not come back
    let redial = 0; // ms before the next try
    function tell(type, data) { subscribers.forEach(function (fn) { fn({ type: type, data: data }); }); }

    function listen() {
        if (lost || !link) { return; }
        const keys = link;
        keys.sequence += 1;
        const stream = keys.sequence;
        const proof = primitives.seal(keys.send, "xnote events\n" + keys.id, utf8(JSON.stringify({ seq: stream })));
        let count = 0;
        source = new EventSource("/api/v1/e2e/events?d=" + encodeURIComponent(keys.id) + "&s=" + encodeURIComponent(b64(proof)));
        source.onmessage = function (ev) {
            let frames;
            try { frames = text(primitives.open(keys.receive, "xnote event\n" + keys.id + "\n" + stream + "\n" + count, unb64(ev.data))); } catch (e) { lose("events"); return; }
            count += 1;
            lastFrame = Date.now();
            dispatch(frames);
        };
        source.onopen = function () {
            redial = 0;
            if (!dropped) { return; }
            dropped = false;
            tell("link", { up: true });
            tell("reconnect", null);
        };
        source.onerror = function () { // the browser would replay the same proof: close and prove again
            source.close();
            if (!dropped) { dropped = true; tell("link", { up: false }); }
            redial = redial ? Math.min(30000, redial * 2) : 1000;
            window.setTimeout(listen, redial);
        };
    }

    remote.events = function (onEvent) {
        subscribers.push(onEvent);
        return function () {
            const at = subscribers.indexOf(onEvent);
            if (at >= 0) { subscribers.splice(at, 1); }
        };
    };

    /* ---------- What an element loads by itself (<img>, <video>, <audio>, download links): fetched through the tunnel, shown as a blob: URL ---------- */
    function blobOf(url) {
        if (!urls[url]) {
            urls[url] = window.fetch(url).then(function (res) {
                if (!res.ok) { throw new Error("HTTP " + res.status); }
                const name = /filename="?([^";]*)/.exec(res.headers.get("Content-Disposition") || "");
                return res.blob().then(function (blob) { return { url: URL.createObjectURL(blob), name: name ? name[1] : "" }; });
            });
        }
        return urls[url];
    }

    function rewrite(el) {
        ["src", "href", "poster"].forEach(function (attribute) {
            const url = el.getAttribute && el.getAttribute(attribute);
            if (!url || url.indexOf("/api/v1/") !== 0) { return; }
            el.removeAttribute(attribute);
            blobOf(url).then(function (blob) {
                el.setAttribute(attribute, blob.url);
                if (attribute === "href" && blob.name) { el.setAttribute("download", blob.name); }
            }, function () {
                delete urls[url];
                el.dispatchEvent(new Event("error"));
            });
        });
    }

    new MutationObserver(function (records) {
        records.forEach(function (record) {
            if (record.type === "attributes") { rewrite(record.target); return; }
            record.addedNodes.forEach(function (node) {
                if (node.nodeType !== 1) { return; }
                rewrite(node);
                node.querySelectorAll("[src], [href], [poster]").forEach(rewrite);
            });
        });
    }).observe(document.documentElement, { childList: true, subtree: true, attributes: true, attributeFilter: ["src", "href", "poster"] });

    /* ---------- Pairing ---------- */
    function deviceName() {
        const agent = navigator.userAgent || "";
        const browser = /(Firefox|Edg|OPR|Chrome|Safari)\//.exec(agent);
        const system = /(Android|iPhone|iPad|Windows|Mac OS X|Linux)/.exec(agent);
        return (browser ? browser[1].replace("Edg", "Edge").replace("OPR", "Opera") : "Browser") + (system ? " (" + system[1] + ")" : "");
    }

    function pairingPost(path, body) {
        return post(path, JSON.stringify(body)).then(function (res) {
            return (res.status === 204 ? Promise.resolve({}) : res.json()).then(function (answer) {
                if (!res.ok) { throw XN.api.Error(res.status, (answer.error && answer.error.code) || "server.pairing_failed"); }
                return answer;
            });
        });
    }

    /* the initiator of CPace: the server proves the code first (Tb), then this side (Ta) */
    function pair(code) {
        const sid = random(16);
        const scalar = random(32);
        const name = utf8(deviceName());
        const share = primitives.share(scalar, primitives.generator(utf8(primitives.normalize(code)), "xnote-pair-v1", sid));
        return pairingPost("/api/v1/pair/start", { sid: b64(sid), share: b64(share), name: text(name) }).then(function (offer) {
            const theirs = unb64(offer.share);
            const isk = primitives.key(sid, primitives.secret(scalar, theirs), share, name, theirs, "xnote");
            if (b64(primitives.tag(isk, sid, theirs, utf8("xnote"))) !== offer.tag) { throw XN.api.Error(403, "server.pairing_failed"); }
            return pairingPost("/api/v1/pair/finish", { id: offer.id, tag: b64(primitives.tag(isk, sid, share, name)) }).then(function () {
                const keys = primitives.linkKeys(isk);
                link = { id: offer.id, send: keys.send, receive: keys.receive, sequence: 0 };
                scalar.fill(0);
                isk.fill(0);
            });
        });
    }

    function screen() {
        const h = XN.h;
        const input = h("input.input", { type: "text", autocomplete: "off", autocapitalize: "characters", spellcheck: "false", maxlength: "16", "aria-label": XN.t("web.pair.code") });
        const error = h("p.muted", { role: "alert" });
        const button = h("button.btn", { type: "submit" }, XN.t("web.pair.go"));
        const submit = function () {
            if (!primitives.normalize(input.value) || button.disabled) { return; }
            button.disabled = true;
            error.textContent = XN.t("web.pair.busy");
            pair(input.value).then(function () {
                back.remove();
                lastFrame = Date.now();
                paired();
                listen();
                watch = window.setInterval(function () { if (Date.now() - lastFrame > EVENTS_LOST) { lose("events"); } }, 5000);
            }, function (err) {
                button.disabled = false;
                error.textContent = XN.t(err && err.code === "server.device_limit" ? "web.pair.full" : "web.pair.wrong");
                input.select();
            });
        };
        const form = h("form.modal-body", { onsubmit: function (ev) { ev.preventDefault(); submit(); } }, h("p", XN.t("web.pair.text")), h("div.cluster", input, button), error);
        const back = h("div.modal-back.pairing", h("div.modal", { role: "dialog", "aria-modal": "true", "aria-labelledby": "pairTitle" }, h("div.modal-head", h("h2#pairTitle", XN.t("web.pair.title"))), form));
        document.body.appendChild(back);
        input.focus();
        if (invited) { input.value = decodeURIComponent(invited[1]); submit(); }
    }

    function script(src) {
        return new Promise(function (resolve, reject) {
            const node = document.createElement("script");
            node.src = src;
            node.onload = resolve;
            node.onerror = reject;
            document.head.appendChild(node);
        });
    }

    /* a closed page leaves the devices (not one the browser keeps for the back button) */
    window.addEventListener("pagehide", function (ev) {
        if (ev.persisted || !link) { return; }
        post("/api/v1/e2e", sealed("DELETE", "/api/v1/devices/" + link.id, {}, new Uint8Array(0)).body, { keepalive: true });
        link = null;
    });

    Promise.all([script("vendor/noble/noble-curves.js"), script("vendor/noble/noble-ciphers.js")]).then(screen);
})();
