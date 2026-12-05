/* xnote - XN.media: the media of the Notebook on the real routes (docs/dev/api/M4-4B.md).
   A media record is {blob, type: image|gif|video|audio|pdf|model, title, caption?, tags?, poster?, width?, height?, duration?, pages?}; its file is a blob of the
   base. Viewers and players point at the route URL (GET /api/v1/b/{b}/blobs/{id}, with Range): no blob: URL, nothing cached on a sensitive base (the server
   answers no-store), and every element made here is dropped when the base locks.
     XN.media.live(m)                  true when m has a blob and the page talks to a real server (else the viewers draw their placeholders)
     XN.media.url(m, opts)             the route URL of the file of m (opts.download), "" without a blob
     XN.media.info(m) -> Promise       {id, size, mime, type, created} of GET blobs/{id}/info, asked once
     XN.media.typeOf(file)             the type the page expects for a file (the server decides): image, gif, video, audio, pdf, model or null
     XN.media.upload(file, {onProgress, signal}) -> Promise<{id, size, mime, type, reused}>
     XN.media.add(file, {title, tags, caption, onProgress, signal}) -> Promise<record>   upload, read the dimensions, then create the media record
     XN.media.remove(m) -> Promise     the record, then its blob (the server refuses a blob a record still uses)
     XN.media.thumb(m), XN.media.frame(m)   real thumbnail / viewer frame, or null (the simulated one is used)
     XN.media.release()                drops every element and cache (lock, wipe)
     XN.media.size(m)                  the size known so far (info), else the simulated one
     XN.media.storage() -> number      bytes of the blobs of the base: the sum of the "size" of the media of the data set */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const media = (XN.media = { MAX: 4 * 1024 * 1024 * 1024 });
    const infos = {}; // blob id -> info (or the pending promise)
    const known = {}; // blob id -> info once answered
    const elements = []; // media elements made here: released at lock
    const EXT = { image: /\.(png|jpe?g|webp|avif|bmp|tiff?)$/i, gif: /\.gif$/i, video: /\.(mp4|m4v|webm|mov|ogv|mkv)$/i, audio: /\.(mp3|m4a|aac|ogg|oga|opus|flac|wav)$/i, pdf: /\.pdf$/i, model: /\.(glb|gltf|obj|stl)$/i };
    media.renderers = { pdf: null, model: null }; // set by the vendored viewers (web/vendor/): function (record, url) -> Node

    function baseId() { const d = XN.store.data("notebook"); return d && d.base ? d.base.id : ""; }
    media.live = function (m) {
        const t = XN.api.transport();
        return !!(m && m.blob && t && t.name === "http");
    };
    media.url = function (m, opts) {
        if (!m || !m.blob || !baseId()) { return ""; }
        return XN.api.url("/b/" + encodeURIComponent(baseId()) + "/blobs/" + encodeURIComponent(m.blob), opts && opts.download ? { download: 1 } : undefined);
    };
    media.info = function (m) {
        if (!m || !m.blob) { return Promise.resolve(null); }
        if (!infos[m.blob]) {
            infos[m.blob] = XN.api.get("/b/" + encodeURIComponent(baseId()) + "/blobs/" + encodeURIComponent(m.blob) + "/info").then(function (res) {
                known[m.blob] = res.data;
                return res.data;
            }, function (err) { delete infos[m.blob]; throw err; });
        }
        return infos[m.blob];
    };
    media.size = function (m) { return (m.blob && known[m.blob] ? known[m.blob].size : m.size) || 0; };
    media.typeOf = function (file) {
        const mime = file.type || "";
        if (mime === "image/gif" || EXT.gif.test(file.name || "")) { return "gif"; }
        if (/^image\//.test(mime) && mime !== "image/svg+xml") { return "image"; }
        if (/^video\//.test(mime)) { return "video"; }
        if (/^audio\//.test(mime)) { return "audio"; }
        if (mime === "application/pdf") { return "pdf"; }
        if (/^model\//.test(mime)) { return "model"; }
        const name = file.name || "";
        return Object.keys(EXT).filter(function (k) { return EXT[k].test(name); })[0] || null;
    };
    media.storage = function () {
        const list = (XN.store.data("notebook") || {}).media || [];
        return list.reduce(function (sum, m) { return sum + (m.blob && known[m.blob] ? known[m.blob].size : (m.size || 0)); }, 0);
    };

    /* ---------- Upload ---------- */
    media.upload = function (file, opts) {
        opts = opts || {};
        if (file.size > media.MAX) { return Promise.reject(new XN.api.Error(413, "storage.blob_too_large", "The file is over 4 GiB")); }
        return XN.api.upload("/b/" + encodeURIComponent(baseId()) + "/blobs", file, { onProgress: opts.onProgress, signal: opts.signal }).then(function (res) { return res.data; });
    };
    /* the pixels, the length or the pages of the file, read from the route URL once it is stored (never from a blob: URL) */
    function measure(m) {
        const url = media.url(m);
        if (!url || !media.live(m)) { return Promise.resolve({}); }
        return new Promise(function (resolve) {
            if ((m.type === "image" || m.type === "gif") && typeof Image === "function") {
                const img = new Image();
                img.onload = function () { resolve({ width: img.naturalWidth, height: img.naturalHeight }); };
                img.onerror = function () { resolve({}); };
                img.src = url;
            } else if ((m.type === "video" || m.type === "audio") && typeof document.createElement === "function") {
                const el = document.createElement(m.type);
                el.preload = "metadata";
                el.onloadedmetadata = function () { const out = { duration: Math.round(el.duration) || 0 }; if (m.type === "video") { out.width = el.videoWidth; out.height = el.videoHeight; } el.removeAttribute("src"); resolve(out); };
                el.onerror = function () { resolve({}); };
                el.src = url;
            } else { resolve({}); }
        });
    }
    media.add = function (file, opts) {
        opts = opts || {};
        return media.upload(file, opts).then(function (blob) {
            known[blob.id] = { id: blob.id, size: blob.size, mime: blob.mime, type: blob.type, created: new Date().toISOString() };
            const rec = { id: XN.util.uid("m"), blob: blob.id, type: blob.type, title: opts.title || String(file.name || "").replace(/\.[A-Za-z0-9]{1,5}$/, "") || blob.type, tags: opts.tags || [], size: blob.size };
            if (opts.caption) { rec.caption = opts.caption; }
            return measure(rec).then(function (dims) {
                Object.keys(dims).forEach(function (k) { if (dims[k]) { rec[k] = dims[k]; } });
                delete rec.size; // the size is the blob's: it is not stored in the record
                (XN.data.get("notebook").media).push(rec);
                return XN.store.save("media", rec).then(function () { rec.size = blob.size; return rec; }, function (err) { const list = XN.data.get("notebook").media; const at = list.indexOf(rec); if (at >= 0) { list.splice(at, 1); } throw err; });
            });
        });
    };
    media.remove = function (m) {
        return XN.store.remove("media", m.id).then(function () {
            if (!m.blob) { return null; }
            delete infos[m.blob];
            delete known[m.blob];
            return XN.api.del("/b/" + encodeURIComponent(baseId()) + "/blobs/" + encodeURIComponent(m.blob)).catch(function (err) { if (err.status !== 404 && err.code !== "storage.blob_in_use") { throw err; } return null; });
        });
    };

    /* ---------- Real viewers (the browser decodes: image, gif, video, audio; the vendored viewers: pdf, model) ---------- */
    function track(el) { elements.push(el); return el; }
    function label(m) { return XN.i18n.pick(m.title); }
    media.thumb = function (m) {
        if (!media.live(m)) { return null; }
        if (m.type === "image" || m.type === "gif") {
            const box = h("div.thumb");
            box.appendChild(track(h("img.art", { src: media.url(m), alt: label(m), loading: "lazy", decoding: "async" })));
            box.appendChild(h("span.type", m.type === "gif" ? "GIF" : "IMG"));
            return box;
        }
        if (m.poster) {
            const box = h("div.thumb");
            box.appendChild(track(h("img.art", { src: media.url({ blob: m.poster }), alt: label(m), loading: "lazy", decoding: "async" })));
            box.appendChild(h("span.type", m.type.toUpperCase()));
            return box;
        }
        return null;
    };
    function stageOf(m) {
        let zoom = 1;
        const img = track(h("img", { src: media.url(m), alt: label(m), class: "vw-img" }));
        const level = h("span.num", "100%");
        const stage = h("div.vw-stage", img);
        function apply() { img.style.transform = "scale(" + zoom + ")"; level.textContent = Math.round(zoom * 100) + "%"; }
        stage.addEventListener("wheel", function (ev) { ev.preventDefault(); zoom = Math.min(4, Math.max(1, zoom + (ev.deltaY < 0 ? 0.25 : -0.25))); apply(); }, { passive: false });
        const bar = h("div.vw-bar",
            h("button.icon-btn", { type: "button", "aria-label": XN.t("viewer.zoom_out"), onclick: function () { zoom = Math.max(1, zoom - 0.25); apply(); } }, XN.icon("zoomout")),
            h("button.icon-btn", { type: "button", "aria-label": XN.t("viewer.zoom_in"), onclick: function () { zoom = Math.min(4, zoom + 0.25); apply(); } }, XN.icon("zoomin")),
            h("button.btn.sm", { type: "button", onclick: function () { zoom = 1; apply(); } }, XN.t("viewer.fit")), level,
            m.width && m.height ? h("span", m.width + " x " + m.height) : null);
        return h("div.vw", stage, bar);
    }
    function player(m) {
        const el = track(h(m.type === "video" ? "video" : "audio", { src: media.url(m), controls: "", preload: "metadata", "aria-label": label(m), class: m.type === "video" ? "vw-video" : "vw-audio" }));
        if (m.type === "video" && m.poster) { el.setAttribute("poster", media.url({ blob: m.poster })); }
        return h("div.vw", h("div.vw-stage" + (m.type === "audio" ? ".vw-audio-stage" : ""), el), h("div.vw-bar", h("span.muted", m.duration ? XN.util.fmtTime(m.duration) : ""),
            h("a.btn.sm", { href: media.url(m, { download: true }), download: "" }, XN.icon("download"), XN.t("nb.media.download"))));
    }
    media.frame = function (m) {
        if (!media.live(m)) { return null; }
        if (m.type === "image" || m.type === "gif") { return stageOf(m); }
        if (m.type === "video" || m.type === "audio") { return player(m); }
        const renderer = media.renderers[m.type];
        if (renderer) { return h("div.vw", renderer(m, media.url(m))); }
        return h("div.vw", h("div.vw-stage", XN.ui.state({ kind: "empty", icon: XN.viewers.icon(m.type), title: XN.t("nb.media.no_viewer"), text: XN.t("nb.media.no_viewer_text") })),
            h("div.vw-bar", h("a.btn.sm", { href: media.url(m, { download: true }), download: "" }, XN.icon("download"), XN.t("nb.media.download"))));
    };

    media.pauseAll = function () { elements.forEach(function (el) { if (typeof el.pause === "function") { try { el.pause(); } catch (e) { /* not playing */ } } }); };

    /* ---------- Lock and wipe: nothing of a media stays in the page ---------- */
    media.release = function () {
        elements.splice(0).forEach(function (el) {
            if (el.removeAttribute) { el.removeAttribute("src"); el.removeAttribute("poster"); }
            if (typeof el.load === "function") { try { el.load(); } catch (e) { /* the element is gone anyway */ } }
        });
        Object.keys(infos).forEach(function (k) { delete infos[k]; });
        Object.keys(known).forEach(function (k) { delete known[k]; });
    };
    XN.bus.on("api-event", function (ev) { if (ev && (ev.type === "lock" || ev.type === "wipe")) { media.release(); } });
})();
