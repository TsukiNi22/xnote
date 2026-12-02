/* xnote POC - application screens: the blocks of the rich --tty preview. A screen of 14-tty-model.js is a list of DATA blocks
   ({k: "stats" | "table" | "kv" | "callout" | "bar" | "image" | "model" | "chart" ...}); this file draws them on the cell grid of the
   engine (styles/tty-*.js) in the ROUNDED style: boxes with rounded corners and the label in the border, tinted callouts, tables, bars,
   sparklines, pictures made of half blocks, animations, 3D wire models, key chips. DOM-free (it only fills a grid), so the tests can
   build every screen. Text is never parsed as mark-up (data holds "//" in URLs). */
(function () {
    "use strict";

    const XN = window.XN;
    const T = XN.tty;
    const A = T.art;
    const R = T.styles.rounded;
    const t = function (k, p) { return XN.t(k, p); };
    const BOLD = T.BOLD;
    const ITALIC = T.ITALIC;
    const ROUND = ["╭", "╮", "╰", "╯", "─", "│"];
    const ICON = { info: "ℹ", ok: "✓", warn: "⚠", danger: "✗", accent: "ℹ", muted: "ℹ" };

    const blocks = (XN.app.ttyBlocks = {});
    const draw = (blocks.draw = {});

    function at(fg, bg, fl) { return { fg: fg, bg: bg, fl: fl || 0 }; }
    function box(doc, x, y, w, h, attr, label, labelAttr) {
        const g = doc.g;
        g.put(x, y, ROUND[0], attr); g.put(x + w - 1, y, ROUND[1], attr); g.put(x, y + h - 1, ROUND[2], attr); g.put(x + w - 1, y + h - 1, ROUND[3], attr);
        for (let i = 1; i < w - 1; i += 1) { g.put(x + i, y, ROUND[4], attr); g.put(x + i, y + h - 1, ROUND[4], attr); }
        for (let j = 1; j < h - 1; j += 1) { g.put(x, y + j, ROUND[5], attr); g.put(x + w - 1, y + j, ROUND[5], attr); }
        if (label) { g.text(x + 2, y, " " + T.cut(label, w - 6) + " ", labelAttr || at(doc.pal.accent, undefined, BOLD)); }
    }
    /* plain wrapped text (no mark-up): returns the number of lines written, moves the cursor when `move` */
    function plainLines(text, width) { return T.wrap(String(text), width); }
    function plain(doc, x, width, text, attr, move) {
        const chars = Array.from(String(text));
        const lines = plainLines(text, width);
        lines.forEach(function (r, k) { for (let i = r[0]; i < r[1]; i += 1) { doc.g.put(x + i - r[0], doc.y + k, chars[i], attr); } });
        if (move !== false) { doc.y += lines.length; }
        return lines.length;
    }
    function wipe(g, reg) { g.clear(reg.x, reg.y, reg.w, reg.h); if (reg.bg) { g.fill(reg.x, reg.y, reg.w, reg.h, reg.bg); } }
    function sampleImage(fn, nw, nh, w, h) { return function (c, r) { return fn(Math.min(nw - 1, Math.floor(c * nw / w)), Math.min(nh - 1, Math.floor(r * nh / (h * 2)))); }; }

    /* a deterministic fake portrait (16 x 16 px: background, shoulders, neck, head, hair, eyes, mouth) from a name: skin, hair, shirt and background vary */
    const SKINS = [[246, 214, 186], [226, 177, 140], [190, 134, 96], [141, 95, 66], [96, 64, 46]];
    const HAIRS = [[40, 30, 26], [92, 60, 36], [170, 120, 60], [210, 200, 190], [150, 50, 40], [30, 30, 40]];
    function hsl(h, s2, l) {
        const k = function (n) { return (n + h / 30) % 12; };
        const a = s2 * Math.min(l, 1 - l);
        const f = function (n) { return l - a * Math.max(-1, Math.min(k(n) - 3, Math.min(9 - k(n), 1))); };
        return [Math.round(f(0) * 255), Math.round(f(8) * 255), Math.round(f(4) * 255)];
    }
    blocks.avatar = function (seed) {
        const rnd = XN.util.rng(String(seed));
        const skin = SKINS[Math.floor(rnd() * SKINS.length)], hair = HAIRS[Math.floor(rnd() * HAIRS.length)];
        const shirt = hsl(Math.floor(rnd() * 360), 0.5, 0.42), bg = hsl(Math.floor(rnd() * 360), 0.35, 0.3);
        const long = rnd() > 0.5;
        const dark = function (c, k) { return [Math.round(c[0] * k), Math.round(c[1] * k), Math.round(c[2] * k)]; };
        return function (px, py) {
            const x = px + 0.5, y = py + 0.5;
            const hx = (x - 8) / 3.5, hy = (y - 6.4) / 4.4;
            const head = hx * hx + hy * hy <= 1;
            if (head) {
                if ((Math.abs(x - 6.6) < 0.7 || Math.abs(x - 9.4) < 0.7) && Math.abs(y - 6.6) < 0.7) { return [28, 24, 30]; }
                if (Math.abs(x - 8) < 1.2 && Math.abs(y - 9.0) < 0.5) { return dark(skin, 0.62); }
                if (y < 4.4 || (long && Math.abs(x - 8) > 2.7 && y < 9.5)) { return hair; }
                return skin;
            }
            if (long && Math.abs(x - 8) < 4.6 && y > 3 && y < 13 && Math.abs(x - 8) >= 3.3) { return hair; }
            if (Math.abs(x - 8) < 1.3 && y > 9.6 && y < 12.4) { return dark(skin, 0.82); }
            const sx = (x - 8) / 7.6, sy = (y - 17.4) / 6.4;
            if (sx * sx + sy * sy <= 1) { return Math.abs(x - 8) < 1.6 && y < 12.6 ? dark(skin, 0.82) : shirt; }
            return dark(bg, 1 - y / 40);
        };
    };

    /* ---------- text blocks ---------- */
    draw.title = function (doc, b) { R.title(doc, T.cut(b.text, doc.cols - 8), T.cut(b.sub || "", doc.cols - 8)); };
    draw.h = function (doc, b) { doc.gap(b.gap === undefined ? 1 : b.gap); R.h(doc, b.level || 2, b.text); };
    draw.p = function (doc, b) { plain(doc, 2, doc.cols - 4, b.text, at(b.tone ? doc.tone(b.tone).fg : doc.pal.fg, undefined, b.bold ? BOLD : 0)); };
    draw.gap = function (doc, b) { doc.gap(b.n === undefined ? 1 : b.n); };
    draw.bullets = function (doc, b) {
        b.items.forEach(function (it) {
            doc.g.text(2, doc.y, "•", at(doc.pal.accent));
            plain(doc, 4, doc.cols - 6, it, at(doc.pal.fg));
        });
    };
    draw.checks = function (doc, b) {
        b.items.forEach(function (it) {
            doc.g.text(2, doc.y, it.on ? "✓" : "○", at(it.on ? doc.pal.ok : doc.pal.muted, undefined, BOLD));
            plain(doc, 4, doc.cols - 6, it.text, at(it.on ? doc.pal.fg : doc.pal.muted));
        });
    };
    draw.callout = function (doc, b) {
        const tone = doc.tone(b.kind || "info"), W = doc.cols - 4, y = doc.y;
        const lines = [].concat(b.text || []);
        let n = 0;
        lines.forEach(function (l) { n += plainLines(l, W - 4).length; });
        box(doc, 2, y, W, n + 2, at(tone.fg), (ICON[b.kind || "info"] || "ℹ") + " " + (b.title || t("tty.note")), at(tone.fg, undefined, BOLD));
        doc.y = y + 1;
        lines.forEach(function (l) { plain(doc, 4, W - 4, l, at(doc.pal.fg)); });
        doc.y = y + n + 2;
    };
    draw.kv = function (doc, b) {
        const p = doc.pal, W = doc.cols - 4, y = doc.y;
        const kw = b.rows.reduce(function (m, r) { return Math.max(m, T.len(r[0])); }, 0);
        box(doc, 2, y, W, b.rows.length + 2, at(p.dim), b.title);
        b.rows.forEach(function (r, i) {
            doc.g.text(4, y + 1 + i, T.pad(r[0], kw, "right"), at(p.muted));
            doc.g.text(4 + kw, y + 1 + i, " : ", at(p.dim));
            doc.g.text(4 + kw + 3, y + 1 + i, T.cut(String(r[1]), W - kw - 9), at(r[2] ? doc.tone(r[2]).fg : p.fg, undefined, r[2] ? BOLD : 0));
        });
        doc.y = y + b.rows.length + 2;
    };
    draw.badges = function (doc, b) { R.badges(doc, b.items); };
    draw.tree = function (doc, b) { R.tree(doc, b.nodes); };
    draw.code = function (doc, b) { R.code(doc, b.lang || "text", b.text, b.name || "", b.tag || ""); };

    /* the width of the columns of a table: natural, then the widest shrunk until it fits */
    function widths(cols, rows, avail) {
        const w = cols.map(function (c, k) { return Math.max(T.len(c.h), rows.reduce(function (m, r) { return Math.max(m, T.len(String(r[k] === undefined || r[k] === null ? "" : r[k]))); }, 0)); });
        let total = w.reduce(function (s, v) { return s + v; }, 0);
        while (total > avail) { let k = 0; w.forEach(function (v, i) { if (v > w[k]) { k = i; } }); w[k] -= 1; total -= 1; }
        let k = cols.length - 1;
        cols.forEach(function (c, i) { if (c.grow) { k = i; } });
        w[k] += Math.max(0, avail - total);
        return w;
    }
    draw.table = function (doc, b) {
        const p = doc.pal, W = doc.cols - 4, y = doc.y, cols = b.cols, rows = b.rows;
        const w = widths(cols, rows, W - (3 * cols.length + 1));
        const rule = function (l, m, r) { return l + w.map(function (v) { return "─".repeat(v + 2); }).join(m) + r; };
        const row = function (yy, cells, attrOf) {
            doc.g.text(2, yy, "│", at(p.dim));
            let x = 3;
            cells.forEach(function (c, k) { doc.g.text(x, yy, " " + T.pad(T.cut(String(c === undefined || c === null ? "" : c), w[k]), w[k], cols[k].align) + " ", attrOf(k)); x += w[k] + 2; doc.g.put(x, yy, "│", at(p.dim)); x += 1; });
        };
        doc.g.text(2, y, rule("╭", "┬", "╮"), at(p.dim));
        if (b.title) { doc.g.text(4, y, " " + T.cut(b.title, W - 8) + " ", at(p.accent, undefined, BOLD)); }
        row(y + 1, cols.map(function (c) { return c.h; }), function () { return at(p.accent, undefined, BOLD); });
        doc.g.text(2, y + 2, rule("├", "┼", "┤"), at(p.dim));
        rows.forEach(function (r, i) {
            const on = i === b.sel;
            if (on) { doc.g.fill(3, y + 3 + i, W - 2, 1, p.accentSoft); }
            row(y + 3 + i, r, function (k) { const tone = cols[k].tone && cols[k].tone(r[k], r); return at(on ? p.accent : (tone ? doc.tone(tone).fg : p.fg), on ? p.accentSoft : undefined, on || tone ? BOLD : 0); });
        });
        doc.g.text(2, y + 3 + rows.length, rule("╰", "┴", "╯"), at(p.dim));
        doc.y = y + rows.length + 4;
    };

    /* a row of stat boxes: {k: "stats", items: [{label, value, sub, tone}]} */
    draw.stats = function (doc, b) {
        const p = doc.pal, n = b.items.length, W = doc.cols - 4, gap = 1;
        const w = Math.floor((W - gap * (n - 1)) / n), y = doc.y, hh = b.items.some(function (it) { return it.sub; }) ? 4 : 3;
        b.items.forEach(function (it, i) {
            const x = 2 + i * (w + gap);
            const tone = it.tone ? doc.tone(it.tone).fg : p.accent;
            box(doc, x, y, w, hh, at(p.dim), it.label, at(p.muted, undefined, BOLD));
            const v = String(it.value);
            doc.g.text(x + 2, y + 1, T.cut(v, w - 4), at(tone, undefined, BOLD));
            if (it.sub) { doc.g.text(x + 2, y + 2, T.cut(it.sub, w - 4), at(p.muted)); }
        });
        doc.y = y + hh;
    };

    /* ---------- bars ---------- */
    /* {k: "bar", label, frac, kind, text, live: "wave" | {total, unit}} - a progress bar; live bars are redrawn by the animation loop */
    draw.bar = function (doc, b) {
        const p = doc.pal, y = doc.y, x0 = 2, lw = b.labelW || 20;
        doc.g.text(x0, y, T.cut(b.label, lw - 1), at(p.muted));
        const x = x0 + lw, w = Math.max(10, doc.cols - 4 - lw - 12);
        const kind = b.kind || "accent";
        if (b.live) {
            const total = b.live.total || 30;
            doc.live(x, y, doc.cols - x - 2, 1, function (g, sec) {
                g.clear(x, y, doc.cols - x - 2, 1);
                const frac = b.live === "wave" ? 0.5 + 0.5 * Math.sin(sec * 1.2 - 1.5) : Math.max(0, 1 - (sec % total) / total);
                R.progressBar(g, p, x, y, w, frac, kind, doc);
                if (b.live !== "wave") { g.text(x + w + 6, y, Math.max(0, Math.ceil(total - (sec % total))) + " s", at(p.muted)); }
            }, 10);
        } else {
            R.progressBar(doc.g, p, x, y, w, b.frac, kind, doc);
            if (b.text) { doc.g.text(x + w + 6, y, T.cut(b.text, 8), at(p.muted)); }
        }
        doc.y = y + 1;
    };
    /* {k: "hbars", rows: [{label, value, max, tone}]} - static horizontal bars with counts */
    draw.hbars = function (doc, b) {
        const p = doc.pal, W = doc.cols - 4, y = doc.y;
        const lw = Math.min(18, b.rows.reduce(function (m, r) { return Math.max(m, T.len(r.label)); }, 0));
        const max = b.max || b.rows.reduce(function (m, r) { return Math.max(m, r.value); }, 1);
        const bw = Math.min(48, W - lw - 12);
        box(doc, 2, y, W, b.rows.length + 2, at(p.dim), b.title);
        b.rows.forEach(function (r, i) {
            const bar = A.hbar(r.value / max, bw);
            doc.g.text(4, y + 1 + i, T.pad(T.cut(r.label, lw), lw), at(p.muted));
            const fullN = Math.max(r.value > 0 ? 1 : 0, bar.full + (bar.part ? 1 : 0));
            doc.g.text(5 + lw, y + 1 + i, "━".repeat(fullN), at(doc.tone(r.tone || "accent").fg));
            doc.g.text(5 + lw + fullN, y + 1 + i, "─".repeat(Math.max(0, bw - fullN)), at(p.border));
            doc.g.text(6 + lw + bw, y + 1 + i, T.pad(String(r.value), 4, "right"), at(p.fg, undefined, BOLD));
        });
        doc.y = y + b.rows.length + 2;
    };
    function resample(data, n) {
        const out = [];
        for (let i = 0; i < n; i += 1) { const pos = i * (data.length - 1) / (n - 1); const a = Math.floor(pos), b = Math.min(data.length - 1, a + 1); out.push(data[a] + (data[b] - data[a]) * (pos - a)); }
        return out;
    }
    /* {k: "spark", title, rows: [{label, data, unit, tone}]} - sparklines that scroll */
    draw.spark = function (doc, b) {
        const p = doc.pal, W = doc.cols - 4, y = doc.y, n = b.rows.length;
        box(doc, 2, y, W, n + 2, at(p.dim), b.title);
        const sw = Math.max(16, W - 40);
        doc.live(3, y + 1, W - 2, n, function (g, sec, fr, reg) {
            wipe(g, reg);
            b.rows.forEach(function (r, i) {
                const data = r.data.length >= sw ? r.data : resample(r.data, sw);
                const off = fr % Math.max(1, data.length - sw);
                const win = data.slice(off, off + sw);
                g.text(4, reg.y + i, T.pad(T.cut(r.label, 14), 14), at(p.muted));
                g.text(19, reg.y + i, A.spark(win), at(doc.tone(r.tone || "accent").fg));
                const last = win[win.length - 1];
                g.text(20 + sw, reg.y + i, T.pad(Math.round(last) + " " + (r.unit || ""), 9, "right"), at(p.fg, undefined, BOLD));
            });
        }, 3);
        doc.y = y + n + 2;
    };

    /* ---------- media (images, animation, models, charts), placed side by side ---------- */
    function media(title, w, h, fps, drawFn, caption) { return { title: title, w: w, h: h, fps: fps, draw: drawFn, caption: caption }; }
    const MEDIA = {
        image: function (b, w) {
            const h = Math.max(6, Math.round(w / 3.4));
            const src = b.id === "scene" ? { f: A.scene, nw: 48, nh: 24 } : b.id === "avatar" ? { f: blocks.avatar(b.seed || "avatar"), nw: 16, nh: 16 } : { f: A.logo, nw: 40, nh: 24 };
            return media(b.title || t("tty.img." + (b.id || "logo")), w, b.h || h, 0, function (g, sec, fr, reg) { A.halfBlocks(g, reg.x, reg.y, reg.w, reg.h, sampleImage(src.f, src.nw, src.nh, reg.w, reg.h)); }, src.nw + "×" + src.nh + " px · xterm-256");
        },
        anim: function (b, w) {
            const p = b.pal;
            if (b.id === "spin") {
                return media(b.title || t("tty.gif.spin"), w, b.h || 7, 12, function (g, sec, fr, reg) {
                    wipe(g, reg);
                    const rows = [[A.SPINNER[fr % 10], p.accent, t("tty.s.index")], [["⣾", "⣽", "⣻", "⢿", "⡿", "⣟", "⣯", "⣷"][fr % 8], p.warn, t("tty.s.sync")], [["◐", "◓", "◑", "◒"][fr % 4], p.info, t("tty.s.audit")], [["▏", "▎", "▍", "▌", "▋", "▊", "▉", "█", "▉", "▊", "▋", "▌", "▍", "▎"][fr % 14], p.ok, t("tty.s.export")]];
                    rows.forEach(function (r, i) { g.text(reg.x + 1, reg.y + i * 2, r[0], at(r[1], undefined, BOLD)); g.text(reg.x + 3, reg.y + i * 2, r[2], at(p.fg)); });
                });
            }
            const FR = 24;
            return media(b.title || t("tty.gif.plasma"), w, b.h || 9, 12, function (g, sec, fr, reg) {
                const f = A.plasma((fr % FR) * Math.PI * 2 / FR);
                A.halfBlocks(g, reg.x, reg.y, reg.w, reg.h, function (c, r) { return f(Math.floor(c * 36 / reg.w), Math.floor(r * 18 / (reg.h * 2))); });
            }, t("tty.gif.caption", { n: FR }));
        },
        model: function (b, w) {
            const p = b.pal;
            const shape = b.shape === "graph" ? graphShape(b.nodes || 12, b.edges || [], b.seed || "g") : A.SHAPES[b.shape === "ico" ? "icosahedron" : "cube"];
            return media(b.title || t(b.shape === "ico" ? "tty.model.ico" : b.shape === "graph" ? "tty.model.graph" : "tty.model.cube"), w, b.h || 11, 30, function (g, sec, fr, reg) {
                const br = new A.Braille(reg.w, reg.h);
                const pts = A.project(shape, sec * 0.9, sec * 0.55, br.cols, br.rows);
                shape.e.forEach(function (e) { const q = pts[e[0]], r = pts[e[1]]; const k = Math.max(0, Math.min(1, ((q.z + r.z) / 2 + 1.8) / 3.6)); br.line(q.x, q.y, r.x, r.y, T.mix(p.dim, p.accent, k)); });
                if (shape.node) { pts.forEach(function (q) { br.plot(q.x, q.y, p.fg); br.plot(q.x + 1, q.y, p.fg); br.plot(q.x, q.y + 1, p.fg); br.plot(q.x + 1, q.y + 1, p.fg); }); }
                br.flush(g, reg.x, reg.y, p.accent, reg.bg);
            });
        },
        chart: function (b, w) {
            const p = b.pal;
            if (b.id === "line") {
                const P50 = A.series("p50", 80, 42, 14), P95 = P50.map(function (v, i) { return v * 1.9 + (i % 5) * 2; });
                return media(b.title || t("tty.chart.line"), w, 10, 10, function (g, sec, fr, reg) {
                    wipe(g, reg);
                    const br = new A.Braille(reg.w - 7, reg.h - 1);
                    A.lineChart(br, [P50, P95], [p.accent, p.warn], 0, 160, fr);
                    [160, 80, 0].forEach(function (v, i) { g.text(reg.x, reg.y + Math.round(i * (reg.h - 2) / 2), T.pad(String(v), 4, "right") + " ┤", at(p.dim)); });
                    br.flush(g, reg.x + 7, reg.y, p.accent, reg.bg);
                    g.text(reg.x + 7, reg.y + reg.h - 1, "● p50", at(p.accent)); g.text(reg.x + 15, reg.y + reg.h - 1, "● p95", at(p.warn));
                });
            }
            if (b.id === "hist") {
                const labels = ["<10", "10-20", "20-50", "50-100", ">100"], vals = [38, 64, 41, 22, 7], tones = [p.ok, p.ok, p.ok, p.warn, p.danger];
                return media(b.title || t("tty.chart.hist"), w, 10, 6, function (g, sec, fr, reg) {
                    wipe(g, reg);
                    vals.forEach(function (v, i) {
                        const bar = A.hbar(Math.min(1, v * (1 + 0.06 * Math.sin(sec * 2 + i)) / 70), Math.max(6, reg.w - 14));
                        g.text(reg.x + 1, reg.y + 1 + i * 2, T.pad(labels[i], 6), at(p.muted));
                        g.text(reg.x + 8, reg.y + 1 + i * 2, "█".repeat(bar.full) + bar.part, at(tones[i]));
                    });
                });
            }
            if (b.id === "heat") {
                const days = XN.i18n.lang === "fr" ? ["Lun", "Mar", "Mer", "Jeu", "Ven", "Sam", "Dim"] : ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"];
                const weeks = Math.max(6, Math.floor((w - 6) / 2));
                const rnd = XN.util.rng(b.seed || "heat");
                const grid = days.map(function (d, r) { const row = []; for (let c = 0; c < weeks; c += 1) { row.push(Math.min(4, Math.floor(Math.pow(rnd(), 1.4) * 5 * (r > 4 ? 0.6 : 1)))); } return row; });
                return media(b.title || t("tty.chart.heat"), w, 8, 0, function (g, sec, fr, reg) {
                    wipe(g, reg);
                    days.forEach(function (d, r) {
                        g.text(reg.x, reg.y + r, d, at(p.dim));
                        grid[r].forEach(function (lv, c) { g.text(reg.x + 4 + c * 2, reg.y + r, [" ", "░", "▒", "▓", "█"][lv] + [" ", "░", "▒", "▓", "█"][lv], at(T.mix(p.dim, p.accent, lv / 4))); });
                    });
                    g.text(reg.x, reg.y + 7, t("tty.chart.less") + " ░▒▓█ " + t("tty.chart.more"), at(p.muted));
                });
            }
            return media(b.title || t("tty.chart.bars"), w, 8, 5, function (g, sec, fr, reg) {
                wipe(g, reg);
                const n = Math.floor(reg.w / 2);
                for (let c = 0; c < n; c += 1) {
                    const v = 0.5 + 0.38 * Math.sin(c * 0.5 + sec * 1.4) + 0.1 * Math.sin(c * 1.9);
                    const total = Math.round(Math.max(0.04, Math.min(1, v)) * reg.h * 8);
                    const col = T.mix(p.accent, p.warn, Math.max(0, Math.min(1, (v - 0.55) * 2.2)));
                    for (let r = 0; r < reg.h; r += 1) { const ch = A.vcell(Math.max(0, Math.min(8, total - (reg.h - 1 - r) * 8))); g.put(reg.x + c * 2, reg.y + r, ch, at(col)); g.put(reg.x + c * 2 + 1, reg.y + r, ch, at(col)); }
                }
            });
        },
    };
    /* a 3D wire model of a graph: `n` nodes on a sphere (seeded), the given edges [[i, j]] (else a ring and a few chords) */
    function graphShape(n, edges, seed) {
        const rnd = XN.util.rng(seed);
        const v = [];
        for (let i = 0; i < n; i += 1) { const a = rnd() * 6.283, z = rnd() * 2 - 1, r = Math.sqrt(1 - z * z); v.push([r * Math.cos(a), z, r * Math.sin(a)]); }
        const e = edges.length ? edges.filter(function (x) { return x[0] < n && x[1] < n; }) : [];
        if (!e.length) { for (let i = 0; i < n; i += 1) { e.push([i, (i + 1) % n]); if (i % 3 === 0) { e.push([i, (i + 4) % n]); } } }
        return { v: v, e: e, size: 0.8, node: true };
    }
    /* {k: "row", items: [media blocks]} or a single media block: one box per item, side by side */
    function mediaRow(doc, items) {
        const n = items.length;
        const w = Math.floor((doc.cols - 4 - (n - 1) * 2) / n) - 2;
        let x = 2, hmax = 0;
        const y = doc.y;
        items.forEach(function (b) {
            const spec = MEDIA[b.k](Object.assign({ pal: doc.pal }, b), b.w || w);
            spec.x = x; spec.y = y; spec.keep = true;
            const h = R.media(doc, spec);
            x += (b.w || w) + 4;
            hmax = Math.max(hmax, h);
        });
        doc.y = y + hmax;
    }
    ["image", "anim", "model", "chart"].forEach(function (k) { draw[k] = function (doc, b) { mediaRow(doc, [Object.assign({}, b, { k: k })]); }; });
    draw.row = function (doc, b) { mediaRow(doc, b.items); };

    /* ---------- input line: {k: "input", label, text, mask} - the label sits in the border, the cursor blinks ---------- */
    draw.input = function (doc, b) {
        const p = doc.pal, W = doc.cols - 4, y = doc.y;
        box(doc, 2, y, W, 3, at(p.accent), b.label, at(p.accent, undefined, BOLD));
        const text = b.mask ? "•".repeat(b.text.length) : b.text;
        const shown = T.cut(text, W - 6);
        doc.g.text(4, y + 1, shown, at(p.fg));
        const cx = 4 + T.len(shown);
        doc.live(cx, y + 1, 1, 1, function (g, sec) { g.put(cx, y + 1, Math.floor(sec * 2) % 2 ? " " : "█", at(p.accent)); }, 4);
        if (b.hint) { doc.g.text(W - T.len(b.hint) - 1, y + 1, T.cut(b.hint, 30), at(p.dim)); }
        doc.y = y + 3;
    };

    /* a person: the portrait beside the facts */
    draw.person = function (doc, b) {
        const p = doc.pal, W = doc.cols - 4, y = doc.y, pw = 22, ph = 10;
        const spec = media(t("tty.home.avatar"), pw - 2, ph - 2, 0, function (g, sec, fr, reg) { A.halfBlocks(g, reg.x, reg.y, reg.w, reg.h, sampleImage(blocks.avatar(b.name), 16, 16, reg.w, reg.h)); });
        spec.x = 2; spec.y = y; spec.keep = true;
        R.media(doc, spec);
        const x = 2 + pw + 1, w = W - pw - 1;
        box(doc, x, y, w, ph, at(p.dim), b.name, at(p.accent, undefined, BOLD));
        doc.y = y + 1;
        plain(doc, x + 2, w - 4, b.summary, at(p.fg));
        let yy = doc.y + 1;
        const lw = b.rows.reduce(function (m, r) { return Math.max(m, T.len(r[0])); }, 0);
        b.rows.forEach(function (r) { if (yy < y + ph - 1) { doc.g.text(x + 2, yy, T.pad(r[0], lw), at(p.muted)); doc.g.text(x + 4 + lw, yy, T.cut(r[1], w - lw - 6), at(p.fg)); yy += 1; } });
        doc.y = y + ph;
    };

    /* ---------- key hints: chips that can be clicked (the key is sent to the terminal) ---------- */
    /* "[Enter] open" -> a chip "Enter" and its label; the hints wrap on several rows */
    draw.keys = function (doc, b) {
        const p = doc.pal, y0 = doc.y;
        repeat(doc, y0);
        let x = 2, y = y0 + 1;
        b.hints.forEach(function (hint) {
            const m = /^\[([^\]]+)\]\s*(.*)$/.exec(hint);
            const key = m ? m[1] : hint, label = m ? m[2] : "";
            const w = T.len(key) + 2 + (label ? T.len(label) + 1 : 0) + 2;
            if (x + w > doc.cols - 2) { x = 2; y += 1; }
            const id = doc.nextLink;
            doc.nextLink += 1;
            doc.g.text(x, y, " " + key + " ", { fg: p.accentText, bg: p.accent, fl: BOLD, lk: id });
            if (label) { doc.g.text(x + T.len(key) + 3, y, label, at(p.muted)); }
            doc.links[id] = function (cell, screen) { if (b.onKey) { b.onKey(key, screen); } };
            x += w;
        });
        doc.y = y + 1;
    };
    function repeat(doc, y) { for (let i = 2; i < doc.cols - 2; i += 1) { doc.g.put(i, y, "─", at(doc.pal.border)); } }

    /* ---------- composition ---------- */
    /* build a doc of `cols` columns from a list of blocks; unknown kinds are skipped. Returns {doc, grid} (the grid cut to the rows used). */
    blocks.compose = function (list, opts) {
        opts = opts || {};
        const style = T.styles.rounded;
        const doc = new T.Doc(opts.cols || 100, 700, opts.pal, style);
        list.forEach(function (b) { if (draw[b.k]) { draw[b.k](doc, b); } });
        const rows = Math.max(doc.y, doc.g.used + 1) + 1;
        return { doc: doc, grid: doc.g.crop(rows) };
    };
})();
