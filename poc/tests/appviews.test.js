/* Application views test (node, no dependency): node poc/tests/appviews.test.js
   Base lists (picker, launch), install keyboard, settings author / content languages / filter. */
"use strict";

const assert = require("assert");
const boot = require("./boot.js");

function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}
function fresh(lang) { return boot({ lang: lang || "en" }); }
function key(el, name) { el.dispatchEvent({ type: "keydown", key: name, target: el, preventDefault: function () {}, stopPropagation: function () { this.cancelBubble = true; } }); }
function dbl(el) { el.dispatchEvent({ type: "dblclick", target: el }); }
function rows(env, root) { return env.all(".bl-row", root || env.one(".app-bases")); }
function selected(env, root) { return rows(env, root).filter(function (r) { return r.getAttribute("aria-selected") === "true"; })[0]; }
function id(el) { return el.getAttribute("data-id"); }

/* ---------- pure rules ---------- */
const app = fresh().XN.app;
check("list moves: arrows, Home / End, pages, clamped", function () {
    assert.strictEqual(app.listMove("ArrowDown", 0, 3), 1);
    assert.strictEqual(app.listMove("ArrowDown", 2, 3), 2);
    assert.strictEqual(app.listMove("ArrowUp", -1, 3), 2);
    assert.strictEqual(app.listMove("ArrowDown", -1, 3), 0);
    assert.strictEqual(app.listMove("Home", 2, 3), 0);
    assert.strictEqual(app.listMove("End", 0, 3), 2);
    assert.strictEqual(app.listMove("PageDown", 0, 20), 5);
    assert.strictEqual(app.listMove("a", 0, 3), -1);
    assert.strictEqual(app.listMove("End", 0, 0), -1);
});
check("type-ahead: prefix, cycles on a repeated letter, accents folded", function () {
    const labels = ["Otter", "Étude", "Echo", "Otter (2)"];
    assert.strictEqual(app.typeAhead(labels, -1, "o"), 0);
    assert.strictEqual(app.typeAhead(labels, 0, "o"), 3);
    assert.strictEqual(app.typeAhead(labels, 0, "oo"), 3);
    assert.strictEqual(app.typeAhead(labels, 0, "et"), 1);
    assert.strictEqual(app.typeAhead(labels, 0, "zz"), -1);
});
check("groups: pinned, then the last opened, then the others; a pin override wins", function () {
    const list = [{ id: "a", opened: "2026-01-01", pinned: true }, { id: "b", opened: "2026-03-01" }, { id: "c", opened: "2026-02-01" }, { id: "d", opened: "2025-01-01" }];
    const ids = function (g) { return g.map(function (x) { return x.id + ":" + x.items.map(function (b) { return b.id; }).join(""); }).join(" "); };
    assert.strictEqual(ids(app.groupBases(list)), "pinned:a recent:bc others:d");
    assert.strictEqual(ids(app.groupBases(list, { a: false, d: true })), "pinned:d recent:bc others:a");
});
check("palette actions of the app: ranked by XN.search over the title and the keywords", function () {
    const env = fresh();
    /* the actions are rows of the open palette only; their title is set as HTML, so the test reads their meta line */
    const has = function (q, key) {
        env.XN.palette.open(q);
        env.flush();
        const found = env.one("#pal-results").textContent.indexOf(env.XN.t(key)) >= 0;
        env.XN.palette.close();
        return found;
    };
    assert.ok(has("verrou", "app.palette.lock_meta"), "keyword");
    assert.ok(has("instal wizard", "app.palette.install_meta"), "every word, in any keyword");
    assert.ok(!has("zzqx", "app.palette.lock_meta"), "nothing alike");
});

