/* xnote POC - viewers for every mode: image, gif, video, audio, pdf, 3d, link (reader).
   Everything is a simulated placeholder drawn from a seed: no real media file exists in the POC.
   media = {id, type: image|gif|video|audio|pdf|3d, title, ext, size, seed, duration?, pages?, shape?, caption?, tags?}
   XN.viewers.frame(media) -> full viewer frame;  XN.viewers.thumb(media) -> small static preview;
   XN.viewers.reader(bookmark) -> cleaned reader view of a link. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const s = XN.s;
    const util = XN.util;
    const viewers = (XN.viewers = {});

    const TYPE_ICON = { image: "image", gif: "gif", video: "video", audio: "audio", pdf: "pdf", "3d": "cube" };
    viewers.icon = function (type) { return TYPE_ICON[type] || "media"; };
    viewers.types = ["image", "gif", "video", "audio", "pdf", "3d"];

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
        const box = h("div.thumb");
        if (media.type === "pdf") {
            const sheet = h("div.vw-sheet", { style: { width: "46%", padding: "8% 6%" } }, h("i.h"), h("i"), h("i"), h("i"), h("i"));
            box.appendChild(sheet);
        } else if (media.type === "audio") {
            box.appendChild(waveNode(media, 0, 18));
        } else if (media.type === "3d") {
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

    /* simulated playback clock: returns controller {playing, pos, toggle(), seek(x)} calling onTick(pos) */
    function clock(host, total, onTick) {
        const c = { playing: false, pos: 0, speed: 1 };
        let last = 0;
        util.whileConnected(host, function (now) {
            if (c.playing) {
                c.pos += ((now - (last || now)) / 1000) * c.speed;
                if (c.pos >= total) { c.pos = total; c.playing = false; }
                onTick(c.pos, c.playing);
            }
            last = now;
        });
        c.toggle = function () { if (c.pos >= total) { c.pos = 0; } c.playing = !c.playing; onTick(c.pos, c.playing); };
        c.seek = function (p) { c.pos = p; onTick(c.pos, c.playing); };
        return c;
    }

    function transport(media, host, stage, extra) {
        const total = media.duration || 60;
        const range = h("input", { type: "range", min: 0, max: total, step: 0.1, value: 0, "aria-label": XN.t("viewer.seek") });
        const time = h("span.num", "0:00 / " + util.fmtTime(total));
        const btn = h("button.icon-btn", { type: "button", "aria-label": XN.t("viewer.play") }, XN.icon("play"));
        const big = stage ? playButton(function () { c.toggle(); }) : null;
        const c = clock(host, total, function (pos, playing) {
            range.value = pos;
            time.textContent = util.fmtTime(pos) + " / " + util.fmtTime(total);
            btn.replaceChildren(XN.icon(playing ? "pause" : "play"));
            if (big) { big.style.display = playing ? "none" : ""; }
            if (extra) { extra(pos / total, playing); }
        });
        btn.addEventListener("click", c.toggle);
        range.addEventListener("input", function () { c.seek(Number(range.value)); });
        const speed = h("select", { "aria-label": XN.t("viewer.speed"), onchange: function (ev) { c.speed = Number(ev.target.value); } },
            [0.5, 1, 1.5, 2].map(function (v) { return h("option", { value: v, selected: v === 1 }, v + "x"); }));
        const bar = h("div.vw-bar", btn, range, time, speed, h("span", XN.icon("volume")));
        return { bar: bar, big: big };
    }

    function viewVideo(media) {
        const stage = h("div.vw-stage", art(media, false), h("span.vw-badge", media.ext ? media.ext.toUpperCase() : "VIDEO"));
        const host = h("div.vw", stage);
        const t = transport(media, host, true);
        stage.appendChild(t.big);
        host.appendChild(t.bar);
        return host;
    }
    function viewGif(media) {
        const stage = h("div.vw-stage.vw-gif", art(media, true), h("span.vw-badge", "GIF"));
        const btn = h("button.btn.sm", { type: "button", onclick: function () { stage.classList.toggle("paused"); } }, XN.icon("pause"), XN.t("viewer.pause"));
        return h("div.vw", stage, h("div.vw-bar", btn, h("span", XN.t("viewer.loop_note"))));
    }
    function viewImage(media) {
        let zoom = 1;
        const picture = art(media, false);
        const stage = h("div.vw-stage", picture, h("span.vw-badge", media.ext ? media.ext.toUpperCase() : "IMG"));
        function apply() { picture.style.transform = "scale(" + zoom + ")"; picture.style.transition = "transform .15s"; }
        const bar = h("div.vw-bar",
            h("button.icon-btn", { type: "button", "aria-label": XN.t("viewer.zoom_out"), onclick: function () { zoom = Math.max(1, zoom - 0.25); apply(); } }, XN.icon("zoomout")),
            h("button.icon-btn", { type: "button", "aria-label": XN.t("viewer.zoom_in"), onclick: function () { zoom = Math.min(3, zoom + 0.25); apply(); } }, XN.icon("zoomin")),
            h("button.btn.sm", { type: "button", onclick: function () { zoom = 1; apply(); } }, XN.t("viewer.fit")),
            h("span", media.dims || "1920 x 1080"));
        return h("div.vw", stage, bar);
    }
    function viewAudio(media) {
        const stage = h("div.vw-stage", { style: { aspectRatio: "16 / 6" } });
        const host = h("div.vw", stage);
        let wave = waveNode(media, 0, 72);
        stage.appendChild(wave);
        const t = transport(media, host, false, function (frac) {
            const bars = wave.children;
            for (let i = 0; i < bars.length; i += 1) { bars[i].classList.toggle("done", i / bars.length < frac); }
        });
        host.appendChild(t.bar);
        return host;
    }
    function viewPdf(media) {
        const pages = media.pages || 8;
        let page = 1;
        let zoom = 1;
        const rnd = util.rng(media.seed || media.id);
        const stage = h("div.vw-stage.tall");
        const label = h("span.num");
        function draw() {
            XN.clear(stage);
            const sheet = h("div.vw-sheet", { style: { transform: "scale(" + zoom + ")" } }, h("i.h"));
            const r = util.rng((media.seed || media.id) + page);
            for (let i = 0; i < 22; i += 1) { sheet.appendChild(h("i", { style: { width: (55 + r() * 45) + "%" } })); if (i % 6 === 5) { sheet.appendChild(h("i.h", { style: { width: "30%", marginTop: "6px" } })); } }
            stage.appendChild(sheet);
            label.textContent = XN.t("viewer.page", { n: page, total: pages });
        }
        rnd();
        draw();
        const bar = h("div.vw-bar",
            h("button.icon-btn", { type: "button", "aria-label": XN.t("viewer.prev"), onclick: function () { page = Math.max(1, page - 1); draw(); } }, XN.icon("left")),
            label,
            h("button.icon-btn", { type: "button", "aria-label": XN.t("viewer.next"), onclick: function () { page = Math.min(pages, page + 1); draw(); } }, XN.icon("right")),
            h("button.icon-btn", { type: "button", "aria-label": XN.t("viewer.zoom_out"), onclick: function () { zoom = Math.max(0.6, zoom - 0.2); draw(); } }, XN.icon("zoomout")),
            h("button.icon-btn", { type: "button", "aria-label": XN.t("viewer.zoom_in"), onclick: function () { zoom = Math.min(1.5, zoom + 0.2); draw(); } }, XN.icon("zoomin")));
        return h("div.vw", stage, bar);
    }

    /* ---- 3D: wireframe on a 2D canvas, drag to rotate ---- */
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
        const canvas = h("canvas", { width: 640, height: 360, "aria-label": media.title, role: "img" });
        const stage = h("div.vw-stage", canvas, h("span.vw-badge", (media.ext || "gltf").toUpperCase()));
        const rot = { x: 0.5, y: 0.6, auto: !window.matchMedia("(prefers-reduced-motion: reduce)").matches };
        let drag = null;
        canvas.addEventListener("pointerdown", function (ev) { drag = { x: ev.clientX, y: ev.clientY }; rot.auto = false; canvas.setPointerCapture(ev.pointerId); });
        canvas.addEventListener("pointermove", function (ev) { if (drag) { rot.y += (ev.clientX - drag.x) * 0.01; rot.x += (ev.clientY - drag.y) * 0.01; drag = { x: ev.clientX, y: ev.clientY }; } });
        canvas.addEventListener("pointerup", function () { drag = null; });
        const ctx = canvas.getContext("2d");
        let color = "#888";
        let themeSeen = "";
        util.whileConnected(stage, function () {
            const theme = document.documentElement.getAttribute("data-theme") + document.documentElement.getAttribute("data-style");
            if (theme !== themeSeen) { themeSeen = theme; color = util.cssVar("--accent") || "#888"; }
            if (rot.auto) { rot.y += 0.012; }
            const W = canvas.width;
            const H = canvas.height;
            ctx.clearRect(0, 0, W, H);
            ctx.strokeStyle = color;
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
                return [W / 2 + x1 * f * 105, H / 2 + y2 * f * 105];
            });
            ctx.beginPath();
            model.e.forEach(function (e) { ctx.moveTo(pts[e[0]][0], pts[e[0]][1]); ctx.lineTo(pts[e[1]][0], pts[e[1]][1]); });
            ctx.stroke();
        });
        const bar = h("div.vw-bar", h("button.btn.sm", { type: "button", onclick: function () { rot.auto = !rot.auto; } }, XN.icon("refresh"), XN.t("viewer.autorotate")),
            h("span", XN.t("viewer.drag_rotate")), h("span", (media.ext || "gltf").toUpperCase() + " · " + (model.v.length) + " " + XN.t("viewer.vertices")));
        return h("div.vw", stage, bar);
    }

    viewers.frame = function (media) {
        const fn = { video: viewVideo, gif: viewGif, image: viewImage, audio: viewAudio, pdf: viewPdf, "3d": view3d }[media.type] || viewImage;
        return fn(media);
    };

    /* modal showing a media viewer + its caption */
    viewers.open = function (media) {
        XN.ui.modal({
            title: media.title, width: 820,
            body: h("div.stack-l", viewers.frame(media),
                h("div.cluster.small.muted", XN.ui.badge(XN.t("media.type." + media.type)), media.ext ? h("span", "." + media.ext) : null, media.size ? h("span", util.fmtSize(media.size)) : null, media.caption ? h("span", media.caption) : null),
                media.tags && media.tags.length ? h("div.cluster", media.tags.map(function (t) { return XN.ui.chip("#" + t); })) : null),
        });
    };

    /* ---- Link reader: the cleaned view xnote would build (fetched page, scripts / trackers stripped) ---- */
    viewers.reader = function (bm, opts) {
        opts = opts || {};
        const sensitive = XN.state.flags().sensitive;
        const bar = h("div.reader-bar", XN.icon("shield"), h("span", XN.t("reader.cleaned", { n: bm.blocked || 0 })),
            h("span.grow"), h("code", bm.site || ""), opts.onArchive ? h("button.btn.sm", { type: "button", onclick: opts.onArchive }, XN.icon("archive"), XN.t("reader.archive")) : null);
        const body = h("div.reader-body", h("h2", bm.title), h("p.muted", { style: { fontFamily: "var(--font)", fontSize: "var(--fs-s)" } }, bm.site + " · " + XN.i18n.date(bm.saved)),
            (bm.reader || []).map(function (p) { return h("p", p); }));
        const frame = h("div.reader", bar, body);
        if (sensitive) {
            return h("div.stack", h("div.callout.warn", XN.t("reader.sensitive_off")), frame);
        }
        return frame;
    };
})();
