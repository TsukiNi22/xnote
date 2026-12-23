/* Shared core APIs of the shell (booted in the node DOM of tests/boot.js): node web/tests/core/core.test.js */
"use strict";

const assert = require("assert");
const boot = require("../boot.js");

function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}

check("top-bar slot: a view mounts its control, a chrome redraw keeps it, another view empties it", function () {
    const env = boot({ lang: "en" });
    env.go("#/notebook/home");
    const slot = function () { return env.one(".topbar-slot", env.root); };
    assert.ok(slot().hidden, "empty slot is hidden");
    const node = env.XN.h("button.pick", "Person");
    env.XN.shell.setTopbarSlot(node);
    assert.ok(!slot().hidden && slot().contains(node));
    env.XN.state.set({ sideRail: true });
    assert.ok(slot().contains(node), "kept when the chrome is rebuilt");
    env.XN.shell.renderView();
    assert.ok(slot().contains(node), "kept when the same view is drawn again");
    env.go("#/notebook/tasks");
    assert.ok(slot().hidden && !slot().contains(node), "cleared by another view");
});

/* ---------- search field completion, list / table filter ---------- */
function key(el, name, extra) {
    const ev = Object.assign({ type: "keydown", key: name, target: el, defaultPrevented: false, preventDefault: function () { this.defaultPrevented = true; }, stopPropagation: function () { this.cancelBubble = true; } }, extra || {});
    el.dispatchEvent(ev);
    return ev;
}
check("searchField: completion popup under body, arrows / Ctrl+N, Enter and Tab accept, Esc closes", function () {
    const env = boot({ lang: "en" });
    const typed = [];
    const field = env.XN.ui.searchField({ items: ["Sensor cables", "Sensor calibration", { label: "Bread", keywords: "levain" }], source: "Pages", onInput: function (v) { typed.push(v); } });
    env.document.body.appendChild(field);
    const input = field.querySelector("input");
    env.type(input, "sensr");
    const pop = function () { return env.one(".xs-pop"); };
    assert.strictEqual(pop().parentNode, env.document.body, "never inside a scroll box");
    assert.strictEqual(env.all(".xs-item").length, 2);
    assert.ok(env.text(pop()).indexOf("1 / 2 of 3") >= 0, env.text(pop()));
    assert.ok(env.one(".xs-item mark") && env.one(".xs-source"));
    key(input, "ArrowDown");
    assert.ok(env.all(".xs-item")[1].classList.contains("kb-active"));
    key(input, "p", { ctrlKey: true });
    assert.ok(env.all(".xs-item")[0].classList.contains("kb-active"));
    key(input, "n", { ctrlKey: true });
    assert.ok(key(input, "Enter").defaultPrevented);
    assert.strictEqual(input.value, "Sensor calibration");
    assert.strictEqual(typed[typed.length - 1], "Sensor calibration");
    assert.ok(!pop(), "closed once accepted");
    env.type(input, "levain");
    key(input, "Tab");
    assert.strictEqual(input.value, "Bread");
    env.type(input, "sens");
    key(input, "Escape");
    assert.ok(!pop() && input.value === "sens", "Esc closes, the text stays");
    env.type(input, "zzzz");
    assert.ok(!pop(), "nothing above the threshold: no popup");
    field.remove();
});
check("searchField: without items the candidates are the rows of the list it filters", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    const field = XN.ui.searchField({ onInput: function () {} });
    const box = XN.h("div", field, XN.ui.list([{ title: "Tide table", sub: "harbour", href: "#/x" }, { title: "Buoy log", href: "#/y" }]));
    env.document.body.appendChild(box);
    const input = field.querySelector("input");
    env.type(input, "tid");
    assert.deepStrictEqual(env.all(".xs-label").map(function (x) { return x.textContent; }), ["Tide table"]);
    box.remove();
});
check("list and table: filter ranks and highlights, query only highlights, a sorted table keeps its order", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    const items = [{ title: "Notes", sub: "sensor log" }, { title: "Sensor calibration" }, { title: "Bread" }];
    const titles = function (node) { return node.querySelectorAll(".title").map(function (x) { return x.textContent; }); };
    assert.deepStrictEqual(titles(XN.ui.list(items, { filter: "senosr" })), ["Sensor calibration", "Notes"]);
    assert.deepStrictEqual(titles(XN.ui.list(items, { query: "sensor" })), ["Notes", "Sensor calibration", "Bread"]);
    assert.ok(XN.ui.list(items, { query: "sensor" }).querySelector(".title mark"));
    assert.ok(/noresults/.test(XN.ui.list(items, { filter: "qqqq" }).className));
    const cols = [{ key: "name", label: "Name" }, { key: "size", label: "Size" }];
    const rows = [{ name: "Old sensor", size: 1 }, { name: "Sensor", size: 2 }, { name: "Bread", size: 3 }];
    const first = function (node) { return node.querySelectorAll("tbody tr").map(function (tr) { return tr.querySelector("td").textContent; }); };
    assert.deepStrictEqual(first(XN.ui.table({ cols: cols, rows: rows, filter: "sensor" })), ["Sensor", "Old sensor"]);
    assert.deepStrictEqual(first(XN.ui.table({ cols: cols, rows: rows, filter: "sensor", sort: { key: "size", dir: "asc" } })), ["Old sensor", "Sensor"]);
});

