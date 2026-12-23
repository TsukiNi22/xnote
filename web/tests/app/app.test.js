/* Application screens model test (node, no dependency): node web/tests/app/app.test.js
   Level rules, alias generator with duplicates, passphrase strength, migration matrix, line diff. */
"use strict";

const assert = require("assert");
global.XN = {};
const app = require("../../js/views/app/common/00-model.js");

function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}

/* ---------- level rules ---------- */
check("Notebook is Open only", function () {
    assert.deepStrictEqual(app.allowedLevels("notebook"), ["open"]);
    assert.strictEqual(app.defaultLevel("notebook"), "open");
});
check("Vault is encrypted at least", function () {
    assert.deepStrictEqual(app.allowedLevels("vault"), ["restricted", "custom"]);
    assert.strictEqual(app.levelAllowed("vault", "open"), false);
    assert.strictEqual(app.flagsOf("vault", "custom", { encrypted: false, sensitive: false }).encrypted, true);
});
check("Profiler supports every level, default Restricted", function () {
    assert.deepStrictEqual(app.allowedLevels("profiler"), ["open", "restricted", "custom"]);
    assert.strictEqual(app.defaultLevel("profiler"), "restricted");
});
check("Vault Custom: encrypted forced on, sensitive free", function () {
    const rules = app.customRules("vault");
    assert.strictEqual(rules.encrypted.forced, true);
    assert.strictEqual(rules.encrypted.value, true);
    assert.strictEqual(rules.sensitive.forced, false);
    assert.deepStrictEqual(app.normalizeCustom("vault", { encrypted: false, sensitive: true }), { encrypted: true, sensitive: true });
});
check("Notebook Custom switches are forced off", function () {
    assert.deepStrictEqual(app.normalizeCustom("notebook", { encrypted: true, sensitive: true }), { encrypted: false, sensitive: false });
});
check("presets give the flags", function () {
    assert.deepStrictEqual(app.flagsOf("profiler", "open"), { encrypted: false, sensitive: false });
    assert.deepStrictEqual(app.flagsOf("profiler", "restricted"), { encrypted: true, sensitive: true });
    assert.deepStrictEqual(app.flagsOf("profiler", "custom", { encrypted: false, sensitive: true }), { encrypted: false, sensitive: true });
});
check("fixLevel falls back to the default of the mode", function () {
    assert.strictEqual(app.fixLevel("notebook", "restricted"), "open");
    assert.strictEqual(app.fixLevel("vault", "open"), "restricted");
    assert.strictEqual(app.fixLevel("profiler", "custom"), "custom");
});

/* ---------- alias generator ---------- */
check("every theme has enough words in EN and FR", function () {
    app.ALIAS_THEMES.forEach(function (theme) {
        ["en", "fr"].forEach(function (lang) {
            const words = app.aliasWords(theme, lang);
            assert.ok(words.length >= 20, theme + " " + lang);
            assert.strictEqual(new Set(words.map(function (w) { return w.toLowerCase(); })).size, words.length, "duplicate word in " + theme + " " + lang);
        });
    });
});
check("duplicates are numbered: Otter, Otter (2), Otter (3)", function () {
    assert.strictEqual(app.uniqueLabel("Otter", []), "Otter");
    assert.strictEqual(app.uniqueLabel("Otter", ["Otter"]), "Otter (2)");
    assert.strictEqual(app.uniqueLabel("Otter", ["Otter", "Otter (2)"]), "Otter (3)");
    assert.strictEqual(app.uniqueLabel("otter", ["Otter"]), "otter (2)");
});
check("generateAlias avoids taken words and always returns a unique label", function () {
    const words = app.aliasWords("animals", "en");
    const taken = words.slice(0, words.length - 1);
    assert.strictEqual(app.generateAlias("animals", taken, function () { return 0; }, "en"), words[words.length - 1]);
    const all = app.generateAlias("animals", words, function () { return 0.5; }, "en");
    assert.ok(/ \(2\)$/.test(all), all);
    assert.ok(words.indexOf(app.generateAlias("animals", [], null, "en")) >= 0);
});
check("baseLabels: display name, alias, open name; duplicates numbered in order", function () {
    const mk = function (id, level, extra) { return Object.assign({ id: id, mode: "profiler", level: level, custom: {}, name: "Real " + id }, extra); };
    const labels = app.baseLabels([
        mk("a", "open"),
        mk("b", "restricted", { alias: "Otter" }),
        mk("c", "restricted", { alias: "Otter" }),
        mk("d", "restricted", { alias: "Fern", display: "Shopping lists" }),
    ]);
    assert.strictEqual(labels.a, "Real a");
    assert.strictEqual(labels.b, "Otter");
    assert.strictEqual(labels.c, "Otter (2)");
    assert.strictEqual(labels.d, "Shopping lists");
});
check("an encrypted base never shows its real name", function () {
    const labels = app.baseLabels([{ id: "x", mode: "vault", level: "restricted", custom: {}, name: "Secret Name", alias: "Fern" }]);
    assert.notStrictEqual(labels.x, "Secret Name");
});