/* ---------- picker ---------- */
check("picker: a click selects (visible state, details) without opening", function () {
    const env = fresh();
    env.go("#/app/picker");
    assert.strictEqual(rows(env).length, 6);
    const row = rows(env).filter(function (r) { return id(r) === "registry-survey"; })[0];
    row.click();
    assert.strictEqual(id(selected(env)), "registry-survey");
    assert.ok(row.classList.contains("on"));
    assert.strictEqual(row.getAttribute("tabindex"), "0");
    assert.strictEqual(rows(env).filter(function (r) { return r.getAttribute("tabindex") === "0"; }).length, 1);
    assert.ok(env.text(env.one(".app-side")).indexOf("/home/demo/xnote/registry-survey") >= 0);
    assert.strictEqual(env.XN.router.current.viewId, "app.picker");
});
check("picker: double-click and Enter open an open base", function () {
    const env = fresh();
    env.go("#/app/picker");
    dbl(rows(env).filter(function (r) { return id(r) === "registry-survey"; })[0]);
    env.flush();
    assert.strictEqual(env.XN.router.current.viewId, "profiler.home");
    env.go("#/app/picker");
    rows(env).filter(function (r) { return id(r) === "harbour-notes"; })[0].click();
    key(selected(env), "Enter");
    env.flush();
    assert.strictEqual(env.XN.router.current.mode, "notebook");
});
check("picker: arrows, Home, End and type-ahead move the selection; a locked base asks the passphrase", function () {
    const env = fresh();
    env.go("#/app/picker");
    const order = rows(env).map(id);
    key(selected(env), "Home");
    assert.strictEqual(id(selected(env)), order[0]);
    key(selected(env), "ArrowDown");
    assert.strictEqual(id(selected(env)), order[1]);
    key(selected(env), "End");
    assert.strictEqual(id(selected(env)), order[order.length - 1]);
    key(selected(env), "q");
    assert.strictEqual(id(selected(env)), "team-vault");
    key(selected(env), "Enter");
    assert.ok(env.one(".modal"));
});
check("picker: rows never show the hidden name of a locked base, the search neither", function () {
    const env = fresh();
    env.go("#/app/picker");
    assert.strictEqual(env.text().indexOf("Case Blue Heron"), -1);
    env.type(env.one(".tb input"), "heron");
    assert.strictEqual(rows(env).length, 0);
    env.type(env.one(".tb input"), "otter");
    assert.strictEqual(rows(env).length, 2);
});
check("picker: remove from list is confirmed, Put back restores", function () {
    const env = fresh();
    env.go("#/app/picker");
    rows(env).filter(function (r) { return id(r) === "registry-survey"; })[0].click();
    key(selected(env), "Delete");
    env.click("Remove from list", env.one(".modal"));
    assert.strictEqual(rows(env).length, 5);
    env.click("Put back");
    assert.strictEqual(rows(env).length, 6);
});
check("picker: import adds a base and selects it, read-only opens with the flag", function () {
    const env = fresh();
    env.go("#/app/picker");
    env.click("Import");
    env.click("Import archive", env.one(".modal"));
    assert.strictEqual(rows(env).length, 7);
    assert.strictEqual(id(selected(env)), "imported-7");
    env.click("Open read-only", env.one(".app-side"));
    assert.strictEqual(env.XN.app.session.readOnly, "imported-7");
    env.XN.app.resetSettings();
});

/* ---------- launch ---------- */
check("launch: the recent list selects, and opens from its action bar", function () {
    const env = fresh();
    env.go("#/app/launch");
    const list = env.one(".bl.compact");
    assert.strictEqual(rows(env, list).length, 4);
    rows(env, list).filter(function (r) { return id(r) === "harbour-notes"; })[0].click();
    assert.strictEqual(env.XN.router.current.viewId, "app.launch");
    env.click("Open", env.one(".bl-bar"));
    assert.strictEqual(env.XN.router.current.mode, "notebook");
});