/* ---------- global palette ---------- */
check("palette: every base, grouped, vault entry names, settings; recents and views when empty", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    env.go("#/notebook/home");
    const groups = function (q) { return Array.from(new Set(XN.palette.search(q).map(function (r) { return r.group; }))); };
    assert.ok(groups("sensor").indexOf("pages") >= 0, groups("sensor").join());
    assert.ok(XN.palette.search(XN.data.get("profiler").entities[0].name).some(function (r) { return r.group === "entities"; }), "profiler entities from the notebook");
    const entry = XN.data.get("vault").entries[0];
    const found = XN.palette.search(entry.title).filter(function (r) { return r.group === "vault"; });
    assert.ok(found.length, "vault entry names");
    assert.ok(XN.palette.search("appearance").some(function (r) { return r.group === "settings"; }));
    assert.ok(XN.palette.search("calender").some(function (r) { return r.group === "views"; }), "typo in a view name");
    XN.palette.open();
    assert.ok(env.all(".pal-item").length > 3, "views and commands when the field is empty");
    const input = env.one(".pal input");
    env.type(input, "calendar");
    key(input, "Enter");
    env.flush();
    assert.ok(!XN.palette.isOpen() && XN.router.current.viewId === "notebook.calendar", XN.router.current.viewId);
    XN.palette.open();
    assert.strictEqual(env.one(".pal-group span").textContent, XN.t("search.recent_group"));
    XN.palette.close();
});
check("\"/\" opens the palette outside a text field; a view can claim it; Ctrl+K always opens", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    env.go("#/notebook/tasks");
    const doc = env.document;
    const press = function (name, target, extra) {
        const ev = Object.assign({ type: "keydown", key: name, target: target || doc.body, defaultPrevented: false, preventDefault: function () { this.defaultPrevented = true; } }, extra || {});
        (doc.listeners.keydown || []).slice().forEach(function (f) { f(ev); });
        return ev;
    };
    press("/", XN.h("input", { type: "text" }));
    assert.ok(!XN.palette.isOpen());
    press("/", XN.h("input", { type: "checkbox" }));
    assert.ok(XN.palette.isOpen());
    XN.palette.close();
    let claimed = 0;
    XN.palette.claimSlash("notebook.tasks", function () { claimed += 1; });
    press("/");
    assert.ok(claimed === 1 && !XN.palette.isOpen());
    press("k", doc.body, { ctrlKey: true });
    assert.ok(XN.palette.isOpen());
    XN.palette.close();
});