/* ---------- passphrase strength ---------- */
check("strength: empty, common and short are weak", function () {
    assert.strictEqual(app.strength("").score, 0);
    assert.strictEqual(app.strength("password").score, 0);
    assert.ok(app.strength("abc123").score <= 1);
    assert.ok(app.strength("Zx9$k").score <= 1);
});
check("strength: a long passphrase is strong, and grows with length", function () {
    assert.ok(app.strength("correct horse battery staple").score >= 3);
    assert.ok(app.strength("orange-harbour-lamp-77-quiet").score >= app.strength("orange-harbour").score);
    assert.ok(app.strength("aaaaaaaaaaaaaaaa").score <= 1);
});

/* ---------- migration matrix ---------- */
check("matrix is 3 x 3 with a diagonal", function () {
    const m = app.migrationMatrix();
    assert.strictEqual(m.length, 3);
    m.forEach(function (row, i) { assert.strictEqual(row.length, 3); assert.strictEqual(row[i].kind, "same"); });
});
check("possible and impossible changes", function () {
    assert.strictEqual(app.migrationKind("profiler", "notebook"), "possible");
    assert.strictEqual(app.migrationKind("vault", "notebook"), "possible");
    assert.strictEqual(app.migrationKind("notebook", "profiler"), "possible");
    assert.strictEqual(app.migrationKind("profiler", "vault"), "impossible");
    assert.strictEqual(app.migrationKind("notebook", "vault"), "impossible");
    assert.strictEqual(app.migrationKind("vault", "profiler"), "impossible");
});
check("impossible changes are explained", function () {
    const plan = app.migrationPlan("notebook", "vault", { level: "open", custom: {} });
    assert.strictEqual(plan.kind, "impossible");
    assert.ok(/^app\.mig\.no\./.test(plan.reasonKey));
    assert.strictEqual(plan.warnings.length, 0);
});
check("Vault -> Notebook: decryption, passphrase, double confirmation", function () {
    const plan = app.migrationPlan("vault", "notebook", { level: "custom", custom: { encrypted: true, sensitive: false } });
    assert.strictEqual(plan.kind, "possible");
    assert.strictEqual(plan.blocked, null);
    assert.strictEqual(plan.decrypt, true);
    assert.strictEqual(plan.passphrase, true);
    assert.strictEqual(plan.confirmations, 2);
    assert.strictEqual(plan.level, "open");
    assert.strictEqual(plan.warnings[0], "decrypt");
});
check("Profiler -> Notebook: flattened, relations become links, Open only", function () {
    const plan = app.migrationPlan("profiler", "notebook", { level: "open", custom: {} });
    assert.ok(plan.warnings.indexOf("flatten") >= 0 && plan.warnings.indexOf("relations_links") >= 0);
    assert.deepStrictEqual(plan.levels, ["open"]);
    assert.strictEqual(plan.decrypt, false);
    assert.strictEqual(plan.confirmations, 1);
    const enc = app.migrationPlan("profiler", "notebook", { level: "custom", custom: { encrypted: true, sensitive: false } });
    assert.strictEqual(enc.decrypt, true);
    assert.strictEqual(enc.confirmations, 2);
});
check("a sensitive base is refused by the main app", function () {
    assert.strictEqual(app.migrationPlan("vault", "notebook", { level: "restricted", custom: {} }).blocked, "sensitive");
    assert.strictEqual(app.migrationPlan("profiler", "notebook", { level: "restricted", custom: {} }).blocked, "sensitive");
});
check("Notebook -> Profiler: the result level can be chosen, encryption is new", function () {
    const open = app.migrationPlan("notebook", "profiler", { level: "open", custom: {} }, "open");
    assert.strictEqual(open.encrypt, false);
    const restricted = app.migrationPlan("notebook", "profiler", { level: "open", custom: {} }, "restricted");
    assert.strictEqual(restricted.encrypt, true);
    assert.deepStrictEqual(restricted.levels, ["open", "restricted", "custom"]);
});