/* ---------- install ---------- */
function radios(env) { return env.all("[role=radio]"); }
function checked(env, group) { return env.all("[role=radio]", group).filter(function (r) { return r.getAttribute("aria-checked") === "true"; })[0]; }
check("install: a radiogroup has one tab stop, arrows select, Enter goes on, Esc goes back", function () {
    const env = fresh();
    env.go("#/app/install/os");
    let group = env.one("[role=radiogroup]");
    assert.strictEqual(radios(env).filter(function (r) { return r.getAttribute("tabindex") === "0"; }).length, 1);
    key(checked(env, group), "Home");
    env.flush();
    group = env.one("[role=radiogroup]");
    assert.ok(checked(env, group).textContent.indexOf("Linux") >= 0);
    key(checked(env, group), "ArrowRight");
    env.flush();
    group = env.one("[role=radiogroup]");
    assert.ok(checked(env, group).textContent.indexOf("Windows") >= 0);
    assert.strictEqual(env.document.activeElement.getAttribute("aria-checked"), "true");
    key(env.document.activeElement, "Enter");
    env.flush();
    assert.strictEqual(env.XN.router.current.params[0], "mode");
    key(env.document.activeElement, "Escape");
    env.flush();
    assert.strictEqual(env.XN.router.current.params[0], "os");
});
check("install: the suggested folders are a choice list; a double-click goes on", function () {
    const env = fresh();
    env.go("#/app/install/target");
    assert.ok(env.text().indexOf("6 bases already there") >= 0);
    const tile = radios(env)[1];
    tile.click();
    env.flush();
    dbl(radios(env)[1]);
    env.flush();
    assert.strictEqual(env.XN.router.current.params[0], "os");
});

/* ---------- settings ---------- */
check("settings: author and content preferences use the shared state keys", function () {
    const env = fresh();
    const st = env.XN.state;
    env.go("#/app/settings/author");
    assert.strictEqual(st.get("author.default"), "Anonymous");
    const input = env.one("[data-focus-key=author]");
    const leave = function (value, type) { input.value = value; input.dispatchEvent({ type: type, target: input }); };
    leave("Marlowe", "change");
    assert.strictEqual(st.get("author.default"), "Marlowe");
    assert.strictEqual(env.XN.app.authorDefault(), env.XN.author.get(), "thin alias");
    leave("Noor Okafor", "blur"); // taken from the completion list: no change event
    assert.strictEqual(st.get("author.default"), "Noor Okafor");
    leave("   ", "change");
    assert.strictEqual(st.get("author.default"), "Anonymous");
    env.go("#/app/settings/content");
    assert.strictEqual(env.XN.app.contentPrefs().langs.join(","), "en,fr");
    assert.ok(env.text().indexOf("not translated") >= 0);
    const de = env.all("input").filter(function (i) { return i.getAttribute("data-focus-key") === "lang:de"; })[0];
    de.checked = true;
    de.dispatchEvent({ type: "change", target: de });
    assert.strictEqual(st.get("content.langs").join(","), "en,fr,de");
});
check("content fallback: default, any, hide", function () {
    const r = fresh().XN.app.resolveContent;
    assert.strictEqual(r(["en", "fr"], "fr", "en", "default").translated, true);
    assert.strictEqual(r(["en"], "fr", "en", "default").lang, "en");
    assert.strictEqual(r(["de"], "fr", "en", "default").lang, null);
    assert.strictEqual(r(["de"], "fr", "en", "any").lang, "de");
    assert.strictEqual(r(["en"], "fr", "en", "hide").lang, null);
});
check("settings filter: finds by label and keyword in both languages, Enter jumps and marks", function () {
    const env = fresh();
    env.go("#/app/settings/general");
    const input = env.one(".app-set-filter input");
    env.type(input, "panic");
    assert.strictEqual(env.all(".app-set-hit")[0].getAttribute("data-section"), "protections");
    env.type(input, "anonyme");
    assert.strictEqual(env.all(".app-set-hit")[0].getAttribute("data-section"), "author");
    key(input, "Enter");
    env.flush();
    assert.strictEqual(env.XN.router.current.params[0], "author");
    assert.ok(env.one(".app-hit"), "the setting is marked");
});
check("settings filter: every entry has its strings and its section", function () {
    const env = fresh("fr");
    const app = env.XN.app;
    const all = ["general", "server", "mcp", "protections", "sources", "author", "content", "appearance"];
    const entries = app.settingsEntries(all, app.findBase("blue-heron"));
    entries.forEach(function (e) {
        assert.ok(e.label && e.label !== e.key, e.key);
        assert.ok(app.sections[e.section], e.section);
    });
    assert.ok(entries.length > app.settingsEntries(all, app.findBase("harbour-notes")).length);
});
