/* xnote POC - styles page: the demo document every TTY style draws (text, lists, quotes, callouts, key / value, badges, table, tree,
   code with copy, diff, progress, pictures, an animation, a rotating 3D wireframe, charts) and the build that turns a style +
   a theme into a grid, a canvas and its live regions. Fake data only (example.org, 198.51.100.0/24, 555-01xx). */
(function () {
    "use strict";

    const XN = window.XN;
    const T = XN.tty;
    const A = T.art;
    const t = function (k, p) { return XN.t(k, p); };

    const JS_CODE = [
        "// look a handle up in the offline index",
        "async function lookup(handle, opts = {}) {",
        "    const url = `https://api.example.org/v1/people/${handle}`;",
        "    const res = await fetch(url, { timeout: 5000 });",
        "    if (!res.ok) { throw new Error(\"lookup failed\"); }",
        "    return res.json();",
        "}",
    ].join("\n");
    const SH_CODE = [
        "$ xnote vault list --level restricted",
        "$ xnote export --format csv > entries.csv",
        "# the passphrase is asked on the terminal, never stored",
    ].join("\n");
    const DIFF_CODE = [
        "@@ -12,4 +12,5 @@ Contacts",
        " Alex Example, 555-0142",
        "-alex@old.example",
        "+alex@example.org",
        "+Tags: client, lyon",
        " Notes: met at the 2026 fair",
    ].join("\n");

    function wipe(g, reg) { g.clear(reg.x, reg.y, reg.w, reg.h); if (reg.bg) { g.fill(reg.x, reg.y, reg.w, reg.h, reg.bg); } }
    function at(fg, bg, fl) { return { fg: fg, bg: bg, fl: fl || 0 }; }

    /* the document: every style gets the same blocks in the same order */
    T.compose = function (doc) {
        const st = doc.st, p = doc.pal, g = doc.g;
        const W = doc.cols - 4;
        const head = function (level, text) { doc.gap(1); st.h(doc, level, text); };
        const mediaRow = function (list) {
            let x = 2, hmax = 0;
            const y = doc.y;
            list.forEach(function (o) { o.x = x; o.y = y; o.keep = true; const h = st.media(doc, o); x += o.w + 4; hmax = Math.max(hmax, h); });
            doc.y = y + hmax;
        };

        st.title(doc, "xnote", t("tty.sub", { cols: doc.cols }));

        /* ----- text ----- */
        head(2, t("tty.h.text"));
        st.p(doc, t("tty.p1"));
        head(3, t("tty.h.lists"));
        st.bullets(doc, [t("tty.b1"), { t: t("tty.b2"), kids: [t("tty.b2a"), t("tty.b2b")] }, t("tty.b3")]);
        doc.gap(1);
        st.quote(doc, t("tty.q1"), t("tty.q1who"));
        head(3, t("tty.h.callouts"));
        st.callout(doc, "info", t("tty.c.info"), t("tty.c.info.t"));
        st.callout(doc, "ok", t("tty.c.ok"), t("tty.c.ok.t"));
        st.callout(doc, "warn", t("tty.c.warn"), t("tty.c.warn.t"));
        st.callout(doc, "danger", t("tty.c.danger"), t("tty.c.danger.t"));

        /* ----- data ----- */
        head(2, t("tty.h.data"));
        st.kv(doc, t("tty.kv.title"), [
            [t("tty.kv.name"), "Alex Example"], [t("tty.kv.mail"), "alex@example.org"], [t("tty.kv.phone"), "+1 555-0142"],
            [t("tty.kv.host"), "198.51.100.23"], [t("tty.kv.level"), "restricted", "warn"], [t("tty.kv.status"), t("tty.kv.verified"), "ok"],
        ]);
        doc.gap(1);
        st.badges(doc, [{ t: "open", tone: "ok" }, { t: "restricted", tone: "warn" }, { t: "custom", tone: "accent" }, { t: "locked", tone: "danger" }, { t: "3 findings", tone: "info" }, { t: "sensitive", tone: "muted" }]);
        doc.gap(1);
        st.table(doc, [{ h: t("tty.col.source"), grow: true }, { h: t("tty.col.type") }, { h: t("tty.col.value") }, { h: "%", align: "right" }], [
            ["directory.example", "email", "alex@example.org", "92"], ["social.example", "handle", "@alex_e", "81"], ["registry.example", "domain", "example.org", "77"],
            ["isp.example", "ip", "198.51.100.23", "64"], ["pages.example", "phone", "+1 555-0142", "41"],
        ], 1);
        doc.gap(1);
        st.tree(doc, [{ n: "demo.xnote", d: true, kids: [
            { n: "notebook", d: true, kids: [{ n: "pages.db", s: "184 KB" }, { n: "journal.db", s: "96 KB" }] },
            { n: "profiler", d: true, kids: [{ n: "entities.db", s: "212 KB" }, { n: "findings.log", s: "31 KB" }] },
            { n: "vault.xv", s: "48 KB" }, { n: "base.toml", s: "1 KB" }] }]);

        /* ----- code ----- */
        head(2, t("tty.h.code"));
        st.code(doc, "js", JS_CODE, "lookup.js");
        doc.gap(1);
        st.code(doc, "shell", SH_CODE, "", "bash");
        doc.gap(1);
        st.code(doc, "diff", DIFF_CODE, "contacts.md");

        /* ----- progress ----- */
        head(2, t("tty.h.progress"));
        const bars = [["Index", 1, "ok"], ["Import", 0.64, "accent"], ["Audit", 0.31, "warn"], ["Sync", 0, "accent", true], ["Export", 0.12, "danger"]];
        bars.forEach(function (b) {
            const y = doc.y, x = 2 + st.progressLabel(doc, b[0], y);
            if (b[3]) { doc.live(x, y, 70, 1, function (gg, sec) { gg.clear(x, y, 70, 1); st.progressBar(gg, p, x, y, 56, 0.5 + 0.5 * Math.sin(sec * 1.2 - 1.5), b[2], doc); }, 15); } else { st.progressBar(g, p, x, y, 56, b[1], b[2], doc); }
            doc.y += 1;
        });

        /* ----- images ----- */
        head(2, t("tty.h.images"));
        mediaRow([
            { title: t("tty.m.logo"), w: 40, h: 12, fps: 0, caption: "40×24 px · 256", draw: function (gg, sec, fr, reg) { A.halfBlocks(gg, reg.x, reg.y, 40, 12, A.logo); } },
            { title: t("tty.m.scene"), w: 48, h: 12, fps: 0, caption: "48×24 px · xterm-256", draw: function (gg, sec, fr, reg) { A.halfBlocks(gg, reg.x, reg.y, 48, 12, A.scene); } },
        ]);

        /* ----- animation ----- */
        head(2, t("tty.h.anim"));
        const FRAMES = 24;
        mediaRow([
            { title: t("tty.m.gif"), w: 36, h: 9, fps: 12, caption: t("tty.m.gif.cap", { n: FRAMES }), draw: function (gg, sec, fr, reg) { A.halfBlocks(gg, reg.x, reg.y, 36, 9, A.plasma((fr % FRAMES) * Math.PI * 2 / FRAMES)); } },
            { title: t("tty.m.spin"), w: 54, h: 9, fps: 12, bg: p.alt, draw: function (gg, sec, fr, reg) {
                wipe(gg, reg);
                const dots = ["⣾", "⣽", "⣻", "⢿", "⡿", "⣟", "⣯", "⣷"];
                gg.text(reg.x + 1, reg.y, A.SPINNER[fr % 10], at(p.accent, undefined, T.BOLD));
                gg.text(reg.x + 3, reg.y, t("tty.s.index"), at(p.fg));
                gg.text(reg.x + 1, reg.y + 2, dots[fr % 8], at(p.warn));
                gg.text(reg.x + 3, reg.y + 2, t("tty.s.sync"), at(p.fg));
                gg.text(reg.x + 1, reg.y + 4, ["◐", "◓", "◑", "◒"][fr % 4], at(p.info));
                gg.text(reg.x + 3, reg.y + 4, t("tty.s.audit"), at(p.fg));
                gg.text(reg.x + 1, reg.y + 6, ["▏", "▎", "▍", "▌", "▋", "▊", "▉", "█", "▉", "▊", "▋", "▌", "▍", "▎"][fr % 14], at(p.ok));
                gg.text(reg.x + 3, reg.y + 6, t("tty.s.export"), at(p.fg));
                gg.text(reg.x + 1, reg.y + 8, "frame " + T.pad(String(fr % FRAMES + 1), 2, "right") + "/" + FRAMES + " · 12 fps · loop", at(p.muted));
            } },
        ]);

        /* ----- 3D ----- */
        head(2, t("tty.h.model"));
        const model = function (name, key) {
            return { title: t(key), w: 30, h: 12, fps: 36, bg: undefined, draw: function (gg, sec, fr, reg) {
                const br = new A.Braille(30, 12);
                A.wire(br, name, sec, p.accent, p.dim);
                br.flush(gg, reg.x, reg.y, p.accent, reg.bg);
            } };
        };
        mediaRow([model("cube", "tty.m.cube"), model("icosahedron", "tty.m.ico"), { title: t("tty.m.state"), w: 26, h: 12, fps: 12, draw: function (gg, sec, fr, reg) {
            wipe(gg, reg);
            const pts = A.project(A.SHAPES.icosahedron, sec * 0.9, sec * 0.55, 30, 12);
            gg.text(reg.x + 1, reg.y, "yaw   " + T.pad((sec * 0.9 % 6.283).toFixed(2), 5, "right") + " rad", at(p.fg));
            gg.text(reg.x + 1, reg.y + 1, "pitch " + T.pad((sec * 0.55 % 6.283).toFixed(2), 5, "right") + " rad", at(p.fg));
            gg.text(reg.x + 1, reg.y + 3, "cube     8 v  12 e", at(p.muted));
            gg.text(reg.x + 1, reg.y + 4, "ico     12 v  30 e", at(p.muted));
            gg.text(reg.x + 1, reg.y + 6, "z-order  near → far", at(p.dim));
            for (let i = 0; i < 4; i += 1) { gg.text(reg.x + 1, reg.y + 8 + i, "v" + i + " " + T.pad(pts[i].x.toFixed(0), 3, "right") + "," + T.pad(pts[i].y.toFixed(0), 3, "right") + " z" + (pts[i].z >= 0 ? "+" : "") + pts[i].z.toFixed(1), at(i % 2 ? p.muted : p.accent)); }
        } }]);

        /* ----- graphs ----- */
        head(2, t("tty.h.graphs"));
        const S1 = A.series("req", 90, 40, 26), S2 = A.series("lat", 90, 24, 12), S3 = A.series("err", 90, 6, 7), S4 = A.series("mem", 90, 62, 8);
        const rows = [[t("tty.g.req"), S1, "req/s", p.accent], [t("tty.g.lat"), S2, "ms", p.warn], [t("tty.g.err"), S3, "%", p.danger], [t("tty.g.mem"), S4, "MB", p.info]];
        mediaRow([{ title: t("tty.m.spark"), w: 92, h: 4, fps: 3, bg: undefined, draw: function (gg, sec, fr, reg) {
            wipe(gg, reg);
            rows.forEach(function (r, i) {
                const win = r[1].slice(fr % 30, fr % 30 + 56);
                gg.text(reg.x + 1, reg.y + i, T.pad(r[0], 14), at(p.muted));
                gg.text(reg.x + 16, reg.y + i, A.spark(win), at(r[3]));
                const last = win[win.length - 1];
                gg.text(reg.x + 74, reg.y + i, T.pad(last.toFixed(0), 4, "right") + " " + r[2], at(p.fg, undefined, T.BOLD));
                gg.text(reg.x + 85, reg.y + i, i % 2 ? "▼" : "▲", at(i % 2 ? p.ok : p.warn));
            });
        } }]);
        doc.gap(1);
        const P50 = A.series("p50", 80, 42, 14), P95 = P50.map(function (v, i) { return v * 1.9 + (i % 5) * 2; });
        mediaRow([
            { title: t("tty.m.line"), w: 60, h: 13, fps: 10, draw: function (gg, sec, fr, reg) {
                wipe(gg, reg);
                const br = new A.Braille(53, 12);
                A.lineChart(br, [P50, P95], [p.accent, p.warn], 0, 160, fr);
                [160, 120, 80, 40, 0].forEach(function (v, i) { gg.text(reg.x, reg.y + Math.round(i * 11 / 4), T.pad(String(v), 4, "right") + " ┤", at(p.dim)); });
                br.flush(gg, reg.x + 7, reg.y, p.accent, reg.bg);
                gg.text(reg.x + 7, reg.y + 12, "t-60s", at(p.dim));
                gg.text(reg.x + 47, reg.y + 12, "now", at(p.dim));
                gg.text(reg.x + 20, reg.y + 12, "● p50", at(p.accent));
                gg.text(reg.x + 30, reg.y + 12, "● p95", at(p.warn));
            } },
            { title: t("tty.m.hist"), w: 28, h: 13, fps: 6, draw: function (gg, sec, fr, reg) {
                wipe(gg, reg);
                const labels = ["<10 ms", "10-20", "20-50", "50-100", "100-200", "200-500", ">500"], vals = [38, 64, 41, 22, 12, 5, 2];
                const tones = [p.ok, p.ok, p.ok, p.warn, p.warn, p.danger, p.danger];
                vals.forEach(function (v, i) {
                    const y = reg.y + 1 + i * 2, f = Math.min(1, (v * (1 + 0.06 * Math.sin(sec * 2 + i))) / 70);
                    const bar = A.hbar(f, 14);
                    gg.text(reg.x + 1, y, T.pad(labels[i], 8), at(p.muted));
                    gg.text(reg.x + 9, y, "█".repeat(bar.full) + bar.part, at(tones[i]));
                    gg.text(reg.x + 24, y, T.pad(String(v), 3, "right"), at(p.fg));
                });
            } },
        ]);
        doc.gap(1);
        mediaRow([
            { title: t("tty.m.bars"), w: 44, h: 8, fps: 5, draw: function (gg, sec, fr, reg) {
                wipe(gg, reg);
                for (let c = 0; c < 22; c += 1) {
                    const v = 0.5 + 0.38 * Math.sin(c * 0.5 + sec * 1.4) + 0.1 * Math.sin(c * 1.9);
                    const total = Math.round(Math.max(0.04, Math.min(1, v)) * reg.h * 8);
                    for (let r = 0; r < reg.h; r += 1) {
                        const e = Math.max(0, Math.min(8, total - (reg.h - 1 - r) * 8));
                        const col = T.mix(p.accent, p.warn, Math.max(0, Math.min(1, (v - 0.55) * 2.2)));
                        const ch = A.vcell(e);
                        gg.put(reg.x + c * 2, reg.y + r, ch, at(col)); gg.put(reg.x + c * 2 + 1, reg.y + r, ch, at(col));
                    }
                }
            } },
            { title: t("tty.m.heat"), w: 46, h: 8, fps: 0, draw: function (gg, sec, fr, reg) {
                wipe(gg, reg);
                const rnd = XN.util.rng("heat");
                ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"].forEach(function (d, r) {
                    gg.text(reg.x, reg.y + r, d, at(p.dim));
                    for (let c = 0; c < 14; c += 1) {
                        const lv = Math.floor(Math.pow(rnd(), 1.4) * 5 * (r > 4 ? 0.6 : 1));
                        const ch = [" ", "░", "▒", "▓", "█"][Math.min(4, lv)], col = T.mix(p.dim, p.accent, lv / 4);
                        gg.text(reg.x + 4 + c * 3, reg.y + r, ch + ch + " ", at(col));
                    }
                });
                gg.text(reg.x, reg.y + 7, t("tty.g.less") + " ░▒▓█ " + t("tty.g.more"), at(p.muted));
            } },
        ]);

        doc.gap(1);
        st.footer(doc, t("tty.footer"));
        void W;
    };

    /* build the grid of a style in a theme: {doc, grid} (the grid is cut to the rows really used) */
    T.build = function (styleId, theme) {
        const st = T.styles[styleId];
        const pal = T.palette(theme, styleId);
        const doc = new T.Doc(T.COLS, 420, pal, st);
        T.compose(doc);
        const rows = Math.max(doc.y, doc.g.used + 1) + 1;
        return { doc: doc, grid: doc.g.crop(rows), pal: pal, style: st };
    };

    /* build and mount: a canvas in `host` showing the style; returns the Screen */
    T.render = function (host, styleId, theme) {
        const b = T.build(styleId, theme);
        const canvas = document.createElement("canvas");
        canvas.className = "tty-canvas";
        canvas.setAttribute("role", "img");
        canvas.setAttribute("aria-label", t("tty.alt", { name: t("tty.style." + styleId) }));
        host.appendChild(canvas);
        const screen = T.mount(canvas, b.grid, b.pal, { glow: !!b.style.glow });
        screen.links = b.doc.links;
        b.doc.regions.forEach(function (reg) { screen.addLive(reg); });
        if (!T.motion.on) { screen.drawAll(); }
        return screen;
    };
})();