/* ---------- diff ---------- */
check("diffLines: added, removed and unchanged lines", function () {
    const d = app.diffLines("a\nb\nc\n", "a\nB\nc\nd\n");
    assert.deepStrictEqual(d.map(function (x) { return x.t + x.text; }), ["=a", "-b", "+B", "=c", "+d"]);
    assert.deepStrictEqual(app.diffLines("", "x\ny\n").map(function (x) { return x.t; }), ["+", "+"]);
    assert.deepStrictEqual(app.diffLines("x\n", "").map(function (x) { return x.t; }), ["-"]);
});

/* ---------- MCP ---------- */
check("MCP modes match the SPEC table", function () {
    const by = {};
    app.MCP_MODES.forEach(function (m) { by[m.id] = m; });
    assert.deepStrictEqual(Object.keys(by), ["read", "append", "propose", "full-propose", "full"]);
    assert.strictEqual(by.read.reads, true);
    assert.strictEqual(by.read.writes, "no");
    assert.strictEqual(by.append.reads, false);
    assert.strictEqual(by.append.writes, "direct");
    assert.strictEqual(by.propose.reads, false);
    assert.strictEqual(by.propose.writes, "inbox");
    assert.strictEqual(by["full-propose"].reads, true);
    assert.strictEqual(by["full-propose"].writes, "inbox");
    assert.strictEqual(by.full.writes, "direct");
    assert.strictEqual(app.authorTag("Tsukini"), "Tsukini · ai");
});
check("MCP answers per mode: refused as if the endpoint did not exist", function () {
    assert.strictEqual(app.mcpDecide("search", "read").result, "ok");
    assert.strictEqual(app.mcpDecide("write_page", "read").note, "read_only");
    assert.strictEqual(app.mcpDecide("search", "append").result, "refused");
    assert.strictEqual(app.mcpDecide("append_note", "append").result, "ok");
    assert.strictEqual(app.mcpDecide("propose_edit", "propose").result, "inbox");
    assert.strictEqual(app.mcpDecide("propose_edit", "full").result, "refused");
    assert.strictEqual(app.mcpDecide("search", "full-propose").result, "ok");
    assert.strictEqual(app.mcpDecide("write_page", "full-propose").result, "refused");
    assert.strictEqual(app.mcpDecide("write_page", "full").result, "ok");
    assert.strictEqual(app.mcpDecide("nope", "full").result, "refused");
});

/* ---------- clear-text label (SPEC: only a custom display name) ---------- */
require("../../js/views/app/common/00a-labels.js");
check("clear-text mark: generated alias is not flagged", function () {
    assert.strictEqual(app.hasClearLabel({ alias: "Otter" }), false);
    assert.strictEqual(app.hasClearLabel({ alias: "Otter", display: "" }), false);
    assert.strictEqual(app.hasClearLabel({ alias: "Otter", display: "   " }), false);
});
check("clear-text mark: custom display name is flagged", function () {
    assert.strictEqual(app.hasClearLabel({ alias: "Fern", display: "Shopping lists" }), true);
    assert.strictEqual(app.hasClearLabel(null), false);
});

/* ---------- scenarios (the whole POC loaded in a node vm with a tiny DOM: tests/boot.js) ---------- */
const boot = require("../boot.js");
function fresh(lang) { return boot({ lang: lang || "en" }); }
function run(env, id) { assert.ok(env.XN.app.runScenario(id), "unknown scenario " + id); env.flush(); }
function noteText(env) { const n = env.one(".poc-note"); return n ? n.textContent : ""; }

