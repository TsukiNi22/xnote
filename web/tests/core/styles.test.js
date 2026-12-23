/* Styles page test (node, no dependency): node web/tests/core/styles.test.js
   check.test.js only covers js/ and css/, so the styles page (web/styles.html + web/styles/) is checked here: syntax of every file, EN / FR parity
   of its strings, every literal key it uses exists, every file of styles.html exists, and the TTY engine (palette helpers, 3D projection,
   bars) plus every TTY style in both themes builds a grid with single-character cells that fits its columns. The component frames
   (styles/components.html) load existing POC files, and every component builds with the real shared code and the tiny DOM of dom-stub.js. */
"use strict";

const assert = require("assert");
const fs = require("fs");
const path = require("path");
const vm = require("vm");
const cp = require("child_process");
const stub = require("../dom-stub.js");

const ROOT = path.resolve(__dirname, "..", "..");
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
load("js/core/base/01-i18n.js");
["strings.js", "tty-core.js", "tty-art.js", "tty-doc.js", "tty-styles.js", "tty-demo.js"].forEach(function (f) { load("styles/" + f); });
const XN = sb.XN;
const T = XN.tty;

check("every file of styles/ parses", function () {
    files.forEach(function (f) { cp.execFileSync(process.execPath, ["--check", path.join(DIR, f)]); });
});

/* the src / href of a page, as paths relative to web/ */
function refsOf(page) {
    const html = fs.readFileSync(path.join(ROOT, page), "utf8");
    const out = [];
    html.replace(/(?:src|href)="([^"#]+)"/g, function (all, p) {
        if (/^(https?:)?\/\//.test(p)) { assert.fail("external reference in " + page + ": " + p); }
        out.push(path.posix.join(path.posix.dirname(page), p));
        return p;
    });
    return out;
}

