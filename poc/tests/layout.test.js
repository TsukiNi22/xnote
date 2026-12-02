/* Layout and Graphite test (node, no dependency): node poc/tests/layout.test.js
   1. WCAG AA contrast (4.5:1) of every text pair of the tokens, light and dark;
   2. no style switch left (data-style, style-*.css links, a stored old "style" pref ignored), the styles page still has its own palettes;
   3. the layout primitives of XN.ui build the right structure, and the older helpers still work;
   4. ?theme / ?lang / ?view deep links;
   5. every --tty screen builds as rich blocks (both widths, both languages): single-character cells, live regions inside the grid. */
"use strict";

const assert = require("assert");
const fs = require("fs");
const path = require("path");
const boot = require("./boot.js");

const ROOT = path.resolve(__dirname, "..");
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
