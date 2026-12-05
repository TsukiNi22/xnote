/* xnote - the vendored viewers (web/vendor/, docs/dev/api/M4-4B.md): PDF.js draws the pages of a PDF on a canvas, three.js turns a 3D model (glTF / GLB, OBJ, STL).
   Both are ES modules of the app's own origin, loaded on the first use (dynamic import, `script-src 'self'`): no eval, no inline script, no blob: URL, no CDN.
   The bytes come from GET /api/v1/b/{b}/blobs/{id} (fetch, ArrayBuffer). On any failure the viewer is replaced by the download fallback.
     XN.media.renderers.pdf(m, url) / .model(m, url) -> Node     set here, called by XN.media.frame
     XN.vendored.load(name) -> Promise<module>                   "pdfjs" | "three" | "gltf" | "obj" | "stl" | "orbit" (loaded once)
   Everything made here is dropped when the base locks (api event lock / wipe): the render loops stop, the WebGL contexts and the PDF documents are destroyed. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const media = XN.media;
    const vendored = (XN.vendored = {});
    const FILES = { pdfjs: "vendor/pdfjs/pdf.min.mjs", three: "vendor/three/three.module.js", gltf: "vendor/three/loaders/GLTFLoader.js", obj: "vendor/three/loaders/OBJLoader.js", stl: "vendor/three/loaders/STLLoader.js", orbit: "vendor/three/controls/OrbitControls.js" };
    const loaded = {}; // name -> promise of the module
    const live = []; // {stop: function} of every viewer on screen

    function absolute(path) { return new URL(path, document.baseURI || (window.location && window.location.href)).href; }
    vendored.url = absolute;
    vendored.load = function (name) {
        if (!FILES[name]) { return Promise.reject(new Error("No vendored module " + name)); }
        if (!loaded[name]) {
            loaded[name] = import(absolute(FILES[name])).then(function (mod) {
                if (name === "pdfjs") { mod.GlobalWorkerOptions.workerSrc = absolute("vendor/pdfjs/pdf.worker.min.mjs"); } // a same-origin worker file, no blob worker
                return mod;
            }, function (err) { delete loaded[name]; throw err; });
        }
        return loaded[name];
    };

    /* the download fallback: shown when the module, the file or the WebGL context is not available */
    function fallback(m, why) {
        return h("div.vw-stage", XN.ui.state({ kind: "empty", icon: XN.viewers.icon(m.type), title: XN.t("nb.media.no_viewer"), text: XN.t("nb.media.no_viewer_text") + (why ? " (" + why + ")" : "") }),
            h("a.btn.sm", { href: media.url(m, { download: true }), download: "" }, XN.icon("download"), XN.t("nb.media.download")));
    }
    function swap(box, node) { XN.clear(box); box.appendChild(node); }
    function bytes(url) {
        return fetch(url, { credentials: "same-origin" }).then(function (res) {
            if (!res.ok) { throw new Error("HTTP " + res.status); }
            return res.arrayBuffer();
        });
    }

    /* ---------- PDF ---------- */
    function pdf(m, url) {
        const box = h("div.vw-stage.vw-pdf", h("p.muted", XN.t("ui.loading")));
        const canvas = h("canvas.vw-canvas");
        const bar = h("div.vw-bar");
        let doc = null;
        let page = 1;
        let task = null;
        const handle = { stop: function () { if (task && task.cancel) { try { task.cancel(); } catch (e) { /* done */ } } if (doc && doc.destroy) { try { doc.destroy(); } catch (e) { /* gone */ } } doc = null; } };
        live.push(handle);
        function draw() {
            if (!doc) { return; }
            doc.getPage(page).then(function (p) {
                const view = p.getViewport({ scale: 1.5 });
                const ctx = canvas.getContext("2d");
                canvas.width = view.width;
                canvas.height = view.height;
                if (task && task.cancel) { try { task.cancel(); } catch (e) { /* done */ } }
                task = p.render({ canvasContext: ctx, viewport: view });
                label.textContent = XN.t("viewer.page", { n: page, total: doc.numPages });
                return task.promise;
            }).catch(function (err) { if (!err || err.name !== "RenderingCancelledException") { swap(box, fallback(m, "render")); } });
        }
        const label = h("span.muted");
        const prev = h("button.icon-btn", { type: "button", "aria-label": XN.t("viewer.prev"), onclick: function () { if (page > 1) { page -= 1; draw(); } } }, XN.icon("left"));
        const next = h("button.icon-btn", { type: "button", "aria-label": XN.t("viewer.next"), onclick: function () { if (doc && page < doc.numPages) { page += 1; draw(); } } }, XN.icon("right"));
        Promise.all([vendored.load("pdfjs"), bytes(url)]).then(function (parts) {
            return parts[0].getDocument({ data: new Uint8Array(parts[1]), isEvalSupported: false, enableScripting: false, useWorkerFetch: false, disableFontFace: false, standardFontDataUrl: absolute("vendor/pdfjs/standard_fonts/") }).promise;
        }).then(function (loadedDoc) {
            doc = loadedDoc;
            swap(box, canvas);
            bar.appendChild(prev);
            bar.appendChild(label);
            bar.appendChild(next);
            bar.appendChild(h("a.btn.sm", { href: media.url(m, { download: true }), download: "" }, XN.icon("download"), XN.t("nb.media.download")));
            draw();
        }).catch(function (err) { swap(box, fallback(m, err && err.message ? err.message : "")); });
        return h("div.vw-pdfbox", box, bar);
    }

    /* ---------- 3D model ---------- */
    function format(buffer) { /* from the bytes, the server decides the type: glTF binary, glTF JSON, ASCII or binary STL, else OBJ */
        const head = new Uint8Array(buffer, 0, Math.min(buffer.byteLength, 84));
        const text = String.fromCharCode.apply(null, head.subarray(0, 5));
        if (text.slice(0, 4) === "glTF") { return "gltf"; }
        const first = String.fromCharCode.apply(null, head.subarray(0, Math.min(head.length, 20))).replace(/^\s+/, "");
        if (first.charAt(0) === "{") { return "gltf"; }
        if (buffer.byteLength >= 84) {
            const triangles = new DataView(buffer).getUint32(80, true);
            if (84 + triangles * 50 === buffer.byteLength) { return "stl"; }
        }
        return text.toLowerCase() === "solid" && /facet|endsolid/.test(new TextDecoder().decode(new Uint8Array(buffer, 0, Math.min(buffer.byteLength, 400)))) ? "stl" : "obj";
    }
    function model(m, url) {
        const box = h("div.vw-stage.vw-model", h("p.muted", XN.t("ui.loading")));
        const handle = { stop: function () { handle.dead = true; } };
        live.push(handle);
        bytes(url).then(function (buffer) {
            const kind = format(buffer);
            return Promise.all([vendored.load("three"), vendored.load(kind), vendored.load("orbit")]).then(function (mods) {
                return { buffer: buffer, kind: kind, THREE: mods[0], loader: mods[1], orbit: mods[2] };
            });
        }).then(function (ctx) {
            if (handle.dead) { return; }
            const THREE = ctx.THREE;
            const canvas = h("canvas.vw-canvas");
            const renderer = new THREE.WebGLRenderer({ canvas: canvas, antialias: true, alpha: true });
            const scene = new THREE.Scene();
            const camera = new THREE.PerspectiveCamera(45, 4 / 3, 0.01, 10000);
            const controls = new ctx.orbit.OrbitControls(camera, canvas);
            let object = null;
            let frame = 0;
            scene.add(new THREE.HemisphereLight(0xffffff, 0x445566, 2.2));
            const sun = new THREE.DirectionalLight(0xffffff, 2);
            sun.position.set(3, 5, 4);
            scene.add(sun);
            if (ctx.kind === "gltf") { object = new Promise(function (ok, bad) { new ctx.loader.GLTFLoader().parse(ctx.buffer, "", function (gltf) { ok(gltf.scene); }, bad); }); }
            else if (ctx.kind === "stl") { const geometry = new ctx.loader.STLLoader().parse(ctx.buffer); object = Promise.resolve(new THREE.Mesh(geometry, new THREE.MeshStandardMaterial({ color: 0x9fb4c7, roughness: 0.6 }))); }
            else { object = Promise.resolve(new ctx.loader.OBJLoader().parse(new TextDecoder().decode(ctx.buffer))); }
            handle.stop = function () {
                handle.dead = true;
                if (frame) { cancelAnimationFrame(frame); }
                try { controls.dispose(); renderer.dispose(); renderer.forceContextLoss(); } catch (e) { /* already gone */ }
            };
            return object.then(function (root) {
                const bounds = new THREE.Box3().setFromObject(root);
                const size = bounds.getSize(new THREE.Vector3()).length() || 1;
                const centre = bounds.getCenter(new THREE.Vector3());
                root.position.sub(centre);
                scene.add(root);
                camera.position.set(size * 0.6, size * 0.45, size * 0.9);
                camera.near = size / 1000;
                camera.far = size * 100;
                controls.autoRotate = true;
                controls.autoRotateSpeed = 1.2;
                swap(box, canvas);
                const tick = function () {
                    if (handle.dead) { return; }
                    const width = canvas.clientWidth || 480;
                    const height = canvas.clientHeight || 360;
                    if (canvas.width !== width || canvas.height !== height) { renderer.setSize(width, height, false); camera.aspect = width / height; camera.updateProjectionMatrix(); }
                    controls.update();
                    renderer.render(scene, camera);
                    frame = requestAnimationFrame(tick);
                };
                tick();
            });
        }).catch(function (err) { handle.dead = true; swap(box, fallback(m, err && err.message ? err.message : "")); });
        return h("div.vw-modelbox", box, h("div.vw-bar", h("span.muted", XN.t("viewer.autorotate")), h("a.btn.sm", { href: media.url(m, { download: true }), download: "" }, XN.icon("download"), XN.t("nb.media.download"))));
    }

    media.renderers.pdf = pdf;
    media.renderers.model = model;
    vendored.release = function () { live.splice(0).forEach(function (one) { try { one.stop(); } catch (e) { /* gone */ } }); };
    XN.bus.on("api-event", function (ev) { if (ev && (ev.type === "lock" || ev.type === "wipe")) { vendored.release(); } });
})();
