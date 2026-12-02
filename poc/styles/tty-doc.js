/* xnote POC - styles page: what the TTY styles share. The palettes (the xsuite graphite + signal green, dark and light, plus the
   xterm colours for the code), the Doc that a style draws its blocks on (a cursor going down a grid, links the mouse can click,
   live regions that animate), the inline mark-up (**bold**, //italic//, `code`, [[link]]), a small syntax colouring and the table
   column layout. A style (tty-styles.js) only decides how each block looks. */
(function () {
    "use strict";

    const XN = window.XN;
    const T = XN.tty;

    T.COLS = 100;

    /* ---------- palettes ---------- */
    const DARK = {
        bg: "#0b0d0f", fg: "#d5dadd", muted: "#8d969d", dim: "#5e676e", border: "#2a3035", surface: "#161a1d", alt: "#1d2226", head: "#191d20",
        accent: "#3ddc97", accentSoft: "#14302a", accentText: "#07130d", warn: "#f0a742", warnSoft: "#33260f", danger: "#f2625f", dangerSoft: "#3a1c1b",
        ok: "#3ddc97", okSoft: "#14302a", info: "#3b8eea", infoSoft: "#14263d", blue: "#3b8eea", cyan: "#29b8db", magenta: "#d670d6",
    };
    const LIGHT = {
        bg: "#fbfaf7", fg: "#1b1e20", muted: "#62676b", dim: "#8a8e91", border: "#d3cec4", surface: "#f2f0eb", alt: "#ebe8e1", head: "#e8e5de",
        accent: "#0a7c55", accentSoft: "#e0eee7", accentText: "#ffffff", warn: "#9a5d00", warnSoft: "#f6ecdc", danger: "#c2342f", dangerSoft: "#f8e4e2",
        ok: "#0f7a4f", okSoft: "#e0eee7", info: "#2472c8", infoSoft: "#e1ebf8", blue: "#2472c8", cyan: "#0b7f99", magenta: "#a22ea2",
    };
    /* the phosphor CRT: one green on near black, amber for the warnings (the xsuite warning colour), always dark */
    const PHOSPHOR = {
        bg: "#050a07", fg: "#3ddc97", muted: "#2ea876", dim: "#1c6b4a", border: "#1c6b4a", surface: "#07130d", alt: "#0c1f15", head: "#0a1a11",
        accent: "#9bffc8", accentSoft: "#0f3322", accentText: "#050a07", warn: "#f0a742", warnSoft: "#33260f", danger: "#f2625f", dangerSoft: "#3a1c1b",
        ok: "#3ddc97", okSoft: "#0f3322", info: "#7fe8c0", infoSoft: "#0f3322", blue: "#7fe8c0", cyan: "#7fe8c0", magenta: "#3ddc97",
    };
    T.palette = function (theme, styleId) {
        const p = Object.assign({}, styleId === "phosphor" ? PHOSPHOR : theme === "light" ? LIGHT : DARK);
        p.syn = styleId === "phosphor"
            ? { kw: p.accent, str: p.fg, num: p.warn, com: p.dim, fn: p.accent, flag: p.muted, prompt: p.warn, txt: p.fg }
            : { kw: p.magenta, str: p.ok, num: p.warn, com: p.dim, fn: p.blue, flag: p.cyan, prompt: p.accent, txt: p.fg };
        p.code = styleId === "phosphor" ? p.accent : p.cyan;
        p.dark = styleId === "phosphor" || theme !== "light";
        return p;
    };

    /* ---------- inline mark-up ---------- */
    T.parseInline = function (src) {
        const plain = [], tags = [];
        const s = Array.from(String(src));
        let b = 0, it = 0, cd = 0, lk = 0;
        for (let i = 0; i < s.length; i += 1) {
            if (s[i] === "*" && s[i + 1] === "*") { b ^= 1; i += 1; continue; }
            if (s[i] === "/" && s[i + 1] === "/") { it ^= 1; i += 1; continue; }
            if (s[i] === "`") { cd ^= 1; continue; }
            if (s[i] === "[" && s[i + 1] === "[") { lk = 1; i += 1; continue; }
            if (s[i] === "]" && s[i + 1] === "]") { lk = 0; i += 1; continue; }
            plain.push(s[i]);
            tags.push(b | (it << 1) | (cd << 2) | (lk << 3));
        }
        return { text: plain.join(""), tags: tags };
    };
    T.stripInline = function (src) { return T.parseInline(src).text; };

    /* ---------- syntax colouring (js and shell are enough for the demo) ---------- */
    const KW = /^(async|function|await|const|let|var|return|if|else|throw|new|for|of|in|import|from|export|class|true|false|null|try|catch)$/;
    T.syntax = function (lang, line) {
        const out = [];
        let i = 0;
        const n = line.length;
        function push(text, role) { if (text) { out.push([text, role]); } }
        if (lang === "shell" || lang === "sh") {
            const m = /^(\$ )(.*)$/.exec(line);
            if (m) { push(m[1], "prompt"); line = m[2]; } else if (/^\s*#/.test(line)) { push(line, "com"); return out; }
            const words = line.split(/(\s+)/);
            let first = true;
            words.forEach(function (w) {
                if (/^\s*$/.test(w)) { push(w, "txt"); } else if (first) { push(w, "fn"); first = false; } else if (/^--?[\w-]+/.test(w)) { push(w, "flag"); } else if (/^["'].*["']$/.test(w)) { push(w, "str"); } else { push(w, "txt"); }
            });
            return out;
        }
        while (i < n) {
            const rest = line.slice(i);
            let m;
            if ((m = /^\/\/.*$/.exec(rest))) { push(m[0], "com"); i = n; }
            else if ((m = /^(["'`])(?:\\.|(?!\1).)*\1?/.exec(rest))) { push(m[0], "str"); i += m[0].length; }
            else if ((m = /^\d+(\.\d+)?/.exec(rest))) { push(m[0], "num"); i += m[0].length; }
            else if ((m = /^[A-Za-z_$][\w$]*/.exec(rest))) {
                const next = line.charAt(i + m[0].length);
                push(m[0], KW.test(m[0]) ? "kw" : next === "(" ? "fn" : "txt");
                i += m[0].length;
            } else { push(rest.charAt(0), "txt"); i += 1; }
        }
        return out;
    };

    /* ---------- table columns: natural width, shrunk (widest first) to fit `avail` cells ---------- */
    T.colWidths = function (cols, rows, avail) {
        const w = cols.map(function (c, k) { return Math.max(T.len(c.h), c.min || 0, rows.reduce(function (m, r) { return Math.max(m, T.len(T.stripInline(r[k]))); }, 0)); });
        let total = w.reduce(function (s, v) { return s + v; }, 0);
        while (total > avail) {
            let k = 0;
            w.forEach(function (v, i) { if (v > w[k]) { k = i; } });
            w[k] -= 1; total -= 1;
        }
        return w;
    };

    /* ---------- the Doc: a cursor going down a grid ---------- */
    function Doc(cols, rows, pal, style) {
        this.g = new T.Grid(cols, rows);
        this.cols = cols;
        this.pal = pal;
        this.st = style;
        this.y = 0;
        this.links = {};
        this.nextLink = 1;
        this.regions = [];
    }
    Doc.prototype.gap = function (n) { this.y += n === undefined ? 1 : n; };
    Doc.prototype.tone = function (kind) {
        const p = this.pal;
        const map = { ok: [p.ok, p.okSoft], warn: [p.warn, p.warnSoft], danger: [p.danger, p.dangerSoft], info: [p.info, p.infoSoft], accent: [p.accent, p.accentSoft], muted: [p.muted, p.alt] };
        const t = map[kind] || map.accent;
        return { fg: t[0], soft: t[1] };
    };
    Doc.prototype.attrOf = function (tag, base) {
        if (this.st.inlAttr) { return this.st.inlAttr(this, tag, base); }
        const a = { fg: base.fg, bg: base.bg, fl: base.fl || 0 };
        if (tag & 1) { a.fl |= T.BOLD; }
        if (tag & 2) { a.fl |= T.ITALIC; }
        if (tag & 4) { a.fg = this.pal.code; }
        if (tag & 8) { a.fg = this.pal.blue; a.fl |= T.UNDER; }
        return a;
    };
    /* write a paragraph of inline mark-up wrapped in `width` cells at the cursor; moves the cursor down, returns the line count */
    Doc.prototype.inline = function (x, width, src, base) {
        const p = T.parseInline(src);
        const chars = Array.from(p.text);
        const lines = T.wrap(p.text, width);
        const b = base || {};
        const self = this;
        lines.forEach(function (r, k) {
            for (let i = r[0]; i < r[1]; i += 1) { self.g.put(x + i - r[0], self.y + k, chars[i], self.attrOf(p.tags[i], b)); }
        });
        this.y += lines.length;
        return lines.length;
    };
    Doc.prototype.rows = function (x, width, src) { return T.wrap(T.stripInline(src), width).length; };
    /* the "copy" mark of a code block: a clickable run of cells (the link id), shows "copied" for a moment */
    Doc.prototype.copyMark = function (x, y, text, idle, done) {
        const id = this.nextLink;
        this.nextLink += 1;
        const IDLE = "⧉ copy ", DONE = "✓ copied";
        const g = this.g;
        function paint(label, attr) { g.text(x, y, label, Object.assign({}, attr, { lk: id })); }
        paint(IDLE, idle);
        this.links[id] = function (cell, screen) {
            if (XN.util && XN.util.copyText) { XN.util.copyText(text); }
            paint(DONE, done);
            screen.drawRows(y, y);
            setTimeout(function () { paint(IDLE, idle); screen.drawRows(y, y); }, 1400);
        };
        return IDLE.length;
    };
    /* a region of cells that animates: draw(grid, seconds, frame, region) */
    /* fps 0 = a still picture: drawn once now, never again */
    Doc.prototype.live = function (x, y, w, h, draw, fps, bg) {
        const reg = { x: x, y: y, w: w, h: h, draw: draw, fps: fps === undefined ? 12 : fps, bg: bg };
        if (reg.fps === 0) { draw(this.g, 0, 0, reg); } else { this.regions.push(reg); }
    };
    T.Doc = Doc;
})();