/* ---------- keyboard core ---------- */
function docKey(env, name, target, extra) {
    const ev = Object.assign({ type: "keydown", key: name, target: target || env.document.activeElement, defaultPrevented: false, preventDefault: function () { this.defaultPrevented = true; }, stopPropagation: function () {}, stopImmediatePropagation: function () { this.stopped = true; } }, extra || {});
    (env.document.listeners.keydown || []).slice().forEach(function (f) { if (!ev.stopped) { f(ev); } });
    return ev;
}
check("roving: arrows, Home / End, type-ahead, one tab stop, in a list and in tabs", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    const list = XN.ui.list([{ title: "Anchor" }, { title: "Buoy" }, { title: "Cable" }]);
    env.document.body.appendChild(list);
    const rows = list.querySelectorAll(".row");
    const at = function () { return rows.indexOf(env.document.activeElement); };
    rows[0].focus();
    assert.ok(docKey(env, "ArrowDown").defaultPrevented);
    assert.strictEqual(at(), 1);
    docKey(env, "End");
    assert.strictEqual(at(), 2);
    docKey(env, "Home");
    assert.strictEqual(at(), 0);
    docKey(env, "c");
    assert.strictEqual(at(), 2);
    assert.deepStrictEqual(rows.map(function (r) { return r.getAttribute("tabindex"); }), ["-1", "-1", "0"]);
    const tabs = XN.ui.tabs([{ value: "a", label: "A" }, { value: "b", label: "B" }], "a", function () {});
    env.document.body.appendChild(tabs);
    const buttons = tabs.querySelectorAll("button");
    buttons[0].focus();
    docKey(env, "ArrowLeft");
    assert.strictEqual(env.document.activeElement, buttons[1], "wraps");
    assert.ok(!docKey(env, "ArrowDown").defaultPrevented, "tabs leave the vertical arrows to the page");
    list.remove();
    tabs.remove();
});
check("overlays: a menu takes and returns the focus, a modal traps Tab and Esc closes only the top one", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    const anchor = XN.h("button", "Open");
    env.document.body.appendChild(anchor);
    anchor.focus();
    const menu = XN.ui.menu(anchor, [{ label: "One", onClick: function () {} }, { label: "Two", onClick: function () {} }]);
    assert.strictEqual(env.document.activeElement.textContent, "One");
    docKey(env, "ArrowDown");
    assert.strictEqual(env.document.activeElement.textContent, "Two");
    docKey(env, "Escape");
    assert.ok(!menu.parentNode && env.document.activeElement === anchor);
    const drawer = XN.ui.drawer({ title: "Form", body: XN.h("input", { type: "text" }) });
    const modal = XN.ui.modal({ title: "Sure?", actions: [{ label: "No" }, { label: "Yes", primary: true }] });
    const inside = modal.el.querySelectorAll("button");
    inside[inside.length - 1].focus();
    assert.ok(docKey(env, "Tab").defaultPrevented);
    assert.strictEqual(env.document.activeElement, inside[0]);
    docKey(env, "Escape");
    assert.ok(!modal.el.parentNode.parentNode && drawer.el.parentNode.parentNode, "the modal closed, the drawer stayed");
    drawer.close();
    anchor.remove();
});
check("skip link, and the focus survives a redraw of the same screen", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    assert.ok(env.document.body.firstChild.classList.contains("skip-link"));
    env.XN.views.register("notebook.zzfocus", { titleKey: "ui.search", nav: false, render: function () { return XN.h("div", XN.h("button", "First"), XN.h("button", "Second")); } });
    env.go("#/notebook/zzfocus");
    env.all("button", env.one(".content-inner", env.root))[1].focus();
    const old = env.document.activeElement;
    XN.shell.renderView();
    assert.ok(env.document.activeElement !== old && env.document.activeElement.textContent === "Second", env.document.activeElement.textContent);
});