check("scenarios: every scenario of the catalog has its strings, runs, and the demo route fires it", function () {
    const env = fresh();
    const app = env.XN.app;
    assert.ok(app.SCENARIOS.length >= 18);
    ["usb", "server-lost", "sensitive-found", "duress", "self-destruct", "mcp-read", "mcp-propose", "mcp-full", "panic", "lock"].forEach(function (id) { assert.ok(app.hasScenario(id), id); });
    app.SCENARIOS.forEach(function (sc) {
        ["title", "text"].forEach(function (k) { assert.ok(env.XN.i18n.has("app.sc." + sc.id + "." + k), sc.id + "." + k); });
        assert.ok(env.XN.i18n.has("app.sc." + sc.id + ".end") || env.XN.i18n.has("app.sc." + sc.id + ".start"), sc.id + " has an ending note");
        app.restoreDemo();
        env.go("#/app/demo/" + sc.id);
        assert.strictEqual(app.lastScenario, sc.id, sc.id + " fired by #/app/demo/" + sc.id);
    });
});
check("scenarios: USB unplugged on an encrypted base wipes (RAM, page, clipboard) and tells the vault", function () {
    const env = fresh();
    const reasons = [];
    env.XN.bus.on("vault:lock", function (ev) { reasons.push(ev.reason); });
    run(env, "usb");
    assert.ok(env.one(".app-wipe"), "wipe screen");
    const t = env.text(env.one(".app-wipe"));
    assert.ok(/USB key unplugged/.test(t) && /Clipboard cleared/.test(t) && /overwritten with zeros/.test(t), t);
    assert.strictEqual(env.XN.app.session.unlockedId, null);
    assert.deepStrictEqual(reasons, ["usb"]);
    assert.ok(/Final state/.test(noteText(env)));
});
check("scenarios: USB unplugged on an Open base is a plain notice, no wipe", function () {
    const env = fresh();
    run(env, "usb-open");
    assert.strictEqual(env.one(".app-wipe"), null);
    assert.ok(/base closed/i.test(env.text(env.one(".modal"))), "notice");
});
check("scenarios: server lost counts 3 missed heartbeats in a banner, then wipes", function () {
    const env = fresh();
    const app = env.XN.app;
    app.openBase(app.findBase("blue-heron"), true);
    app.settingsOf(app.findBase("blue-heron")).prot.serverLost = true;
    const hb = app.serverLost();
    assert.ok(env.one(".app-hb"), "banner");
    assert.strictEqual(hb.misses, 0);
    assert.ok(/0 of 3/.test(env.text(env.one(".app-hb"))));
    env.step(1);
    assert.strictEqual(hb.misses, 1);
    assert.ok(/1 of 3/.test(env.text(env.one(".app-hb"))) && /wipe in 4 s/.test(env.text(env.one(".app-hb"))));
    env.flush();
    assert.strictEqual(app.heartbeat(), null);
    assert.strictEqual(env.one(".app-hb"), null);
    assert.ok(/Server lost/.test(env.text(env.one(".app-wipe"))));
});
check("scenarios: server back before the end resumes without a wipe", function () {
    const env = fresh();
    run(env, "server-back");
    assert.strictEqual(env.one(".app-wipe"), null);
    assert.strictEqual(env.XN.app.heartbeat(), null);
    assert.strictEqual(env.one(".app-hb"), null);
    assert.notStrictEqual(env.XN.app.session.unlockedId, null, "the base stays unlocked");
});
check("scenarios: sensitive base found by the main app: refused, listed under its alias, open bases offered", function () {
    const env = fresh();
    run(env, "sensitive-found");
    assert.strictEqual(env.XN.router.current.viewId, "app.picker");
    const t = env.text(env.one(".modal"));
    assert.ok(/Sensitive base refused/.test(t) && /Otter/.test(t) && /Harbour Notes/.test(t), t);
    assert.ok(t.indexOf("Case Blue Heron") < 0, "the real name is never shown");
    assert.ok(env.text(env.one(".app-bases")).indexOf("Case Blue Heron") < 0);
});
check("scenarios: duress passphrase opens the decoy looking exactly like a normal open; only the POC note says so", function () {
    const env = fresh();
    const app = env.XN.app;
    run(env, "duress");
    assert.ok(env.one(".modal input"), "passphrase prompt");
    env.type(env.one(".modal input"), "decoy-demo");
    env.click("Unlock", env.one(".modal"));
    assert.strictEqual(app.session.decoy, "blue-heron");
    assert.strictEqual(env.one(".toast"), null, "no toast");
    assert.strictEqual(env.one(".app-wipe"), null);
    assert.strictEqual(env.XN.router.current.mode, "profiler", "the base is open");
    assert.ok(/Decoy opened/.test(noteText(env)));
    /* a normal open leaves the same screen (same route), without any POC note */
    const route = env.XN.router.current.hash;
    app.restoreDemo();
    app.requestOpen(app.findBase("blue-heron"));
    env.type(env.one(".modal input"), "demo-pass");
    env.click("Unlock", env.one(".modal"));
    assert.strictEqual(env.XN.router.current.hash, route);
    assert.strictEqual(noteText(env), "");
});
check("scenarios: duress passphrase set to wipe wipes the real base", function () {
    const env = fresh();
    run(env, "duress-wipe");
    env.type(env.one(".modal input"), "decoy-demo");
    env.click("Unlock", env.one(".modal"));
    assert.ok(/Duress passphrase/.test(env.text(env.one(".app-wipe"))));
    assert.ok(/real base was wiped/.test(noteText(env)));
});
check("scenarios: N failures: 3/5, 4/5 with the last warning, 5/5 self-destruct, base gone until Restore demo", function () {
    const env = fresh();
    const app = env.XN.app;
    run(env, "self-destruct");
    const wrong = function () { env.type(env.one(".modal input"), "nope"); env.click("Unlock", env.one(".modal")); };
    wrong();
    assert.strictEqual(app.session.failures["grey-lantern"], 3);
    assert.ok(/2 attempts left/.test(env.text(env.one(".modal"))));
    assert.strictEqual(env.one(".app-pass-msg.danger"), null);
    wrong();
    assert.strictEqual(app.session.failures["grey-lantern"], 4);
    assert.ok(env.one(".app-pass-msg.danger"), "last warning");
    wrong();
    assert.ok(app.session.destroyed["grey-lantern"]);
    assert.ok(/Self-destruct/.test(env.text(env.one(".app-wipe"))));
    env.click("Back to the picker", env.one(".app-wipe"));
    assert.strictEqual(env.XN.router.current.viewId, "app.picker");
    assert.ok(env.text(env.one(".app-bases")).indexOf("Otter (2)") < 0, "gone from the picker");
    assert.ok(env.one(".app-gone"));
    env.click("Restore", env.one(".app-gone"));
    assert.ok(!app.session.destroyed["grey-lantern"]);
    assert.ok(env.text(env.one(".app-bases")).indexOf("Otter (2)") >= 0, "back after the restore");
});
check("scenarios: the fast button starts at 4/5, the automatic one runs to the destruction", function () {
    const env = fresh();
    const app = env.XN.app;
    run(env, "self-destruct-fast");
    assert.strictEqual(app.session.failures["grey-lantern"], 4);
    env.type(env.one(".modal input"), "nope");
    env.click("Unlock", env.one(".modal"));
    assert.ok(app.session.destroyed["grey-lantern"]);
    run(env, "countdown");
    assert.ok(app.session.destroyed["grey-lantern"]);
    assert.ok(env.one(".app-wipe"));
});
check("scenarios: incoming MCP calls follow the mode of the base", function () {
    const env = fresh();
    const app = env.XN.app;
    const harbour = app.findBase("harbour-notes");
    run(env, "mcp-read");
    let e = app.settingsOf(harbour).mcp.log[0];
    assert.strictEqual(e.result, "refused");
    assert.ok(/no such endpoint/.test(e.note), e.note);
    assert.strictEqual(env.XN.router.current.viewId, "app.settings");
    const pending = app.pendingProposals(harbour);
    run(env, "mcp-propose");
    assert.strictEqual(app.pendingProposals(harbour), pending + 1);
    assert.strictEqual(app.settingsOf(harbour).mcp.log[0].result, "inbox");
    assert.strictEqual(env.XN.router.current.params[1], "inbox");
    run(env, "mcp-full");
    e = app.settingsOf(harbour).mcp.log[0];
    assert.strictEqual(e.result, "ok");
    assert.ok(/Tsukini · ai/.test(e.note), e.note);
    assert.strictEqual(app.settingsOf(harbour).mcp.history[0].author, "Tsukini · ai");
    run(env, "mcp-append");
    assert.ok(/appended/.test(app.settingsOf(harbour).mcp.log[0].note));
    run(env, "mcp-sensitive");
    const heron = app.settingsOf(app.findBase("blue-heron")).mcp;
    assert.strictEqual(heron.log[0].notice, true);
    assert.ok(/notice sent to the AI/.test(heron.log[0].note));
    assert.strictEqual(app.settingsOf(harbour).mcp.log[0].notice, false, "no notice on a base that is not sensitive");
});
check("scenarios: panic key (Esc x3) ends on the neutral page, lock and idle wipe then ask the passphrase again", function () {
    const env = fresh();
    run(env, "panic");
    assert.ok(env.one(".app-neutral"), "neutral page");
    assert.ok(env.text(env.one(".app-neutral")).toLowerCase().indexOf("xnote") < 0, "no sign of xnote on the neutral page");
    ["lock", "idle"].forEach(function (id) {
        run(env, id);
        assert.ok(env.one(".app-wipe"), id);
        env.click("Type the passphrase again", env.one(".app-wipe"));
        assert.strictEqual(env.one(".app-wipe"), null);
        assert.ok(env.one(".modal input"), id + ": the passphrase is asked again");
    });
});
check("scenarios: restoreDemo puts everything back", function () {
    const env = fresh();
    const app = env.XN.app;
    run(env, "self-destruct-fast");
    env.type(env.one(".modal input"), "nope");
    env.click("Unlock", env.one(".modal"));
    run(env, "mcp-full");
    run(env, "duress");
    app.restoreDemo();
    assert.strictEqual(Object.keys(app.session.destroyed).length, 0);
    assert.strictEqual(Object.keys(app.session.failures).length, 0);
    assert.strictEqual(app.session.decoy, null);
    assert.strictEqual(env.one(".app-wipe"), null);
    assert.strictEqual(env.one(".modal"), null);
    assert.strictEqual(env.one(".poc-note"), null);
    assert.strictEqual(app.settingsOf(app.findBase("harbour-notes")).mcp.enabled, false);
    assert.strictEqual(app.settingsOf(app.findBase("blue-heron")).prot.duress, false);
    assert.strictEqual(app.settingsOf(app.findBase("harbour-notes")).mcp.history.length, 0);
    env.go("#/app/picker");
    assert.strictEqual(env.all(".bl-row", env.one(".app-bases")).length, 6);
});
check("scenarios: the panel lists every scenario, runs one and restores", function () {
    const env = fresh("fr");
    const app = env.XN.app;
    app.scenarioPanel(true);
    const panel = env.one(".poc-panel");
    assert.ok(panel);
    assert.strictEqual(env.all(".sc-item", panel).length, app.SCENARIOS.length);
    assert.ok(env.text(panel).indexOf("Restaurer la démo") >= 0, "French strings");
    env.click("Clé USB débranchée", panel);
    assert.strictEqual(env.one(".poc-panel"), null, "the panel closes");
    assert.ok(env.one(".app-wipe"));
});

