/* xnote POC - styles page: what a terminal can draw besides text. Pictures in half blocks (an upper half block with two colours =
   two pixels per cell, quantized to the xterm-256 palette like a real 256-colour terminal), an animation (plasma frames), a
   rotating wireframe (3D projected in JS, drawn in braille dots), charts (sparklines, braille lines, histograms, bars).
   Pure functions on a Grid, no DOM: the C++ version ports them one to one. */
(function () {
    "use strict";

    const XN = window.XN;
    const T = XN.tty;
    const A = (T.art = {});

    /* ---------- pictures: pixel(x, y) -> [r, g, b], drawn two pixels per cell ---------- */
    A.halfBlocks = function (g, x, y, cols, rows, pixel) {
        for (let r = 0; r < rows; r += 1) {
            for (let c = 0; c < cols; c += 1) {
                const top = pixel(c, 2 * r), bot = pixel(c, 2 * r + 1);
                g.put(x + c, y + r, "▀", { fg: T.xterm(T.nearest256(top[0], top[1], top[2])), bg: T.xterm(T.nearest256(bot[0], bot[1], bot[2])) });
            }
        }
    };
    function lerp(a, b, t) { return [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t]; }
    function dist(px, py, ax, ay, bx, by) {
        const dx = bx - ax, dy = by - ay;
        const t = Math.max(0, Math.min(1, ((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy)));
        return Math.hypot(px - (ax + t * dx), py - (ay + t * dy));
    }
    function inRound(px, py, x0, y0, x1, y1, r) {
        if (px < x0 || px > x1 || py < y0 || py > y1) { return false; }
        const cx = Math.max(x0 + r, Math.min(x1 - r, px)), cy = Math.max(y0 + r, Math.min(y1 - r, py));
        return Math.hypot(px - cx, py - cy) <= r;
    }
    /* the xsuite logo: a graphite tile, a signal-green screen with an X (square cap, miter) - 40 x 24 pixels */
    A.LOGO = { w: 40, h: 24 };
    A.logo = function (px, py) {
        const x = px + 0.5, y = py + 0.5;
        const bg = lerp([16, 19, 21], [11, 13, 15], y / 24);
        if (!inRound(x, y, 6, 1.5, 34, 22.5, 4)) { return bg; }
        if (!inRound(x, y, 6.8, 2.3, 33.2, 21.7, 3.4)) { return [42, 48, 53]; }
        const inScreen = x >= 9.5 && x <= 30.5 && y >= 5 && y <= 16.5;
        if (inScreen) {
            const border = x < 10.5 || x > 29.5 || y < 6 || y > 15.5;
            const pen = dist(x, y, 14, 8.6, 26, 13.4) < 0.95 || dist(x, y, 26, 8.6, 14, 13.4) < 0.95;
            if (border || pen) { return [61, 220, 151]; }
            return [11, 13, 15];
        }
        if (x >= 17 && x <= 23 && y >= 17 && y <= 19) { return [29, 34, 38]; }
        return lerp([29, 34, 38], [22, 26, 29], (y - 2) / 20);
    };
    /* a dusk landscape: sky, a signal-green moon, graphite hills - the 256-colour showcase (48 x 24 pixels) */
    A.SCENE = { w: 48, h: 24 };
    A.scene = function (px, py) {
        const x = px + 0.5, y = py + 0.5;
        const hill1 = 15 + 3.2 * Math.sin(x * 0.19 + 1) + 2 * Math.sin(x * 0.47);
        const hill2 = 18.5 + 2.2 * Math.sin(x * 0.3 + 4) + 1.2 * Math.sin(x * 0.8);
        if (y > hill2) { return lerp([24, 30, 28], [11, 13, 15], (y - hill2) / 6); }
        if (y > hill1) { return lerp([29, 38, 40], [22, 30, 30], (y - hill1) / 5); }
        const moon = Math.hypot(x - 36, y - 6);
        if (moon < 3.2) { return lerp([61, 220, 151], [180, 245, 215], Math.max(0, 1 - moon / 3.2)); }
        if (moon < 5.2) { return lerp([40, 110, 90], [24, 36, 58], (moon - 3.2) / 2); }
        const star = ((px * 7 + py * 13) % 41 === 0) && y < 9;
        if (star) { return [215, 218, 221]; }
        const t = y / hill1;
        return t < 0.6 ? lerp([14, 22, 44], [37, 52, 92], t / 0.6) : lerp([37, 52, 92], [240, 167, 66], (t - 0.6) / 0.4);
    };
    /* the animated picture of the "gif" demo: a plasma that cycles graphite -> green -> amber (whole multiples of t: it loops at 2 pi) */
    A.plasma = function (t) {
        return function (px, py) {
            const v = Math.sin(px * 0.31 + t) + Math.sin(py * 0.37 + t * 2) + Math.sin((px + py) * 0.2 + t) + Math.sin(Math.hypot(px - 18, py - 9) * 0.42 - t * 3);
            const k = (v + 4) / 8;
            return k < 0.5 ? lerp([16, 19, 21], [61, 220, 151], k * 2) : lerp([61, 220, 151], [240, 167, 66], (k - 0.5) * 2);
        };
    };
    A.SPINNER = ["⠋", "⠙", "⠹", "⠸", "⠼", "⠴", "⠦", "⠧", "⠇", "⠏"];

    /* ---------- braille canvas: 2 x 4 dots per cell ---------- */
    function Braille(cols, rows) {
        this.cols = cols;
        this.rows = rows;
        this.bits = new Uint8Array(cols * rows);
        this.col = new Array(cols * rows).fill(null);
    }
    const DOTBIT = [[0, 1, 2, 6], [3, 4, 5, 7]];
    Braille.prototype.plot = function (px, py, color) {
        px = Math.round(px); py = Math.round(py);
        if (px < 0 || py < 0 || px >= this.cols * 2 || py >= this.rows * 4) { return; }
        const i = (py >> 2) * this.cols + (px >> 1);
        this.bits[i] |= 1 << DOTBIT[px & 1][py & 3];
        if (color) { this.col[i] = color; }
    };
    Braille.prototype.line = function (x0, y0, x1, y1, color) {
        x0 = Math.round(x0); y0 = Math.round(y0); x1 = Math.round(x1); y1 = Math.round(y1);
        const dx = Math.abs(x1 - x0), dy = -Math.abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
        let err = dx + dy;
        for (let guard = 0; guard < 4000; guard += 1) {
            this.plot(x0, y0, color);
            if (x0 === x1 && y0 === y1) { break; }
            const e2 = 2 * err;
            if (e2 >= dy) { err += dy; x0 += sx; }
            if (e2 <= dx) { err += dx; y0 += sy; }
        }
    };
    /* write the dots into the grid at (x, y); `fg` is the colour of the cells that have no colour of their own */
    Braille.prototype.flush = function (g, x, y, fg, bg) {
        g.clear(x, y, this.cols, this.rows);
        if (bg) { g.fill(x, y, this.cols, this.rows, bg); }
        for (let r = 0; r < this.rows; r += 1) {
            for (let c = 0; c < this.cols; c += 1) {
                const i = r * this.cols + c;
                if (this.bits[i]) { g.put(x + c, y + r, String.fromCharCode(0x2800 + this.bits[i]), { fg: this.col[i] || fg }); }
            }
        }
    };
    A.Braille = Braille;

    /* ---------- 3D: wireframe shapes, rotated, projected in perspective, drawn in braille ---------- */
    function edgesOf(verts, len) {
        const out = [];
        for (let i = 0; i < verts.length; i += 1) {
            for (let j = i + 1; j < verts.length; j += 1) {
                const d = Math.hypot(verts[i][0] - verts[j][0], verts[i][1] - verts[j][1], verts[i][2] - verts[j][2]);
                if (Math.abs(d - len) < 0.01) { out.push([i, j]); }
            }
        }
        return out;
    }
    const CUBE_V = [];
    [-1, 1].forEach(function (a) { [-1, 1].forEach(function (b) { [-1, 1].forEach(function (c) { CUBE_V.push([a, b, c]); }); }); });
    const PHI = (1 + Math.sqrt(5)) / 2;
    const ICO_V = [];
    [-1, 1].forEach(function (a) { [-1, 1].forEach(function (b) { ICO_V.push([0, a, b * PHI]); ICO_V.push([a, b * PHI, 0]); ICO_V.push([b * PHI, 0, a]); }); });
    A.SHAPES = {
        cube: { v: CUBE_V, e: edgesOf(CUBE_V, 2), size: 1.0 },
        icosahedron: { v: ICO_V, e: edgesOf(ICO_V, 2), size: 0.72 },
    };
    A.project = function (shape, ay, ax, cols, rows) {
        const sy = Math.sin(ay), cy = Math.cos(ay), sx = Math.sin(ax), cx = Math.cos(ax);
        const scale = Math.min(cols * 2, rows * 4) * 0.5 * shape.size * 0.86;
        return shape.v.map(function (p) {
            const x1 = p[0] * cy + p[2] * sy, z1 = -p[0] * sy + p[2] * cy;
            const y2 = p[1] * cx - z1 * sx, z2 = p[1] * sx + z1 * cx;
            const f = 3.6 / (z2 + 4.2);
            return { x: cols + x1 * f * scale * 0.62, y: rows * 2 + y2 * f * scale * 0.62, z: z2 };
        });
    };
    /* draw a rotating shape: near edges bright, far edges dim (colours near / far) */
    A.wire = function (br, shapeName, t, near, far) {
        const shape = A.SHAPES[shapeName];
        const pts = A.project(shape, t * 0.9, t * 0.55, br.cols, br.rows);
        br.bits.fill(0);
        br.col.fill(null);
        shape.e.forEach(function (e) {
            const a = pts[e[0]], b = pts[e[1]];
            const k = Math.max(0, Math.min(1, ((a.z + b.z) / 2 + 1.8) / 3.6));
            br.line(a.x, a.y, b.x, b.y, T.mix(far, near, k));
        });
        return pts;
    };

    /* ---------- charts ---------- */
    A.SPARK = "▁▂▃▄▅▆▇█";
    A.spark = function (values, lo, hi) {
        const mn = lo === undefined ? Math.min.apply(null, values) : lo;
        const mx = hi === undefined ? Math.max.apply(null, values) : hi;
        return values.map(function (v) { return A.SPARK.charAt(Math.max(0, Math.min(7, Math.round((v - mn) / ((mx - mn) || 1) * 7)))); }).join("");
    };
    /* the cells of a horizontal bar of `frac` (0..1) in `width` cells: {full, part, rest} with eighths of a block */
    A.hbar = function (frac, width) {
        const eighths = Math.round(Math.max(0, Math.min(1, frac)) * width * 8);
        const full = Math.floor(eighths / 8), rem = eighths % 8;
        return { full: full, part: rem ? "▏▎▍▌▋▊▉".charAt(rem - 1) : "", rest: width - full - (rem ? 1 : 0) };
    };
    /* the character of a vertical bar cell: `eighths` of the cell filled from the bottom */
    A.vcell = function (eighths) { return eighths <= 0 ? " " : eighths >= 8 ? "█" : String.fromCharCode(0x2580 + eighths); };
    A.series = function (seed, n, base, amp) {
        const rnd = XN.util.rng(seed);
        const out = [];
        let v = base;
        for (let i = 0; i < n; i += 1) { v = Math.max(1, base + (v - base) * 0.7 + (rnd() - 0.5) * amp); out.push(v); }
        return out;
    };
    /* a braille line chart of several series in an area of cols x rows cells (min..max on the vertical axis) */
    A.lineChart = function (br, series, colors, min, max, shift) {
        br.bits.fill(0);
        br.col.fill(null);
        const w = br.cols * 2, h = br.rows * 4;
        series.forEach(function (s, k) {
            let px = null, py = null;
            for (let i = 0; i < w; i += 1) {
                const pos = ((i + (shift || 0)) / (w - 1)) * (s.length - 1);
                const a = Math.floor(pos) % s.length, b = (a + 1) % s.length;
                const v = s[a] + (s[b] - s[a]) * (pos - Math.floor(pos));
                const y = (h - 1) - (v - min) / ((max - min) || 1) * (h - 1);
                if (px !== null) { br.line(px, py, i, y, colors[k]); } else { br.plot(i, y, colors[k]); }
                px = i; py = y;
            }
        });
    };
})();
