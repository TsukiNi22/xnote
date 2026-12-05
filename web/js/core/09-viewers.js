/* xnote POC - viewers for every mode: image, gif, video, audio, pdf, model (3D), link (reader).
   Everything is a simulated placeholder drawn from a seed: no real media file exists in the POC.
   media = {id, type: image|gif|video|audio|pdf|model, title, ext, size, seed, duration?, pages?, shape?, caption?, tags?}
   XN.viewers.frame(media) -> full viewer frame;  XN.viewers.thumb(media) -> small static preview;
   XN.viewers.reader(bookmark, opts) -> cleaned reader view of a link.
   Public API (unchanged): frame, thumb, open, icon, types, reader.
   reader opts: {onArchive(record), archive: {date, sha256}, preview: true (the caller already asked the user)} */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const s = XN.s;
    const util = XN.util;
    const viewers = (XN.viewers = {});

    XN.i18n.register({
        en: {
            "viewer.sim": "Simulated preview: no real file is decoded.",
            "viewer.page_input": "Page number", "viewer.pages": "Pages", "viewer.zoom_level": "Zoom {n}%", "viewer.fit_width": "Fit",
            "viewer.back10": "Back 10 s", "viewer.fwd10": "Forward 10 s", "viewer.volume": "Volume", "viewer.mute": "Mute", "viewer.unmute": "Unmute",
            "viewer.loop": "Loop", "viewer.fullscreen": "Fullscreen", "viewer.gif_playing": "Playing", "viewer.gif_paused": "Paused",
            "viewer.reset": "Reset view", "viewer.wireframe": "Wireframe", "viewer.points": "Points", "viewer.edges": "edges",
            "viewer.orbit_hint": "Drag to orbit, wheel to zoom, arrow keys to rotate.",
            "viewer.fmt.gltf": "glTF 2.0", "viewer.fmt.glb": "glTF 2.0 (binary)", "viewer.fmt.obj": "Wavefront OBJ", "viewer.fmt.stl": "STL (triangle mesh)",
            "reader.frame": "Sandboxed preview: no scripts, no network", "reader.frame_title": "Cleaned copy of {title}",
            "reader.removed": "Removed from the page", "reader.removed.scripts": "Scripts", "reader.removed.pixels": "Tracking pixels", "reader.removed.ads": "Ads", "reader.removed.trackers": "Trackers",
            "reader.total": "{n} items removed",
            "reader.archived_on": "Archived on {date}", "reader.fingerprint": "SHA-256 fingerprint", "reader.archived_toast": "Archived on {date}, sha256 {short}",
            "reader.proxy": "Network path", "reader.proxy.none": "Direct", "reader.proxy.tor": "Tor", "reader.proxy.socks": "SOCKS proxy",
            "reader.socks_host": "Proxy host:port", "reader.proxy_bad": "Use host:port, for example 192.0.2.10:9050",
            "reader.proxy_note.none": "Direct connection: the site sees your IP address.", "reader.proxy_note.tor": "Through Tor: the site sees an exit node (simulated).",
            "reader.proxy_note.socks": "Through the SOCKS proxy {addr} (simulated).",
            "reader.gate_title": "Preview off", "reader.load_anyway": "Load the preview anyway",
            "reader.demo_note": "Simulated copy: this page was cleaned by xnote before it reached the frame.",
        },
        fr: {
            "viewer.sim": "Aperçu simulé : aucun vrai fichier n'est décodé.",
            "viewer.page_input": "Numéro de page", "viewer.pages": "Pages", "viewer.zoom_level": "Zoom {n} %", "viewer.fit_width": "Ajuster",
            "viewer.back10": "Reculer de 10 s", "viewer.fwd10": "Avancer de 10 s", "viewer.volume": "Volume", "viewer.mute": "Couper le son", "viewer.unmute": "Remettre le son",
            "viewer.loop": "Boucle", "viewer.fullscreen": "Plein écran", "viewer.gif_playing": "En lecture", "viewer.gif_paused": "En pause",
            "viewer.reset": "Réinitialiser la vue", "viewer.wireframe": "Fil de fer", "viewer.points": "Points", "viewer.edges": "arêtes",
            "viewer.orbit_hint": "Glisser pour orbiter, molette pour zoomer, flèches pour tourner.",
            "viewer.fmt.gltf": "glTF 2.0", "viewer.fmt.glb": "glTF 2.0 (binaire)", "viewer.fmt.obj": "Wavefront OBJ", "viewer.fmt.stl": "STL (maillage de triangles)",
            "reader.frame": "Aperçu isolé : aucun script, aucun réseau", "reader.frame_title": "Copie nettoyée de {title}",
            "reader.removed": "Retiré de la page", "reader.removed.scripts": "Scripts", "reader.removed.pixels": "Pixels de suivi", "reader.removed.ads": "Publicités", "reader.removed.trackers": "Pisteurs",
            "reader.total": "{n} éléments retirés",
            "reader.archived_on": "Archivé le {date}", "reader.fingerprint": "Empreinte SHA-256", "reader.archived_toast": "Archivé le {date}, sha256 {short}",
            "reader.proxy": "Chemin réseau", "reader.proxy.none": "Direct", "reader.proxy.tor": "Tor", "reader.proxy.socks": "Proxy SOCKS",
            "reader.socks_host": "Hôte:port du proxy", "reader.proxy_bad": "Utilisez hôte:port, par exemple 192.0.2.10:9050",
            "reader.proxy_note.none": "Connexion directe : le site voit votre adresse IP.", "reader.proxy_note.tor": "Via Tor : le site voit un nœud de sortie (simulé).",
            "reader.proxy_note.socks": "Via le proxy SOCKS {addr} (simulé).",
            "reader.gate_title": "Aperçu désactivé", "reader.load_anyway": "Charger l'aperçu quand même",
            "reader.demo_note": "Copie simulée : cette page a été nettoyée par xnote avant d'atteindre le cadre.",
        },
    });

    const TYPE_ICON = { image: "image", gif: "gif", video: "video", audio: "audio", pdf: "pdf", model: "cube", "3d": "cube" }; // "3d" is the POC name of "model" (the Profiler data still uses it)
    viewers.icon = function (type) { return TYPE_ICON[type] || "media"; };
    viewers.types = ["image", "gif", "video", "audio", "pdf", "model"];

    function clamp(v, lo, hi) { return Math.min(hi, Math.max(lo, v)); }

    /* abstract picture from a seed: sky, sun, hills (token colors only) */
    function art(media, animated) {
        const rnd = util.rng(media.seed || media.id);
        const svg = s("svg", { class: "art", viewBox: "0 0 160 120", preserveAspectRatio: "xMidYMid slice", role: "img", "aria-label": media.title });
        svg.appendChild(s("rect", { width: 160, height: 120, fill: "var(--node-alt)" }));
        svg.appendChild(s("circle", { cx: 30 + rnd() * 100, cy: 22 + rnd() * 18, r: 9 + rnd() * 8, fill: "var(--warn)", opacity: ".75", class: animated ? "bounce" : "" }));
        const fills = ["var(--line)", "var(--accent)", "var(--ok)"];
        for (let i = 0; i < 3; i += 1) {
            const base = 70 + i * 16 + rnd() * 8;
            let d = "M0 120 L0 " + base;
            for (let x = 0; x <= 160; x += 20) { d += " L" + x + " " + (base - 6 - rnd() * 26); }
            d += " L160 120 Z";
            svg.appendChild(s("path", { d: d, fill: fills[i], opacity: String(0.35 + i * 0.2) }));
        }
        return svg;
    }

    viewers.thumb = function (media) {
        const real = XN.media ? XN.media.thumb(media) : null; // a stored file of a real server: the browser draws it (09b-media.js)
        if (real) { return real; }
        const box = h("div.thumb");
        if (media.type === "pdf") {
            const sheet = h("div.vw-sheet", { style: { width: "46%", padding: "8% 6%" } }, h("i.h"), h("i"), h("i"), h("i"), h("i"));
            box.appendChild(sheet);
        } else if (media.type === "audio") {
            box.appendChild(waveNode(media, 0, 18));
        } else if (media.type === "model" || media.type === "3d") {
            box.appendChild(XN.icon("cube", 44));
        } else {
            box.appendChild(art(media, false));
        }
        box.appendChild(h("span.type", media.ext ? media.ext.toUpperCase() : media.type));
        return box;
    };

    function waveNode(media, done, count) {
        const rnd = util.rng(media.seed || media.id);
        const wave = h("div.vw-wave");
        for (let i = 0; i < (count || 64); i += 1) {
            wave.appendChild(h("i", { style: { height: (14 + rnd() * 80) + "%" }, class: i / (count || 64) < done ? "done" : "" }));
        }
        return wave;
    }

    function playButton(onClick) {
        return h("button.vw-play", { type: "button", "aria-label": XN.t("viewer.play"), onclick: onClick }, XN.icon("play"));
    }

    /* simulated playback clock: returns controller {playing, pos, loop, speed, toggle(), seek(x)} calling onTick(pos, playing) */
    function clock(host, total, onTick) {
        const c = { playing: false, pos: 0, speed: 1, loop: false };
        let last = 0;
        util.whileConnected(host, function (now) {
            if (c.playing) {
                c.pos += ((now - (last || now)) / 1000) * c.speed;
                if (c.pos >= total) {
                    if (c.loop) { c.pos = 0; } else { c.pos = total; c.playing = false; }
                }
                onTick(c.pos, c.playing);
            }
            last = now;
        });
        c.toggle = function () { if (c.pos >= total) { c.pos = 0; } c.playing = !c.playing; onTick(c.pos, c.playing); };
        c.seek = function (p) { c.pos = clamp(p, 0, total); onTick(c.pos, c.playing); };
        return c;
    }

    function toggleButton(icon, label, onChange) {
        const btn = h("button.icon-btn", { type: "button", "aria-label": label, title: label, "aria-pressed": "false" }, XN.icon(icon));
        btn.addEventListener("click", function () {
            const on = btn.getAttribute("aria-pressed") !== "true";
            btn.setAttribute("aria-pressed", on ? "true" : "false");
            btn.classList.toggle("on", on);
            onChange(on);
        });
        return btn;
    }

    /* transport bar: play, skip +-10 s, seek, time, speed, volume / mute, loop, fullscreen (stage given) */
    function transport(media, host, stage, extra) {
        const total = media.duration || 60;
        const range = h("input", { type: "range", min: 0, max: total, step: 0.1, value: 0, "aria-label": XN.t("viewer.seek") });
        const time = h("span.num", "0:00 / " + util.fmtTime(total));
        const btn = h("button.icon-btn", { type: "button", "aria-label": XN.t("viewer.play"), title: XN.t("viewer.play") }, XN.icon("play"));
        const big = stage ? playButton(function () { c.toggle(); }) : null;
        const c = clock(host, total, function (pos, playing) {
            range.value = pos;
            time.textContent = util.fmtTime(pos) + " / " + util.fmtTime(total);
            btn.replaceChildren(XN.icon(playing ? "pause" : "play"));
            btn.setAttribute("aria-label", XN.t(playing ? "viewer.pause" : "viewer.play"));
            btn.title = XN.t(playing ? "viewer.pause" : "viewer.play");
            if (big) { big.style.display = playing ? "none" : ""; }
            if (stage) { stage.classList.toggle("playing", playing); }
            if (extra) { extra(pos / total, playing); }
        });
        btn.addEventListener("click", c.toggle);
        range.addEventListener("input", function () { c.seek(Number(range.value)); });
        const back = h("button.btn.sm", { type: "button", "aria-label": XN.t("viewer.back10"), title: XN.t("viewer.back10"), onclick: function () { c.seek(c.pos - 10); } }, "-10 s");
        const fwd = h("button.btn.sm", { type: "button", "aria-label": XN.t("viewer.fwd10"), title: XN.t("viewer.fwd10"), onclick: function () { c.seek(c.pos + 10); } }, "+10 s");
        const speed = h("select", { "aria-label": XN.t("viewer.speed"), onchange: function (ev) { c.speed = Number(ev.target.value); } },
            [0.5, 1, 1.5, 2].map(function (v) { return h("option", { value: v, selected: v === 1 }, v + "x"); }));
        const volume = h("input", { type: "range", min: 0, max: 100, step: 1, value: 80, class: "vw-volume", "aria-label": XN.t("viewer.volume") });
        const mute = toggleButton("volume", XN.t("viewer.mute"), function (on) {
            mute.setAttribute("aria-label", XN.t(on ? "viewer.unmute" : "viewer.mute"));
            mute.title = XN.t(on ? "viewer.unmute" : "viewer.mute");
            volume.disabled = on;
        });
        const loop = toggleButton("refresh", XN.t("viewer.loop"), function (on) { c.loop = on; });
        const parts = [btn, back, fwd, range, time, speed, mute, volume, loop];
        if (stage && stage.requestFullscreen) {
            parts.push(h("button.icon-btn", { type: "button", "aria-label": XN.t("viewer.fullscreen"), title: XN.t("viewer.fullscreen"), onclick: function () {
                if (document.fullscreenElement) { document.exitFullscreen(); } else { stage.requestFullscreen().catch(function () { /* refused: ignored */ }); }
            } }, XN.icon("fullscreen")));
        }
        return { bar: h("div.vw-bar", parts), big: big, c: c, total: total };
    }

    function viewVideo(media) {
        const clockBadge = h("span.vw-time.num", "0:00");
        const stage = h("div.vw-stage", art(media, true), h("span.vw-badge", media.ext ? media.ext.toUpperCase() : "VIDEO"), clockBadge);
        const host = h("div.vw", stage);
        const t = transport(media, host, stage, function () { clockBadge.textContent = util.fmtTime(t.c.pos); });
        stage.appendChild(t.big);
        host.appendChild(t.bar);
        return host;
    }
    function viewGif(media) {
        const stage = h("div.vw-stage.vw-gif", art(media, true), h("span.vw-badge", "GIF"));
        const state = h("span", XN.t("viewer.gif_playing"));
        const btn = h("button.btn.sm", { type: "button", "aria-pressed": "true" }, XN.icon("pause"), XN.t("viewer.pause"));
        btn.addEventListener("click", function () {
            const paused = stage.classList.toggle("paused");
            btn.replaceChildren(XN.icon(paused ? "play" : "pause"), document.createTextNode(XN.t(paused ? "viewer.play" : "viewer.pause")));
            btn.setAttribute("aria-pressed", paused ? "false" : "true");
            state.textContent = XN.t(paused ? "viewer.gif_paused" : "viewer.gif_playing");
        });
        return h("div.vw", stage, h("div.vw-bar", btn, state, h("span", XN.t("viewer.loop_note"))));
    }
    function viewImage(media) {
        let zoom = 1;
        const picture = art(media, false);
        const stage = h("div.vw-stage", picture, h("span.vw-badge", media.ext ? media.ext.toUpperCase() : "IMG"));
        const level = h("span.num", "100%");
        function apply() { picture.style.transform = "scale(" + zoom + ")"; picture.style.transition = "transform .15s"; level.textContent = Math.round(zoom * 100) + "%"; }
        stage.addEventListener("wheel", function (ev) { ev.preventDefault(); zoom = clamp(zoom + (ev.deltaY < 0 ? 0.25 : -0.25), 1, 3); apply(); }, { passive: false });
        const bar = h("div.vw-bar",
            h("button.icon-btn", { type: "button", "aria-label": XN.t("viewer.zoom_out"), onclick: function () { zoom = Math.max(1, zoom - 0.25); apply(); } }, XN.icon("zoomout")),
            h("button.icon-btn", { type: "button", "aria-label": XN.t("viewer.zoom_in"), onclick: function () { zoom = Math.min(3, zoom + 0.25); apply(); } }, XN.icon("zoomin")),
            h("button.btn.sm", { type: "button", onclick: function () { zoom = 1; apply(); } }, XN.t("viewer.fit")),
            level,
            h("span", media.dims || "1920 x 1080"));
        return h("div.vw", stage, bar);
    }
    function viewAudio(media) {
        const stage = h("div.vw-stage", { style: { aspectRatio: "16 / 6" } });
        const host = h("div.vw", stage);
        const wave = waveNode(media, 0, 72);
        wave.tabIndex = 0;
        wave.setAttribute("role", "slider");
        wave.setAttribute("aria-label", XN.t("viewer.seek"));
        wave.setAttribute("aria-valuemin", "0");
        wave.setAttribute("aria-valuemax", "100");
        wave.setAttribute("aria-valuenow", "0");
        stage.appendChild(wave);
        const t = transport(media, host, null, function (frac) {
            const bars = wave.children;
            for (let i = 0; i < bars.length; i += 1) { bars[i].classList.toggle("done", i / bars.length < frac); }
            wave.setAttribute("aria-valuenow", String(Math.round(frac * 100)));
        });
        wave.addEventListener("click", function (ev) {
            const box = wave.getBoundingClientRect();
            t.c.seek(clamp((ev.clientX - box.left) / box.width, 0, 1) * t.total);
        });
        wave.addEventListener("keydown", function (ev) {
            if (ev.key === "ArrowRight") { ev.preventDefault(); t.c.seek(t.c.pos + 5); }
            else if (ev.key === "ArrowLeft") { ev.preventDefault(); t.c.seek(t.c.pos - 5); }
            else if (ev.key === " ") { ev.preventDefault(); t.c.toggle(); }
        });
        host.appendChild(t.bar);
        return host;
    }
    function viewPdf(media) {
        const pages = media.pages || 8;
        let page = 1;
        let zoom = 1;
        const scroller = h("div.vw-scroll");
        const stage = h("div.vw-stage.tall", scroller);
        const level = h("span.num");
        const input = h("input", { type: "number", min: 1, max: pages, value: 1, class: "vw-page-input", "aria-label": XN.t("viewer.page_input") });
        const total = h("span.num", "/ " + pages);
        const thumbs = h("div.vw-thumbs", { "aria-label": XN.t("viewer.pages") });
        const thumbButtons = [];
        for (let n = 1; n <= Math.min(pages, 40); n += 1) {
            const b = h("button.vw-thumb", { type: "button", "aria-label": XN.t("viewer.page", { n: n, total: pages }), onclick: function () { go(n); } },
                h("i.h"), h("i"), h("i"), h("i"), h("span", String(n)));
            thumbButtons.push(b);
            thumbs.appendChild(b);
        }
        function sheetFor(n) {
            const sheet = h("div.vw-sheet", { style: { width: (62 * zoom) + "%" } }, h("i.h"));
            const r = util.rng((media.seed || media.id) + n);
            for (let i = 0; i < 22; i += 1) {
                sheet.appendChild(h("i", { style: { width: (55 + r() * 45) + "%" } }));
                if (i % 6 === 5) { sheet.appendChild(h("i.h", { style: { width: "30%", marginTop: "6px" } })); }
            }
            return sheet;
        }
        function draw() {
            XN.clear(scroller);
            scroller.appendChild(sheetFor(page));
            input.value = String(page);
            level.textContent = XN.t("viewer.zoom_level", { n: Math.round(zoom * 100) });
            thumbButtons.forEach(function (b, i) { b.classList.toggle("on", i + 1 === page); });
        }
        function go(n) { page = clamp(Math.round(n) || 1, 1, pages); draw(); }
        function setZoom(z) { zoom = clamp(Math.round(z * 100) / 100, 0.6, 2.4); draw(); }
        input.addEventListener("change", function () { go(Number(input.value)); });
        stage.addEventListener("wheel", function (ev) {
            if (ev.ctrlKey) { ev.preventDefault(); setZoom(zoom + (ev.deltaY < 0 ? 0.2 : -0.2)); }
        }, { passive: false });
        stage.tabIndex = 0;
        stage.addEventListener("keydown", function (ev) {
            if (ev.key === "ArrowRight" || ev.key === "PageDown") { ev.preventDefault(); go(page + 1); }
            else if (ev.key === "ArrowLeft" || ev.key === "PageUp") { ev.preventDefault(); go(page - 1); }
            else if (ev.key === "+") { setZoom(zoom + 0.2); }
            else if (ev.key === "-") { setZoom(zoom - 0.2); }
        });
        draw();
        const bar = h("div.vw-bar",
            h("button.icon-btn", { type: "button", "aria-label": XN.t("viewer.prev"), onclick: function () { go(page - 1); } }, XN.icon("left")),
            input, total,
            h("button.icon-btn", { type: "button", "aria-label": XN.t("viewer.next"), onclick: function () { go(page + 1); } }, XN.icon("right")),
            h("button.icon-btn", { type: "button", "aria-label": XN.t("viewer.zoom_out"), onclick: function () { setZoom(zoom - 0.2); } }, XN.icon("zoomout")),
            level,
            h("button.icon-btn", { type: "button", "aria-label": XN.t("viewer.zoom_in"), onclick: function () { setZoom(zoom + 0.2); } }, XN.icon("zoomin")),
            h("button.btn.sm", { type: "button", onclick: function () { setZoom(1); } }, XN.t("viewer.fit_width")));
        return h("div.vw", stage, bar, pages > 1 ? thumbs : null);
    }

    /* ---- 3D: wireframe / points on a 2D canvas, orbit by dragging (glTF, glb, OBJ, STL: simulated) ---- */
    const SHAPES = {
        cube: function () {
            const v = [];
            for (let i = 0; i < 8; i += 1) { v.push([(i & 1) ? 1 : -1, (i & 2) ? 1 : -1, (i & 4) ? 1 : -1]); }
            const e = [];
            for (let a = 0; a < 8; a += 1) { for (let b = a + 1; b < 8; b += 1) { const d = (a ^ b); if (d === 1 || d === 2 || d === 4) { e.push([a, b]); } } }
            return { v: v, e: e };
        },
        pyramid: function () {
            return { v: [[-1, 1, -1], [1, 1, -1], [1, 1, 1], [-1, 1, 1], [0, -1.2, 0]], e: [[0, 1], [1, 2], [2, 3], [3, 0], [0, 4], [1, 4], [2, 4], [3, 4]] };
        },
        torus: function () {
            const v = [];
            const e = [];
            const N = 14;
            const M = 8;
            for (let i = 0; i < N; i += 1) {
                for (let j = 0; j < M; j += 1) {
                    const a = (i / N) * Math.PI * 2;
                    const b = (j / M) * Math.PI * 2;
                    v.push([(1 + 0.4 * Math.cos(b)) * Math.cos(a), 0.4 * Math.sin(b), (1 + 0.4 * Math.cos(b)) * Math.sin(a)]);
                    e.push([i * M + j, i * M + ((j + 1) % M)]);
                    e.push([i * M + j, ((i + 1) % N) * M + j]);
                }
            }
            return { v: v, e: e };
        },
        gear: function () {
            const v = [];
            const e = [];
            const T = 10;
            for (let layer = 0; layer < 2; layer += 1) {
                for (let i = 0; i < T * 2; i += 1) {
                    const r = (i % 2) ? 0.78 : 1;
                    const a = (i / (T * 2)) * Math.PI * 2;
                    v.push([r * Math.cos(a), layer ? 0.25 : -0.25, r * Math.sin(a)]);
                }
            }
            const n = T * 2;
            for (let layer = 0; layer < 2; layer += 1) { for (let i = 0; i < n; i += 1) { e.push([layer * n + i, layer * n + ((i + 1) % n)]); } }
            for (let i = 0; i < n; i += 2) { e.push([i, n + i]); }
            return { v: v, e: e };
        },
    };
    function view3d(media) {
        const model = (SHAPES[media.shape] || SHAPES.cube)();
        const ext = (media.ext || "gltf").toLowerCase();
        const canvas = h("canvas", { width: 640, height: 360, tabindex: 0, "aria-label": media.title + ". " + XN.t("viewer.orbit_hint"), role: "img" });
        const stage = h("div.vw-stage", canvas, h("span.vw-badge", ext.toUpperCase()));
        const rot = { x: 0.5, y: 0.6, auto: !window.matchMedia("(prefers-reduced-motion: reduce)").matches, zoom: 1, points: false };
        let drag = null;
        canvas.addEventListener("pointerdown", function (ev) {
            drag = { x: ev.clientX, y: ev.clientY };
            rot.auto = false;
            try { canvas.setPointerCapture(ev.pointerId); } catch (e) { /* no capture: the drag still works inside the canvas */ }
            canvas.classList.add("grabbing");
        });
        canvas.addEventListener("pointermove", function (ev) {
            if (drag) { rot.y += (ev.clientX - drag.x) * 0.01; rot.x = clamp(rot.x + (ev.clientY - drag.y) * 0.01, -1.5, 1.5); drag = { x: ev.clientX, y: ev.clientY }; }
        });
        ["pointerup", "pointercancel"].forEach(function (name) { canvas.addEventListener(name, function () { drag = null; canvas.classList.remove("grabbing"); }); });
        canvas.addEventListener("wheel", function (ev) { ev.preventDefault(); rot.zoom = clamp(rot.zoom * (ev.deltaY < 0 ? 1.1 : 0.9), 0.5, 2.5); }, { passive: false });
        canvas.addEventListener("keydown", function (ev) {
            const step = 0.12;
            if (ev.key === "ArrowLeft") { rot.y -= step; } else if (ev.key === "ArrowRight") { rot.y += step; } else if (ev.key === "ArrowUp") { rot.x = clamp(rot.x - step, -1.5, 1.5); }
            else if (ev.key === "ArrowDown") { rot.x = clamp(rot.x + step, -1.5, 1.5); } else if (ev.key === "+") { rot.zoom = clamp(rot.zoom * 1.1, 0.5, 2.5); } else if (ev.key === "-") { rot.zoom = clamp(rot.zoom * 0.9, 0.5, 2.5); }
            else { return; }
            ev.preventDefault();
            rot.auto = false;
        });
        const ctx = canvas.getContext("2d");
        let color = "#888";
        let themeSeen = "";
        util.whileConnected(stage, function () {
            const theme = document.documentElement.getAttribute("data-theme");
            if (theme !== themeSeen) { themeSeen = theme; color = util.cssVar("--accent") || "#888"; }
            if (rot.auto) { rot.y += 0.012; }
            const W = canvas.width;
            const H = canvas.height;
            ctx.clearRect(0, 0, W, H);
            ctx.strokeStyle = color;
            ctx.fillStyle = color;
            ctx.lineWidth = 1.5;
            const cx = Math.cos(rot.x);
            const sx = Math.sin(rot.x);
            const cy = Math.cos(rot.y);
            const sy = Math.sin(rot.y);
            const pts = model.v.map(function (p) {
                const x1 = p[0] * cy + p[2] * sy;
                const z1 = -p[0] * sy + p[2] * cy;
                const y2 = p[1] * cx - z1 * sx;
                const z2 = p[1] * sx + z1 * cx;
                const f = 3.2 / (3.2 + z2);
                return [W / 2 + x1 * f * 105 * rot.zoom, H / 2 + y2 * f * 105 * rot.zoom];
            });
            ctx.beginPath();
            if (rot.points) {
                pts.forEach(function (p) { ctx.moveTo(p[0] + 2.5, p[1]); ctx.arc(p[0], p[1], 2.5, 0, Math.PI * 2); });
                ctx.fill();
            } else {
                model.e.forEach(function (e) { ctx.moveTo(pts[e[0]][0], pts[e[0]][1]); ctx.lineTo(pts[e[1]][0], pts[e[1]][1]); });
                ctx.stroke();
            }
        });
        const auto = toggleButton("refresh", XN.t("viewer.autorotate"), function (on) { rot.auto = on; });
        auto.setAttribute("aria-pressed", rot.auto ? "true" : "false");
        auto.classList.toggle("on", rot.auto);
        const mode = h("button.btn.sm", { type: "button", "aria-pressed": "false", onclick: function () {
            rot.points = !rot.points;
            mode.textContent = XN.t(rot.points ? "viewer.wireframe" : "viewer.points");
            mode.setAttribute("aria-pressed", rot.points ? "true" : "false");
        } }, XN.t("viewer.points"));
        const reset = h("button.btn.sm", { type: "button", onclick: function () { rot.x = 0.5; rot.y = 0.6; rot.zoom = 1; } }, XN.icon("home"), XN.t("viewer.reset"));
        const bar = h("div.vw-bar", auto, mode, reset,
            h("span", XN.t("viewer.orbit_hint")),
            h("span", (XN.i18n.has("viewer.fmt." + ext) ? XN.t("viewer.fmt." + ext) : ext.toUpperCase()) + " · " + model.v.length + " " + XN.t("viewer.vertices") + " · " + model.e.length + " " + XN.t("viewer.edges")));
        return h("div.vw", stage, bar);
    }

    viewers.frame = function (media) {
        const real = XN.media ? XN.media.frame(media) : null;
        if (real) { return real; }
        const fn = { video: viewVideo, gif: viewGif, image: viewImage, audio: viewAudio, pdf: viewPdf, model: view3d, "3d": view3d }[media.type] || viewImage;
        return fn(media);
    };

    /* modal showing a media viewer + its caption */
    viewers.open = function (media, opts) {
        opts = opts || {};
        const size = h("span", media.size ? util.fmtSize(media.size) : "");
        if (XN.media && XN.media.live(media)) {
            XN.media.info(media).then(function (info) { size.textContent = info ? util.fmtSize(info.size) + " - " + info.mime : ""; }, function () { size.textContent = ""; });
        }
        const actions = [{ label: XN.t("ui.close") }];
        if (opts.onDelete) { actions.unshift({ label: XN.t("nb.media.delete"), danger: true, onClick: function () { opts.onDelete(media); } }); }
        XN.ui.modal({
            title: XN.i18n.pick(media.title), width: 820,
            body: h("div.stack-l", viewers.frame(media),
                h("div.cluster.small.muted", XN.ui.badge(XN.t("media.type." + media.type)), media.ext ? h("span", "." + media.ext) : null, size, media.caption ? h("span", XN.i18n.pick(media.caption)) : null),
                media.tags && media.tags.length ? h("div.cluster", media.tags.map(function (t) { return XN.ui.chip("#" + t); })) : null),
            actions: actions, onClose: function () { if (XN.media) { XN.media.pauseAll(); } },
        });
    };

    /* ---- Link reader: the cleaned view xnote would build, in a sandboxed frame (no script, no network, fake HTML) ---- */
    const proxy = { mode: "none", addr: "" }; // kept in memory only, shared by every reader of the session
    const allowed = {}; // links whose preview the user chose to load while the base is sensitive
    const REMOVED = ["scripts", "pixels", "ads", "trackers"];
    const REMOVED_ICON = { scripts: "code", pixels: "eye", ads: "flag", trackers: "fingerprint" };

    function keyOf(bm) { return String(bm.id || bm.url || bm.title); }
    /* 64 hex digits from the bookmark; the first 32 are the fingerprint the Notebook details tab shows */
    function fingerprint(bm) {
        const rnd = util.rng((bm.id || "") + (bm.url || bm.title || ""));
        let out = "";
        for (let i = 0; i < 64; i += 1) { out += Math.floor(rnd() * 16).toString(16); }
        return out;
    }
    viewers.fingerprint = fingerprint; // the same value everywhere a bookmark's archive is shown
    /* split bm.blocked into scripts / pixels / ads / trackers (deterministic, the sum stays bm.blocked) */
    function breakdown(bm) {
        const total = Math.max(0, Number(bm.blocked) || 0);
        const rnd = util.rng(keyOf(bm) + ":blocked");
        const weights = REMOVED.map(function () { return 1 + rnd() * 3; });
        const sum = weights.reduce(function (a, b) { return a + b; }, 0);
        const out = {};
        let given = 0;
        REMOVED.forEach(function (k, i) {
            const n = i === REMOVED.length - 1 ? total - given : Math.floor((weights[i] / sum) * total);
            out[k] = n;
            given += n;
        });
        return out;
    }
    function esc(text) {
        return String(text === undefined || text === null ? "" : text).replace(/[&<>"']/g, function (c) { return { "&": "&amp;", "<": "&lt;", ">": "&gt;", "\"": "&quot;", "'": "&#39;" }[c]; });
    }
    function safeColor(name, fallback) {
        const v = util.cssVar(name);
        return /^[#a-z0-9(),.% -]+$/i.test(v) ? v : fallback;
    }
    /* the fake clean page: plain HTML + a style block, nothing that can load or run */
    function srcdocOf(bm) {
        const paras = (bm.reader || []).map(function (p) { return "<p>" + esc(p) + "</p>"; }).join("");
        return "<!doctype html><html lang=\"" + XN.i18n.lang + "\"><head><meta charset=\"utf-8\"><title>" + esc(bm.title) + "</title><style>" +
            "body{margin:0;padding:18px 22px;background:" + safeColor("--bg", "#fff") + ";color:" + safeColor("--text", "#111") + ";font:16px/1.7 Georgia,'Times New Roman',serif}" +
            "main{max-width:68ch;margin:0 auto}h1{font:700 22px/1.3 system-ui,sans-serif;margin:0 0 4px}" +
            ".meta{margin:0 0 14px;color:" + safeColor("--muted", "#666") + ";font:14px system-ui,sans-serif}" +
            "footer{margin-top:18px;padding-top:10px;border-top:1px solid " + safeColor("--border", "#ccc") + ";color:" + safeColor("--muted", "#666") + ";font:13px system-ui,sans-serif}" +
            "</style></head><body><main><h1>" + esc(bm.title) + "</h1><p class=\"meta\">" + esc(bm.site) + " · " + esc(XN.i18n.date(bm.saved)) + "</p>" + paras +
            "<footer>" + esc(XN.t("reader.demo_note")) + "</footer></main></body></html>";
    }
    function validAddr(addr) { return /^[A-Za-z0-9.-]+:\d{1,5}$/.test(addr.trim()); }

    viewers.reader = function (bm, opts) {
        opts = opts || {};
        const flags = XN.state.flags();
        const key = keyOf(bm);
        let rec = opts.archive || (bm.archived ? { date: bm.archivedAt || bm.saved, sha256: fingerprint(bm) } : null);
        const root = h("div.reader-wrap");

        function removedList() {
            const parts = breakdown(bm);
            const total = REMOVED.reduce(function (a, k) { return a + parts[k]; }, 0);
            return h("div.reader-removed", h("div.reader-removed-head", XN.icon("shield"), h("b", XN.t("reader.removed")), h("span.muted", XN.t("reader.total", { n: total }))),
                h("ul.reader-removed-list", REMOVED.map(function (k) {
                    return h("li", { title: XN.t("reader.removed." + k) }, XN.icon(REMOVED_ICON[k]), h("span", XN.t("reader.removed." + k)), h("b.num", String(parts[k])));
                })));
        }
        function archiveBox() {
            if (rec) {
                return h("div.reader-archived", XN.icon("archive"), h("span", XN.t("reader.archived_on", { date: XN.i18n.date(rec.date) })),
                    h("span.muted", XN.t("reader.fingerprint")), h("code", { title: rec.sha256 }, "sha256:" + rec.sha256));
            }
            return null;
        }
        function proxyBox() {
            const note = h("div.reader-proxy-note.muted.xs");
            const host = h("input", { type: "text", class: "reader-socks", placeholder: "192.0.2.10:9050", value: proxy.addr, "aria-label": XN.t("reader.socks_host"), spellcheck: "false", autocomplete: "off" });
            const bad = h("span.reader-proxy-bad.xs", { role: "alert" });
            function sync() {
                host.style.display = proxy.mode === "socks" ? "" : "none";
                const ok = proxy.mode !== "socks" || validAddr(proxy.addr);
                bad.textContent = ok || !proxy.addr ? "" : XN.t("reader.proxy_bad");
                note.textContent = XN.t("reader.proxy_note." + proxy.mode, { addr: proxy.addr || "host:port" });
            }
            const pick = h("select", { "aria-label": XN.t("reader.proxy"), onchange: function (ev) { proxy.mode = ev.target.value; sync(); } },
                ["none", "tor", "socks"].map(function (m) { return h("option", { value: m, selected: proxy.mode === m }, XN.t("reader.proxy." + m)); }));
            host.addEventListener("input", function () { proxy.addr = host.value; sync(); });
            sync();
            return h("div.reader-proxy", XN.icon("globe"), h("span", XN.t("reader.proxy")), pick, host, bad, note);
        }
        function frameBox() {
            const frame = h("iframe.reader-frame", { sandbox: "", srcdoc: srcdocOf(bm), title: XN.t("reader.frame_title", { title: bm.title }), referrerpolicy: "no-referrer" });
            let seen = document.documentElement.getAttribute("data-theme");
            util.whileConnected(frame, function () {
                const now = document.documentElement.getAttribute("data-theme");
                if (now !== seen) { seen = now; frame.srcdoc = srcdocOf(bm); }
            });
            return frame;
        }
        function archive() {
            rec = { date: util.today(), sha256: fingerprint(bm) };
            if (opts.onArchive) { opts.onArchive(rec); }
            draw();
        }
        function gate() {
            return h("div.callout.warn.reader-gate", XN.icon("fingerprint"), " ", h("b", XN.t("reader.gate_title")), h("p", XN.t("reader.sensitive_off")),
                h("button.btn", { type: "button", onclick: function () { allowed[key] = true; draw(); } }, XN.icon("eye"), XN.t("reader.load_anyway")));
        }
        function draw() {
            XN.clear(root);
            const bar = h("div.reader-bar", XN.icon("shield"), h("span", XN.t("reader.cleaned", { n: bm.blocked || 0 })),
                h("span.grow"), h("code", bm.site || ""),
                opts.onArchive && !rec ? h("button.btn.sm", { type: "button", onclick: archive }, XN.icon("archive"), XN.t("reader.archive")) : null);
            const previewOff = flags.sensitive && !rec && !opts.preview && !allowed[key];
            root.appendChild(h("div.reader", bar, proxyBox(), removedList(), archiveBox(),
                previewOff ? gate() : h("div.reader-view", h("div.reader-frame-note.muted.xs", XN.icon("lock"), " ", XN.t("reader.frame")), frameBox())));
        }
        draw();
        return root;
    };
})();