/* ---------- scroll ---------- */
check("scroll: same view kept (page and inner boxes), another view at the top, Back restores", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    const win = env.window;
    win.scrollTo = function (x, y) { win.scrollX = x; win.scrollY = y; };
    XN.views.register("notebook.zzlong", { titleKey: "ui.search", nav: false, render: function () { return XN.h("div.page", XN.h("div.box", "long")); } });
    XN.views.register("notebook.zzother", { titleKey: "ui.search", nav: false, render: function () { return XN.h("div", "other"); } });
    const box = function () { return env.one(".content-inner .box", env.root); };
    win.history.state = null;
    env.go("#/notebook/zzlong");
    const first = "first-entry";
    win.history.state = { xn: first };
    env.go("#/notebook/zzlong/a");
    win.scrollY = 300;
    box().scrollTop = 40;
    XN.shell.renderView();
    env.flush();
    assert.strictEqual(win.scrollY, 300);
    assert.strictEqual(box().scrollTop, 40);
    win.history.state = null;
    env.go("#/notebook/zzother");
    assert.strictEqual(win.scrollY, 0, "another view starts at the top");
    win.history.state = { xn: first };
    env.go("#/notebook/zzlong/a");
    assert.strictEqual(win.scrollY, 300, "Back restores");
    assert.strictEqual(box().scrollTop, 40);
});
/* ---------- link component ---------- */
check("links.check: deterministic, archive used only for a dead link with a snapshot", function () {
    const env = boot({ lang: "en" });
    const links = env.XN.links;
    assert.strictEqual(JSON.stringify(links.check("https://docs.example/a")), JSON.stringify(links.check("https://docs.example/a")));
    const seen = {};
    for (let i = 0; i < 200; i += 1) {
        const info = links.check("https://docs.example/page/" + i);
        seen[info.status] = true;
        if (info.status === "archived") {
            assert.ok(info.state === "gone" || info.state === "dead");
            assert.strictEqual(info.href, "https://web.archive.org/web/" + info.snapshot.stamp + "/" + info.url);
            assert.ok(/^\d{14}$/.test(info.snapshot.stamp), info.snapshot.stamp);
        } else {
            assert.strictEqual(info.href, info.url, "otherwise the given link is kept");
        }
    }
    ["ok", "redirect", "slow", "gone", "dead", "archived"].forEach(function (s) { assert.ok(seen[s], "never " + s); });
    links.fixture("https://old.example/x", { state: "dead", snapshot: "20240102030405" });
    assert.strictEqual(links.best("https://old.example/x"), "https://web.archive.org/web/20240102030405/https://old.example/x");
    links.fixture("https://lost.example/x", { state: "gone", snapshot: null });
    assert.strictEqual(links.check("https://lost.example/x").status, "gone");
    assert.strictEqual(links.best("https://lost.example/x"), "https://lost.example/x");
    assert.strictEqual(links.check("https://web.archive.org/web/20230101000000/https://old.example/").status, "archived");
});
check("ui.link: no href, status tag, card on focus under body, Tab enters it, Esc closes it before a modal", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    XN.links.fixture("https://old.example/guide", { state: "dead", snapshot: "20240102030405", title: "Old guide" });
    let replaced = null;
    const node = XN.ui.link("https://old.example/guide", { onReplace: function (u) { replaced = u; } });
    XN.ui.modal({ title: "t", body: node, actions: [] });
    const a = node.querySelector("a");
    assert.strictEqual(a.getAttribute("href"), null, "nothing can be fetched");
    assert.strictEqual(a.getAttribute("tabindex"), "0");
    assert.ok(env.text(node).indexOf("Archived") >= 0);
    a.dispatchEvent({ type: "focus" });
    const card = function () { return env.one(".xl-card"); };
    assert.strictEqual(card().parentNode, env.document.body);
    assert.ok(env.text(card()).indexOf("Old guide") >= 0 && env.text(card()).indexOf("2024") >= 0);
    assert.ok(env.text(card()).indexOf("https://web.archive.org/web/20240102030405/https://old.example/guide") >= 0);
    assert.ok(key(a, "Tab").defaultPrevented, "Tab goes into the card");
    assert.ok(card().contains(env.document.activeElement));
    const esc = docKey(env, "Escape", env.document.activeElement);
    assert.ok(esc.defaultPrevented);
    assert.strictEqual(card(), null);
    assert.ok(env.one(".modal"), "the modal stays open");
    assert.strictEqual(env.document.activeElement, a, "the focus is back on the link");
    key(a, "ArrowDown");
    card().querySelector(".btn").click();
    assert.strictEqual(replaced, "https://web.archive.org/web/20240102030405/https://old.example/guide");
    assert.strictEqual(card(), null);
    assert.strictEqual(env.text(XN.ui.link("")), "-");
});
/* ---------- content languages and author ---------- */
check("content.pick: interface language, default language with the tag, universal values, fallback settings", function () {
    const env = boot({ lang: "fr" });
    const XN = env.XN;
    const both = { en: "Tide", fr: "Marée" };
    assert.strictEqual(XN.content.text(both), "Marée");
    assert.strictEqual(XN.content.text(both, "en"), "Tide");
    const missing = XN.content.pick({ en: "Tide", fr: "" });
    assert.strictEqual(missing.value, "Tide");
    assert.ok(!missing.translated && missing.lang === "en" && missing.wanted === "fr");
    assert.ok(env.text(XN.ui.content({ en: "Tide" })).indexOf("(FR)") >= 0);
    assert.strictEqual(XN.ui.langTag(XN.content.pick(both)), null);
    ["plain.png", { universal: "model.glb" }].forEach(function (v) {
        const p = XN.content.pick(v);
        assert.ok(p.universal && p.translated);
        assert.strictEqual(XN.ui.langTag(p), null);
    });
    assert.ok(XN.content.isUniversalKind("3d") && !XN.content.isUniversalKind("text"));
    XN.state.set({ "content.fallback": "hide" });
    assert.strictEqual(XN.content.text({ en: "Tide" }), "");
    XN.state.set({ "content.fallback": "any", "content.defaultLang": "de", "content.langs": ["de", "fr"] });
    assert.strictEqual(XN.content.text({ it: "Marea" }), "Marea");
    XN.state.set({ "content.untranslatedTags": false });
    assert.strictEqual(XN.ui.langTag(XN.content.pick({ it: "Marea" })), null);
});
check("content.set / universal / status", function () {
    const env = boot({ lang: "en" });
    const c = env.XN.content;
    const same = function (a, b) { assert.strictEqual(JSON.stringify(a), JSON.stringify(b)); };
    same(c.set("Tide", "fr", "Marée"), { en: "Tide", fr: "Marée" });
    same(c.universal({ en: "a.png", fr: "b.png" }, true), { universal: "a.png" });
    same(c.universal({ universal: "a.png" }, false), { en: "a.png" });
    const st = c.status({ en: "Tide" });
    assert.ok(st.done === 1 && st.total === 2);
    same(st.missing, ["fr"]);
    assert.ok(c.status({ universal: "x" }).universal);
});
check("langEditor: language tabs, missing marker, add a language, universal toggle", function () {
    const env = boot({ lang: "en" });
    let last = null;
    const ed = env.XN.ui.langEditor({ label: "Title", value: { en: "Tide" }, onChange: function (v) { last = v; } });
    env.document.body.appendChild(ed);
    const tab = function (l) { return ed.querySelector("[data-lang=\"" + l + "\"]"); };
    assert.ok(tab("en") && tab("fr").classList.contains("ml-missing"));
    assert.ok(env.text(ed).indexOf("1 of 2") >= 0 && env.text(ed).indexOf("FR") >= 0);
    tab("fr").click();
    assert.strictEqual(ed.input.value, "");
    assert.strictEqual(ed.input.getAttribute("placeholder"), "Tide");
    env.type(ed.input, "Marée");
    assert.strictEqual(last.fr, "Marée");
    assert.ok(!tab("fr").classList.contains("ml-missing") && env.text(ed).indexOf("2 of 2") >= 0);
    ed.querySelector(".ml-add").click();
    env.click("Deutsch");
    assert.ok(tab("de") && ed.lang() === "de");
    assert.strictEqual(JSON.stringify(ed.value()), JSON.stringify({ en: "Tide", fr: "Marée" }), "empty languages are not stored");
    const box = ed.querySelector("input[type=checkbox]");
    box.checked = true;
    box.dispatchEvent({ type: "change" });
    assert.strictEqual(JSON.stringify(ed.value()), JSON.stringify({ universal: "Tide" }));
});
check("author: default setting, field never empty, known names, edited by, demo", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    assert.strictEqual(XN.author.get(), "Anonymous");
    XN.author.set("  Noor   Okafor ");
    assert.strictEqual(XN.author.get(), "Noor Okafor");
    const field = XN.ui.authorField({});
    assert.strictEqual(field.input.value, "Noor Okafor");
    field.input.value = "";
    assert.strictEqual(field.value(), "Noor Okafor");
    let picked = null;
    const other = XN.ui.authorField({ value: "Mika Sato", onChange: function (v) { picked = v; } });
    assert.strictEqual(other.value(), "Mika Sato");
    other.input.dispatchEvent({ type: "change" });
    assert.strictEqual(picked, "Mika Sato");
    assert.ok(XN.author.known().indexOf("Mika Sato") >= 0);
    assert.strictEqual(XN.author.stamp("").author, "Noor Okafor");
    assert.ok(env.text(XN.ui.editedBy({ author: "Mika Sato", date: "2026-12-02" })).indexOf("edited by Mika Sato, ") === 0);
    XN.content.demo();
    assert.ok(env.all(".modal .ml-editor").length === 3 && env.one(".modal .lang-tag"));
});
/* ---------- follow-ups ---------- */
check("menu: what an item opens keeps the focus; the palette marks its row with .kb-active", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    const anchor = XN.h("button", { type: "button" }, "menu");
    env.document.body.appendChild(anchor);
    let field = null;
    const menu = XN.ui.menu(anchor, [{ label: "Rename", onClick: function () { field = XN.h("input"); env.document.body.appendChild(field); field.focus(); } }]);
    assert.strictEqual(env.document.activeElement, menu.querySelector("button"), "the menu takes the focus");
    menu.querySelector("button").click();
    assert.strictEqual(env.document.activeElement, field);
    XN.palette.open("set");
    assert.ok(env.one(".pal-item.sel").classList.contains("kb-active"));
    assert.strictEqual(env.all(".pal-item.kb-active").length, 1);
    XN.palette.close();
});
check("palette finds every view of every base, and the author and content settings", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    ["notebook", "profiler", "vault", "app"].forEach(function (mode) {
        XN.views.sections(mode).forEach(function (sec) {
            sec.views.forEach(function (v) {
                const route = XN.router.href(v.id);
                const found = XN.palette.search(XN.t(v.titleKey), mode === "app" ? "notebook" : mode).slice(0, 8);
                assert.ok(found.some(function (r) { return r.doc.route === route; }), v.id);
            });
        });
    });
    [["Author", "set:author"], ["Content languages", "set:content"]].forEach(function (c) {
        const ids = XN.palette.search(c[0], "notebook").map(function (r) { return r.doc.id; });
        assert.strictEqual(ids.filter(function (i) { return i === c[1]; }).length, 1, c[1]);
    });
});
check("read-only base: mark in the top bar, edit buttons refused, zoom and other bases untouched", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    env.go("#/notebook/home");
    const badge = function () { return env.one(".ro-badge"); };
    assert.ok(badge().hidden && !XN.shell.readOnly());
    XN.app.session.baseId = "b1";
    XN.app.session.readOnly = "b1";
    assert.ok(XN.shell.readOnly() && !badge().hidden);
    /* the test DOM does not parse the icon markup: the same data-icon hook by hand */
    const icon = function (name) { return XN.h("svg", { "data-icon": name }); };
    const add = XN.h("button", { type: "button" }, icon("plus"), "Add");
    const zoom = XN.h("button", { type: "button", "aria-label": "Zoom in" }, icon("plus"));
    const copy = XN.h("button", { type: "button" }, icon("copy"));
    const box = env.one(".content-inner");
    [add, zoom, copy].forEach(function (b) { box.appendChild(b); });
    const refused = function (target) {
        let stopped = false;
        (env.document.listeners.click || []).slice().forEach(function (f) { f({ target: target, preventDefault: function () { stopped = true; }, stopImmediatePropagation: function () {} }); });
        return stopped;
    };
    assert.ok(refused(add) && !refused(zoom) && !refused(copy));
    XN.app.session.readOnly = null;
    assert.ok(badge().hidden && !refused(add));
});
check("completion without items: the title alone, not the tags of the same cell", function () {
    const env = boot({ lang: "en" });
    const h = env.XN.h;
    const field = env.XN.ui.searchField({});
    const cell = h("td", h("a", h("span", "Tide ", h("mark", "gau"), "ge")), h("span", h("span.tag", "#sensor")));
    const row = h("div.row", h("span.title", "Tide tables", h("span.tag", "#harbour")));
    env.document.body.appendChild(h("div.content-inner", field, h("table.dt", h("tbody", h("tr", cell))), h("ul.list", h("li", row))));
    env.type(field.querySelector("input"), "tide");
    const labels = env.all(".xs-label").map(function (n) { return env.text(n); }).join("|");
    assert.ok(labels.indexOf("#") < 0, labels);
    assert.strictEqual(env.all(".xs-item").length, 2, labels);
});
