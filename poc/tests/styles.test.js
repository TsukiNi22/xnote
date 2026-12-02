/* Styles page test (node, no dependency): node poc/tests/styles.test.js
   check.js only covers js/ and css/, so the styles page (poc/styles.html + poc/styles/) is checked here: syntax of every file, EN / FR parity
   of its strings, every literal key it uses exists, every file of styles.html exists, and the TTY engine (palette helpers, 3D projection,
   bars) plus every TTY style in both themes builds a grid with single-character cells that fits its columns. */
"use strict";

const assert = require("assert");
const fs = require("fs");
const path = require("path");
const vm = require("vm");
const cp = require("child_process");

const ROOT = path.resolve(__dirname, "..");
const DIR = path.join(ROOT, "styles");

function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}
const files = fs.readdirSync(DIR).filter(function (f) { return f.endsWith(".js"); }).sort();

/* the TTY engine and the strings, in a vm (no DOM needed to build a grid) */
const sb = { console: console, Math: Math, JSON: JSON, Array: Array, Object: Object, String: String, Number: Number, Uint8Array: Uint8Array, Uint16Array: Uint16Array, Date: Date, setTimeout: setTimeout,
    performance: { now: function () { return 0; } }, document: { addEventListener: function () {}, hidden: false, documentElement: { setAttribute: function () {} } }, navigator: {}, addEventListener: function () {}, requestAnimationFrame: function () { return 0; },
    matchMedia: function () { return { matches: false, addEventListener: function () {} }; } };
sb.window = sb;
sb.XN = {};
vm.createContext(sb);
sb.XN.util = { rng: function (seed) { let a = (seed | 0) || 1; return function () { a = (a * 16807) % 2147483647; return a / 2147483647; }; } };
const load = function (rel) { vm.runInContext(fs.readFileSync(path.join(ROOT, rel), "utf8"), sb, { filename: rel }); };
load("js/core/01-i18n.js");
["strings.js", "tty-core.js", "tty-art.js", "tty-doc.js", "tty-styles.js", "tty-demo.js"].forEach(function (f) { load("styles/" + f); });
const XN = sb.XN;
const T = XN.tty;

check("every file of styles/ parses", function () {
    files.forEach(function (f) { cp.execFileSync(process.execPath, ["--check", path.join(DIR, f)]); });
});