check("styles.html and the component frame reference only existing files, and every styles/ file is used", function () {
    const refs = refsOf("styles.html").concat(refsOf("styles/components.html"));
    refs.forEach(function (p) { if (p !== "index.html") { assert.ok(fs.existsSync(path.join(ROOT, p)), "missing " + p); } });
    const frameUrl = /"(styles\/components\.html)\?/.exec(fs.readFileSync(path.join(DIR, "components.js"), "utf8"));
    assert.ok(frameUrl, "components.js opens the frame page");
    refs.push(frameUrl[1]);
    fs.readdirSync(DIR).forEach(function (f) { assert.ok(refs.indexOf("styles/" + f) >= 0, "styles/" + f + " is not referenced"); });
    const html = fs.readFileSync(path.join(ROOT, "styles.html"), "utf8") + fs.readFileSync(path.join(DIR, "components.html"), "utf8");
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

/* ---- the component frames ---- */
/* one frame: the scripts of components.html in their own vm, then the boot with the query string of the iframe */
function frame(query) {
    const doc = stub.makeDocument();
    const host = doc.createElement("main");
    host.id = "demo";
    doc.body.appendChild(host);
    doc.addEventListener = function (type, fn) { stub.Element.prototype.addEventListener.call(doc, type, fn); };
    const store = {};
    const queue = [];
    const moved = { count: 0 };
    class FrameElement extends stub.Element {}
    FrameElement.prototype.scrollIntoView = function () { moved.count += 1; };
    ["createElement", "createElementNS"].forEach(function (name) {
        const make = doc[name];
        doc[name] = function () { const e = make.apply(doc, arguments); Object.setPrototypeOf(e, FrameElement.prototype); return e; };
    });
    const win = {
        document: doc, console: console, Date: Date, Math: Math, JSON: JSON, Intl: Intl, URLSearchParams: URLSearchParams, Uint8Array: Uint8Array, Uint32Array: Uint32Array, TextEncoder: TextEncoder,
        Node: stub.Node, Element: FrameElement, HTMLElement: FrameElement, Text: stub.Text,
        location: { search: query, hash: "" }, navigator: { language: "en" }, innerWidth: 1140, innerHeight: 800, scrollX: 0, scrollY: 0,
        localStorage: { getItem: function (k) { return k in store ? store[k] : null; }, setItem: function (k, v) { store[k] = String(v); } },
        sessionStorage: { getItem: function () { return null; }, setItem: function () {} },
        matchMedia: function () { return { matches: false, addEventListener: function () {} }; },
        setTimeout: function (f) { queue.push(f); return queue.length; }, clearTimeout: function () {}, requestAnimationFrame: function () { return 0; },
        addEventListener: function () {}, removeEventListener: function () {},
        Event: function Event(type, init) { Object.assign(this, { type: type, preventDefault: function () {}, stopPropagation: function () {} }, init || {}); },
    };
    win.window = win;
    vm.createContext(win);
    refsOf("styles/components.html").filter(function (p) { return /\.js$/.test(p); }).forEach(function (p) { vm.runInContext(fs.readFileSync(path.join(ROOT, p), "utf8"), win, { filename: p }); });
    return { XN: win.XN, doc: doc, moved: moved, all: function (sel) { return doc.body.querySelectorAll(sel); }, text: function () { return doc.body.textContent; } };
}

check("the component list of the styles page is the one of the frame, with a name and a text each", function () {
    const sandbox = { window: { XN: { h: function () {}, t: function () {} } } };
    vm.createContext(sandbox);
    vm.runInContext(fs.readFileSync(path.join(DIR, "components.js"), "utf8"), sandbox);
    const C = sandbox.window.XN.components;
    const ids = frame("?c=rating").XN.cmpDemo.IDS;
    assert.strictEqual(C.IDS.join(","), ids.join(","));
    ids.forEach(function (id) { assert.ok(XN.i18n.has("cmp." + id + ".name") && XN.i18n.has("cmp." + id + ".desc"), "texts of " + id); });
    C.LIST.forEach(function (c) { assert.ok(c.height >= 200 && c.api, "height and API of " + c.id); });
    assert.strictEqual(C.src("link", "dark", "fr"), "styles/components.html?c=link&theme=dark&lang=fr&mode=notebook&level=open");
});

/* what each frame must show once booted */
const SHOWN = {
    search: [".searchfield input", ".xs-pop .xs-item", ".xs-item mark", ".list .row"],
    palette: [".pal-back .pal-item", ".pal-preview h3", ".pal-facets .chip", ".cmp-block .btn"],
    link: [".xl-tag[data-state=ok]", ".xl-tag[data-state=redirect]", ".xl-tag[data-state=slow]", ".xl-tag[data-state=gone]", ".xl-tag[data-state=dead]", ".xl-tag[data-state=archived]", ".xl-card .btn"],
    content: [".ml .lang-tag", ".ml-editor .ml-tabs", ".ml-editor textarea", ".ml-universal input"],
    author: [".field input", ".edited-by", ".xs-pop .xs-item"],
    archive: [".modal-back .arc", ".arc-items li", ".arc-notice.warn", ".modal-foot .btn.primary"],
    rating: [".rating button.star.on", ".rating[role=img] span.star", "button[aria-pressed=true]", ".is-gold"],
    graph: [".gv-svg .gv-node", ".gv-node.sel", ".gv-plane[display=inline]", ".gv-plane[display=none]", ".gv-badge", ".gv-label", "svg.gv-model .gv-wire"],
};

["en", "fr"].forEach(function (lang) {
    ["light", "dark"].forEach(function (theme) {
        check("component frames build in " + lang + " / " + theme + " with the shared code, without taking the focus or scrolling", function () {
            Object.keys(SHOWN).forEach(function (id) {
                const f = frame("?c=" + id + "&theme=" + theme + "&lang=" + lang + "&mode=notebook&level=open");
                assert.strictEqual(f.doc.documentElement.getAttribute("data-theme"), theme, id + " theme");
                assert.strictEqual(f.XN.i18n.lang, lang, id + " language");
                SHOWN[id].forEach(function (sel) { assert.ok(f.all(sel).length, id + " (" + lang + "): nothing matches " + sel); });
                assert.ok(!/⟦/.test(f.text()), id + " has a missing string: " + (/⟦[^⟧]*⟧/.exec(f.text()) || [""])[0]);
                assert.strictEqual(f.doc.activeElement, f.doc.body, id + " moved the focus at load");
                assert.strictEqual(f.moved.count, 0, id + " scrolled at load");
            });
        });
    });
});
