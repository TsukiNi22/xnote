/* Application screens model test (node, no dependency): node poc/tests/app.test.js
   Level rules, alias generator with duplicates, passphrase strength, migration matrix, line diff. */
"use strict";

const assert = require("assert");
global.XN = {};
const app = require("../js/views/app/00-model.js");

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
require("../js/views/app/00a-labels.js");
check("clear-text mark: generated alias is not flagged", function () {
    assert.strictEqual(app.hasClearLabel({ alias: "Otter" }), false);
    assert.strictEqual(app.hasClearLabel({ alias: "Otter", display: "" }), false);
    assert.strictEqual(app.hasClearLabel({ alias: "Otter", display: "   " }), false);
});
check("clear-text mark: custom display name is flagged", function () {
    assert.strictEqual(app.hasClearLabel({ alias: "Fern", display: "Shopping lists" }), true);
    assert.strictEqual(app.hasClearLabel(null), false);
});
