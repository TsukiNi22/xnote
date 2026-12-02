/* xnote POC - styles page: the five TTY styles. Each one decides how every block of the document looks (heading, paragraph, bullets,
   quote, callout, key / value, code with its language label and copy mark, diff, tree, table, badges, progress, media frame) and
   draws it on the cell grid of a Doc. They share no layout: boxes with rounded corners / left rails and filled rows / powerline
   segments / plain text / a green phosphor CRT with double lines. Same palette family (xsuite graphite + signal green). */
(function () {
    "use strict";

    const XN = window.XN;
    const T = XN.tty;
    const S = (T.styles = {});
    T.STYLE_IDS = ["rounded", "rails", "powerline", "plain", "phosphor"];

    const BOLD = T.BOLD, ITALIC = T.ITALIC, DIM = T.DIM;
    const ROUND = ["╭", "╮", "╰", "╯", "─", "│"];
    const DOUBLE = ["╔", "╗", "╚", "╝", "═", "║"];
    const ARROW = "", ARROW_L = "", THIN = "", CAP_L = "", CAP_R = "";
    const ICON = { info: "ℹ", ok: "✓", warn: "⚠", danger: "✗" };
    const NAME = { info: "NOTE", ok: "DONE", warn: "WARNING", danger: "DANGER" };

    function a(fg, bg, fl) { return { fg: fg, bg: bg, fl: fl || 0 }; }
    function box(doc, x, y, w, h, set, attr) {
        const g = doc.g;
        g.put(x, y, set[0], attr); g.put(x + w - 1, y, set[1], attr); g.put(x, y + h - 1, set[2], attr); g.put(x + w - 1, y + h - 1, set[3], attr);
        for (let i = 1; i < w - 1; i += 1) { g.put(x + i, y, set[4], attr); g.put(x + i, y + h - 1, set[4], attr); }
        for (let j = 1; j < h - 1; j += 1) { g.put(x, y + j, set[5], attr); g.put(x + w - 1, y + j, set[5], attr); }
    }
    function repeat(doc, x, y, w, ch, attr) { for (let i = 0; i < w; i += 1) { doc.g.put(x + i, y, ch, attr); } }
    /* the widths of the columns of a table, filled to exactly `avail` cells (the "grow" column, else the last, takes the rest) */
    function fitCols(cols, rows, avail) {
        const w = T.colWidths(cols, rows, avail);
        let extra = avail - w.reduce(function (s, v) { return s + v; }, 0);
        let k = 0;
        cols.forEach(function (c, i) { if (c.grow) { k = i; } });
        if (!cols.some(function (c) { return c.grow; })) { k = cols.length - 1; }
        w[k] += Math.max(0, extra);
        extra = 0;
        return w;
    }
    function cell(text, w, align) { return T.pad(T.cut(T.stripInline(text), w), w, align); }
    /* one line of code coloured by its syntax, cut to `width` cells */
    function codeLine(doc, x, y, width, lang, line, bg) {
        let cx = x;
        const end = x + width;
        T.syntax(lang, line).forEach(function (tok) {
            const col = doc.pal.syn[tok[1]] || doc.pal.fg;
            const chars = Array.from(tok[0]);
            for (let i = 0; i < chars.length && cx < end; i += 1) { doc.g.put(cx, y, chars[i], a(col, bg, tok[1] === "com" ? ITALIC : tok[1] === "kw" ? BOLD : 0)); cx += 1; }
        });
    }
    function diffTone(doc, line) {
        if (/^\+/.test(line)) { return doc.tone("ok"); }
        if (/^-/.test(line)) { return doc.tone("danger"); }
        if (/^@@/.test(line)) { return { fg: doc.pal.cyan, soft: undefined }; }
        return { fg: doc.pal.fg, soft: undefined };
    }
    /* a row of powerline segments: [{t, bg, fg, fl}], arrows between, the last arrow on `endBg`; returns the x after it */
    function segs(doc, x, y, list, endBg) {
        let cx = x;
        list.forEach(function (s, k) {
            cx = doc.g.text(cx, y, s.t, a(s.fg, s.bg, s.fl));
            const next = k + 1 < list.length ? list[k + 1].bg : endBg;
            doc.g.put(cx, y, ARROW, a(s.bg, next));
            cx += 1;
        });
        return cx;
    }
    function bulletsOf(doc, items, depth, mark, W, x0) {
        items.forEach(function (it) {
            const text = typeof it === "string" ? it : it.t;
            const x = x0 + depth * 3;
            doc.g.text(x, doc.y, mark(depth), a(doc.pal.accent));
            doc.inline(x + 2, W - depth * 3 - 2, text, a(doc.pal.fg));
            if (it.kids) { bulletsOf(doc, it.kids, depth + 1, mark, W, x0); }
        });
    }
    /* the lines of a tree: [{prefix, node}] */
    function treeLines(nodes, prefix, out) {
        nodes.forEach(function (n, i) {
            const last = i === nodes.length - 1;
            out.push({ prefix: prefix, last: last, n: n });
            if (n.kids) { treeLines(n.kids, prefix + (last ? "   " : "│  "), out); }
        });
        return out;
    }
    const lineSplit = function (text) { return String(text).replace(/\n$/, "").split("\n"); };

    /* =====================================================================================================================
       1. rounded: everything in boxes with rounded corners, the label of a box sits in its border
       ===================================================================================================================== */
    S.rounded = {
        id: "rounded",
        title: function (doc, title, sub) {
            const p = doc.pal, W = doc.cols - 4, y = doc.y;
            box(doc, 2, y, W, 4, ROUND, a(p.accent));
            doc.g.text(2 + Math.floor((W - T.len(title)) / 2), y + 1, title, a(p.accent, undefined, BOLD));
            doc.g.text(2 + Math.floor((W - T.len(sub)) / 2), y + 2, sub, a(p.muted));
            doc.y += 5;
        },
        h: function (doc, level, text) {
            const p = doc.pal, y = doc.y;
            if (level === 2) {
                doc.g.text(2, y, "──", a(p.border));
                const e = doc.g.text(5, y, text, a(p.accent, undefined, BOLD));
                repeat(doc, e + 1, y, doc.cols - 2 - e - 1, "─", a(p.border));
            } else { doc.g.text(2, y, "›", a(p.accent, undefined, BOLD)); doc.g.text(4, y, text, a(p.fg, undefined, BOLD)); }
            doc.y += 1;
        },
        p: function (doc, src) { doc.inline(2, doc.cols - 4, src, a(doc.pal.fg)); },
        bullets: function (doc, items) { bulletsOf(doc, items, 0, function (d) { return d ? "◦" : "•"; }, doc.cols - 4, 2); },
        quote: function (doc, src, who) {
            const p = doc.pal, y0 = doc.y;
            const n = doc.inline(4, doc.cols - 6, src, a(p.muted, undefined, ITALIC));
            if (who) { doc.g.text(4, doc.y, "— " + who, a(p.dim)); doc.y += 1; }
            for (let j = 0; j < n + (who ? 1 : 0); j += 1) { doc.g.put(2, y0 + j, "│", a(p.border)); }
        },
        callout: function (doc, kind, title, src) {
            const t = doc.tone(kind), W = doc.cols - 4, y = doc.y;
            const n = doc.rows(0, W - 4, src);
            box(doc, 2, y, W, n + 2, ROUND, a(t.fg));
            doc.g.text(4, y, " " + ICON[kind] + " " + title + " ", a(t.fg, undefined, BOLD));
            doc.y = y + 1;
            doc.inline(4, W - 4, src, a(doc.pal.fg));
            doc.y = y + n + 2;
        },
        kv: function (doc, title, rows) {
            const p = doc.pal, W = doc.cols - 4, y = doc.y;
            const kw = rows.reduce(function (m, r) { return Math.max(m, T.len(r[0])); }, 0);
            box(doc, 2, y, W, rows.length + 2, ROUND, a(p.border));
            doc.g.text(4, y, " " + title + " ", a(p.accent, undefined, BOLD));
            rows.forEach(function (r, i) {
                doc.g.text(4, y + 1 + i, T.pad(r[0], kw, "right"), a(p.muted));
                doc.g.text(4 + kw, y + 1 + i, " : ", a(p.dim));
                doc.g.text(4 + kw + 3, y + 1 + i, r[1], a(r[2] ? doc.tone(r[2]).fg : p.fg, undefined, r[2] ? BOLD : 0));
            });
            doc.y = y + rows.length + 2;
        },
        code: function (doc, lang, text, name, tag) {
            const p = doc.pal, W = doc.cols - 4, y = doc.y, lines = lineSplit(text), nw = String(lines.length).length;
            box(doc, 2, y, W, lines.length + 2, ROUND, a(p.border));
            const e = doc.g.text(4, y, " " + (tag || lang) + " ", a(p.accent, undefined, BOLD));
            if (name) { doc.g.text(e, y, "· " + name + " ", a(p.muted)); }
            doc.g.put(2 + W - 12, y, " ", a(p.fg));
            doc.copyMark(2 + W - 11, y, text, a(p.muted), a(p.ok, undefined, BOLD));
            doc.g.put(2 + W - 3, y, " ", a(p.fg));
            lines.forEach(function (ln, i) {
                doc.g.text(4, y + 1 + i, T.pad(String(i + 1), nw, "right"), a(p.dim));
                doc.g.put(4 + nw + 1, y + 1 + i, "│", a(p.border));
                if (lang === "diff") { const t = diffTone(doc, ln); doc.g.text(4 + nw + 3, y + 1 + i, T.cut(ln, W - nw - 8), a(t.fg)); } else { codeLine(doc, 4 + nw + 3, y + 1 + i, W - nw - 8, lang, ln); }
            });
            doc.y = y + lines.length + 2;
        },
        tree: function (doc, nodes) {
            const p = doc.pal, W = doc.cols - 4;
            treeLines(nodes, "", []).forEach(function (l) {
                const x = 4 + T.len(l.prefix);
                doc.g.text(4, doc.y, l.prefix, a(p.border));
                doc.g.text(x, doc.y, l.last ? "╰─ " : "├─ ", a(p.border));
                doc.g.text(x + 3, doc.y, l.n.n + (l.n.d ? "/" : ""), l.n.d ? a(p.accent, undefined, BOLD) : a(p.fg));
                if (l.n.s) { doc.g.text(2 + W - 8, doc.y, T.pad(l.n.s, 7, "right"), a(p.muted)); }
                doc.y += 1;
            });
        },
        table: function (doc, cols, rows, sel) {
            const p = doc.pal, W = doc.cols - 4, y = doc.y;
            const w = fitCols(cols, rows, W - (3 * cols.length + 1));
            function rule(l, m, r, k) { return l + w.map(function (v) { return "─".repeat(v + 2); }).join(m) + r; }
            const row = function (yy, cells, attrOf) {
                doc.g.text(2, yy, "│", a(p.border));
                let x = 3;
                cells.forEach(function (c, k) { doc.g.text(x, yy, " " + cell(c, w[k], cols[k].align) + " ", attrOf(k)); x += w[k] + 2; doc.g.put(x, yy, "│", a(p.border)); x += 1; });
            };
            doc.g.text(2, y, rule("╭", "┬", "╮"), a(p.border));
            row(y + 1, cols.map(function (c) { return c.h; }), function () { return a(p.accent, undefined, BOLD); });
            doc.g.text(2, y + 2, rule("├", "┼", "┤"), a(p.border));
            rows.forEach(function (r, i) {
                if (i === sel) { doc.g.fill(3, y + 3 + i, W - 2, 1, p.accentSoft); }
                row(y + 3 + i, r, function () { return a(i === sel ? p.accent : p.fg, i === sel ? p.accentSoft : undefined, i === sel ? BOLD : 0); });
            });
            doc.g.text(2, y + 3 + rows.length, rule("╰", "┴", "╯"), a(p.border));
            doc.y = y + rows.length + 4;
        },
        badges: function (doc, items) {
            let x = 2;
            items.forEach(function (b) {
                const t = doc.tone(b.tone);
                doc.g.put(x, doc.y, CAP_L, a(t.fg));
                doc.g.text(x + 1, doc.y, " " + b.t + " ", a(doc.pal.accentText, t.fg, BOLD));
                doc.g.put(x + 3 + T.len(b.t), doc.y, CAP_R, a(t.fg));
                x += T.len(b.t) + 5;
            });
            doc.y += 1;
        },
        progressBar: function (g, p, x, y, w, frac, kind, doc) {
            const t = doc.tone(kind), n = Math.round(frac * w);
            for (let i = 0; i < w; i += 1) { g.put(x + i, y, i < n ? "━" : "─", a(i < n ? t.fg : p.border)); }
            g.text(x + w + 1, y, T.pad(Math.round(frac * 100) + "%", 4, "right"), a(p.fg, undefined, BOLD));
        },
        progressLabel: function (doc, label, y) { doc.g.text(2, y, label, a(doc.pal.muted)); return 16; },
        media: function (doc, o) {
            const p = doc.pal, x = o.x === undefined ? 2 : o.x, y = o.y === undefined ? doc.y : o.y, h = o.h + 2 + (o.caption ? 1 : 0);
            box(doc, x, y, o.w + 2, h, ROUND, a(p.border));
            doc.g.text(x + 2, y, " " + o.title + " ", a(p.accent, undefined, BOLD));
            if (o.caption) { doc.g.text(x + 2, y + o.h + 1, T.cut(o.caption, o.w - 2), a(p.muted)); }
            doc.live(x + 1, y + 1, o.w, o.h, o.draw, o.fps);
            if (!o.keep) { doc.y = y + h; }
            return h;
        },
        footer: function (doc, text) { repeat(doc, 2, doc.y, doc.cols - 4, "─", a(doc.pal.border)); doc.g.text(2 + Math.floor((doc.cols - 4 - T.len(text) - 2) / 2), doc.y, " " + text + " ", a(doc.pal.muted)); doc.y += 1; },
    };

    /* =====================================================================================================================
       2. rails: the Qt look - no lines, filled rows and a left accent rail (the selected row of xdesk), small capitals
       ===================================================================================================================== */
    S.rails = {
        id: "rails",
        title: function (doc, title, sub) {
            const p = doc.pal, y = doc.y;
            doc.g.fill(0, y, doc.cols, 4, p.surface);
            for (let j = 0; j < 4; j += 1) { doc.g.text(0, y + j, "██", a(p.accent)); }
            doc.g.text(4, y, "XSUITE · STYLES · TTY", a(p.muted, undefined, BOLD));
            doc.g.text(4, y + 1, title, a(p.fg, undefined, BOLD));
            doc.g.text(4, y + 2, sub, a(p.muted));
            repeat(doc, 0, y + 4, doc.cols, "▔", a(p.border));
            doc.y += 6;
        },
        h: function (doc, level, text) {
            const p = doc.pal, y = doc.y;
            if (level === 2) { doc.g.fill(0, y, doc.cols, 1, p.head); doc.g.put(0, y, "▌", a(p.accent)); doc.g.text(2, y, text.toUpperCase(), a(p.muted, p.head, BOLD)); } else { doc.g.put(2, y, "▎", a(p.accent)); doc.g.text(4, y, text, a(p.fg, undefined, BOLD)); }
            doc.y += 1;
        },
        p: function (doc, src) { doc.inline(2, doc.cols - 4, src, a(doc.pal.fg)); },
        bullets: function (doc, items) { bulletsOf(doc, items, 0, function (d) { return d ? "·" : "›"; }, doc.cols - 4, 2); },
        quote: function (doc, src, who) {
            const p = doc.pal, y0 = doc.y, W = doc.cols - 4;
            const n = doc.rows(0, W - 4, src) + (who ? 1 : 0);
            doc.g.fill(2, y0, W, n, p.alt);
            doc.inline(4, W - 4, src, a(p.muted, p.alt, ITALIC));
            if (who) { doc.g.text(4, doc.y, "— " + who, a(p.dim, p.alt)); doc.y += 1; }
            for (let j = 0; j < n; j += 1) { doc.g.put(2, y0 + j, "▎", a(p.muted, p.alt)); }
        },
        callout: function (doc, kind, title, src) {
            const t = doc.tone(kind), W = doc.cols - 4, y = doc.y;
            const n = doc.rows(0, W - 4, src);
            doc.g.fill(2, y, W, n + 3, t.soft);
            for (let j = 0; j < n + 3; j += 1) { doc.g.put(2, y + j, "▌", a(t.fg, t.soft)); }
            doc.g.text(4, y + 1, ICON[kind] + " " + title, a(t.fg, t.soft, BOLD));
            doc.y = y + 2;
            doc.inline(4, W - 4, src, a(doc.pal.fg, t.soft));
            doc.y = y + n + 3;
        },
        kv: function (doc, title, rows) {
            const p = doc.pal, W = doc.cols - 4, y = doc.y;
            const kw = rows.reduce(function (m, r) { return Math.max(m, T.len(r[0])); }, 0);
            doc.g.fill(2, y, W, 1, p.head);
            doc.g.text(4, y, title.toUpperCase(), a(p.muted, p.head, BOLD));
            rows.forEach(function (r, i) {
                const bg = i === 0 ? p.accentSoft : i % 2 ? p.alt : undefined;
                if (bg) { doc.g.fill(2, y + 1 + i, W, 1, bg); }
                if (i === 0) { doc.g.put(2, y + 1, "▌", a(p.accent, bg)); }
                doc.g.text(4, y + 1 + i, r[0].toUpperCase(), a(p.muted, bg));
                doc.g.text(4 + kw + 3, y + 1 + i, r[1], a(r[2] ? doc.tone(r[2]).fg : p.fg, bg, r[2] ? BOLD : 0));
            });
            doc.y = y + rows.length + 1;
        },
        code: function (doc, lang, text, name, tag) {
            const p = doc.pal, W = doc.cols - 4, y = doc.y, lines = lineSplit(text), nw = String(lines.length).length;
            doc.g.fill(2, y, W, lines.length + 2, p.alt);
            for (let j = 0; j < lines.length + 2; j += 1) { doc.g.put(2, y + j, "▎", a(p.dim, p.alt)); }
            const e = doc.g.text(4, y, " " + (tag || lang).toUpperCase() + " ", a(p.accentText, p.accent, BOLD));
            if (name) { doc.g.text(e + 1, y, name, a(p.muted, p.alt)); }
            doc.copyMark(2 + W - 9, y, text, a(p.muted, p.alt), a(p.ok, p.alt, BOLD));
            lines.forEach(function (ln, i) {
                doc.g.text(4, y + 1 + i, T.pad(String(i + 1), nw, "right"), a(p.dim, p.alt));
                if (lang === "diff") { const t = diffTone(doc, ln); doc.g.text(4 + nw + 2, y + 1 + i, T.cut(ln, W - nw - 6), a(t.fg, p.alt)); } else { codeLine(doc, 4 + nw + 2, y + 1 + i, W - nw - 6, lang, ln, p.alt); }
            });
            doc.y = y + lines.length + 2;
        },
        tree: function (doc, nodes) {
            const p = doc.pal, W = doc.cols - 4;
            treeLines(nodes, "", []).forEach(function (l) {
                const x = 2 + T.len(l.prefix);
                doc.g.text(2, doc.y, l.prefix.replace(/│/g, "▏"), a(p.dim));
                doc.g.text(x, doc.y, "▏", a(p.dim));
                doc.g.text(x + 2, doc.y, (l.n.d ? "▾ " : "  ") + l.n.n + (l.n.d ? "/" : ""), l.n.d ? a(p.accent, undefined, BOLD) : a(p.fg));
                if (l.n.s) { doc.g.text(2 + W - 8, doc.y, T.pad(l.n.s, 7, "right"), a(p.muted)); }
                doc.y += 1;
            });
        },
        table: function (doc, cols, rows, sel) {
            const p = doc.pal, W = doc.cols - 4, y = doc.y;
            const w = fitCols(cols, rows, W - 2 - 3 * (cols.length - 1) - 2);
            function line(yy, cells, attr) {
                let x = 4;
                cells.forEach(function (c, k) { doc.g.text(x, yy, cell(c, w[k], cols[k].align), attr); x += w[k] + 3; });
            }
            doc.g.fill(2, y, W, 1, p.head);
            line(y, cols.map(function (c) { return c.h.toUpperCase(); }), a(p.muted, p.head, BOLD));
            rows.forEach(function (r, i) {
                const bg = i === sel ? p.accentSoft : i % 2 ? p.alt : undefined;
                if (bg) { doc.g.fill(2, y + 1 + i, W, 1, bg); }
                if (i === sel) { doc.g.put(2, y + 1 + i, "▌", a(p.accent, bg)); }
                line(y + 1 + i, r, a(i === sel ? p.accent : p.fg, bg, i === sel ? BOLD : 0));
            });
            doc.y = y + rows.length + 1;
        },
        badges: function (doc, items) {
            let x = 2;
            items.forEach(function (b) {
                const t = doc.tone(b.tone);
                doc.g.text(x, doc.y, " " + b.t.toUpperCase() + " ", a(t.fg, t.soft, BOLD));
                x += T.len(b.t) + 3;
            });
            doc.y += 1;
        },
        progressBar: function (g, p, x, y, w, frac, kind, doc) {
            const t = doc.tone(kind), n = Math.round(frac * w);
            for (let i = 0; i < w; i += 1) { g.put(x + i, y, "━", a(i < n ? t.fg : p.border)); }
            g.text(x + w + 1, y, T.pad(Math.round(frac * 100) + "%", 4, "right"), a(p.fg, undefined, BOLD));
        },
        progressLabel: function (doc, label, y) { doc.g.text(2, y, label.toUpperCase(), a(doc.pal.muted, undefined, BOLD)); return 16; },
        media: function (doc, o) {
            const p = doc.pal, x = o.x === undefined ? 2 : o.x, y = o.y === undefined ? doc.y : o.y, h = o.h + 2 + (o.caption ? 1 : 0), w = o.w + 2;
            doc.g.fill(x, y, w, h, p.surface);
            doc.g.fill(x, y, w, 1, p.head);
            doc.g.put(x, y, "▌", a(p.accent, p.head));
            doc.g.text(x + 2, y, o.title.toUpperCase(), a(p.muted, p.head, BOLD));
            if (o.caption) { doc.g.text(x + 1, y + o.h + 1, T.cut(o.caption, o.w), a(p.muted, p.surface)); }
            doc.live(x + 1, y + 1, o.w, o.h, o.draw, o.fps, p.surface);
            if (!o.keep) { doc.y = y + h; }
            return h;
        },
        footer: function (doc, text) { repeat(doc, 0, doc.y, doc.cols, "▔", a(doc.pal.border)); doc.g.text(2, doc.y + 1, text, a(doc.pal.muted)); doc.y += 2; },
    };

    /* =====================================================================================================================
       3. powerline: filled header bars made of segments with arrows (prompt / status line look)
       ===================================================================================================================== */
    S.powerline = {
        id: "powerline",
        inlAttr: function (doc, tag, base) {
            const o = { fg: base.fg, bg: base.bg, fl: base.fl || 0 };
            if (tag & 1) { o.fl |= BOLD; }
            if (tag & 2) { o.fl |= ITALIC; }
            if (tag & 4) { o.fg = doc.pal.accent; o.bg = doc.pal.alt; }
            if (tag & 8) { o.fg = doc.pal.blue; o.fl |= T.UNDER; }
            return o;
        },
        title: function (doc, title, sub) {
            const p = doc.pal, y = doc.y;
            doc.g.fill(0, y, doc.cols, 1, p.head);
            segs(doc, 0, y, [{ t: " ✱ " + title + " ", bg: p.accent, fg: p.accentText, fl: BOLD }, { t: " styles ", bg: p.alt, fg: p.fg }, { t: " tty ", bg: p.head, fg: p.muted }], p.head);
            doc.g.text(doc.cols - 2 - T.len(sub), y, sub, a(p.muted, p.head));
            doc.y += 2;
        },
        h: function (doc, level, text) {
            const p = doc.pal, y = doc.y;
            if (level === 2) {
                const e = segs(doc, 0, y, [{ t: " § " + text + " ", bg: p.accent, fg: p.accentText, fl: BOLD }], undefined);
                repeat(doc, e + 1, y, doc.cols - 2 - e - 1, "─", a(p.border));
            } else { doc.g.put(2, y, THIN, a(p.accent)); doc.g.text(4, y, text, a(p.fg, undefined, BOLD)); }
            doc.y += 1;
        },
        p: function (doc, src) { doc.inline(2, doc.cols - 4, src, a(doc.pal.fg)); },
        bullets: function (doc, items) { bulletsOf(doc, items, 0, function (d) { return d ? "▪" : THIN; }, doc.cols - 4, 2); },
        quote: function (doc, src, who) {
            const p = doc.pal, y0 = doc.y;
            segs(doc, 2, y0, [{ t: " quote ", bg: p.alt, fg: p.muted }], undefined);
            const lines = doc.inline(14, doc.cols - 16, src, a(p.muted, undefined, ITALIC));
            if (who) { doc.g.text(14, doc.y, "— " + who, a(p.dim)); doc.y += 1; }
            return lines;
        },
        callout: function (doc, kind, title, src) {
            const t = doc.tone(kind), W = doc.cols - 4, y = doc.y;
            const n = doc.rows(0, W - 4, src);
            doc.g.fill(2, y, W, n + 1, t.soft);
            segs(doc, 2, y, [{ t: " " + ICON[kind] + " " + NAME[kind] + " ", bg: t.fg, fg: doc.pal.accentText, fl: BOLD }, { t: " " + title + " ", bg: t.soft, fg: t.fg, fl: BOLD }], t.soft);
            doc.y = y + 1;
            doc.inline(4, W - 4, src, a(doc.pal.fg, t.soft));
            doc.y = y + n + 1;
        },
        kv: function (doc, title, rows) {
            const p = doc.pal;
            const kw = rows.reduce(function (m, r) { return Math.max(m, T.len(r[0])); }, 0);
            segs(doc, 2, doc.y, [{ t: " " + title + " ", bg: p.accent, fg: p.accentText, fl: BOLD }], undefined);
            doc.y += 1;
            rows.forEach(function (r) {
                segs(doc, 2, doc.y, [{ t: " " + T.pad(r[0], kw) + " ", bg: p.head, fg: p.muted }, { t: " " + T.pad(r[1], 30) + " ", bg: p.alt, fg: r[2] ? doc.tone(r[2]).fg : p.fg, fl: r[2] ? BOLD : 0 }], undefined);
                doc.y += 1;
            });
        },
        code: function (doc, lang, text, name, tag) {
            const p = doc.pal, W = doc.cols - 4, y = doc.y, lines = lineSplit(text), nw = String(lines.length).length;
            doc.g.fill(2, y, W, 1, p.head);
            const list = [{ t: " " + (tag || lang) + " ", bg: p.accent, fg: p.accentText, fl: BOLD }];
            if (name) { list.push({ t: " " + name + " ", bg: p.alt, fg: p.fg }); }
            segs(doc, 2, y, list, p.head);
            doc.g.put(2 + W - 10, y, ARROW_L, a(p.alt, p.head));
            doc.copyMark(2 + W - 9, y, text, a(p.fg, p.alt), a(p.ok, p.alt, BOLD));
            doc.g.fill(2, y + 1, W, lines.length, p.alt);
            lines.forEach(function (ln, i) {
                doc.g.text(2, y + 1 + i, " " + T.pad(String(i + 1), nw, "right") + " ", a(p.dim, p.head));
                doc.g.put(2 + nw + 2, y + 1 + i, ARROW, a(p.head, p.alt));
                if (lang === "diff") { const t = diffTone(doc, ln); doc.g.text(2 + nw + 4, y + 1 + i, T.cut(ln, W - nw - 6), a(t.fg, p.alt)); } else { codeLine(doc, 2 + nw + 4, y + 1 + i, W - nw - 6, lang, ln, p.alt); }
            });
            segs(doc, 2, y + lines.length + 1, [{ t: " " + lines.length + " lines ", bg: p.head, fg: p.muted }, { t: " UTF-8 ", bg: p.alt, fg: p.dim }], undefined);
            doc.y = y + lines.length + 2;
        },
        tree: function (doc, nodes) {
            const p = doc.pal, W = doc.cols - 4;
            treeLines(nodes, "", []).forEach(function (l) {
                const x = 2 + T.len(l.prefix);
                doc.g.text(2, doc.y, l.prefix, a(p.border));
                doc.g.text(x, doc.y, l.n.d ? "▾ " : THIN + " ", a(l.n.d ? p.accent : p.dim));
                doc.g.text(x + 2, doc.y, l.n.n + (l.n.d ? "/" : ""), l.n.d ? a(p.accent, undefined, BOLD) : a(p.fg));
                if (l.n.s) { doc.g.text(2 + W - 8, doc.y, T.pad(l.n.s, 7, "right"), a(p.muted)); }
                doc.y += 1;
            });
        },
        table: function (doc, cols, rows, sel) {
            const p = doc.pal, W = doc.cols - 4, y = doc.y;
            const w = fitCols(cols, rows, W - 4 - 3 * cols.length);
            const head = cols.map(function (c, k) { return { t: " " + cell(c.h, w[k], c.align) + " ", bg: k % 2 ? p.alt : p.head, fg: p.accent, fl: BOLD }; });
            segs(doc, 2, y, [{ t: "   ", bg: p.head, fg: p.dim }].concat(head), undefined);
            rows.forEach(function (r, i) {
                const yy = y + 1 + i, bg = i === sel ? p.accentSoft : undefined;
                if (i === sel) { doc.g.fill(2, yy, W, 1, bg); segs(doc, 2, yy, [{ t: " ▶ ", bg: p.accent, fg: p.accentText, fl: BOLD }], bg); }
                let x = 7;
                r.forEach(function (c, k) {
                    doc.g.text(x, yy, cell(c, w[k], cols[k].align), a(i === sel ? p.accent : p.fg, bg, i === sel ? BOLD : 0));
                    if (k < r.length - 1) { doc.g.put(x + w[k] + 1, yy, THIN, a(p.dim, bg)); }
                    x += w[k] + 3;
                });
            });
            segs(doc, 2, y + rows.length + 1, [{ t: " " + rows.length + " rows ", bg: p.alt, fg: p.muted }, { t: " sorted by confidence ", bg: p.head, fg: p.dim }], undefined);
            doc.y = y + rows.length + 2;
        },
        badges: function (doc, items) {
            let x = 2;
            items.forEach(function (b) {
                const t = doc.tone(b.tone);
                doc.g.put(x, doc.y, ARROW_L, a(t.fg));
                doc.g.text(x + 1, doc.y, " " + b.t.toUpperCase() + " ", a(doc.pal.accentText, t.fg, BOLD));
                doc.g.put(x + 3 + T.len(b.t), doc.y, ARROW, a(t.fg));
                x += T.len(b.t) + 5;
            });
            doc.y += 1;
        },
        progressBar: function (g, p, x, y, w, frac, kind, doc) {
            const t = doc.tone(kind), n = Math.round(frac * w);
            for (let i = 0; i < w; i += 1) { g.put(x + i, y, " ", a(p.fg, i < n ? t.fg : p.alt)); }
            g.text(x + w + 1, y, T.pad(Math.round(frac * 100) + "%", 4, "right"), a(p.fg, undefined, BOLD));
        },
        progressLabel: function (doc, label, y) { segs(doc, 2, y, [{ t: " " + T.pad(label, 10) + " ", bg: doc.pal.head, fg: doc.pal.muted }], undefined); return 16; },
        media: function (doc, o) {
            const p = doc.pal, x = o.x === undefined ? 2 : o.x, y = o.y === undefined ? doc.y : o.y, h = o.h + 2, w = o.w + 2;
            doc.g.fill(x, y, w, 1, p.head);
            segs(doc, x, y, [{ t: " " + o.title + " ", bg: p.accent, fg: p.accentText, fl: BOLD }], p.head);
            doc.g.fill(x, y + 1, w, o.h, p.alt);
            doc.live(x + 1, y + 1, o.w, o.h, o.draw, o.fps, p.alt);
            doc.g.fill(x, y + h - 1, w, 1, p.head);
            doc.g.text(x + 1, y + h - 1, T.cut(o.caption || "", o.w), a(p.muted, p.head));
            if (!o.keep) { doc.y = y + h; }
            return h;
        },
        footer: function (doc, text) { segs(doc, 2, doc.y, [{ t: " " + text + " ", bg: doc.pal.head, fg: doc.pal.muted }], undefined); doc.y += 1; },
    };

    /* =====================================================================================================================
       4. plain: minimal, like a markdown pager - no box, no fill, one accent colour, a readable measure
       ===================================================================================================================== */
    const MEASURE = 76;
    S.plain = {
        id: "plain",
        title: function (doc, title, sub) { doc.g.text(2, doc.y, "# " + title, a(doc.pal.accent, undefined, BOLD)); doc.g.text(2, doc.y + 1, sub, a(doc.pal.muted)); doc.y += 3; },
        h: function (doc, level, text) {
            doc.g.text(2, doc.y, level === 2 ? "##" : "###", a(doc.pal.dim));
            doc.g.text(level === 2 ? 5 : 6, doc.y, text, a(level === 2 ? doc.pal.accent : doc.pal.fg, undefined, BOLD));
            doc.y += 1;
        },
        p: function (doc, src) { doc.inline(2, MEASURE, src, a(doc.pal.fg)); },
        bullets: function (doc, items) { bulletsOf(doc, items, 0, function (d) { return d ? "*" : "-"; }, MEASURE, 2); },
        quote: function (doc, src, who) {
            const y0 = doc.y;
            const n = doc.inline(4, MEASURE - 2, src, a(doc.pal.muted, undefined, ITALIC));
            for (let j = 0; j < n; j += 1) { doc.g.put(2, y0 + j, ">", a(doc.pal.dim)); }
            if (who) { doc.g.text(4, doc.y, "-- " + who, a(doc.pal.dim)); doc.y += 1; }
        },
        callout: function (doc, kind, title, src) {
            const t = doc.tone(kind);
            doc.g.text(2, doc.y, "[" + (kind === "info" ? "i" : kind === "ok" ? "ok" : "!") + "]", a(t.fg, undefined, BOLD));
            doc.g.text(7, doc.y, title, a(t.fg, undefined, BOLD));
            doc.y += 1;
            doc.inline(7, MEASURE - 5, src, a(doc.pal.fg));
        },
        kv: function (doc, title, rows) {
            const kw = rows.reduce(function (m, r) { return Math.max(m, T.len(r[0])); }, 0);
            doc.g.text(2, doc.y, title, a(doc.pal.fg, undefined, BOLD));
            doc.y += 1;
            rows.forEach(function (r) {
                doc.g.text(4, doc.y, T.pad(r[0], kw), a(doc.pal.muted));
                doc.g.text(4 + kw + 2, doc.y, r[1], a(r[2] ? doc.tone(r[2]).fg : doc.pal.fg, undefined, r[2] ? BOLD : 0));
                doc.y += 1;
            });
        },
        code: function (doc, lang, text, name, tag) {
            const p = doc.pal, lines = lineSplit(text), y = doc.y;
            const e = doc.g.text(4, y, (tag || lang) + (name ? " · " + name : ""), a(p.dim, undefined, ITALIC));
            doc.g.text(e + 2, y, "[", a(p.dim));
            doc.copyMark(e + 3, y, text, a(p.muted), a(p.ok, undefined, BOLD));
            doc.g.text(e + 11, y, "]", a(p.dim));
            lines.forEach(function (ln, i) {
                if (lang === "diff") { const t = diffTone(doc, ln); doc.g.text(4, y + 1 + i, ln, a(t.fg)); } else { codeLine(doc, 4, y + 1 + i, doc.cols - 8, lang, ln); }
            });
            doc.y = y + lines.length + 1;
        },
        tree: function (doc, nodes) {
            const p = doc.pal;
            treeLines(nodes, "", []).forEach(function (l) {
                const x = 4 + T.len(l.prefix);
                doc.g.text(4, doc.y, l.prefix, a(p.dim));
                doc.g.text(x, doc.y, l.last ? "└─ " : "├─ ", a(p.dim));
                doc.g.text(x + 3, doc.y, l.n.n + (l.n.d ? "/" : ""), l.n.d ? a(p.fg, undefined, BOLD) : a(p.fg));
                if (l.n.s) { doc.g.text(60, doc.y, T.pad(l.n.s, 8, "right"), a(p.muted)); }
                doc.y += 1;
            });
        },
        table: function (doc, cols, rows, sel) {
            const p = doc.pal, y = doc.y;
            const w = fitCols(cols, rows, MEASURE - 2 * cols.length - 2);
            function line(yy, cells, attr) { let x = 4; cells.forEach(function (c, k) { doc.g.text(x, yy, cell(c, w[k], cols[k].align), attr); x += w[k] + 2; }); }
            line(y, cols.map(function (c) { return c.h; }), a(p.fg, undefined, BOLD));
            repeat(doc, 4, y + 1, MEASURE - 2, "─", a(p.dim));
            rows.forEach(function (r, i) {
                if (i === sel) { doc.g.text(2, y + 2 + i, ">", a(p.accent, undefined, BOLD)); }
                line(y + 2 + i, r, a(i === sel ? p.accent : p.fg, undefined, i === sel ? BOLD : 0));
            });
            doc.y = y + rows.length + 2;
        },
        badges: function (doc, items) {
            let x = 2;
            items.forEach(function (b) { doc.g.text(x, doc.y, "[", a(doc.pal.dim)); doc.g.text(x + 1, doc.y, b.t, a(doc.tone(b.tone).fg)); doc.g.text(x + 1 + T.len(b.t), doc.y, "]", a(doc.pal.dim)); x += T.len(b.t) + 3; });
            doc.y += 1;
        },
        progressBar: function (g, p, x, y, w, frac, kind, doc) {
            const t = doc.tone(kind), n = Math.round(frac * (w - 2));
            g.text(x, y, "[", a(p.dim));
            for (let i = 0; i < w - 2; i += 1) { g.put(x + 1 + i, y, i < n - 1 ? "=" : i === n - 1 ? ">" : " ", a(t.fg)); }
            g.text(x + w - 1, y, "]", a(p.dim));
            g.text(x + w + 1, y, T.pad(Math.round(frac * 100) + "%", 4, "right"), a(p.fg));
        },
        progressLabel: function (doc, label, y) { doc.g.text(2, y, label, a(doc.pal.muted)); return 16; },
        media: function (doc, o) {
            const p = doc.pal, x = o.x === undefined ? 4 : o.x, y = o.y === undefined ? doc.y : o.y, h = o.h + 2 + (o.caption ? 1 : 0);
            doc.g.text(x, y, "-- " + o.title + " --", a(p.fg, undefined, BOLD));
            if (o.caption) { doc.g.text(x, y + o.h + 1, "fig. " + T.cut(o.caption, o.w - 6), a(p.muted, undefined, ITALIC)); }
            doc.live(x, y + 1, o.w, o.h, o.draw, o.fps);
            if (!o.keep) { doc.y = y + h; }
            return h;
        },
        footer: function (doc, text) { doc.g.text(2, doc.y, text, a(doc.pal.dim)); doc.y += 1; },
    };

    /* =====================================================================================================================
       5. phosphor: green CRT, double lines, upper case, dot leaders, inverse video, a blinking cursor, scanlines (CSS)
       ===================================================================================================================== */
    const BANNER = [
        "██╗  ██╗███╗   ██╗ ██████╗ ████████╗███████╗",
        "╚██╗██╔╝████╗  ██║██╔═══██╗╚══██╔══╝██╔════╝",
        " ╚███╔╝ ██╔██╗ ██║██║   ██║   ██║   █████╗  ",
        " ██╔██╗ ██║╚██╗██║██║   ██║   ██║   ██╔══╝  ",
        "██╔╝ ██╗██║ ╚████║╚██████╔╝   ██║   ███████╗",
        "╚═╝  ╚═╝╚═╝  ╚═══╝ ╚═════╝    ╚═╝   ╚══════╝",
    ];
    S.phosphor = {
        id: "phosphor",
        glow: true,
        inlAttr: function (doc, tag, base) {
            const o = { fg: base.fg, bg: base.bg, fl: base.fl || 0 };
            if (tag & 1) { o.fg = doc.pal.accent; o.fl |= BOLD; }
            if (tag & 2) { o.fl |= ITALIC; }
            if (tag & 4) { o.fg = doc.pal.warn; }
            if (tag & 8) { o.fl |= T.UNDER; o.fg = doc.pal.accent; }
            return o;
        },
        title: function (doc, title, sub) {
            const p = doc.pal, y = doc.y;
            BANNER.forEach(function (ln, i) { doc.g.text(Math.floor((doc.cols - T.len(ln)) / 2), y + i, ln, a(p.accent)); });
            doc.g.text(Math.floor((doc.cols - T.len(sub)) / 2), y + 7, sub.toUpperCase(), a(p.muted));
            doc.y += 9;
        },
        h: function (doc, level, text) {
            const p = doc.pal, y = doc.y;
            if (level === 2) {
                doc.g.text(2, y, "══╣", a(p.border));
                const e = doc.g.text(6, y, " " + text.toUpperCase() + " ", a(p.accent, undefined, BOLD));
                doc.g.put(e, y, "╠", a(p.border));
                repeat(doc, e + 1, y, doc.cols - 2 - e - 1, "═", a(p.border));
            } else { doc.g.text(2, y, ">> " + text.toUpperCase(), a(p.accent, undefined, BOLD)); }
            doc.y += 1;
        },
        p: function (doc, src) { doc.inline(2, 80, src, a(doc.pal.fg)); },
        bullets: function (doc, items) { bulletsOf(doc, items, 0, function (d) { return d ? "·" : "»"; }, 80, 2); },
        quote: function (doc, src, who) {
            const y0 = doc.y;
            const n = doc.inline(4, 76, src, a(doc.pal.muted, undefined, ITALIC));
            for (let j = 0; j < n; j += 1) { doc.g.put(2, y0 + j, "║", a(doc.pal.dim)); }
            if (who) { doc.g.text(4, doc.y, "— " + who.toUpperCase(), a(doc.pal.dim)); doc.g.put(2, doc.y, "║", a(doc.pal.dim)); doc.y += 1; }
        },
        callout: function (doc, kind, title, src) {
            const t = doc.tone(kind), W = doc.cols - 4, y = doc.y, p = doc.pal;
            const n = doc.rows(0, 76, src);
            doc.g.fill(2, y, W, 1, t.fg);
            doc.g.text(3, y, " ▓▒░ " + NAME[kind] + " ░▒▓ " + title.toUpperCase(), a(p.bg, t.fg, BOLD));
            for (let j = 0; j < n; j += 1) { doc.g.put(2, y + 1 + j, "║", a(t.fg)); }
            doc.y = y + 1;
            doc.inline(4, 76, src, a(p.fg));
        },
        kv: function (doc, title, rows) {
            const p = doc.pal;
            doc.g.text(2, doc.y, "[" + title.toUpperCase() + "]", a(p.accent, undefined, BOLD));
            doc.y += 1;
            rows.forEach(function (r) {
                const k = r[0].toUpperCase();
                doc.g.text(4, doc.y, k, a(p.muted));
                repeat(doc, 5 + T.len(k), doc.y, 24 - T.len(k), ".", a(p.dim));
                doc.g.text(30, doc.y, r[1], a(r[2] ? doc.tone(r[2]).fg : p.fg, undefined, r[2] ? BOLD : 0));
                doc.y += 1;
            });
        },
        code: function (doc, lang, text, name, tag) {
            const p = doc.pal, W = doc.cols - 4, y = doc.y, lines = lineSplit(text), nw = String(lines.length).length;
            box(doc, 2, y, W, lines.length + 2, DOUBLE, a(p.border));
            doc.g.text(4, y, "[ " + (tag || lang).toUpperCase() + (name ? " · " + name : "") + " ]", a(p.accent, undefined, BOLD));
            doc.g.text(2 + W - 12, y, "[", a(p.border));
            doc.copyMark(2 + W - 11, y, text, a(p.muted), a(p.accent, undefined, BOLD));
            doc.g.text(2 + W - 3, y, "]", a(p.border));
            lines.forEach(function (ln, i) {
                doc.g.text(4, y + 1 + i, T.pad(String(i + 1), nw, "right"), a(p.dim));
                if (lang === "diff") { doc.g.text(4 + nw + 2, y + 1 + i, T.cut(ln, W - nw - 6), a(/^\+/.test(ln) ? p.accent : /^-/.test(ln) ? p.warn : p.fg)); } else { codeLine(doc, 4 + nw + 2, y + 1 + i, W - nw - 6, lang, ln); }
            });
            doc.y = y + lines.length + 2;
        },
        tree: function (doc, nodes) {
            const p = doc.pal, W = doc.cols - 4;
            treeLines(nodes, "", []).forEach(function (l) {
                const x = 4 + T.len(l.prefix);
                doc.g.text(4, doc.y, l.prefix.replace(/│/g, "║"), a(p.dim));
                doc.g.text(x, doc.y, l.last ? "╚═ " : "╠═ ", a(p.dim));
                doc.g.text(x + 3, doc.y, (l.n.n + (l.n.d ? "/" : "")).toUpperCase(), l.n.d ? a(p.accent, undefined, BOLD) : a(p.fg));
                if (l.n.s) { doc.g.text(2 + W - 8, doc.y, T.pad(l.n.s, 7, "right"), a(p.muted)); }
                doc.y += 1;
            });
        },
        table: function (doc, cols, rows, sel) {
            const p = doc.pal, W = doc.cols - 4, y = doc.y;
            const w = fitCols(cols, rows, W - (3 * cols.length + 1));
            function rule(l, m, r) { return l + w.map(function (v) { return "═".repeat(v + 2); }).join(m) + r; }
            function row(yy, cells, attrOf) {
                doc.g.text(2, yy, "║", a(p.border));
                let x = 3;
                cells.forEach(function (c, k) { doc.g.text(x, yy, " " + cell(c, w[k], cols[k].align) + " ", attrOf(k)); x += w[k] + 2; doc.g.put(x, yy, "║", a(p.border)); x += 1; });
            }
            doc.g.text(2, y, rule("╔", "╦", "╗"), a(p.border));
            row(y + 1, cols.map(function (c) { return c.h.toUpperCase(); }), function () { return a(p.accent, undefined, BOLD); });
            doc.g.text(2, y + 2, rule("╠", "╬", "╣"), a(p.border));
            rows.forEach(function (r, i) {
                if (i === sel) { doc.g.fill(3, y + 3 + i, W - 2, 1, p.fg); }
                row(y + 3 + i, r, function () { return a(i === sel ? p.bg : p.fg, i === sel ? p.fg : undefined, i === sel ? BOLD : 0); });
            });
            doc.g.text(2, y + 3 + rows.length, rule("╚", "╩", "╝"), a(p.border));
            doc.y = y + rows.length + 4;
        },
        badges: function (doc, items) {
            let x = 2;
            items.forEach(function (b) { doc.g.text(x, doc.y, " " + b.t.toUpperCase() + " ", a(doc.pal.bg, doc.tone(b.tone).fg, BOLD)); x += T.len(b.t) + 3; });
            doc.y += 1;
        },
        progressBar: function (g, p, x, y, w, frac, kind, doc) {
            const t = doc.tone(kind), n = Math.round(frac * w);
            g.put(x - 1, y, "▐", a(p.border));
            for (let i = 0; i < w; i += 1) { g.put(x + i, y, i < n ? "█" : "▒", a(i < n ? t.fg : p.dim)); }
            g.put(x + w, y, "▌", a(p.border));
            g.text(x + w + 2, y, T.pad(Math.round(frac * 100) + "%", 4, "right"), a(p.fg, undefined, BOLD));
        },
        progressLabel: function (doc, label, y) { doc.g.text(2, y, label.toUpperCase(), a(doc.pal.muted)); return 16; },
        media: function (doc, o) {
            const p = doc.pal, x = o.x === undefined ? 2 : o.x, y = o.y === undefined ? doc.y : o.y, h = o.h + 2 + (o.caption ? 1 : 0);
            box(doc, x, y, o.w + 2, h, DOUBLE, a(p.border));
            doc.g.text(x + 2, y, "[ " + o.title.toUpperCase() + " ]", a(p.accent, undefined, BOLD));
            if (o.caption) { doc.g.text(x + 2, y + o.h + 1, T.cut(o.caption.toUpperCase(), o.w - 2), a(p.muted)); }
            doc.live(x + 1, y + 1, o.w, o.h, o.draw, o.fps);
            if (!o.keep) { doc.y = y + h; }
            return h;
        },
        footer: function (doc, text) {
            const row = doc.y + 1, pal = doc.pal;
            repeat(doc, 2, doc.y, doc.cols - 4, "═", a(pal.border));
            doc.g.text(2, row, "> " + text.toUpperCase() + " ", a(pal.muted));
            const x = 4 + T.len(text) + 1;
            doc.live(x, row, 1, 1, function (g, t) { g.put(x, row, Math.floor(t * 2) % 2 === 0 ? "█" : " ", a(pal.accent)); }, 4);
            doc.y += 2;
        },
    };
})();