/* ---------- --tty preview (14-tty-model.js, 15-tty.js) ---------- */
function ttyKeys(env, keys) { Array.from(keys).forEach(function (k) { env.window.dispatchEvent(new env.window.KeyboardEvent("keydown", { key: k })); }); }
function ttyKey(env, k) { env.window.dispatchEvent(new env.window.KeyboardEvent("keydown", { key: k })); env.flush(); }
function lines(text) { return text.split("\n"); }

check("tty: every screen is a fixed-width frame (80x24 and 100x30) with box-drawing characters and key hints", function () {
    const env = fresh();
    const XN = env.XN;
    const tty = XN.app.tty;
    [[80, 24], [100, 30]].forEach(function (sz) {
        tty.setSize(sz[0], sz[1]);
        const screens = [tty.picker(), tty.settings(XN.app.findBase("blue-heron")), tty.search("lantern"), tty.search(""), tty.limited("profiler.graph"), tty.limited("notebook.media"),
            tty.passphrase({ base: XN.app.findBase("grey-lantern"), max: 5, msg: "", level: "" }, 3),
            tty.wipe({ reason: "usb", base: XN.app.findBase("usb-secret") }), tty.dialog({ title: "T", text: "x".repeat(300), buttons: ["OK"] })];
        ["profiler", "notebook", "vault"].forEach(function (m) { screens.push(tty.home(m)); });
        screens.forEach(function (sc, i) {
            const rows = lines(tty.frame(sc));
            assert.strictEqual(rows.length, sz[1], "screen " + i + " rows at " + sz[0]);
            rows.forEach(function (r, j) { assert.strictEqual(Array.from(r).length, sz[0], "screen " + i + " line " + j + " width " + Array.from(r).length + ": " + r); });
            assert.ok(/^┌/.test(rows[0]) && /┘$/.test(rows[rows.length - 1]) && rows[rows.length - 3].charAt(0) === "├", "box drawing");
            assert.ok(/\[[^\]]+\]/.test(rows[rows.length - 2]), "key hints on screen " + i);
        });
    });
    tty.setSize(100, 30);
});
check("tty: the picker never shows the real name of a restricted base, in EN and FR, with the clear-text mark where it applies", function () {
    ["en", "fr"].forEach(function (lang) {
        const env = fresh(lang);
        const app = env.XN.app;
        const check1 = function () {
            const text = app.tty.text();
            app.installs().forEach(function (inst) {
                inst.bases.forEach(function (b) {
                    if (app.isEncrypted(b)) { assert.ok(text.indexOf(b.name) < 0, lang + ": real name leaked: " + b.name); }
                });
            });
            return text;
        };
        env.go("#/app/picker");
        const text = check1();
        ["Otter", "Otter (2)", "Fern", "Shopping lists", "Quartz", "Harbour Notes"].forEach(function (w) { assert.ok(text.indexOf(w) >= 0, w); });
        assert.ok(text.indexOf(env.XN.t("app.clear.short")) >= 0, "readable-without-passphrase mark");
        assert.ok(text.indexOf(env.XN.t("tty.picker.state.locked")) >= 0);
        app.session.destroyed["grey-lantern"] = true;
        const after = check1();
        assert.ok(after.indexOf("Otter (2)") < 0, "a destroyed base leaves the list");
        env.go("#/app/picker");
        assert.ok(env.XN.router.current.viewId === "app.picker");
    });
});
check("tty: the search returns the same documents as XN.search, grouped by section", function () {
    const env = fresh();
    const XN = env.XN;
    [["notebook", "lantern"], ["notebook", "mooring permit"], ["profiler", "voss"], ["vault", "mail"], ["notebook", "zzzzqx"]].forEach(function (c) {
        XN.state.set({ mode: c[0] });
        const real = XN.search.engine(c[0]).query(c[1]).results;
        const found = XN.app.tty.searchResults(c[1], c[0]);
        assert.strictEqual(found.total, real.length, c.join(": ") + " count");
        const flat = [];
        found.groups.forEach(function (g) { g.items.forEach(function (d) { flat.push(d.id); assert.strictEqual(d.section, g.section); }); });
        assert.strictEqual(JSON.stringify(flat.slice().sort()), JSON.stringify(real.map(function (r) { return r.doc.id; }).sort()), c.join(": ") + " ids");
        const text = XN.app.tty.text({ search: c[1] });
        if (real.length) { assert.ok(text.indexOf(real[0].doc.title.slice(0, 20)) >= 0 || text.indexOf("… +") >= 0, "first result shown"); } else { assert.ok(text.indexOf(XN.t("search.none")) >= 0); }
    });
});
check("tty: home screens read the data objects (counts, recent changes, tasks, masked secrets)", function () {
    const env = fresh();
    const XN = env.XN;
    const tty = XN.app.tty;
    const pr = XN.data.get("profiler");
    const text = tty.frame(tty.home("profiler"));
    assert.ok(text.indexOf("Entities " + pr.entities.length) >= 0 && text.indexOf(XN.profiler.lib.recentChanges(pr, 1)[0].entity.name) >= 0);
    const nb = XN.data.get("notebook");
    const nbText = tty.frame(tty.home("notebook"));
    assert.ok(nbText.indexOf("Tasks of the day") >= 0 && nbText.indexOf("Pages " + nb.pages.length) >= 0);
    const v = tty.frame(tty.home("vault"));
    assert.ok(v.indexOf("••••••") >= 0, "masked secrets");
    assert.ok(/clipboard cleared in \d+ s/.test(v) && v.indexOf("[c] copy") >= 0, "copy hint");
    XN.data.get("vault").entries.forEach(function (e) { e.fields.forEach(function (f) { if (f.secret && typeof f.value === "string" && f.value) { assert.ok(v.indexOf(f.value) < 0); } }); });
    ["profiler.graph", "notebook.graph", "notebook.media"].forEach(function (id) { const s = tty.frame(tty.limited(id)); assert.ok(/Limited in --tty/.test(s) && /open in GUI/.test(s), id); });
    XN.state.set({ lang: "fr" });
    assert.ok(tty.frame(tty.home("vault")).indexOf("presse-papiers vidé dans") >= 0, "French follows the switch");
});
check("tty: settings show the server, the MCP mode and the protections of the base", function () {
    const env = fresh();
    const app = env.XN.app;
    const b = app.findBase("blue-heron");
    app.settingsOf(b).mcp.mode = "full-propose";
    app.settingsOf(b).prot.duress = true;
    const text = app.tty.frame(app.tty.settings(b));
    ["Server", "MCP", "Protections", "Panic key", "Duress passphrase", "Failed attempts allowed: 5"].forEach(function (w) { assert.ok(text.indexOf(w) >= 0, w); });
    assert.ok(text.indexOf("full-propose") >= 0 && text.indexOf("sends proposals") >= 0, "MCP mode and what it allows");
    assert.ok(text.indexOf("[x] Duress passphrase: opens a decoy") >= 0);
});
check("tty: scenario screens - wipe, countdown banner, neutral page without any sign of xnote", function () {
    const env = fresh();
    const app = env.XN.app;
    run(env, "usb");
    let text = app.tty.text();
    assert.ok(/USB KEY UNPLUGGED/.test(text) && /Clipboard cleared/.test(text) && /\[Enter\]/.test(text), text);
    run(env, "panic");
    text = app.tty.text();
    assert.ok(/404 Not Found/.test(text), "neutral page");
    assert.ok(!/xnote/i.test(text) && text.indexOf("┌") < 0 && text.indexOf("[") < 0, "no frame, no hint, no xnote");
    app.restoreDemo();
    const b = app.findBase("blue-heron");
    app.openBase(b, true);
    app.settingsOf(b).prot.serverLost = true;
    const hb = app.serverLost();
    env.step(1);
    assert.ok(/SERVER NOT ANSWERING/.test(app.tty.text()) && /1 of 3/.test(app.tty.text()), "banner above the screen");
    app.heartbeatStop();
    app.restoreDemo();
    app.countdown(app.findBase("grey-lantern"));
    assert.ok(/Attempts \[□□□□□\]/.test(app.tty.text()));
    env.step(2);
    assert.ok(/\[■□□□□\]/.test(app.tty.text()) || /\[■■□□□\]/.test(app.tty.text()));
    env.flush();
    assert.ok(/SELF-DESTRUCT|Self-destruct/i.test(app.tty.text()));
});
check("tty: the TTY switch draws the screen, takes the keys (passphrase, search, wipe) and ?tty=1 turns it on", function () {
    const env = fresh();
    const app = env.XN.app;
    assert.ok(env.all(".pocbar button").some(function (b) { return /TTY/.test(b.textContent); }), "TTY button in the POC bar");
    app.ttyOn(true);
    assert.ok(app.ttyActive() && env.one(".tty") && env.document.body.classList.contains("tty-on"));
    assert.ok(env.text(env.one(".tty-screen")).indexOf("Choose a base") >= 0 || env.text(env.one(".tty-screen")).indexOf("Harbour Notes") >= 0);
    /* passphrase typed in the terminal drives the real prompt */
    env.go("#/app/picker");
    ttyKey(env, "3");
    ttyKey(env, "Enter");
    assert.ok(app.passPrompt(), "the passphrase prompt is up");
    ttyKeys(env, "wrong");
    ttyKey(env, "Enter");
    assert.strictEqual(app.session.failures["blue-heron"], 1);
    assert.ok(/Wrong passphrase/.test(env.text(env.one(".tty-screen"))));
    ttyKeys(env, "demo-pass");
    ttyKey(env, "Enter");
    assert.strictEqual(app.session.unlockedId, "blue-heron");
    assert.ok(env.text(env.one(".tty-screen")).indexOf("Entities") >= 0, "home of the profiler");
    /* search prompt */
    ttyKey(env, "/");
    ttyKeys(env, "voss");
    assert.ok(/Search: voss/.test(env.text(env.one(".tty-screen"))));
    ttyKey(env, "Escape");
    /* a wipe is followed in the terminal */
    run(env, "usb");
    app.ttyRender();
    assert.ok(/USB KEY UNPLUGGED/.test(env.text(env.one(".tty-screen"))));
    ttyKey(env, "Enter");
    assert.strictEqual(app.shown(), null);
    assert.strictEqual(env.XN.router.current.viewId, "app.picker");
    ttyKey(env, "q");
    assert.ok(!app.ttyActive() && !env.document.body.classList.contains("tty-on"));
    const url = boot({ lang: "en", search: "?tty=1" });
    assert.ok(url.XN.app.ttyActive(), "?tty=1");
});
check("scenarios: an open panel is redrawn in the new language and stays open", function () {
    const env = fresh("en");
    env.XN.app.scenarioPanel(true);
    assert.strictEqual(env.one(".poc-panel").getAttribute("aria-label"), "Scenarios");
    env.XN.state.set({ lang: "fr" });
    const panel = env.one(".poc-panel");
    assert.ok(panel, "still open");
    assert.strictEqual(env.all(".poc-panel").length, 1);
    assert.strictEqual(panel.getAttribute("aria-label"), "Scénarios");
    assert.ok(env.text(panel).indexOf("Restaurer la démo") >= 0);
    env.XN.state.set({ lang: "en" });
    env.XN.app.scenarioPanel(false);
    env.XN.state.set({ lang: "fr" });
    assert.strictEqual(env.one(".poc-panel"), null, "a closed panel stays closed");
});
