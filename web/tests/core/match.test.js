/* XN.search.match / rank / filter (js/core/search/10a-match.js, node, no dependency): node web/tests/core/match.test.js */
"use strict";

const assert = require("assert");
global.window = global;
global.XN = { util: { esc: function (t) { return String(t).replace(/[&<>"']/g, function (c) { return "&#" + c.charCodeAt(0) + ";"; }); } } };
XN.c2dmp = require("../../js/core/viewers/09a-c2dmp.js");
XN.search = require("../../js/core/search/10-search.js");
require("../../js/core/search/10a-match.js");
const S = XN.search;

function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}
const tier = function (q, text) { const m = S.match(q, text); return m ? m.tier : null; };
const cut = function (q, text) { return S.ranges(q, text).map(function (r) { return text.slice(r[0], r[1]); }); };

check("normalisation: case, accents, separators, ligatures", function () {
    assert.strictEqual(S.normalize("Éléphant_blanc.v2  (Œuvre)"), "elephant blanc v2 oeuvre");
    assert.strictEqual(tier("wifi", "Wi-Fi"), "exact");
    assert.strictEqual(tier("wi fi", "WiFi"), "exact");
    assert.strictEqual(tier("RELEVE", "relevé"), "exact");
});
check("tiers: exact > prefix > word prefix > substring > fuzzy", function () {
    const texts = ["sensor", "sensor calibration", "buoy sensor", "multisensor", "senosr"];
    assert.deepStrictEqual(texts.map(function (t) { return tier("sensor", t); }), ["exact", "prefix", "word", "substring", "fuzzy"]);
    const scores = texts.map(function (t) { return S.match("sensor", t).score; });
    assert.deepStrictEqual(scores.slice().sort(function (a, b) { return b - a; }), scores);
});
check("typos are found by c2dmp, other words are not", function () {
    [["calibraiton", "calibration"], ["clibration", "calibration"], ["sensr", "sensor"], ["setings", "Settings"], ["pssword", "password"], ["jurnal", "Journal"], ["tak", "task"], ["grpah", "Graph"]]
        .forEach(function (p) { assert.strictEqual(tier(p[0], p[1]), "fuzzy", p[0] + " / " + p[1]); });
    [["abc", "xyz"], ["task", "desk"], ["vault", "salt"], ["xyzzy", "sensor"], ["calib", "calendar"], ["journal", "tribunal"], ["settings", "strings"], ["2024", "2042"], ["ab", "ac"]]
        .forEach(function (p) { assert.strictEqual(tier(p[0], p[1]), null, p[0] + " / " + p[1]); });
});
check("ranges point into the original text", function () {
    assert.deepStrictEqual(cut("relev", "Le relevé du jour"), ["relev"]);
    assert.deepStrictEqual(cut("wifi", "Home Wi-Fi key"), ["Wi-Fi"]);
    assert.deepStrictEqual(cut("cal sen", "Sensor calibration"), ["Sen", "cal"]);
    assert.strictEqual(cut("sensr", "The sensor").join(""), "sensr");
    assert.strictEqual(S.markHtml("a<b sensor", [[4, 10]]), "a&#60;b <mark>sensor</mark>");
});
check("rank: weights, threshold, AND of the words, stable order", function () {
    const rows = [
        { id: 1, title: "Notes", body: "the sensor log" },
        { id: 2, title: "Sensor calibration", body: "buoy" },
        { id: 3, title: "Bread", tags: ["sensor"] },
        { id: 4, title: "Sensor cables", body: "darkroom" },
    ];
    const ids = function (q, o) { return S.filter(rows, q, o).map(function (r) { return r.id; }); };
    assert.deepStrictEqual(ids("sensor"), [4, 2, 3, 1]);
    assert.deepStrictEqual(ids("sensor", { keepOrder: true }), [1, 2, 3, 4]);
    assert.deepStrictEqual(ids("sensor darkroom"), [4]);
    assert.deepStrictEqual(ids("zzz"), []);
    assert.deepStrictEqual(ids(""), [1, 2, 3, 4]);
    assert.deepStrictEqual(ids("sensor", { fields: ["title"] }), [4, 2]);
    assert.deepStrictEqual(ids("senosr", { fields: [{ key: "body", weight: 0.4 }] }), [], "a fuzzy hit in a light field is under the threshold");
    const same = [{ title: "alpha one" }, { title: "alpha two" }];
    assert.deepStrictEqual(S.rank(same, "alpha").map(function (r) { return r.index; }), [0, 1]);
});
check("plain strings, getters and {en, fr} values", function () {
    assert.deepStrictEqual(S.filter(["Journal", "Graph"], "gra"), ["Graph"]);
    const rows = [{ v: { en: "Tide table", fr: "Table des marées" } }];
    assert.strictEqual(S.filter(rows, "tide", { fields: [{ key: "title", get: function (r) { return r.v; } }] }).length, 1);
});
