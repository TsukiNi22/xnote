/* Notebook views test (node, no dependency): node web/tests/notebook.test.js
   The DOM-free logic (wiki completion, tree and languages; calendar and journal; tables) and the views booted in a vm
   (tests/boot.js): wiki page and editor, journal, calendar, tables, driven with the same events a keyboard sends. */
"use strict";

const assert = require("assert");
const boot = require("./boot.js");

function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { process.exitCode = 1; console.error("FAIL " + name + ": " + (e && e.stack ? e.stack.split("\n").slice(0, 4).join("\n") : e)); }
}
function key(el, name, extra) {
    el.dispatchEvent(Object.assign({ type: "keydown", key: name, preventDefault: function () {}, stopPropagation: function () { this.cancelBubble = true; } }, extra || {}));
}
function noError(env, where) {
    const bad = env.one(".callout.warn pre");
    assert.ok(!bad, where + ": " + (bad ? bad.textContent.slice(0, 600) : ""));
}
function fk(env, value) {
    const found = env.all("[data-fk]").filter(function (el) { return el.getAttribute("data-fk") === value; })[0];
    assert.ok(found, "no element data-fk=" + value);
    return found;
}
/* plain copies: values coming from the vm have other prototypes */
function plain(v) { return JSON.parse(JSON.stringify(v)); }

/* ---------- wiki logic ---------- */
check("wiki: triggers, completion and slash commands", function () {
    const lib = boot().XN.notebook.wikiLib;
    const at = function (text) { return lib.trigger(text, text.length); };
    assert.strictEqual(at("see [[Buo").type, "page");
    assert.strictEqual(at("see [[Buoy#Hu").type, "heading");
    assert.strictEqual(at("a #tag").type, "tag");
    assert.strictEqual(at("hi @Ine").type, "person");
    assert.strictEqual(at("text\n/tab").type, "slash");
    assert.strictEqual(at("see [[Buoy]] now"), null);
    const done = lib.apply("see [[Buo]]", 9, at("see [[Buo"), lib.completionText(at("see [[Buo"), "Buoy hardware"));
    assert.strictEqual(done.text, "see [[Buoy hardware]]");
    assert.ok(lib.slash("tab", function (id) { return id; }).some(function (c) { return c.id === "table"; }));
    assert.strictEqual(lib.mediaSnippet("database", "projects", "Open").indexOf("media:table-projects") > 0, true);
});
check("wiki: tree by section and per-language texts", function () {
    const env = boot();
    const data = env.XN.data.get("notebook");
    const lib = env.XN.notebook.wikiLib;
    const tree = lib.tree(data.pages, data.sections);
    assert.strictEqual(tree.reduce(function (n, s) { return n + s.count; }, 0), data.pages.length);
    const home = env.XN.notebook.page("home");
    assert.ok(lib.translated(home, "fr") && lib.translated(home, "en"));
    assert.strictEqual(lib.text(home, "fr").title, "Accueil");
    const glossary = env.XN.notebook.page("glossary");
    assert.ok(!lib.translated(glossary, "fr"));
    assert.strictEqual(lib.text(glossary, "fr").translated, false);
});
check("wiki: [[Page#Heading]] resolves, backlinks include table relations", function () {
    const env = boot();
    const nb = env.XN.notebook;
    const link = nb.resolve("Sensor calibration#Procedure");
    assert.ok(/sensor-calibration\/at\/procedure/.test(link.href), link.href);
    assert.ok(nb.backlinks(nb.page("buoy-hardware")).rows.length >= 1);
});

