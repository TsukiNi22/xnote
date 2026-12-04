/* xnote POC - styles page: TTY core. A terminal is a fixed grid of cells (one character, one foreground, one background, a few
   flags per cell), drawn on a canvas the way a real terminal does: one cell = one fixed box, the blocks / braille / box lines
   are drawn as shapes so the cells always touch. No HTML widgets. The grid is the model the C++ version will fill (same idea:
   cols x rows of cells), the canvas is only its picture. Also: the xterm-256 palette, the animation loop (stops when the page is
   hidden or the terminal is out of view, and when the user asks for reduced motion). */
(function () {
    "use strict";

    const XN = window.XN;
    const T = (XN.tty = XN.tty || {});

    /* ---------- xterm-256 palette (the 16 basic colours are the ones of xcluster's tty page) ---------- */
    const BASIC = [0x000000, 0xcd3131, 0x0dbc79, 0xe5e510, 0x2472c8, 0xbc3fbc, 0x11a8cd, 0xe5e5e5, 0x666666, 0xf14c4c, 0x23d18b, 0xf5f543, 0x3b8eea, 0xd670d6, 0x29b8db, 0xffffff];
    const LEVELS = [0, 95, 135, 175, 215, 255];
    function hex6(n) { return "#" + ("000000" + n.toString(16)).slice(-6); }
    T.xterm = function (i) {
        if (i < 16) { return hex6(BASIC[i]); }
        if (i < 232) { const n = i - 16; return hex6((LEVELS[Math.floor(n / 36)] << 16) | (LEVELS[Math.floor(n / 6) % 6] << 8) | LEVELS[n % 6]); }
        const g = 8 + (i - 232) * 10;
        return hex6((g << 16) | (g << 8) | g);
    };
    function nearLevel(v) { let best = 0; for (let i = 1; i < 6; i += 1) { if (Math.abs(LEVELS[i] - v) < Math.abs(LEVELS[best] - v)) { best = i; } } return best; }
    /* the nearest of the 240 colours 16..255 of an (r, g, b): what a 256-colour terminal would show */
    T.nearest256 = function (r, g, b) {
        const ri = nearLevel(r), gi = nearLevel(g), bi = nearLevel(b);
        const cube = 16 + 36 * ri + 6 * gi + bi;
        const cd = Math.pow(LEVELS[ri] - r, 2) + Math.pow(LEVELS[gi] - g, 2) + Math.pow(LEVELS[bi] - b, 2);
        const avg = Math.round((r + g + b) / 3);
        const gi2 = Math.max(0, Math.min(23, Math.round((avg - 8) / 10)));
        const gv = 8 + gi2 * 10;
        const gd = Math.pow(gv - r, 2) + Math.pow(gv - g, 2) + Math.pow(gv - b, 2);
        return gd < cd ? 232 + gi2 : cube;
    };
    T.hexToRgb = function (hex) { const n = parseInt(hex.slice(1), 16); return [(n >> 16) & 255, (n >> 8) & 255, n & 255]; };
    T.rgbToHex = function (r, g, b) { return hex6((Math.round(r) << 16) | (Math.round(g) << 8) | Math.round(b)); };
    T.mix = function (a, b, t) {
        const x = T.hexToRgb(a), y = T.hexToRgb(b);
        return T.rgbToHex(x[0] + (y[0] - x[0]) * t, x[1] + (y[1] - x[1]) * t, x[2] + (y[2] - x[2]) * t);
    };

    /* ---------- flags of a cell ---------- */
    T.BOLD = 1; T.DIM = 2; T.ITALIC = 4; T.UNDER = 8; T.STRIKE = 16;

    /* ---------- the grid ---------- */
    function Grid(cols, rows) {
        this.cols = cols;
        this.rows = rows;
        const n = cols * rows;
        this.ch = new Array(n).fill(" ");
        this.fg = new Array(n).fill(null);
        this.bg = new Array(n).fill(null);
        this.fl = new Uint8Array(n);
        this.lk = new Uint16Array(n);
        this.used = -1;
    }
    /* put one character; a = {fg, bg, fl, lk}: fg null = default colour, bg undefined = keep what is under the character */
    Grid.prototype.put = function (x, y, ch, a) {
        if (x < 0 || y < 0 || x >= this.cols || y >= this.rows) { return; }
        const i = y * this.cols + x;
        this.ch[i] = ch;
        this.fg[i] = a && a.fg ? a.fg : null;
        if (a && a.bg !== undefined) { this.bg[i] = a.bg; }
        this.fl[i] = a && a.fl ? a.fl : 0;
        this.lk[i] = a && a.lk ? a.lk : 0;
        if (y > this.used) { this.used = y; }
    };
    /* write a string from (x, y); returns the x after the last character */
    Grid.prototype.text = function (x, y, str, a) {
        const chars = Array.from(String(str));
        for (let k = 0; k < chars.length; k += 1) { this.put(x + k, y, chars[k], a); }
        return x + chars.length;
    };
    Grid.prototype.fill = function (x, y, w, h, bg) {
        for (let j = 0; j < h; j += 1) {
            for (let i = 0; i < w; i += 1) {
                const cx = x + i, cy = y + j;
                if (cx < 0 || cy < 0 || cx >= this.cols || cy >= this.rows) { continue; }
                this.bg[cy * this.cols + cx] = bg;
                if (cy > this.used) { this.used = cy; }
            }
        }
    };
    Grid.prototype.clear = function (x, y, w, h) {
        for (let j = 0; j < h; j += 1) {
            for (let i = 0; i < w; i += 1) {
                const cx = x + i, cy = y + j;
                if (cx < 0 || cy < 0 || cx >= this.cols || cy >= this.rows) { continue; }
                const k = cy * this.cols + cx;
                this.ch[k] = " "; this.fg[k] = null; this.bg[k] = null; this.fl[k] = 0; this.lk[k] = 0;
            }
        }
    };
    Grid.prototype.row = function (y) { return this.ch.slice(y * this.cols, (y + 1) * this.cols).join(""); };
    Grid.prototype.toText = function (y0, y1) {
        const out = [];
        for (let y = y0 || 0; y <= (y1 === undefined ? this.used : y1); y += 1) { out.push(this.row(y).replace(/\s+$/, "")); }
        return out.join("\n");
    };
    /* a copy of the first `rows` rows (the grid is first drawn tall, then cut to what was used) */
    Grid.prototype.crop = function (rows) {
        const g = new Grid(this.cols, rows);
        const n = this.cols * rows;
        for (let i = 0; i < n; i += 1) { g.ch[i] = this.ch[i]; g.fg[i] = this.fg[i]; g.bg[i] = this.bg[i]; g.fl[i] = this.fl[i]; g.lk[i] = this.lk[i]; }
        g.used = Math.min(this.used, rows - 1);
        return g;
    };
    T.Grid = Grid;

    /* ---------- text helpers (every character used is one cell wide) ---------- */
    T.len = function (s) { return Array.from(String(s)).length; };
    T.pad = function (s, w, align) {
        const n = Math.max(0, w - T.len(s));
        if (align === "right") { return " ".repeat(n) + s; }
        if (align === "center") { return " ".repeat(Math.floor(n / 2)) + s + " ".repeat(n - Math.floor(n / 2)); }
        return s + " ".repeat(n);
    };
    T.cut = function (s, w) {
        const c = Array.from(String(s));
        return c.length <= w ? s : c.slice(0, Math.max(0, w - 1)).join("") + "…";
    };
    /* word wrap: the [start, end) ranges (in characters) of the lines of `text` for a width */
    T.wrap = function (text, width) {
        const chars = Array.from(String(text));
        const lines = [];
        let start = 0;
        while (start < chars.length) {
            while (start < chars.length && chars[start] === " " && lines.length) { start += 1; }
            if (start >= chars.length) { break; }
            let end = Math.min(chars.length, start + width);
            if (end < chars.length) {
                let cut = end;
                while (cut > start && chars[cut] !== " ") { cut -= 1; }
                if (cut > start) { end = cut; }
            }
            lines.push([start, end]);
            start = end;
        }
        return lines.length ? lines : [[0, 0]];
    };

    /* ---------- the picture of a grid on a canvas ---------- */
    const FONT = "\"JetBrains Mono\", \"DejaVu Sans Mono\", \"Noto Sans Mono\", ui-monospace, SFMono-Regular, Menlo, Consolas, monospace";
    const BRAILLE_DOT = [[0, 0], [0, 1], [0, 2], [1, 0], [1, 1], [1, 2], [0, 3], [1, 3]];
    /* light / heavy lines: [up, right, down, left] weights; rounded corners are arcs */
    const LINES = {};
    [["─", [0, 1, 0, 1]], ["│", [1, 0, 1, 0]], ["┌", [0, 1, 1, 0]], ["┐", [0, 0, 1, 1]], ["└", [1, 1, 0, 0]], ["┘", [1, 0, 0, 1]], ["├", [1, 1, 1, 0]], ["┤", [1, 0, 1, 1]], ["┬", [0, 1, 1, 1]], ["┴", [1, 1, 0, 1]], ["┼", [1, 1, 1, 1]],
        ["━", [0, 2, 0, 2]], ["┃", [2, 0, 2, 0]], ["┏", [0, 2, 2, 0]], ["┓", [0, 0, 2, 2]], ["┗", [2, 2, 0, 0]], ["┛", [2, 0, 0, 2]], ["┣", [2, 2, 2, 0]], ["┫", [2, 0, 2, 2]], ["┳", [0, 2, 2, 2]], ["┻", [2, 2, 0, 2]], ["╋", [2, 2, 2, 2]],
        ["╭", [0, 1, 1, 0]], ["╮", [0, 0, 1, 1]], ["╰", [1, 1, 0, 0]], ["╯", [1, 0, 0, 1]]].forEach(function (e) { LINES[e[0]] = e[1]; });
    const ROUND = { "╭": 1, "╮": 1, "╰": 1, "╯": 1 };

    function Screen(canvas, grid, pal, opts) {
        this.canvas = canvas;
        this.grid = grid;
        this.pal = pal;
        this.opts = opts || {};
        this.ctx = canvas.getContext("2d");
        this.live = [];
        this.links = {};
        this.flash = {};
        this.visible = true;
        this.t0 = performance.now();
        this.fontPx = this.opts.fontPx || 15;
        this.glow = !!this.opts.glow;
        this.layout();
    }
    Screen.prototype.layout = function () {
        const ctx = this.ctx;
        ctx.font = this.fontPx + "px " + FONT;
        const m = ctx.measureText("M");
        this.cellW = m.width || this.fontPx * 0.6;
        const asc = m.fontBoundingBoxAscent || this.fontPx * 0.95;
        const desc = m.fontBoundingBoxDescent || this.fontPx * 0.3;
        this.cellH = Math.ceil(asc + desc);
        this.dpr = window.devicePixelRatio || 1;
        const cssW = this.grid.cols * this.cellW, cssH = this.grid.rows * this.cellH;
        this.canvas.width = Math.ceil(cssW * this.dpr);
        this.canvas.height = Math.ceil(cssH * this.dpr);
        this.canvas.style.aspectRatio = cssW + " / " + cssH;
        this.canvas.style.width = cssW + "px";
        this.cssW = cssW;
        this.cssH = cssH;
        this.drawAll();
    };
    Screen.prototype.X = function (c) { return Math.round(c * this.cellW * this.dpr) / this.dpr; };
    Screen.prototype.Y = function (r) { return r * this.cellH; };
    Screen.prototype.drawAll = function () { this.drawRows(0, this.grid.rows - 1); };
    Screen.prototype.drawRows = function (y0, y1) {
        const ctx = this.ctx, g = this.grid, pal = this.pal;
        ctx.setTransform(this.dpr, 0, 0, this.dpr, 0, 0);
        ctx.textBaseline = "alphabetic";
        ctx.textAlign = "center";
        let cur = "";
        for (let y = Math.max(0, y0); y <= Math.min(g.rows - 1, y1); y += 1) {
            const top = this.Y(y), h = this.cellH;
            ctx.globalAlpha = 1;
            ctx.fillStyle = pal.bg;
            ctx.fillRect(0, top, this.cssW, h);
            let x = 0;
            while (x < g.cols) {
                const bg = g.bg[y * g.cols + x];
                let e = x + 1;
                while (e < g.cols && g.bg[y * g.cols + e] === bg) { e += 1; }
                if (bg) { ctx.fillStyle = bg; ctx.fillRect(this.X(x), top, this.X(e) - this.X(x), h); }
                x = e;
            }
            for (let c = 0; c < g.cols; c += 1) {
                const i = y * g.cols + c;
                const ch = g.ch[i];
                const fl = g.fl[i];
                if (ch === " " && !(fl & T.UNDER)) { continue; }
                const fg = g.fg[i] || pal.fg;
                const x0 = this.X(c), x1 = this.X(c + 1);
                ctx.globalAlpha = fl & T.DIM ? 0.6 : 1;
                ctx.fillStyle = fg;
                ctx.strokeStyle = fg;
                if (ch !== " " && !this.shape(ch, x0, top, x1, top + h, fg, g.bg[i] || pal.bg)) {
                    const font = (fl & T.ITALIC ? "italic " : "") + (fl & T.BOLD ? "700 " : "400 ") + this.fontPx + "px " + FONT;
                    if (font !== cur) { ctx.font = font; cur = font; }
                    if (this.glow) { ctx.shadowColor = fg; ctx.shadowBlur = 4; }
                    ctx.fillText(ch, (x0 + x1) / 2, top + h - Math.round(h * 0.26));
                    if (this.glow) { ctx.shadowBlur = 0; }
                }
                if (fl & T.UNDER) { ctx.fillRect(x0, top + h - 2, x1 - x0, 1); }
                if (fl & T.STRIKE) { ctx.fillRect(x0, top + Math.round(h / 2), x1 - x0, 1); }
            }
        }
        ctx.globalAlpha = 1;
    };
    /* the characters drawn as shapes (blocks, braille, light / heavy / rounded lines, powerline caps); false = a font glyph */
    Screen.prototype.shape = function (ch, x0, y0, x1, y1, fg, bg) {
        const ctx = this.ctx;
        const code = ch.codePointAt(0);
        const w = x1 - x0, h = y1 - y0;
        if (code >= 0x2800 && code <= 0x28ff) {
            const bits = code - 0x2800;
            const r = Math.max(1, Math.min(w, h) * 0.13);
            for (let b = 0; b < 8; b += 1) {
                if (!(bits & (1 << b))) { continue; }
                ctx.beginPath();
                ctx.arc(x0 + w * (0.3 + 0.4 * BRAILLE_DOT[b][0]), y0 + h * (0.125 + 0.25 * BRAILLE_DOT[b][1]), r, 0, 6.2832);
                ctx.fill();
            }
            return true;
        }
        if (code >= 0x2580 && code <= 0x259f) {
            if (code === 0x2580) { ctx.fillRect(x0, y0, w, Math.round(h / 2)); }
            else if (code <= 0x2588) { const n = code - 0x2580; const hh = Math.round(h * n / 8); ctx.fillRect(x0, y1 - hh, w, hh); }
            else if (code <= 0x258f) { const n = 8 - (code - 0x2588); ctx.fillRect(x0, y0, Math.round(w * n / 8), h); }
            else if (code === 0x2590) { ctx.fillRect(x0 + Math.round(w / 2), y0, w - Math.round(w / 2), h); }
            else if (code <= 0x2593) { const a = ctx.globalAlpha; ctx.globalAlpha = a * (0.25 * (code - 0x2590)); ctx.fillRect(x0, y0, w, h); ctx.globalAlpha = a; }
            else if (code === 0x2594) { ctx.fillRect(x0, y0, w, Math.max(1, Math.round(h / 8))); }
            else if (code === 0x2595) { ctx.fillRect(x1 - Math.max(1, Math.round(w / 8)), y0, Math.max(1, Math.round(w / 8)), h); }
            else {
                const Q = { 0x2596: 4, 0x2597: 8, 0x2598: 1, 0x2599: 13, 0x259a: 9, 0x259b: 7, 0x259c: 11, 0x259d: 2, 0x259e: 6, 0x259f: 14 }[code] || 0;
                const mx = x0 + Math.round(w / 2), my = y0 + Math.round(h / 2);
                if (Q & 1) { ctx.fillRect(x0, y0, mx - x0, my - y0); }
                if (Q & 2) { ctx.fillRect(mx, y0, x1 - mx, my - y0); }
                if (Q & 4) { ctx.fillRect(x0, my, mx - x0, y1 - my); }
                if (Q & 8) { ctx.fillRect(mx, my, x1 - mx, y1 - my); }
            }
            return true;
        }
        if (LINES[ch]) {
            const arms = LINES[ch];
            const lw = Math.max(1, Math.round(h / 14)) * (arms.indexOf(2) >= 0 ? 2 : 1);
            const cx = Math.round((x0 + x1) / 2), cy = Math.round((y0 + y1) / 2);
            ctx.lineWidth = lw;
            ctx.lineCap = "butt";
            if (ROUND[ch]) {
                const rad = Math.min(w, h) / 2;
                const dx = arms[1] ? 1 : -1, dy = arms[2] ? 1 : -1;
                ctx.beginPath();
                ctx.moveTo(cx + dx * w / 2, cy);
                ctx.lineTo(cx + dx * rad, cy);
                ctx.arcTo(cx, cy, cx, cy + dy * rad, rad);
                ctx.lineTo(cx, cy + dy * h / 2);
                ctx.stroke();
                return true;
            }
            const half = lw / 2;
            if (arms[0]) { ctx.fillRect(cx - half, y0, lw, cy - y0 + half); }
            if (arms[2]) { ctx.fillRect(cx - half, cy - half, lw, y1 - cy + half); }
            if (arms[1]) { ctx.fillRect(cx - half, cy - half, x1 - cx + half, lw); }
            if (arms[3]) { ctx.fillRect(x0, cy - half, cx - x0 + half, lw); }
            return true;
        }
        if (code >= 0xe0b0 && code <= 0xe0b6) {
            ctx.beginPath();
            if (code === 0xe0b0) { ctx.moveTo(x0, y0); ctx.lineTo(x1, (y0 + y1) / 2); ctx.lineTo(x0, y1); ctx.closePath(); ctx.fill(); }
            else if (code === 0xe0b2) { ctx.moveTo(x1, y0); ctx.lineTo(x0, (y0 + y1) / 2); ctx.lineTo(x1, y1); ctx.closePath(); ctx.fill(); }
            else if (code === 0xe0b1) { ctx.lineWidth = 1.2; ctx.moveTo(x0, y0); ctx.lineTo(x1, (y0 + y1) / 2); ctx.lineTo(x0, y1); ctx.stroke(); }
            else if (code === 0xe0b3) { ctx.lineWidth = 1.2; ctx.moveTo(x1, y0); ctx.lineTo(x0, (y0 + y1) / 2); ctx.lineTo(x1, y1); ctx.stroke(); }
            else if (code === 0xe0b4) { ctx.ellipse(x0, (y0 + y1) / 2, w, h / 2, 0, -1.5708, 1.5708); ctx.closePath(); ctx.fill(); }
            else if (code === 0xe0b6) { ctx.ellipse(x1, (y0 + y1) / 2, w, h / 2, 0, 1.5708, 4.7124); ctx.closePath(); ctx.fill(); }
            else { return false; }
            return true;
        }
        return false;
    };
    /* the cell under a mouse event, or null */
    Screen.prototype.cellAt = function (ev) {
        const r = this.canvas.getBoundingClientRect();
        if (!r.width || !r.height) { return null; }
        const x = Math.floor((ev.clientX - r.left) / r.width * this.grid.cols);
        const y = Math.floor((ev.clientY - r.top) / r.height * this.grid.rows);
        return x >= 0 && y >= 0 && x < this.grid.cols && y < this.grid.rows ? { x: x, y: y } : null;
    };

    /* ---------- live regions: a rectangle of cells redrawn by draw(grid, seconds, frame) at a given rate ---------- */
    Screen.prototype.addLive = function (reg) {
        reg.last = -1e9;
        reg.frame = 0;
        this.live.push(reg);
        this.step(reg, 0);
    };
    Screen.prototype.step = function (reg, sec) {
        reg.draw(this.grid, sec, reg.frame, reg);
        reg.frame += 1;
        this.drawRows(reg.y, reg.y + reg.h - 1);
    };
    Screen.prototype.tick = function (now) {
        const sec = (now - this.t0) / 1000;
        for (let k = 0; k < this.live.length; k += 1) {
            const reg = this.live[k];
            if (now - reg.last >= 1000 / (reg.fps || 12)) { reg.last = now; this.step(reg, sec); }
        }
    };

    /* ---------- the animation loop: only terminals in view, only while the page is shown and motion is allowed ---------- */
    const screens = [];
    let raf = 0;
    let media = null;
    try { media = window.matchMedia("(prefers-reduced-motion: reduce)"); } catch (e) { media = null; }
    T.motion = { reduced: !!(media && media.matches), on: !(media && media.matches) };
    function running() { return T.motion.on && !document.hidden; }
    function loop(now) {
        raf = 0;
        if (!running()) { return; }
        let any = false;
        for (let k = 0; k < screens.length; k += 1) {
            const s = screens[k];
            if (s.visible && s.live.length && s.canvas.isConnected) { s.tick(now); any = true; }
        }
        if (any) { raf = requestAnimationFrame(loop); }
    }
    T.kick = function () { if (!raf && running()) { raf = requestAnimationFrame(loop); } };
    T.setMotion = function (on) { T.motion.on = !!on; if (on) { T.kick(); } };
    document.addEventListener("visibilitychange", T.kick);
    if (media && media.addEventListener) { media.addEventListener("change", function () { T.motion.reduced = media.matches; T.setMotion(!media.matches); }); }

    /* mount: a canvas for a grid; returns the Screen (links: id -> function, clicked on the cells that carry the id) */
    T.mount = function (canvas, grid, pal, opts) {
        const s = new Screen(canvas, grid, pal, opts);
        screens.push(s);
        try {
            const io = new IntersectionObserver(function (entries) { entries.forEach(function (en) { s.visible = en.isIntersecting; }); if (s.visible) { T.kick(); } });
            io.observe(canvas);
        } catch (e) { /* no observer: always visible */ }
        canvas.addEventListener("mousemove", function (ev) { const c = s.cellAt(ev); canvas.style.cursor = c && grid.lk[c.y * grid.cols + c.x] ? "pointer" : "default"; });
        canvas.addEventListener("click", function (ev) {
            const c = s.cellAt(ev);
            const id = c ? grid.lk[c.y * grid.cols + c.x] : 0;
            if (id && s.links[id]) { s.links[id](c, s); }
        });
        T.kick();
        return s;
    };
    T.unmount = function (s) { const k = screens.indexOf(s); if (k >= 0) { screens.splice(k, 1); } };
    T.count = function () { return screens.length; };
})();
