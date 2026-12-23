/* Search engine unit test (node, no dependency): node web/tests/core/search.test.js */
"use strict";

const assert = require("assert");
global.XN = { util: { esc: function (t) { return String(t).replace(/[&<>"']/g, function (c) { return "&#" + c.charCodeAt(0) + ";"; }); } } };
const search = require("../../js/core/search/10-search.js");
const core = search.core;

function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}

check("fold accents", function () { assert.strictEqual(core.fold("Éléphant Œuvre Çà"), "elephant oeuvre ca"); });
check("damerau transposition = 1", function () { assert.strictEqual(core.damerau("calibration", "calibraiton", 2), 1); });
check("damerau cut off", function () { assert.strictEqual(core.damerau("abc", "wxyz", 1), 2); });
check("phonetic: sounds alike", function () {
    assert.strictEqual(core.phonetic("photographie"), core.phonetic("fotografi"));
    assert.strictEqual(core.phonetic("bonjour"), core.phonetic("bonjoure"));
    assert.notStrictEqual(core.phonetic("maison"), core.phonetic("montagne"));
});

const docs = [
    { id: "p1", section: "pages", title: "Sensor calibration", tags: ["hardware"], fields: { body: "How to calibrate the pressure sensor of the buoy in the darkroom." } },
    { id: "p2", section: "pages", title: "Recette du pain au levain", tags: ["cuisine"], fields: { body: "Farine, eau, sel et levain. Pétrir puis laisser reposer la pâte." } },
    { id: "p3", section: "pages", title: "Photographie de nuit", tags: ["photo"], fields: { body: "Réglages pour la photographie de nuit en bord de mer." } },
    { id: "t1", section: "tasks", title: "Order spare sensor cables", tags: ["hardware"], fields: { body: "Check the darkroom log before ordering." } },
    { id: "s1", section: "snippets", title: "Parse CSV in python", tags: ["python"], fields: { body: "import csv reader rows" } },
];
const ix = core.createIndex(docs);
function ids(raw, opts) { return core.search(ix, raw, opts).results.map(function (r) { return r.doc.id; }); }

check("exact title match first", function () { assert.strictEqual(ids("sensor calibration")[0], "p1"); });
check("typo tolerant (transposition)", function () { assert.strictEqual(ids("calibraiton")[0], "p1"); });
check("typo tolerant (missing letter)", function () { assert.ok(ids("sensr").indexOf("p1") >= 0); });
check("accent folding", function () { assert.ok(ids("petrir").indexOf("p2") >= 0); });
check("phonetic match", function () { assert.ok(ids("fotografi").indexOf("p3") >= 0); });
check("prefix completion on the last word", function () { assert.ok(ids("calib").indexOf("p1") >= 0); });
check("glued words split", function () { assert.ok(ids("darkroomlog").indexOf("t1") >= 0); });
check("AND of words", function () { assert.deepStrictEqual(ids("sensor cables"), ["t1"]); });
check("tag filter", function () { assert.deepStrictEqual(ids("#python"), ["s1"]); });
check("facets", function () { const r = core.search(ix, "sensor"); assert.ok(r.facets.pages >= 1 && r.facets.tasks >= 1); });
check("suggestion for a typo", function () { assert.strictEqual(core.search(ix, "calibraiton").suggestion, "calibration"); });
check("completion ghost", function () { assert.ok(/^(rate|ration)$/.test(core.search(ix, "calib").completion)); });
check("section classification", function () { const c = core.classify(ix, "python csv rows"); assert.strictEqual(c.section, "snippets"); });
check("related", function () { assert.strictEqual(core.related(ix, 0, 2)[0].doc.id, "t1"); });