/* ---------- time logic ---------- */
check("calendar: weeks, keyboard moves, items and moves", function () {
    const env = boot();
    const cal = env.XN.notebook.cal;
    const weeks = cal.monthWeeks("2026-12-02");
    assert.strictEqual(weeks[0][0], "2026-11-30");
    assert.ok(weeks.every(function (w) { return w.length === 7; }));
    assert.strictEqual(cal.keyMove("2026-12-02", "ArrowDown"), "2026-12-09");
    assert.strictEqual(cal.keyMove("2026-01-31", "PageDown"), "2026-02-28");
    assert.strictEqual(cal.keyMove("2026-12-02", "Home"), "2026-11-30");
    assert.strictEqual(cal.keyMove("2026-12-02", "a"), null);
    assert.strictEqual(cal.weekNumber("2026-01-01"), 1);
    const data = env.XN.data.get("notebook");
    const item = cal.itemsOf(data, "2026-12-02", { tasks: false, journal: false })[0];
    assert.strictEqual(item.type, "event");
    cal.move(item, "2026-12-04");
    assert.ok(cal.itemsOf(data, "2026-12-04").some(function (x) { return x.id === item.id; }));
    assert.strictEqual(cal.problem({ title: " ", date: "2026-12-02" }), "title");
    assert.strictEqual(cal.problem({ title: "x", date: "2026-12-02", time: "10:00", endTime: "09:00" }), "end");
});
check("journal: filters, on this day, quick add", function () {
    const env = boot();
    const jr = env.XN.notebook.jr;
    const journal = env.XN.data.get("notebook").journal;
    const found = jr.filter(journal, { tag: "meeting" });
    assert.ok(found.length && found.every(function (j) { return j.tags.indexOf("meeting") >= 0; }));
    assert.ok(jr.onThisDay(journal, "2026-12-02").some(function (m) { return m.ago === "year"; }));
    const own = [];
    const entry = jr.quickAdd(own, "2026-12-02", "checked the buoy #ops", "09:10");
    assert.strictEqual(entry.body, "- 09:10 checked the buoy #ops");
    assert.deepStrictEqual(plain(entry.tags), ["ops"]);
    assert.strictEqual(jr.quickAdd(own, "2026-12-02", "   "), null);
});

/* ---------- table logic ---------- */
check("tables: parse, filter, sort, groups, summaries, columns, keyboard", function () {
    const env = boot();
    const tbl = env.XN.notebook.tbl;
    const table = env.XN.util.byId(env.XN.data.get("notebook").tables, "projects");
    const col = function (id) { return tbl.column(table, id); };
    assert.strictEqual(tbl.parse(col("budget"), "12,5") === undefined, false);
    assert.strictEqual(tbl.parse(col("budget"), "abc"), undefined);
    const view = { filters: [{ col: "status", op: "is", value: "Done" }], sorts: [{ col: "budget", dir: "desc" }] };
    const rows = tbl.rows(table, view, env.XN.notebook.valueLabel);
    assert.ok(rows.length === 2 && rows[0].cells.budget >= rows[1].cells.budget);
    const groups = tbl.groups(table.rows, col("status"));
    assert.strictEqual(groups[groups.length - 1].key, "");
    assert.strictEqual(tbl.summary(rows, col("budget"), "sum"), 40);
    const v = {};
    assert.strictEqual(tbl.moveColumn(table, v, "name", 1), false);
    assert.strictEqual(tbl.toggleColumn(table, v, "name"), false);
    tbl.toggleColumn(table, v, "due");
    assert.ok(tbl.columns(table, v).every(function (c) { return c.id !== "due"; }));
    assert.strictEqual(tbl.resize(v, col("name"), 0, -1000), tbl.MIN_W);
    assert.deepStrictEqual(plain(tbl.move({ r: 0, c: 2 }, "Tab", 3, 3)), { r: 1, c: 0 });
    assert.strictEqual(tbl.move({ r: 2, c: 2 }, "Tab", 3, 3), null);
});

