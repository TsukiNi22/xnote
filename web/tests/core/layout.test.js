/* Layout and Graphite test (node, no dependency): node web/tests/core/layout.test.js
   1. WCAG AA contrast (4.5:1) of every text pair of the tokens, light and dark;
   2. no style switch left (data-style, style-*.css links, a stored old "style" pref ignored), the styles page still has its own palettes;
   3. the layout primitives of XN.ui build the right structure, and the older helpers still work;
   4. ?theme / ?lang / ?view deep links;
   5. every --tty screen builds as rich blocks (both widths, both languages): single-character cells, live regions inside the grid. */
"use strict";

const assert = require("assert");
const fs = require("fs");
const path = require("path");
const boot = require("../boot.js");

const ROOT = path.resolve(__dirname, "..", "..");
function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}
const read = function (rel) { return fs.readFileSync(path.join(ROOT, rel), "utf8"); };

/* ---------- 1. contrast ---------- */
function tokens(block) {
    const out = {};
    block.replace(/--([\w-]+):\s*(#[0-9a-fA-F]{6})\b/g, function (m, k, v) { out[k] = v; return m; });
    return out;
}
function lum(hex) {
    const n = parseInt(hex.slice(1), 16);
    const f = function (c) { c /= 255; return c <= 0.03928 ? c / 12.92 : Math.pow((c + 0.055) / 1.055, 2.4); };
    return 0.2126 * f((n >> 16) & 255) + 0.7152 * f((n >> 8) & 255) + 0.0722 * f(n & 255);
}
function ratio(a, b) { const x = lum(a), y = lum(b); return (Math.max(x, y) + 0.05) / (Math.min(x, y) + 0.05); }
const css = read("css/tokens.css");
const light = tokens(css.slice(0, css.indexOf("@media")));
const dark = tokens(css.slice(css.indexOf(':root[data-theme="dark"]')));
const PAIRS = [["text", "bg"], ["text", "surface"], ["text", "sidebar"], ["text", "code-bg"], ["text", "accent-soft"], ["muted", "bg"], ["muted", "surface"], ["muted", "sidebar"], ["muted", "code-bg"], ["muted", "surface-head"],
    ["accent", "surface"], ["accent", "bg"], ["accent", "accent-soft"], ["accent-text", "accent"], ["accent-text", "accent-hover"], ["warn", "surface"], ["warn", "warn-soft"], ["danger", "surface"], ["danger", "danger-soft"], ["ok", "surface"], ["ok", "ok-soft"]];
[["light", light], ["dark", dark]].forEach(function (th) {
    check("contrast AA (4.5:1) of every text pair, " + th[0], function () {
        PAIRS.forEach(function (p) {
            assert.ok(th[1][p[0]] && th[1][p[1]], th[0] + " has --" + p[0] + " and --" + p[1]);
            const r = ratio(th[1][p[0]], th[1][p[1]]);
            assert.ok(r >= 4.5, th[0] + ": --" + p[0] + " on --" + p[1] + " is " + r.toFixed(2) + ":1");
        });
    });
});

/* ---------- 1b. focus and selection never change the size of an element, and the ring is never cut ---------- */
const STATE = /:focus(-visible|-within)?(?![\w-])|\.(on|sel|active|selected|now|is-active|kb-active)(?![\w-])|\[aria-(selected|current|pressed|checked)|\[data-active|:checked/;
const SIZING = /^(border|border-(top|right|bottom|left)|border(-(top|right|bottom|left))?-width|padding(-[a-z]+)?|margin(-[a-z]+)?|height|min-height|max-height|width|min-width|font|font-weight|font-size|line-height|letter-spacing)$/;
/* every "selector { declarations }" of a style sheet, the blocks of @media included */
function rules(text) {
    const out = [];
    text.replace(/\/\*[\s\S]*?\*\//g, "").replace(/([^{}]+)\{([^{}]*)\}/g, function (m, sel, body) {
        out.push({ selectors: sel.trim().split(/\s*,\s*/), decls: body.split(";").map(function (d) { return d.split(":")[0].trim(); }).filter(Boolean), body: body });
        return m;
    });
    return out;
}
const SHEETS = fs.readdirSync(path.join(ROOT, "css")).map(function (n) { return "css/" + n; }).concat(["styles/styles.css"]);
check("no focus or selected rule changes a size (border, padding, margin, height, width, font)", function () {
    const bad = [];
    SHEETS.forEach(function (file) {
        rules(read(file)).forEach(function (r) {
            const state = r.selectors.filter(function (s) { return STATE.test(s.replace(/:not\([^)]*\)/g, "")); });
            const sizing = r.decls.filter(function (d) { return SIZING.test(d); });
            if (state.length && sizing.length) { bad.push(file + ": " + state.join(", ") + " { " + sizing.join(", ") + " }"); }
        });
    });
    assert.deepStrictEqual(bad, [], "\n  " + bad.join("\n  "));
});
check("no focus ring drawn outside its element (a scroll container would cut it)", function () {
    const bad = [];
    SHEETS.forEach(function (file) {
        rules(read(file)).forEach(function (r) {
            if (!r.selectors.some(function (s) { return /:focus/.test(s); })) { return; }
            const offset = /outline-offset\s*:\s*([\d.]+)px/.exec(r.body);
            const shadow = /box-shadow\s*:\s*([^;]+)/.exec(r.body);
            const checkable = r.selectors.every(function (s) { return /\[type=("?)(checkbox|radio|range)\1\]|^a:not\(\[class\]\)/.test(s); });
            if (offset && Number(offset[1]) > (checkable ? 1 : 0)) { bad.push(file + ": " + r.selectors.join(", ") + " has an outer outline-offset"); }
            if (shadow && !/^\s*(inset|none|var\(--focus\))/.test(shadow[1])) { bad.push(file + ": " + r.selectors.join(", ") + " has an outer box-shadow"); }
        });
    });
    assert.deepStrictEqual(bad, [], "\n  " + bad.join("\n  "));
    assert.ok(/--focus:\s*inset /.test(read("css/tokens.css")), "--focus is an inset shadow");
    assert.ok(/:focus-visible \{ outline: 2px solid var\(--accent\); outline-offset: -2px; \}/.test(read("css/base.css")), "the global ring is inside the element");
});
check("every selector list of a style sheet is well formed (no rule swallowed by the next one)", function () {
    SHEETS.forEach(function (file) {
        const src = read(file).replace(/\/\*[\s\S]*?\*\//g, "\u0001");
        assert.ok(!/,\s*\u0001/.test(src.replace(/\([^)]*\)/g, "()").replace(/\{[^{}]*\}/g, "{}")), file + ": a selector list ends with a comma before a comment");
    });
});

/* ---------- 1c. nothing overlaps in the top bar, the toolbars and the steppers, at four widths, mouse and touch ----------
   dom-stub has no layout: the sizes are read from the style sheets as the cascade leaves them at each width. */
const LINKED = read("index.html").match(/css\/[\w-]+\.css/g);
/* the declarations of exactly this selector at this width and pointer ("padding-bottom" also read from the "padding" shorthand) */
function styleAt(selector, width, coarse) {
    const out = {};
    const applies = function (media) {
        return media.split(" and ").every(function (c) {
            const m = /\((max|min)-width:\s*(\d+)px\)/.exec(c);
            if (m) { return m[1] === "max" ? width <= Number(m[2]) : width >= Number(m[2]); }
            return /pointer:\s*coarse/.test(c) && coarse;
        });
    };
    const take = function (sel, body) {
        if (sel.trim().split(/\s*,\s*/).indexOf(selector) < 0) { return; }
        body.split(";").forEach(function (d) {
            const at = d.indexOf(":");
            if (at < 0) { return; }
            const key = d.slice(0, at).trim();
            const value = d.slice(at + 1).trim();
            out[key] = value;
            if (key === "padding") {
                const v = value.match(/(calc|var)\((?:[^()]|\([^()]*\))*\)|\S+/g);
                out["padding-bottom"] = v[2] || v[0];
            }
        });
    };
    LINKED.forEach(function (file) {
        read(file).replace(/\/\*[\s\S]*?\*\//g, "").replace(/@media([^{]+)\{((?:[^{}]*\{[^{}]*\})*)\s*\}|([^{}@]+)\{([^{}]*)\}/g, function (m, media, inner, sel, body) {
            if (!media) { take(sel, body); } else if (applies(media.trim())) { inner.replace(/([^{}]+)\{([^{}]*)\}/g, function (n, s, b) { take(s, b); return n; }); }
            return m;
        });
    });
    return out;
}
/* "32px", "var(--ctl-h)", "calc(var(--ctl-h) - 2px)" -> a number of pixels */
function px(value) {
    const tokensAt = styleAt(":root", 1440, false);
    const flat = String(value).replace(/var\((--[\w-]+)\)/g, function (m, k) { return tokensAt[k]; }).replace(/calc|[()]|px/g, "").trim();
    const m = /^(-?[\d.]+)(?:\s*([-+])\s*([\d.]+))?$/.exec(flat);
    assert.ok(m, "a size in pixels: " + value);
    return Number(m[1]) + (m[2] ? (m[2] === "-" ? -1 : 1) * Number(m[3]) : 0);
}
const WIDTHS = [1440, 1024, 768, 390];
const BAR = ["menu-btn", "brand", "base-block", "crumbs", "spacer", "ro-badge", "topbar-slot", "search-entry"];

check("top bar: every child is covered by the overlap guard", function () {
    const env = boot({ lang: "en" });
    env.go("#/profiler/entity");
    const unknown = env.one(".topbar").children.filter(function (c) { return !BAR.some(function (n) { return new RegExp("(^| )" + n + "( |$)").test(c.className); }); });
    assert.deepStrictEqual(unknown.map(function (c) { return c.className; }), [], "add the new top bar child to BAR and to the checks below");
    assert.ok(env.one(".topbar .topbar-slot .pr-who"), "the profile pill is the control of the slot");
});
check("top bar: no control covers the border or the accent line (1440, 1024, 768, 390, mouse and touch)", function () {
    WIDTHS.forEach(function (w) {
        [false, true].forEach(function (coarse) {
            const where = w + (coarse ? " touch" : " mouse") + ": ";
            const at = function (sel) { return styleAt(sel, w, coarse); };
            const line = /inset 0 calc\(-1 \* var\(--bar-line\)\) 0/.test(at('.app[data-sensitive="1"] .topbar')["box-shadow"]) ? px("var(--bar-line)") : NaN;
            const pad = px(at(".topbar")["padding-bottom"]);
            assert.ok(pad >= line, where + "the bar keeps the accent line free (padding-bottom " + pad + ", line " + line + ")");
            const room = px("var(--topbar-h)") - px(at(".topbar")["border-bottom"].split(" ")[0]) - pad;
            const high = function (sel) { const s = at(sel); return Math.max(s.height ? px(s.height) : 0, s["min-height"] ? px(s["min-height"]) : 0); };
            const touch = coarse ? px(at(".icon-btn")["min-height"]) : 0;
            const boxes = { "menu button": Math.max(high(".icon-btn"), touch), search: high(".search-entry"), "profile pill": high(".pr-who") };
            Object.keys(boxes).forEach(function (n) { assert.ok(boxes[n] > 0 && boxes[n] <= room, where + n + " is " + boxes[n] + " px high in " + room); });
            if (!coarse) { assert.strictEqual(boxes["profile pill"], boxes.search, where + "the pill is as high as the search box"); }
            [".pr-who-step", ".pr-who-main"].forEach(function (sel) {
                const margin = at(sel)["margin-block"] ? px(at(sel)["margin-block"]) : 0;
                assert.ok(high(sel) + 2 * margin <= boxes["profile pill"] - 2, where + sel + " stays inside the pill");
            });
        });
    });
});
check("top bar, toolbars, steppers: the boxes never overlap (what gives way is clipped, wrapped or hidden)", function () {
    WIDTHS.forEach(function (w) {
        const where = w + ": ";
        const at = function (sel) { return styleAt(sel, w, false); };
        assert.ok(at(".crumbs")["min-width"] === "0" && at(".crumbs").overflow === "hidden", where + "the breadcrumb gives way and is clipped");
        if (w <= 860) { assert.strictEqual(at(".topbar-slot").flex, "none", where + "the slot is never squeezed below its control"); }
        assert.strictEqual(at(".toolbar")["flex-wrap"], "wrap", where + "a toolbar wraps");
        assert.ok(at(".stepper li").flex === "1 1 0" && at(".stepper li")["min-width"] === "0", where + "the steps share the width");
        if (w > 600) { assert.ok(at(".stepper .t").overflow === "hidden" && at(".stepper .t")["max-width"] === "100%", where + "a long step label is cut"); }
        else { assert.strictEqual(at(".stepper:not(.vertical) .t").visibility, "hidden", where + "only the current step has its label"); }
    });
    const bad = [];
    SHEETS.forEach(function (file) {
        rules(read(file)).forEach(function (r) {
            const hit = r.selectors.filter(function (s) {
                return new RegExp("\\.(topbar|toolbar|tb|stepper|pr-who|" + BAR.join("|") + ")(?![\\w-])").test(s) && !/::(before|after)|\.pr-who-(pop|list|input|foot)/.test(s) && !/^styles\//.test(file);
            });
            const margin = /(?:^|;)\s*margin(-[a-z]+)?\s*:[^;]*(^|\s)-\d/.test(r.body) && !hit.every(function (s) { return /\.pr-who-(step|main)$/.test(s); });
            const out = /position\s*:\s*(absolute|fixed)/.test(r.body);
            if (hit.length && (margin || out)) { bad.push(file + ": " + hit.join(", ") + (margin ? " has a negative margin" : " is out of the flow")); }
        });
    });
    assert.deepStrictEqual(bad, [], "\n  " + bad.join("\n  "));
});

/* ---------- 2. one style ---------- */
check("Graphite only: no data-style, no style switch, no style-*.css", function () {
    const files = [];
    (function walk(dir) { fs.readdirSync(dir, { withFileTypes: true }).forEach(function (d) { const p = path.join(dir, d.name); if (d.isDirectory()) { walk(p); } else if (/\.(js|css|html)$/.test(d.name)) { files.push(p); } }); })(path.join(ROOT, "js"));
    (function walk(dir) { fs.readdirSync(dir).forEach(function (n) { files.push(path.join(dir, n)); }); })(path.join(ROOT, "css"));
    files.push(path.join(ROOT, "index.html"));
    files.forEach(function (f) { assert.ok(!/data-style|style-(graphite|console|cluster|ops)\.css/.test(fs.readFileSync(f, "utf8")), path.relative(ROOT, f) + " mentions a style switch"); });
    assert.ok(!fs.existsSync(path.join(ROOT, "css", "style-console.css")));
    assert.ok(fs.readFileSync(path.join(ROOT, "styles.html"), "utf8").indexOf("styles/styles.css") >= 0, "styles.html keeps its own css");
    const env = boot({ lang: "en" });
    assert.strictEqual(env.XN.state.all().style, undefined, "no style pref");
    assert.ok(!env.XN.i18n.has("poc.style"), "no style string");
    assert.ok(env.one(".pocbar a.poc-styles"), "the Styles link stays");
    assert.ok(env.one(".statusbar"), "the status bar stays");
});

/* ---------- 3. primitives ---------- */
check("XN.ui layout primitives build their structure; the older helpers still work", function () {
    const env = boot({ lang: "en" });
    const ui = env.XN.ui;
    const has = function (node, sel) { return !!node.querySelector(sel); };
    const clicked = [];
    const page = ui.page({ title: "Entries", lead: "All of them", primary: { label: "Add", icon: "plus", onClick: function () { clicked.push("add"); } }, secondary: [{ label: "Import" }],
        tabs: { options: [{ value: "a", label: "A" }, { value: "b", label: "B" }], value: "a", onChange: function () {} } }, ui.panel({ title: "Panel", actions: [{ label: "Act" }], footer: "foot" }, "body"));
    assert.ok(has(page, "header.pg-head h1") && has(page, ".pg-actions .btn.primary") && has(page, ".tabs") && has(page, ".panel .panel-head h2") && has(page, ".panel-foot"));
    page.querySelector(".pg-actions .btn.primary").click();
    assert.deepStrictEqual(clicked, ["add"]);
    const props = ui.props([{ k: "Host", v: "198.51.100.23", mono: true, copy: true }, { k: "Empty", v: "" }]);
    assert.strictEqual(props.querySelectorAll(".prop").length, 2);
    assert.ok(has(props, ".copy-btn") && /-/.test(props.querySelectorAll(".prop")[1].textContent));
    const tb = ui.toolbar({ search: { value: "", onInput: function () {} }, count: "3 of 9", view: { value: "list", onChange: function () {} }, actions: [{ label: "New" }] });
    assert.ok(has(tb, ".searchfield input") && has(tb, ".tb-count") && has(tb, ".seg") && has(tb, ".btn"));
    const sp = ui.split({ side: ui.list([{ title: "One", meta: "1", selected: true, onClick: function () {} }, { title: "Two", sub: "x", href: "#/x" }]), main: "detail" });
    assert.ok(has(sp, ".split2-side ul.list") && has(sp, ".row.on") && has(sp, "a.row"));
    let sorted = null;
    const table = ui.table({ cols: [{ key: "n", label: "Name", sortable: true }, { key: "v", label: "Value", align: "num" }], rows: [{ n: "a", v: 1 }, { n: "b", v: 2 }], sort: { key: "n", dir: "asc" }, onSort: function (k, d) { sorted = [k, d]; },
        actions: function () { return [{ icon: "edit", title: "Edit" }]; }, onRow: function () {}, selected: 0 });
    assert.ok(has(table, "table.tbl thead th[aria-sort=ascending]") && has(table, "td.num") && has(table, ".row-actions .btn") && table.querySelectorAll("tbody tr").length === 2);
    table.querySelector(".th-sort").click();
    assert.deepStrictEqual(sorted, ["n", "desc"]);
    assert.ok(/(^| )state( |$)/.test(ui.table({ cols: [{ key: "n", label: "N" }], rows: [] }).className) && ui.table({ cols: [{ key: "n", label: "N" }], rows: [] }).className.indexOf("empty") >= 0, "an empty table shows an empty state");
    const kpi = ui.kpi({ label: "Pages", value: 23, delta: "+2", sub: "this week", spark: [1, 3, 2, 5], href: "#/x" });
    assert.ok(kpi.tagName === "A" && has(kpi, ".kpi-value") && has(kpi, "svg.kpi-spark"));
    const dash = ui.dash({ kpis: [{ label: "A", value: 1 }], quick: [{ label: "Go" }], recent: { items: [{ title: "r" }] }, alerts: { items: [] }, activity: { items: [{ title: "a" }] } });
    assert.ok(has(dash, ".dash-kpis .kpi") && has(dash, ".dash-quick .btn") && has(dash, ".dash-main .panel") && has(dash, ".dash-side .panel"));
    ["empty", "loading", "error"].forEach(function (kind) {
        const st = ui.state({ kind: kind, title: "T", text: "x", action: { label: "Do", onClick: function () {} } });
        assert.ok(has(st, ".state." + kind + " h3") && has(st, ".state-actions .btn.primary"), kind);
    });
    assert.ok(has(ui.state({ kind: "error", onRetry: function () {} }), ".btn.primary"), "an error offers a retry");
    const dr = ui.drawer({ title: "Edit", body: "x", actions: [{ label: "Save", primary: true }] });
    assert.ok(env.one(".drawer .drawer-head h2") && env.one(".drawer .drawer-foot .btn.primary"));
    dr.close();
    assert.ok(!env.one(".drawer"));
    const f = ui.field("Name", env.XN.h("input"), { help: "Help", error: "Bad", required: true });
    assert.ok(/invalid/.test(f.className) && has(f, ".field-msg.err") && has(f, ".req"));
    assert.ok(has(ui.field("Plain", env.XN.h("input")), "span"), "ui.field(label, control) keeps working");
    ui.confirmDanger("Delete?", "Sure?", function () {}, "Delete");
    assert.ok(env.one(".modal .modal-foot .btn.danger"), "a destructive confirmation is red");
    ["card", "pageHeader", "empty", "badge", "chip", "levelBadge", "seg", "tabs", "menu", "toast", "modal", "confirm", "coming"].forEach(function (n) { assert.strictEqual(typeof ui[n], "function", "ui." + n); });
    assert.ok(has(ui.pageHeader({ title: "T", lead: "L" }), "h1") && has(ui.card("T", "x"), "h2"));
});

check("XN.ui second batch: table hooks and groups, toolbar handle, panel, split, nav, state, list actions, pressed, secret rows, live field, stepper", function () {
    const env = boot({ lang: "en" });
    const ui = env.XN.ui;
    const h = env.XN.h;
    const has = function (node, sel) { return !!node.querySelector(sel); };
    const cls = function (node, name) { return new RegExp("(^| )" + name + "( |$)").test(node.className); };
    /* table: rowClass, groups (sorted inside each group), actionsVisible */
    const cols = [{ key: "n", label: "Name", sortable: true }, { key: "v", label: "V", align: "num" }];
    const t1 = ui.table({ cols: cols, rows: [{ n: "a", v: 1 }, { n: "b", v: 2 }], rowClass: function (r) { return r.n === "b" ? "is-dim" : ""; }, actions: function () { return [{ label: "Go" }]; }, actionsVisible: "always" });
    assert.ok(has(t1, "table.ra-always") && has(t1, "tr.is-dim") && t1.querySelectorAll("tr.is-dim").length === 1, "rowClass and actionsVisible");
    const t2 = ui.table({ cols: cols, sort: { key: "n", dir: "desc" }, sortLocal: true, onSort: function () {},
        groups: [{ title: "G1", rows: [{ n: "a", v: 1 }, { n: "c", v: 3 }] }, { title: "G2", count: 7, rows: [{ n: "x", v: 9 }, { n: "z", v: 8 }] }, { title: "G3", rows: [] }] });
    assert.strictEqual(t2.querySelectorAll("tr.grp").length, 2, "an empty group has no header");
    assert.strictEqual(t2.querySelectorAll("tbody").length, 2);
    const names = t2.querySelectorAll("tbody tr").filter(function (r) { return !cls(r, "grp"); }).map(function (r) { return r.querySelector("td").textContent; });
    assert.deepStrictEqual(names, ["c", "a", "z", "x"], "sorted inside each group");
    assert.ok(/7/.test(t2.querySelectorAll("tr.grp")[1].textContent), "the group count");
    assert.ok(cls(ui.table({ cols: cols, rows: [], query: "zz", onClear: function () {} }), "noresults"), "an empty search table shows the no-results state");
    assert.deepStrictEqual(ui.sortRows([{ n: "b" }, { n: "a" }], { key: "n", dir: "asc" }).map(function (r) { return r.n; }), ["a", "b"]);
    /* toolbar: live count (text, Node), labelled selects, chips */
    const picked = [];
    const tb = ui.toolbar({ count: "", selects: [{ label: "Sort", value: "b", options: [{ value: "a", label: "A" }, { value: "b", label: "B" }], onChange: function (v) { picked.push(v); } }], chips: [h("button.chip", "x")], seg: ui.seg([{ value: "1", label: "One" }], "1", function () {}, "f") });
    tb.setCount("3 of 9");
    assert.strictEqual(tb.querySelector(".tb-count").textContent, "3 of 9");
    tb.setCount(h("b", "5"));
    assert.ok(has(tb, ".tb-count b"), "a Node as the count");
    assert.ok(has(tb, "label.tb-select select") && has(tb, ".tb-chips .chip") && has(tb, ".seg"));
    assert.ok(has(ui.toolbar({ count: h("span", "n") }), ".tb-count span"));
    /* panel: class, count slot, tone ok */
    const pn = ui.panel({ title: "P", count: 4, tone: "ok", class: "mine other" }, "x");
    assert.ok(cls(pn, "ok") && cls(pn, "mine") && cls(pn, "other") && has(pn, ".panel-head .panel-count"), "panel class, count and tone");
    /* split: right side, bare */
    const sp = ui.split({ side: "S", main: "M", sidePosition: "right", sideBox: false });
    assert.ok(cls(sp, "right") && cls(sp, "bare"), "split flags");
    assert.strictEqual(sp.children[0].className.indexOf("split2-main") >= 0, true, "the main part comes first when the side is on the right");
    /* nav */
    const nav = ui.nav({ label: "Settings", sections: [{ title: "Main", items: [{ label: "A", icon: "home", href: "#/a", active: true, badge: "2" }, { label: "B", onClick: function () {} }] }, { items: [{ label: "C", href: "#/c" }] }] });
    assert.ok(nav.tagName === "NAV" && cls(nav, "snav") && has(nav, ".snav-title") && has(nav, "a.snav-item.on") && has(nav, "button.snav-item") && nav.querySelectorAll(".snav-item").length === 3);
    /* state noresults, list actions, list empty search */
    const nr = ui.state({ kind: "noresults", query: "foo", onClear: function () {} });
    assert.ok(cls(nr, "noresults") && /foo/.test(nr.textContent) && has(nr, ".state-actions .btn"), "the empty search names the query and offers to clear it");
    const li = ui.list([{ title: "One", onClick: function () {}, actions: [{ icon: "star", title: "Fav", pressed: true }] }]);
    assert.ok(has(li, "li.has-ra .ra .btn.on"), "list item actions");
    assert.ok(cls(ui.list([], { query: "x", onClear: function () {} }), "noresults"), "an empty filtered list shows the no-results state");
    /* action pressed */
    const pr = ui.action({ label: "Fav", pressed: true });
    assert.ok(cls(pr, "on") && pr.getAttribute("aria-pressed") === "true");
    assert.strictEqual(ui.action({ label: "Fav", pressed: false }).getAttribute("aria-pressed"), "false");
    /* page: a Node as the primary action */
    const live = h("button.btn.primary.live", "Run");
    assert.ok(has(ui.page({ title: "T", primary: live }), ".pg-actions .btn.live"), "a live primary button");
    /* props: a secret row, masked until held */
    const hidden = [];
    let alive = 0;
    const row = ui.props([{ k: "Password", secret: true, reveal: function () { alive += 1; return "s3cret"; }, onHide: function () { alive -= 1; hidden.push(1); } }]);
    assert.ok(!/s3cret/.test(row.textContent) && has(row, ".secret-mask") && has(row, ".reveal-hold") && has(row, ".copy-btn"), "masked by default");
    const hold = row.querySelector(".reveal-hold");
    hold.dispatchEvent(new env.window.KeyboardEvent("keydown", { key: " " }));
    assert.ok(/s3cret/.test(row.textContent) && alive === 1, "shown while the key is held");
    hold.dispatchEvent(new env.window.KeyboardEvent("keyup", { key: " " }));
    assert.ok(!/s3cret/.test(row.textContent) && alive === 0 && hidden.length === 1, "hidden when released");
    hold.dispatchEvent(new env.window.KeyboardEvent("keydown", { key: " " }));
    ui.hideSecrets();
    assert.ok(!/s3cret/.test(row.textContent) && alive === 0, "ui.hideSecrets hides every revealed secret");
    /* live field: the message changes without rebuilding the control */
    const input = h("input");
    const f = ui.field("Port", input, { help: "1024-65535", required: true });
    const kept = f.querySelector("input");
    f.setError("Out of range");
    assert.ok(cls(f, "invalid") && /Out of range/.test(f.textContent) && f.querySelector("input") === kept && f.input === input && f.el === f, "setError keeps the input");
    f.setError("");
    assert.ok(!cls(f, "invalid") && /1024/.test(f.textContent));
    f.setHelp("New help");
    assert.ok(/New help/.test(f.textContent));
    /* stepper */
    const stp = ui.stepper(["One", "Two", { label: "Three", onClick: function () {} }], 1);
    assert.ok(stp.tagName === "OL" && stp.querySelectorAll("li").length === 3 && cls(stp.querySelectorAll("li")[0], "done") && cls(stp.querySelectorAll("li")[1], "now") && has(stp, "button"), "stepper states");
    assert.ok(cls(ui.stepper(["A", "B"], 0, { vertical: true }), "vertical"));
});

/* ---------- 1d. a dialog stays between the top bar and the bottom bars; its body scrolls, head and buttons stay ---------- */
check("modal: the box fits between the bars and its footer is visible (1440x900, 1440x1200, 390x844)", function () {
    [[1440, 900, false], [1440, 1200, false], [390, 844, true]].forEach(function (v) {
        const where = v[0] + "x" + v[1] + ": ";
        const at = function (sel) { return styleAt(sel, v[0], v[2]); };
        const back = at(".modal-back");
        const pads = back.padding.match(/calc\((?:[^()]|\([^()]*\))*\)|\S+/g);
        /* the POC bar sets --poc-h itself: a tall one here */
        const sum = function (value) {
            return String(value).replace(/var\(--poc-h, 0px\)/g, "80px").replace(/var\((--[\w-]+)\)/g, function (m, k) { return styleAt(":root", v[0], v[2])[k]; })
                .match(/\d+(?=px)/g).reduce(function (n, x) { return n + Number(x); }, 0);
        };
        const top = sum(pads[0]);
        const bottom = sum(pads[2]);
        assert.ok(back.position === "fixed" && back.inset === "0" && back["align-items"] === "flex-start", where + "the backdrop covers the window");
        assert.ok(top > px("var(--topbar-h)"), where + "below the top bar, with a margin (" + top + ")");
        assert.ok(bottom > 80 + px("var(--status-h)"), where + "above the status bar and the POC bar, with a margin (" + bottom + ")");
        const box = at(".modal");
        assert.ok(box.display === "flex" && box["flex-direction"] === "column" && box["max-height"] === "100%", where + "the box never grows past that space");
        assert.ok(v[1] - top - bottom > 400, where + "room is left for the head, the body and the buttons");
        assert.ok(at(".modal-head").flex === "none" && at(".modal-foot").flex === "none", where + "head and footer keep their size");
        assert.ok(at(".modal-body")["min-height"] === "0" && at(".modal-body")["overflow-y"] === "auto", where + "the body scrolls inside");
    });
    const env = boot({ lang: "en" });
    const parts = function (box) { return box.children.map(function (c) { return c.className.split(" ")[0]; }).join(); };
    const plain = env.XN.ui.modal({ title: "x", body: env.XN.h("p", "y"), actions: [{ label: "ok" }] });
    assert.strictEqual(parts(plain.el), "modal-head,modal-body,modal-foot");
    plain.close();
    const archive = env.XN.ui.archiveExport({ items: [{ id: "a", label: "A" }] });
    assert.strictEqual(parts(archive.el), "modal-head,modal-body,modal-foot", "the footer of the export dialog is not inside the scrolling body");
    archive.close();
});

check("popovers stay inside the window, and a star icon is marked so that it can be filled", function () {
    const env = boot({ lang: "en" });
    const ui = env.XN.ui;
    env.window.innerWidth = 1000;
    env.window.innerHeight = 600;
    const rect = function (left, top, width, height) { return function () { return { left: left, top: top, right: left + width, bottom: top + height, width: width, height: height }; }; };
    const place = function (anchorRect, menuRect) {
        const menu = env.XN.h("div.menu");
        const anchor = env.XN.h("button");
        menu.getBoundingClientRect = menuRect;
        anchor.getBoundingClientRect = anchorRect;
        ui.placeMenu(menu, anchor);
        return { top: parseFloat(menu.style.top), left: parseFloat(menu.style.left), max: parseFloat(menu.style.maxHeight) };
    };
    const under = place(rect(100, 100, 40, 32), rect(0, 0, 200, 120));
    assert.deepStrictEqual([under.top, under.left], [136, 100], "under the anchor");
    const over = place(rect(950, 540, 40, 32), rect(0, 0, 200, 120));
    assert.ok(over.top === 416 && over.left === 792, "over the anchor and inside the right edge: " + JSON.stringify(over));
    const tall = place(rect(10, 300, 40, 32), rect(0, 0, 200, 900));
    assert.ok(tall.top === 8 && tall.max <= 584, "a tall menu scrolls inside the window: " + JSON.stringify(tall));
    const menu = ui.menu(env.XN.h("button"), [{ label: "One", icon: "star", onClick: function () {} }]);
    assert.ok(menu.parentNode === env.document.body, "a menu is a child of body (top layer)");
    assert.ok(/setAttribute\("data-icon"/.test(read("js/core/base/05-icons.js")) && /svg\[data-icon="star"\]/.test(read("css/layout.css")), "the star hook");
});

check("shell: breadcrumb, collapsible sections, icon rail, status bar, in both themes", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    env.go("#/notebook/home");
    assert.ok(/Notebook/.test(env.text(env.one(".crumbs"))) && env.one(".crumb.cur"));
    assert.ok(env.all(".nav-group").length >= 2 && env.one(".nav-item.active"));
    XN.state.set({ navCollapsed: ["library"] });
    assert.ok(env.all(".nav-group.closed").length >= 1 || env.all(".nav-title[aria-expanded=false]").length >= 1, "a section collapses");
    XN.state.set({ sideRail: true });
    assert.strictEqual(env.one(".app").getAttribute("data-rail"), "1");
    XN.state.set({ sideRail: false, navCollapsed: [], theme: "dark" });
    assert.strictEqual(env.document.documentElement.getAttribute("data-theme"), "dark");
    XN.state.set({ theme: "light" });
    assert.strictEqual(env.document.documentElement.getAttribute("data-theme"), "light");
});

/* ---------- 4. deep links ---------- */
check("?theme=dark&lang=fr&view=notebook.wiki opens that view in that theme and language", function () {
    const env = boot({ search: "?theme=dark&lang=fr&view=notebook.wiki" });
    assert.strictEqual(env.XN.state.get("theme"), "dark");
    assert.strictEqual(env.XN.state.get("lang"), "fr");
    assert.strictEqual(env.XN.router.current.viewId, "notebook.wiki");
});

/* ---------- 5. TTY blocks ---------- */
["en", "fr"].forEach(function (lang) {
    check("--tty: every screen draws as rounded blocks (" + lang + ", 80 and 100 columns, both themes)", function () {
        const env = boot({ lang: lang });
        const XN = env.XN;
        const app = XN.app;
        const tty = app.tty;
        const T = XN.tty;
        const screens = function () {
            const out = [tty.picker({ sel: 0 }), tty.settings(app.findBase("blue-heron")), tty.search("lantern"), tty.search(""), tty.demo(), tty.sources(), tty.lookups([]), tty.web([]),
                tty.limited("profiler.graph"), tty.limited("notebook.graph"), tty.limited("notebook.media"), tty.limited("vault.audit", "Audit"),
                tty.passphrase({ base: app.findBase("grey-lantern"), max: 5, msg: "Wrong", level: "danger" }, 3), tty.counting({ base: app.findBase("grey-lantern"), max: 5, used: 2 }),
                tty.wipe({ reason: "usb", base: app.findBase("usb-secret") }), tty.dialog({ title: "T", text: "one\ntwo", buttons: ["OK"] })];
            ["profiler", "notebook", "vault"].forEach(function (m) { out.push(tty.home(m)); });
            return out;
        };
        [80, 100].forEach(function (cols) {
            tty.setSize(cols, cols === 80 ? 24 : 30);
            ["dark", "light"].forEach(function (theme) {
                const pal = T.palette(theme, "rounded");
                screens().forEach(function (sc, n) {
                    const list = [{ k: "title", text: sc.title || "xnote", sub: sc.info || "" }].concat(tty.blocksOf(sc), [{ k: "keys", hints: sc.keys || [], onKey: function () {} }]);
                    const b = app.ttyBlocks.compose(list, { cols: cols, pal: pal });
                    const where = "screen " + n + " " + cols + " " + theme;
                    assert.strictEqual(b.grid.cols, cols, where);
                    assert.ok(b.grid.rows > 6 && b.grid.rows < 700, where + " rows " + b.grid.rows);
                    b.grid.ch.forEach(function (c, i) { assert.strictEqual(Array.from(c).length, 1, where + " cell " + i + " " + JSON.stringify(c)); });
                    b.doc.regions.forEach(function (r) { assert.ok(r.x >= 0 && r.y >= 0 && r.x + r.w <= cols && r.y + r.h <= b.grid.rows, where + " region " + r.x + "," + r.y + " " + r.w + "x" + r.h); r.draw(b.grid, 0.7, 3, r); });
                    assert.ok(!/⟦/.test(b.grid.toText(0, b.grid.rows - 1)), where + " has a missing string");
                });
            });
        });
        tty.setSize(100, 30);
        const demo = [];
        tty.demo().blocks.forEach(function (x) { demo.push(x.k); (x.items || []).forEach(function (y) { if (y.k) { demo.push(y.k); } }); });
        ["image", "anim", "model", "chart", "spark", "bar", "table", "kv", "callout", "tree", "row"].forEach(function (k) { assert.ok(demo.indexOf(k) >= 0, "the demo has a " + k + " block"); });
    });
});

check("--tty: the neutral page stays plain text (no box, no key hints, no canvas)", function () {
    const env = boot({ lang: "en" });
    const s = env.XN.app.tty.neutral();
    assert.ok(s.bare && !s.blocks);
});