check("styles.html references only existing files, and every styles/ file is used", function () {
    const html = fs.readFileSync(path.join(ROOT, "styles.html"), "utf8");
    const refs = [];
    html.replace(/(?:src|href)="([^"#]+)"/g, function (all, p) { refs.push(p); return all; });
    refs.forEach(function (p) { if (/^(https?:)?\/\//.test(p)) { assert.fail("external reference: " + p); } if (!/^index\.html$/.test(p)) { assert.ok(fs.existsSync(path.join(ROOT, p)), "missing " + p); } });
    fs.readdirSync(DIR).forEach(function (f) { assert.ok(refs.indexOf("styles/" + f) >= 0, "styles/" + f + " is not referenced by styles.html"); });
    assert.ok(!/eval\(|new Function|import\s*\(|type="module"/.test(files.map(function (f) { return fs.readFileSync(path.join(DIR, f), "utf8"); }).join("\n") + html), "no eval / module");
});

check("EN and FR have the same keys and the same {placeholders}", function () {
    const res = XN.i18n.check();
    assert.strictEqual(res.missingFr.join(","), "", "missing in FR");
    assert.strictEqual(res.missingEn.join(","), "", "missing in EN");
    const en = {};
    const fr = {};
    const src = fs.readFileSync(path.join(DIR, "strings.js"), "utf8");
    const grab = function (block, into) { block.replace(/"([\w.]+)": "((?:[^"\\]|\\.)*)"/g, function (all, k, v) { into[k] = v; return all; }); };
    const iEn = src.indexOf("en: {"), iFr = src.indexOf("fr: {");
    grab(src.slice(iEn, iFr), en);
    grab(src.slice(iFr), fr);
    const ph = function (s) { return (s.match(/\{\w+\}/g) || []).sort().join(","); };
    Object.keys(en).forEach(function (k) { assert.ok(fr[k] !== undefined, "no FR for " + k); assert.strictEqual(ph(fr[k]), ph(en[k]), "placeholders of " + k); });
    assert.ok(Object.keys(en).length > 150, "the strings were read");
});

check("every key used by the styles/ files exists (literals and prefixes)", function () {
    const keys = {};
    const src = fs.readFileSync(path.join(DIR, "strings.js"), "utf8");
    src.replace(/"([\w.]+)": "/g, function (all, k) { keys[k] = true; return all; });
    const all = Object.keys(keys);
    files.filter(function (f) { return f !== "strings.js"; }).forEach(function (f) {
        const text = fs.readFileSync(path.join(DIR, f), "utf8");
        text.replace(/\bt\("([\w.]+)"(\s*\+)?/g, function (m, k, plus) {
            if (plus) { assert.ok(all.some(function (x) { return x.indexOf(k) === 0; }), f + ": no key with the prefix " + k); } else { assert.ok(keys[k], f + ": unknown key " + k); }
            return m;
        });
    });
    /* the lists built from data: nav keys of gui.js, the style names */
    const gui = fs.readFileSync(path.join(DIR, "gui.js"), "utf8");
    gui.replace(/"(g\.nav\.[a-z]+)"/g, function (m, k) { assert.ok(keys[k], "unknown " + k); return m; });
    T.STYLE_IDS.forEach(function (id) { assert.ok(keys["tty.style." + id] && keys["tty.desc." + id], "names of the style " + id); });
    ["graphite", "console", "cluster", "ops"].forEach(function (id) { ["name", "desc", "src"].forEach(function (p) { assert.ok(keys["gui." + id + "." + p], "gui." + id + "." + p); }); });
});

check("xterm palette: 16 basic, the 6x6x6 cube, the grey ramp, and the nearest colour", function () {
    assert.strictEqual(T.xterm(16), "#000000");
    assert.strictEqual(T.xterm(231), "#ffffff");
    assert.strictEqual(T.xterm(196), "#ff0000");
    assert.strictEqual(T.xterm(232), "#080808");
    assert.strictEqual(T.xterm(255), "#eeeeee");
    assert.strictEqual(T.nearest256(255, 0, 0), 196);
    assert.strictEqual(T.nearest256(0, 0, 0), 16);
    assert.strictEqual(T.nearest256(128, 128, 128), 244);
    for (let i = 16; i < 256; i += 1) { const c = T.hexToRgb(T.xterm(i)); assert.strictEqual(T.nearest256(c[0], c[1], c[2]), i, "round trip " + i); }
    assert.strictEqual(T.mix("#000000", "#ffffff", 0.5), "#808080");
});

check("bars and sparklines", function () {
    const A = T.art;
    assert.strictEqual(JSON.stringify(A.hbar(0, 10)), JSON.stringify({ full: 0, part: "", rest: 10 }));
    assert.strictEqual(JSON.stringify(A.hbar(1, 10)), JSON.stringify({ full: 10, part: "", rest: 0 }));
    const b = A.hbar(0.5, 9);
    assert.strictEqual(b.full + (b.part ? 1 : 0) + b.rest, 9);
    assert.strictEqual(A.hbar(2, 4).full, 4);
    assert.strictEqual(A.spark([0, 7], 0, 7), "▁█");
    assert.strictEqual(A.vcell(0), " ");
    assert.strictEqual(A.vcell(8), "█");
    assert.strictEqual(A.vcell(4), "▄");
});

check("3D projection: the cube turns, stays in the box and keeps its 12 edges", function () {
    const A = T.art;
    const cube = A.SHAPES.cube;
    assert.strictEqual(cube.v.length, 8);
    assert.strictEqual(cube.e.length, 12);
    assert.strictEqual(A.SHAPES.icosahedron.v.length, 12);
    assert.strictEqual(A.SHAPES.icosahedron.e.length, 30);
    for (let k = 0; k < 40; k += 1) {
        const pts = A.project(cube, k * 0.31, k * 0.17, 30, 12);
        pts.forEach(function (p) { assert.ok(p.x >= 0 && p.x <= 60 && p.y >= 0 && p.y <= 48, "point inside the 60x48 dots: " + p.x + "," + p.y); });
    }
    const a = A.project(cube, 0.2, 0.1, 30, 12), b = A.project(cube, 0.9, 0.1, 30, 12);
    assert.ok(a.some(function (p, i) { return Math.abs(p.x - b[i].x) > 1; }), "it rotates");
});

check("the plasma loops: the frame 24 is the frame 0", function () {
    const A = T.art;
    const f = function (k) { return JSON.stringify([A.plasma(k * Math.PI * 2 / 24)(3, 5), A.plasma(k * Math.PI * 2 / 24)(20, 11)].map(function (c) { return c.map(function (v) { return Math.round(v * 1000) / 1000; }); })); };
    assert.strictEqual(f(0), f(24));
});

check("inline mark-up and the wrap", function () {
    const p = T.parseInline("a **b** //c// `d` [[e]]");
    assert.strictEqual(p.text, "a b c d e");
    assert.strictEqual(p.tags.join(","), "0,0,1,0,2,0,4,0,8");
    T.wrap("one two three four", 9).forEach(function (r) { assert.ok(r[1] - r[0] <= 9); });
    assert.strictEqual(T.colWidths([{ h: "a" }, { h: "bb" }], [["x".repeat(30), "y"]], 20).reduce(function (s, v) { return s + v; }, 0), 20);
});

["en", "fr"].forEach(function (lang) {
    check("TTY styles build in " + lang + " (every style, both themes): single-character cells, inside the grid, live regions drawn", function () {
        XN.i18n.set(lang);
        assert.strictEqual(T.STYLE_IDS.slice().sort().join(","), "phosphor,plain,powerline,rails,rounded");
        T.STYLE_IDS.forEach(function (id) {
            ["dark", "light"].forEach(function (th) {
                const b = T.build(id, th);
                const where = id + "/" + th;
                assert.strictEqual(b.grid.cols, T.COLS, where + " columns");
                assert.ok(b.grid.rows > 120 && b.grid.rows < 260, where + " rows " + b.grid.rows);
                b.grid.ch.forEach(function (c, i) { assert.strictEqual(Array.from(c).length, 1, where + " cell " + i + " is one character: " + JSON.stringify(c)); });
                const text = b.grid.toText(0, b.grid.rows - 1);
                assert.ok(!/⟦/.test(text), where + " has a missing string");
                assert.ok(/XNOTE|xnote/i.test(text), where + " has its title");
                ["Alex Example", "directory.example", "demo.xnote"].forEach(function (s) { assert.ok(text.indexOf(s) >= 0, where + " shows " + s); });
                assert.ok(b.doc.regions.length >= 10, where + " live regions " + b.doc.regions.length);
                b.doc.regions.forEach(function (r) { assert.ok(r.x >= 0 && r.y >= 0 && r.x + r.w <= T.COLS && r.y + r.h <= b.grid.rows, where + " region " + r.x + "," + r.y + " " + r.w + "x" + r.h); });
                assert.ok(Object.keys(b.doc.links).length >= 3, where + " has copy marks");
                /* a frame of every live region draws without throwing */
                b.doc.regions.forEach(function (r) { r.draw(b.grid, 0.5, 3, r); });
            });
        });
    });
});

check("the five TTY styles are really different from each other", function () {
    XN.i18n.set("en");
    const seen = {};
    T.STYLE_IDS.forEach(function (id) { seen[T.build(id, "dark").grid.toText(0, 40)] = id; });
    assert.strictEqual(Object.keys(seen).length, T.STYLE_IDS.length);
});

check("the GUI palettes: the four styles x two themes are defined in styles.css", function () {
    const css = fs.readFileSync(path.join(DIR, "styles.css"), "utf8");
    ["graphite", "console", "cluster", "ops"].forEach(function (id) {
        ["dark", "light"].forEach(function (th) { assert.ok(css.indexOf("[data-sty=\"" + id + "\"][data-th=\"" + th + "\"]") >= 0, id + " " + th); });
    });
    assert.ok(!/@import|url\(http|https?:\/\//.test(css), "no external resource");
});