/* ---------- views ---------- */
check("every Notebook view renders in EN and FR", function () {
    ["en", "fr"].forEach(function (lang) {
        const env = boot({ lang: lang });
        ["/notebook/home", "/notebook/wiki", "/notebook/wiki/home", "/notebook/wiki/buoy-hardware", "/notebook/wiki/lanternfish-project", "/notebook/wiki/home/edit",
            "/notebook/journal", "/notebook/journal/2026-11-24", "/notebook/calendar", "/notebook/tables", "/notebook/tables/reading", "/notebook/tables/equipment", "/notebook/graph"].forEach(function (route) {
            env.go("#" + route);
            noError(env, lang + " " + route);
        });
    });
});
check("wiki page: crumbs, languages, contents, embeds, tree keyboard", function () {
    const env = boot();
    env.go("#/notebook/wiki/buoy-hardware");
    noError(env, "page");
    assert.ok(env.one(".nb-crumbs") && env.one(".nb-toc") && env.all(".nb-lang").length === 2);
    /* the DOM stub does not parse the Markdown HTML: the embeds are checked through the kit */
    const kit = env.XN.notebook.kit;
    (env.XN.notebook.page("buoy-hardware").body.match(/media:[\w-]+/g) || []).forEach(function (ref) {
        assert.ok(!kit.embed(ref.slice(6), "caption", true).classList.contains("is-missing"), ref);
    });
    assert.ok(kit.embed("table-projects", "", true).querySelector("table"));
    assert.ok(kit.embed("m-nope", "", true).classList.contains("is-missing"));
    const items = env.all("[role=treeitem]");
    assert.strictEqual(items.filter(function (el) { return el.getAttribute("tabindex") === "0"; }).length, 1);
    items[0].focus();
    key(items[0], "ArrowDown");
    assert.strictEqual(env.document.activeElement, items[1]);
    env.go("#/notebook/wiki/glossary");
    env.XN.state.set({ lang: "fr" });
    env.flush();
    assert.ok(env.one(".nb-untranslated"), "untranslated notice");
});
check("graph: pages, sections, tags and media in three layers, neighbour focus, flat or layered", function () {
    const env = boot();
    env.go("#/notebook/graph");
    const nb = env.XN.notebook;
    const m = nb.graphModel();
    noError(env, "graph");
    assert.strictEqual(m.byId["buoy-hardware"].layer, 0);
    assert.strictEqual(m.byId["s:Projects"].layer, 1);
    assert.strictEqual(m.byId["t:lanternfish"].layer, 2);
    assert.strictEqual(m.byId["m:m-hull-3d"].badge, "3D");
    assert.ok(m.byId["buoy-hardware"].image, "a page that embeds a picture carries it");
    assert.ok(m.edges.every(function (e) { return m.byId[e.from] && m.byId[e.to]; }));
    const untagged = nb.graphModel({ tag: true });
    assert.ok(untagged.nodes.every(function (n) { return n.kind !== "tag"; }) && untagged.edges.length < m.edges.length);
    assert.strictEqual(env.all(".gv-node").length, m.nodes.length);
    assert.ok(env.all(".gv-label").length <= 10, "a few labels on the whole graph");
    assert.ok(env.one(".gv-svg").classList.contains("gv-faded"));
    const home = function () { return env.all(".gv-node").filter(function (el) { return el.getAttribute("data-id") === "home"; })[0]; };
    const start = home().getAttribute("transform");
    home().focus();
    key(home(), "ArrowRight", { ctrlKey: true });
    assert.notStrictEqual(home().getAttribute("transform"), start, "Ctrl+arrows move a node");
    env.one("[data-act=rearrange]").click();
    env.flush();
    assert.strictEqual(home().getAttribute("transform"), start, "re-arrange puts it back");
    assert.ok(env.one(".gv-options .nb-glegend") && !env.one(".nb-gbar"), "the filters are in the shared options, no toolbar of its own");
    assert.strictEqual(env.all("[data-layer]").length, 3);

    env.go("#/notebook/graph/buoy-hardware");
    noError(env, "graph around a page");
    assert.ok(env.all(".gv-node").length < m.nodes.length);
    assert.strictEqual(env.one(".gv-node.sel").getAttribute("data-id"), "buoy-hardware");
    const button = function (text) { return env.all("button, a.btn").filter(function (el) { return el.textContent.trim() === text; })[0]; };
    button("Whole graph").click();
    env.flush();
    assert.strictEqual(env.all(".gv-node").length, m.nodes.length);
    button("2D").click();
    assert.ok(env.all(".gv-plane").every(function (el) { return el.getAttribute("display") === "none"; }));
    env.one("[data-kind=tag]").click();
    env.flush();
    assert.strictEqual(env.all(".gv-node.gv-k-tag").length, 0);

    env.one("[data-opt=\"gv.cats_only\"]").checked = true;
    env.one("[data-opt=\"gv.cats_only\"]").dispatchEvent({ type: "change", target: env.one("[data-opt=\"gv.cats_only\"]") });
    env.flush();
    assert.strictEqual(env.all(".gv-node").length, env.all(".gv-node.gv-cat").length, "categories only");
    assert.strictEqual(env.one("[data-category=orphan]").textContent, "Orphan page");
    env.go("#/notebook/graph");
    env.go("#/notebook/graph/buoy-hardware");
    assert.strictEqual(env.one(".gv-node.sel").getAttribute("data-id"), "buoy-hardware", "a linked page opens its category");
    const listed = env.all(".nb-ginfo .list button, .nb-ginfo .list a, .nb-ginfo li button").filter(function (el) { return el.textContent.indexOf("Projects") >= 0; })[0];
    assert.ok(listed, "neighbour in the side list");
    listed.click();
    env.flush();
    assert.strictEqual(env.one(".gv-node.sel").getAttribute("data-id"), "s:Projects", "its category opens too");
    env.one("[data-act=fullscreen]").click();
    env.flush();
    assert.ok(env.one(".gv-frame.nb-gv").classList.contains("full") && env.one(".gv-frame.full .gv-options .nb-glegend"), "fullscreen keeps the options");

    const section = env.all(".gv-node").filter(function (el) { return el.getAttribute("data-id") === "s:Projects"; })[0];
    section.focus();
    key(section, "Enter");
    env.flush();
    assert.strictEqual(env.location.hash, "#/notebook/wiki");
    noError(env, "wiki of a section");
    env.go("#/notebook/graph");
    assert.ok(!env.one(".gv-frame.full"), "opening a node left fullscreen");
});
check("wiki editor: completion popup inserts a page link, save keeps it", function () {
    const env = boot();
    env.XN.state.set({ nbEditMode: "split" });
    env.go("#/notebook/wiki/glossary/edit");
    const area = env.one("textarea.nb-source");
    area.value = "See [[Buoy";
    area.selectionStart = area.selectionEnd = area.value.length;
    area.dispatchEvent({ type: "input", target: area });
    const pop = env.one(".xs-pop.nb-suggest");
    assert.ok(pop && pop.parentNode === env.document.body, "the popup is a child of body");
    const options = env.all(".xs-item", pop);
    assert.ok(options.length && options[0].textContent.indexOf("Buoy hardware") >= 0, "suggestions");
    assert.ok(options[0].classList.contains("kb-active"));
    assert.ok(options[0].querySelector("mark"), "the match is highlighted");
    key(area, "p", { ctrlKey: true });
    assert.ok(env.all(".xs-item", pop)[options.length - 1].classList.contains("kb-active"), "Ctrl+P wraps to the last row");
    key(area, "n", { ctrlKey: true });
    key(area, "Escape");
    assert.ok(!env.one(".xs-pop.nb-suggest"), "Esc closes");
    key(area, " ", { ctrlKey: true });
    key(area, "Enter");
    assert.strictEqual(area.value, "See [[Buoy hardware]]");
    env.click("Save");
    assert.ok(env.XN.notebook.page("glossary").body.indexOf("[[Buoy hardware]]") >= 0);
});
check("journal: write today, mood by keyboard, save", function () {
    const env = boot();
    env.go("#/notebook/journal/2026-12-03");
    const area = env.one("textarea.nb-journal-text");
    env.type(area, "Range test went fine #radio");
    key(env.one(".nb-moods"), "End");
    env.click("Save entry");
    noError(env, "journal save");
    const entry = env.XN.notebook.jr.byDate(env.XN.data.get("notebook").journal)["2026-12-03"];
    assert.ok(entry && entry.mood === 5 && entry.tags.indexOf("radio") >= 0);
    assert.strictEqual(env.all(".nb-week-day").length, 7);
});
check("calendar: Enter on a day adds an event, arrows move, Alt+arrows move an item", function () {
    const env = boot();
    env.XN.state.set({ nbCalView: "month" });
    env.go("#/notebook/calendar");
    const cell = fk(env, "day:2026-12-02");
    cell.focus();
    key(cell, "ArrowRight");
    assert.strictEqual(env.document.activeElement.getAttribute("data-day"), "2026-12-03");
    key(env.document.activeElement, "Enter");
    const form = env.one(".nb-pop .nb-form");
    assert.ok(form, "quick form");
    env.one("input[type=\"text\"]", form).value = "Dry run";
    const before = env.XN.data.get("notebook").events.length;
    env.click("Save", env.one(".nb-pop"));
    assert.strictEqual(env.XN.data.get("notebook").events.length, before + 1);
    assert.ok(!env.one(".nb-pop"), "popover closed");
    const event = env.XN.data.get("notebook").events[before];
    const item = fk(env, "item:event:" + event.id + ":2026-12-03");
    key(item, "ArrowRight", { altKey: true });
    assert.strictEqual(event.date, "2026-12-04");
    ["week", "day", "agenda"].forEach(function (mode) { env.XN.state.set({ nbCalView: mode }); env.flush(); noError(env, mode); });
});
check("tables: arrows and Enter edit a cell, every view type renders, the row drawer opens", function () {
    const env = boot();
    env.go("#/notebook/tables/projects");
    const grid = env.one("table.nb-grid");
    assert.ok(grid);
    const first = env.all("[data-fk]", grid).filter(function (el) { return el.getAttribute("data-fk").indexOf("cell:") === 0 && el.getAttribute("tabindex") === "0"; })[0];
    assert.ok(first, "one cell in the Tab order");
    const rowId = first.getAttribute("data-fk").split(":")[1];
    first.focus();
    key(first, "ArrowRight");
    assert.strictEqual(env.document.activeElement.getAttribute("data-fk"), "cell:" + rowId + ":status");
    key(env.document.activeElement, "ArrowLeft");
    key(env.document.activeElement, "Enter");
    const input = env.one("input.nb-cellinput");
    assert.ok(input, "inline editor");
    input.value = "Renamed row";
    key(input, "Enter");
    env.flush();
    const table = env.XN.util.byId(env.XN.data.get("notebook").tables, "projects");
    assert.strictEqual(env.XN.util.byId(table.rows, rowId).cells.name, "Renamed row");
    ["Board", "Cards", "Calendar"].forEach(function (label) { env.click(label, env.one(".nb-viewbar")); noError(env, label); });
    env.go("#/notebook/tables/projects/r1");
    assert.ok(env.one(".drawer .nb-rowdrawer"), "row drawer");
});
check("templates, tasks and bookmarks search through the shared matcher and highlight", function () {
    const env = boot();
    /* media is left out: its thumbnails need the SVG parsing the DOM stub does not have */
    [["#/notebook/templates", "meet", ".nb-tpl-grid mark"], ["#/notebook/tasks", "gask", "table.dt mark"], ["#/notebook/bookmarks", "tide", ".list mark"]].forEach(function (c) {
        env.go(c[0]);
        env.type(env.all("input", env.root).filter(function (el) { return el.getAttribute("type") === "search"; })[0], c[1]);
        env.flush();
        noError(env, c[0]);
        assert.ok(env.one(c[2]), c[0] + " highlights " + c[1]);
        env.type(env.all("input", env.root).filter(function (el) { return el.getAttribute("type") === "search"; })[0], "zzzzqq");
        assert.ok(!env.one(c[2]), c[0] + " nothing under the threshold");
        env.type(env.all("input", env.root).filter(function (el) { return el.getAttribute("type") === "search"; })[0], "");
    });
});
