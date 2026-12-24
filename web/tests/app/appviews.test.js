/* Application views test (node, no dependency): node web/tests/app/appviews.test.js
   Base lists (picker, launch), install keyboard, settings author / content languages / filter. */
"use strict";

const assert = require("assert");
const boot = require("../boot.js");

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
check("picker: read-only opens with the flag; Copy path copies the path and says so", function () {
    const env = fresh();
    const copied = [];
    env.XN.util.copyText = function (text) { copied.push(text); };
    env.go("#/app/picker");
    rows(env).filter(function (r) { return id(r) === "registry-survey"; })[0].click();
    /* a bare click: env.click would also run the timer that removes the toast */
    env.all("button", env.one(".app-side")).filter(function (b) { return b.textContent.indexOf("Copy path") >= 0; })[0].click();
    assert.strictEqual(copied.length, 1);
    assert.ok(/\/registry-survey$/.test(copied[0]), copied[0]);
    assert.ok(env.text(env.one(".toasts")).indexOf("Path copied") >= 0);
    assert.ok(env.text().indexOf("Reveal folder") < 0);
    env.click("Open read-only", env.one(".app-side"));
    assert.strictEqual(env.XN.app.session.readOnly, "registry-survey");
    env.XN.app.resetSettings();
});

/* ---------- import / export ---------- */
check("export items: locked bases stay sealed and unnamed, `only` preselects one base", function () {
    const env = fresh();
    const a = env.XN.app;
    const items = a.exportItems(a.install());
    const by = {};
    items.forEach(function (it) { by[it.id] = it; });
    assert.strictEqual(by["base:blue-heron"].clear, false);
    assert.strictEqual(by["base:harbour-notes"].clear, true);
    assert.ok(by.attachments && by.history && by.settings);
    const text = function (it) { return it.label + it.detail + String(typeof it.data === "function" ? it.data() : it.data || ""); };
    ["xnote", "json", "backup"].forEach(function (f) {
        assert.ok(a.exportItems(a.install(), null, f).every(function (it) { return text(it).indexOf("Blue Heron") < 0; }), "hidden name in " + f);
    });
    const backup = a.exportItems(a.install(), "harbour-notes", "backup").filter(function (it) { return it.checked !== false; });
    assert.strictEqual(backup.map(function (it) { return it.id + " " + it.clear + " " + it.path.split(".").pop(); }).join(), "base:harbour-notes false xnbak", "one base, so a plain file");
    assert.ok(by["base:harbour-notes"].size > 1000000, "size read from the base");
    const one = a.exportItems(a.install(), "blue-heron").filter(function (it) { return it.checked !== false; });
    assert.strictEqual(one.map(function (it) { return it.id; }).join(","), "base:blue-heron");
    assert.ok(env.XN.archive.zip([{ path: "a.txt", data: env.XN.archive.bytes(by.settings.data) }]).length > 100);
});
check("export: the view, the picker and the settings backup open the shared archive dialog", function () {
    const env = fresh();
    const open = function (hash, label) {
        env.go(hash);
        env.click(label);
        const modal = env.one(".modal");
        assert.ok(modal && env.one(".arc", modal), hash);
        assert.ok(env.all("input", modal).filter(function (x) { return x.getAttribute("type") === "password"; }).length === 2, "password twice");
        env.click("Cancel", modal);
    };
    open("#/app/transfer", "Choose what to export");
    open("#/app/picker", "Export");
    open("#/app/settings/general", "Back up");
});
check("export formats: every kind offers its data formats, the first item alone makes a plain file", function () {
    const env = fresh();
    const a = env.XN.app;
    const ids = function (kind) { return a.dataFormats(kind).map(function (f) { return f.id; }).join(" "); };
    assert.strictEqual(ids("base"), "xnote json backup");
    assert.strictEqual(ids("vault"), env.XN.vaultLogic.EXPORT_FORMATS.map(function (f) { return f.id; }).join(" "));
    assert.strictEqual(ids("notebook"), "markdown html pdf json obsidian");
    assert.strictEqual(ids("profiler"), "json csv pdf graphml gexf markdown compact");
    assert.strictEqual(ids("settings"), "json");
    const base = { mode: "notebook" };
    ["vault", "notebook", "profiler", "settings"].forEach(function (kind) {
        a.dataFormats(kind).forEach(function (f) {
            const items = a.contentItems(kind, base, f.id, "Otter");
            assert.strictEqual(items.filter(function (it) { return it.required || it.checked; }).length, 1, kind + " " + f.id);
            items.forEach(function (it) {
                const data = typeof it.data === "function" ? it.data() : it.data;
                assert.ok(data && data.length > 10 && data.indexOf("Case Blue Heron") < 0 && data.indexOf("[object ") < 0, kind + " " + f.id + " " + it.id);
                if (f.id === "json" || (it.required && /bitwarden-json|proton/.test(f.id))) { JSON.parse(data); }
                if (f.id === "csv" && /csv$/.test(it.path)) { assert.ok(data.charAt(0) === "\"", it.id); }
                if (f.id === "html") { assert.ok(data.indexOf("<!doctype html>") === 0, it.id); }
            });
        });
    });
    const graph = a.contentItems("profiler", base, "graphml", "Otter")[0].data();
    assert.ok(graph.indexOf("<graphml>") > 0 && graph.indexOf("<edge ") > 0);
});
check("export view: each kind lists its formats; a row opens the dialog on its format; a locked base is unlocked first", function () {
    const env = fresh();
    const modals = function () { return env.all(".modal"); };
    const radios = function () { return env.all("input", env.one(".modal")).filter(function (x) { return x.getAttribute("name") === "arc-data"; }); };
    const locked = function () { assert.strictEqual(radios().length, 0, "no second format choice"); return env.one(".arc-locked", env.one(".modal")).getAttribute("data-format"); };
    env.go("#/app/transfer");
    assert.strictEqual(env.all(".app-tx-formats li").length, 3);
    env.click("Notebook", env.one(".app-tx-kinds"));
    assert.strictEqual(env.all(".app-tx-formats li").length, 5);
    env.one("button", env.one("[data-format=html]")).click();
    assert.strictEqual(locked(), "html");
    env.click("Cancel", env.one(".modal"));
    env.click("Choose what to export");
    assert.strictEqual(radios().length, 5, "nothing chosen yet: the dialog offers the list");
    env.click("Cancel", env.one(".modal"));
    env.click("Vault", env.one(".app-tx-kinds"));
    assert.strictEqual(env.all(".app-tx-formats li").length, 7);
    env.one("button", env.one("[data-format=csv]")).click();
    assert.ok(!env.one(".arc"), "the passphrase comes first");
    const input = env.all("input", env.one(".modal")).filter(function (x) { return x.getAttribute("type") === "password"; })[0];
    input.value = env.XN.app.DEMO.pass;
    env.click("Unlock", env.one(".modal"));
    env.flush();
    assert.ok(env.one(".arc"), "then the dialog");
    assert.strictEqual(locked(), "csv");
    assert.ok(modals().length === 1);
});
check("export vault: a readable format without password keeps the two confirmations", function () {
    const env = fresh();
    const a = env.XN.app;
    let done = null;
    const team = env.XN.util.byId(a.install().bases, "team-vault");
    a.isEncrypted = function () { return false; };
    assert.strictEqual(a.baseFlags(team).sensitive, false);
    a.exportArchive(a.install(), { kind: "vault", base: "team-vault", format: "csv", onDone: function (r) { done = r; } });
    env.click("Export", env.one(".modal-foot"));
    assert.ok(env.text(env.document.body).indexOf("Export in clear text?") >= 0);
    env.click("I understand, continue");
    env.flush();
    const word = env.all("input").filter(function (x) { return x.getAttribute("placeholder") === "EXPORT"; })[0];
    env.click("Export in clear text");
    assert.strictEqual(done, null, "the word is needed");
    word.value = "export";
    env.click("Export in clear text");
    assert.strictEqual(done.dataFormat, "csv");
});
check("import detection: the data format from the name, archives apart", function () {
    const a = fresh().XN.app;
    const is = function (name, want) { assert.strictEqual(a.detectData(name), want, name); };
    is("team.kdbx", "vault/kdbx");
    is("vault.1pux", "vault/1pux");
    is("bitwarden_export.json", "vault/bitwarden-json");
    is("bitwarden_encrypted.json", "vault/bitwarden-enc");
    is("passwords.csv", "vault/csv");
    is("case-entities.csv", "profiler/csv");
    is("settings.json", "settings/json");
    is("journal.pdf", "notebook/pdf");
    is("graph.gexf", "profiler/gexf");
    is("export.zip", null);
    is("export.tar.gz", null);
    is("export.exe", null);
    assert.strictEqual(a.importFormats().length, 3 + 7 + 5 + 7 + 1);
});
check("import wizard: a plain data file, its format can be corrected; an encrypted format asks its password", function () {
    const env = fresh();
    env.go("#/app/transfer/import");
    env.click("bitwarden-export.json");
    assert.ok(env.text().indexOf("plain file, Vault · Bitwarden JSON") >= 0);
    env.click("Next");
    assert.strictEqual(env.all(".app-tx-list input").length, 3);
    env.click("Next");
    env.click("Import", env.one(".app-tx-foot"));
    assert.ok(env.text().indexOf("Import finished (simulated)") >= 0);
    assert.strictEqual(env.XN.app.listedBases(env.XN.app.install()).length, 6, "records add no base");
    env.click("Import another file");
    env.click("team-keepass.kdbx");
    env.click("Next");
    env.click("Next");
    assert.ok(env.text().indexOf("needs its password") >= 0);
});
check("archive detection: bytes first, then the name; .enc and the zip flag mean encrypted", function () {
    const detect = fresh().XN.app.detectArchive;
    const is = function (name, head, format, encrypted) {
        const got = detect(name, head);
        assert.strictEqual(got.format + " " + got.encrypted, format + " " + encrypted, name);
    };
    is("a.zip", [0x50, 0x4b, 3, 4, 20, 0, 0, 0], "zip", false);
    is("a.zip", [0x50, 0x4b, 3, 4, 20, 0, 1, 0], "zip", true);
    is("a.zip", null, "zip", null);
    is("a.bin", [0x37, 0x7a, 0xbc, 0xaf, 0x27, 0x1c], "7z", null);
    is("a.tar.gz", [0x1f, 0x8b], "tar.gz", false);
    is("a.tgz", null, "tar.gz", false);
    is("a.tar.zst.enc", [1, 2, 3], "tar.zst", true);
    is("a.tar.xz", null, "tar.xz", false);
    is("a.tar.bz2", null, "tar.bz2", false);
    is("notes.pdf", [0x25, 0x50], "null", false);
});
check("import plan: keep by default, replace, rename to a free name, skip the unticked", function () {
    const a = fresh().XN.app;
    const entries = [{ id: "a", name: "Notes", exists: true, renameable: true }, { id: "b", name: "Notes", exists: true, renameable: true },
        { id: "s", name: "Settings", exists: true, renameable: false }, { id: "n", name: "New", exists: false, renameable: true }, { id: "x", name: "Off", exists: false, renameable: true }];
    const say = function (rows) { return rows.map(function (r) { return r.id + ":" + r.action + (r.newName ? "=" + r.newName : ""); }).join(" "); };
    const picked = { a: true, b: true, s: true, n: true };
    assert.strictEqual(say(a.importPlan(entries, picked, {}, ["Notes"])), "a:keep b:keep s:keep n:add x:skip");
    assert.strictEqual(say(a.importPlan(entries, picked, { a: "rename", b: "rename", s: "rename" }, ["Notes", "Notes (2)"])), "a:rename=Notes (3) b:rename=Notes (4) s:keep n:add x:skip");
});
check("import wizard: contents, conflicts and summary, tagged simulated; a renamed base joins the list", function () {
    const env = fresh();
    env.go("#/app/transfer/import");
    assert.ok(env.text().indexOf("Simulated") >= 0);
    env.click("harbour-export.zip");
    assert.ok(env.text().indexOf("not encrypted") >= 0);
    env.click("Next");
    const boxes = env.all(".app-tx-list input");
    assert.strictEqual(boxes.length, 5);
    env.click("Next");
    assert.strictEqual(env.all(".app-tx-list li").length, 3, "the conflicts");
    env.click("Rename", env.one("[data-entry=base:harbour-notes]"));
    env.click("Import", env.one(".app-tx-foot"));
    assert.strictEqual(env.all("[data-action=rename]").length, 1);
    assert.strictEqual(env.all("[data-action=add]").length, 2);
    assert.ok(env.text().indexOf("Imported as Harbour Notes (2)") >= 0);
    env.go("#/app/picker");
    assert.strictEqual(rows(env).length, 8);
    env.XN.app.restoreDemo();
    assert.strictEqual(env.XN.app.listedBases(env.XN.app.install()).length, 6);
});
check("import wizard: an encrypted archive asks for its password; a wrong one is refused", function () {
    const env = fresh();
    env.go("#/app/transfer/import");
    env.click("team-backup.7z");
    env.click("Next");
    const input = env.all("input").filter(function (i) { return i.getAttribute("type") === "password"; })[0];
    env.click("Next");
    assert.ok(env.text().indexOf("needs its password") >= 0);
    input.value = "wrong";
    env.click("Next");
    assert.ok(env.text().indexOf("Wrong password") >= 0);
    input.value = "demo";
    env.click("Next");
    assert.strictEqual(input.value, "", "not kept");
    assert.strictEqual(env.all(".app-tx-list input").length, 5);
    env.click("None");
    assert.ok(env.text().indexOf("Tick at least one item") >= 0);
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
check("server mode: its limits are on screen before a mode is picked", function () {
    [["en", /plain HTTP/, /constant time/, /pairing from succeeding/, /acts as you/], ["fr", /HTTP simple/, /temps constant/, /association/, /comme vous/]].forEach(function (row) {
        const env = fresh(row[0]);
        env.go("#/app/settings/server");
        const box = env.one(".app-srv-limits");
        assert.ok(box, row[0]);
        row.slice(1).forEach(function (pattern) { assert.ok(pattern.test(box.textContent), row[0] + " " + pattern); });
    });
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
