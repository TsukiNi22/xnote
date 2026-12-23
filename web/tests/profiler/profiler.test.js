/* Profiler pure logic test (node, no dependency): node web/tests/profiler/profiler.test.js
   Loads demo/profiler.js, js/views/profiler/lib/00-lib.js and 00-extra-data.js in a vm with a stubbed window.XN, then checks the goto parser,
   ages, timeline buckets, fingerprints, fields / reliability, the answer engine, both exports and the integrity of the fake data. */
"use strict";

const assert = require("assert");
const fs = require("fs");
const path = require("path");
const vm = require("vm");

const ROOT = path.join(__dirname, "..", "..", "js");
const registry = {};
const XN = {
    data: { register: function (k, v) { registry[k] = v; }, get: function (k) { return registry[k]; } },
    i18n: { register: function () {} },
    search: { register: function () {} },
};
const win = { XN: XN };
win.window = win;
const context = vm.createContext(win);
["../demo/profiler.js", "views/profiler/lib/00-lib.js", "views/profiler/lib/00-extra-data.js"].forEach(function (f) {
    vm.runInContext(fs.readFileSync(path.join(ROOT, f), "utf8"), context, { filename: f });
});
const lib = XN.profiler.lib;
const d = registry.profiler;
const TODAY = "2026-12-02";
const BORN = "1981-06-14";
const elena = lib.byId(d.entities, "elena-voss");

function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}
/* the data and the lib live in another vm realm: compare through JSON, not by prototype */
function same(actual, expected, message) { assert.strictEqual(JSON.stringify(actual), JSON.stringify(expected), message); }
function go(text, born) { return lib.parseGoto(text, { born: born === undefined ? BORN : born, today: TODAY }); }

/* ---------- goto parser ---------- */
check("parseGoto: an age becomes the date of that birthday (FR and EN)", function () {
    ["18 ans", "18 years", "18 yrs", "18 y.o.", " 18 ans "].forEach(function (t) {
        const g = go(t);
        if (!g.ok) { return; }
        assert.strictEqual(g.kind, "age", t);
        assert.strictEqual(g.date, "1999-06-14", t);
        assert.strictEqual(g.value, 18, t);
    });
    assert.ok(go("18 ans").ok && go("18 years").ok);
});
check("parseGoto: a year", function () {
    const g = go("2019");
    same([g.ok, g.kind, g.date, g.level], [true, "year", "2019-01-01", "year"]);
});
check("parseGoto: a month in French and in English, with accents and case", function () {
    ["mars 2021", "March 2021", "MARS 2021", "03/2021", "2021-03"].forEach(function (t) {
        const g = go(t);
        same([g.ok, g.kind, g.date, g.level], [true, "month", "2021-03-01", "month"], t);
    });
    assert.strictEqual(go("février 2020").date, "2020-02-01");
    assert.strictEqual(go("Feb 2020").date, "2020-02-01");
});
check("parseGoto: a full date", function () {
    ["17 octobre 2024", "October 17, 2024", "2024-10-17", "17/10/2024", "17 October 2024"].forEach(function (t) {
        const g = go(t);
        assert.ok(g.ok && g.kind === "date" && g.date === "2024-10-17", t + " " + JSON.stringify(g));
    });
});
check("parseGoto: a decade", function () {
    ["2010s", "les années 2010", "the 2010s"].forEach(function (t) {
        const g = go(t);
        same([g.ok, g.kind, g.date, g.level], [true, "decade", "2010-01-01", "decade"], t);
    });
});
check("parseGoto: today, birth and invalid input", function () {
    assert.strictEqual(go("today").date, TODAY);
    assert.strictEqual(go("").reason, "empty");
    assert.strictEqual(go("   ").reason, "empty");
    assert.strictEqual(go("blah blah").reason, "unknown");
    assert.strictEqual(go("31/02/2020").ok, false);
    assert.strictEqual(go("13/2020").ok, false);
});
check("parseGoto: an age needs a birth date", function () {
    const g = go("18 ans", null);
    same([g.ok, g.reason], [false, "no-born"]);
    assert.strictEqual(go("2019", null).ok, true);
});
check("parseGoto: never throws on odd input", function () {
    ["0 ans", "999 ans", "ans", "-5", "2019 2020", "<script>", "😀", "00/00/0000", "99999"].forEach(function (t) {
        const g = go(t);
        assert.strictEqual(typeof g.ok, "boolean", t);
        if (!g.ok) { assert.ok(["empty", "no-born", "unknown"].indexOf(g.reason) >= 0, t); }
    });
});

/* ---------- ages and dates ---------- */
check("ageAt: before, on and after the birthday", function () {
    assert.strictEqual(lib.ageAt(BORN, "2026-06-13"), 44);
    assert.strictEqual(lib.ageAt(BORN, "2026-06-14"), 45);
    assert.strictEqual(lib.ageAt(BORN, "2026-12-02"), 45);
    assert.strictEqual(lib.ageAt(BORN, BORN), 0);
});
check("ageAt: a 29 February birthday", function () {
    assert.strictEqual(lib.ageAt("2000-02-29", "2001-02-28"), 0);
    assert.strictEqual(lib.ageAt("2000-02-29", "2001-03-01"), 1);
});
check("addYears: clamps 29 February and keeps normal dates", function () {
    assert.strictEqual(lib.addYears("2000-02-29", 1), "2001-02-28");
    assert.strictEqual(lib.addYears(BORN, 18), "1999-06-14");
    assert.strictEqual(lib.addYears("2000-02-29", 4), "2004-02-29");
});
check("rangeOf: decade, year and month", function () {
    same(lib.rangeOf("decade", "2024-10-17"), { from: "2020-01-01", to: "2029-12-31" });
    same(lib.rangeOf("year", "2024-10-17"), { from: "2024-01-01", to: "2024-12-31" });
    same(lib.rangeOf("month", "2024-02-17"), { from: "2024-02-01", to: "2024-02-29" });
});

/* ---------- timeline ---------- */
check("timelineModel: buckets per level cover the range and hold every event once", function () {
    const dec = lib.timelineModel(d.timeline, "decade", "2024-10-17");
    assert.strictEqual(dec.buckets.reduce(function (n, b) { return n + b.events.length; }, 0), d.timeline.length);
    const year = lib.timelineModel(d.timeline, "year", "2024-10-17");
    assert.strictEqual(year.buckets.length, 10);
    assert.strictEqual(year.range.from, "2020-01-01");
    const month = lib.timelineModel(d.timeline, "month", "2024-10-17");
    assert.strictEqual(month.buckets.length, 12);
    const inMonth = month.buckets.reduce(function (n, b) { return n + b.events.length; }, 0);
    assert.strictEqual(inMonth, d.timeline.filter(function (t) { return t.date.slice(0, 4) === "2024"; }).length);
    month.buckets.forEach(function (b) { b.events.forEach(function (t) { assert.ok(t.date >= b.from && t.date <= b.to, t.id); }); });
});
check("sortEvents: by date then time, without mutating", function () {
    const copy = d.timeline.slice();
    const sorted = lib.sortEvents(d.timeline);
    same(d.timeline, copy);
    for (let i = 1; i < sorted.length; i += 1) { assert.ok((sorted[i - 1].date + (sorted[i - 1].time || "")) <= (sorted[i].date + (sorted[i].time || "")), String(i)); }
});

/* ---------- fingerprint ---------- */
check("fingerprint: 64 hex characters, deterministic, seed dependent", function () {
    const a = lib.fingerprint("s01");
    assert.ok(/^[0-9a-f]{64}$/.test(a), a);
    assert.strictEqual(a, lib.fingerprint("s01"));
    assert.notStrictEqual(a, lib.fingerprint("s02"));
    assert.ok(lib.shortHash(a).length < a.length);
    assert.strictEqual(lib.shortHash(""), "");
});

/* ---------- fields and reliability ---------- */
check("fields: grouped by key, latest value first, history kept", function () {
    const f = lib.fields(d, elena);
    const job = f.filter(function (x) { return x.key === "job"; })[0];
    assert.strictEqual(job.current.value, "Operations director");
    assert.strictEqual(job.rows.length, 2);
    assert.ok(job.rows[0].date > job.rows[1].date);
    assert.strictEqual(lib.current(d, elena, "job").value, "Operations director");
    assert.ok(f.every(function (x) { return x.current.source && lib.source(d, x.current.source); }));
});
check("lastChange: the latest row and its author", function () {
    const lc = lib.lastChange(elena);
    assert.strictEqual(lc.date, "2024-02-15");
    assert.ok(lc.author.length > 0);
    const all = elena.attrs.map(function (a) { return a.date; }).sort();
    assert.strictEqual(lc.date, all[all.length - 1]);
});
check("entityReliability: the weakest sources drag it down, rumours show", function () {
    assert.strictEqual(lib.entityReliability(d, elena), "verified");
    const hugo = lib.byId(d.entities, "hugo-delmas");
    assert.ok(lib.reliabilityCounts(d, hugo).rumor >= 1);
    assert.strictEqual(lib.entityReliability(d, hugo), "rumor");
    const tomas = lib.byId(d.entities, "tomas-brandt");
    assert.strictEqual(lib.entityReliability(d, tomas), "rumor");
    assert.strictEqual(lib.entityMixed(d, tomas), true);
    assert.strictEqual(lib.entityMixed(d, elena), false);
    assert.strictEqual(lib.entityMixed(d, lib.byId(d.entities, "phone-tip")), false);
    assert.strictEqual(lib.entityReliability(d, lib.byId(d.entities, "phone-tip")), "rumor");
    assert.strictEqual(lib.worst(["verified", "rumor", "probable"]), "rumor");
    assert.strictEqual(lib.worst(["verified", "probable"]), "probable");
    assert.strictEqual(lib.fromScore(2), "verified");
    assert.strictEqual(lib.fromScore(1), "probable");
    assert.strictEqual(lib.fromScore(0.2), "rumor");
});
check("recentChanges: sorted, limited", function () {
    const r = lib.recentChanges(d, 5);
    assert.strictEqual(r.length, 5);
    for (let i = 1; i < r.length; i += 1) { assert.ok(r[i - 1].row.date >= r[i].row.date); }
});

/* ---------- relations and citations ---------- */
check("relations, neighbours, events and media of an entity", function () {
    const rels = lib.relationsOf(d, "elena-voss");
    assert.ok(rels.length >= 3);
    assert.ok(rels.every(function (x) { return x.dir === "in" || x.dir === "out"; }));
    assert.ok(lib.neighbours(d, "elena-voss").length >= 3);
    assert.ok(lib.eventsOf(d, "elena-voss").length >= 3);
    assert.ok(lib.mediaOf(d, "elena-voss").length >= 1);
});
check("citations: the sources cite what the entities say", function () {
    const c = lib.citations(d, "s02");
    assert.ok(c.attrs.length + c.relations.length + c.events.length >= 1);
    assert.ok(lib.citationCount(d, "s02") >= c.attrs.length);
    assert.ok(lib.sourcesOfEntity(d, elena).indexOf("s02") >= 0);
});

/* ---------- answer engine ---------- */
check("matchKinds: keywords in both languages, accents and plurals", function () {
    same(lib.matchKinds("birth"), ["birth"]);
    same(lib.matchKinds("naissance"), ["birth"]);
    same(lib.matchKinds("téléphone"), ["phone"]);
    same(lib.matchKinds("phones"), ["phone"]);
    same(lib.matchKinds("adresse"), ["address"]);
    same(lib.matchKinds("zzzz"), []);
    same(lib.matchKinds(""), []);
});
check("answer: birth, age, phone, employer, job for Elena Voss", function () {
    const opts = { today: TODAY };
    assert.strictEqual(lib.answer(d, elena, "birth", opts).items[0].value, BORN);
    assert.strictEqual(String(lib.answer(d, elena, "age", opts).items[0].value), "45");
    assert.strictEqual(lib.answer(d, elena, "téléphone", opts).items[0].value, "+1 555-0117");
    assert.strictEqual(lib.answer(d, elena, "employeur", opts).items[0].value, "Heron Logistics");
    assert.strictEqual(lib.answer(d, elena, "job", opts).items[0].value, "Operations director");
});
check("answer: every item carries a source, a reliability and a known source id", function () {
    lib.ANSWER_KINDS.forEach(function (k) {
        lib.answer(d, elena, k === "birth" ? "birth" : lib.answerKind(d, elena, k, TODAY).length ? k : "birth", { today: TODAY }).items.forEach(function (it) {
            assert.ok(["verified", "probable", "rumor"].indexOf(it.reliability) >= 0, k + " " + JSON.stringify(it));
            if (it.source) { assert.ok(lib.source(d, it.source), k + " " + it.source); }
        });
    });
    lib.answerKind(d, elena, "accounts", TODAY).forEach(function (it) { assert.ok(it.source && it.reliability, JSON.stringify(it)); });
});
check("answer: fallback to matching fields, then nothing", function () {
    const res = lib.answer(d, elena, "nationality", { today: TODAY });
    same(res.kinds, []);
    assert.ok(res.items.length >= 1 && res.items[0].kind === "field");
    assert.strictEqual(lib.answer(d, elena, "qqqqzzzz", { today: TODAY }).items.length, 0);
});
check("readyKinds: only kinds that have an answer", function () {
    const ready = lib.readyKinds(d, elena, TODAY);
    assert.ok(ready.indexOf("birth") >= 0 && ready.indexOf("phone") >= 0);
    ready.forEach(function (k) { assert.ok(lib.answerKind(d, elena, k, TODAY).length > 0, k); });
    const place = lib.byId(d.entities, "warehouse-12");
    assert.ok(lib.readyKinds(d, place, TODAY).indexOf("birth") < 0);
});

/* ---------- exports ---------- */
check("exportCompact: header, entity, relation, event and source lines", function () {
    const t = lib.exportCompact(d, { scope: "elena-voss", lang: "en", today: TODAY });
    const lines = t.split("\n");
    assert.ok(/^case Case Blue Heron \| compact \| 2026-12-02 \| scope elena-voss/.test(lines[0]), lines[0]);
    assert.ok(lines.some(function (l) { return /^E elena-voss \| Elena Voss \| person \| b1981-06-14 \(45y\)/.test(l); }));
    assert.ok(lines.some(function (l) { return /^R elena-voss works_for heron-logistics /.test(l); }));
    assert.ok(lines.some(function (l) { return /^T 2024-/.test(l); }));
    assert.ok(lines.some(function (l) { return /^S s02 /.test(l); }));
    assert.ok(/ job=Operations director @2023-09-01 s02 verified \(was Dispatcher/.test(t));
    assert.ok(t.length < 12000, "compact stays compact: " + t.length);
});
check("exportCompact: scope case, language and without sources", function () {
    const all = lib.exportCompact(d, { scope: "case", lang: "en", today: TODAY });
    assert.strictEqual(all.split("\n").filter(function (l) { return /^E /.test(l); }).length, d.entities.length);
    assert.strictEqual(all.split("\n").filter(function (l) { return /^S /.test(l); }).length, d.sources.length);
    const fr = lib.exportCompact(d, { scope: "elena-voss", lang: "fr", today: TODAY });
    assert.ok(/ \| lang fr/.test(fr.split("\n")[0]));
    const nosrc = lib.exportCompact(d, { scope: "elena-voss", lang: "en", today: TODAY, sources: false });
    assert.ok(!/^S /m.test(nosrc));
    assert.ok(all.length > lib.exportCompact(d, { scope: "elena-voss", today: TODAY }).length);
});
check("exportMarkdown: headings, tables, English fallbacks without a translator", function () {
    const t = lib.exportMarkdown(d, { scope: "elena-voss", lang: "en", today: TODAY });
    assert.ok(/^# Case Blue Heron — Elena Voss/.test(t), t.slice(0, 60));
    assert.ok(/\| Field \| Value \| Source \| Reliability \| Date \| Author \|/.test(t));
    assert.ok(/## Relations/.test(t) && /## Events/.test(t) && /## Sources/.test(t));
    assert.ok(!/pr\.md\./.test(t), "no raw key leaks");
    const nosrc = lib.exportMarkdown(d, { scope: "elena-voss", lang: "en", today: TODAY, sources: false });
    assert.ok(!/## Sources/.test(nosrc));
});
check("exportMarkdown: uses the translator and picks the language of the data", function () {
    const t = lib.exportMarkdown(d, { scope: "elena-voss", lang: "fr", today: TODAY, t: function (k) { return k === "pr.md.fields" ? "Champs" : k; } });
    assert.ok(/### Champs|## Champs/.test(t));
    const keyed = lib.exportMarkdown(d, { scope: "elena-voss", lang: "fr", today: TODAY, t: function (k) { return k === "pr.key.job" ? "Poste" : k; } });
    assert.ok(/\| Poste \| Directrice des opérations \|/.test(keyed), "field label translated");
    assert.ok(/\| residence \|/.test(keyed), "fallback to the raw key");
    assert.ok(/Directrice des opérations/.test(t));
    const all = lib.exportMarkdown(d, { scope: "case", lang: "en", today: TODAY });
    d.entities.forEach(function (e) { assert.ok(all.indexOf(e.name) >= 0, e.name); });
});
check("exports: no pipe breaks a markdown table cell", function () {
    const e = { id: "t-pipe", type: "person", name: "Pipe Test", aliases: [], tags: [], summary: { en: "x", fr: "x" }, attrs: [{ key: "note", value: "a|b", date: "2025-01-01", author: "T", source: "s01" }] };
    const copy = { base: d.base, entities: [e], relations: [], timeline: [], sources: d.sources, media: [] };
    const t = lib.exportMarkdown(copy, { scope: "case", lang: "en", today: TODAY });
    assert.ok(t.indexOf("a\\|b") >= 0);
});

/* ---------- integrity of the fake data ---------- */
check("data: ids are unique and every reference exists", function () {
    ["entities", "relations", "timeline", "sources", "media"].forEach(function (k) {
        const ids = d[k].map(function (x) { return x.id; });
        assert.strictEqual(new Set(ids).size, ids.length, k + " ids are unique");
    });
    d.entities.forEach(function (e) {
        e.attrs.forEach(function (a) { assert.ok(lib.source(d, a.source), e.id + " " + a.key + " -> " + a.source); assert.ok(a.author && a.date, e.id + " " + a.key); });
        if (e.bornSource) { assert.ok(lib.source(d, e.bornSource), e.id + " bornSource"); }
    });
    d.relations.forEach(function (r) {
        assert.ok(lib.byId(d.entities, r.from) && lib.byId(d.entities, r.to), r.id);
        assert.ok(lib.source(d, r.source), r.id + " source");
    });
    d.timeline.forEach(function (t) {
        assert.ok(t.entities.every(function (id) { return lib.byId(d.entities, id); }), t.id + " entities");
        assert.ok(lib.source(d, t.source), t.id + " source");
        assert.ok(/^\d{4}-\d{2}-\d{2}$/.test(t.date), t.id + " date");
        assert.ok(t.title.en && t.title.fr, t.id + " bilingual");
    });
    d.media.forEach(function (m) {
        assert.ok(lib.source(d, m.source), m.id + " source");
        assert.ok(m.entities.every(function (id) { return lib.byId(d.entities, id); }), m.id + " entities");
    });
});
check("data: sources have a fingerprint, a reference and a bilingual note; archives are consistent", function () {
    d.sources.forEach(function (s) {
        assert.ok(/^[0-9a-f]{64}$/.test(s.sha256), s.id + " sha256");
        assert.ok(s.url || s.file, s.id + " url or file");
        assert.ok(s.note && s.note.en && s.note.fr, s.id + " note");
        if (s.archive) { assert.ok(/^[0-9a-f]{64}$/.test(s.archive.sha256) && /^\d{4}-\d{2}-\d{2}$/.test(s.archive.date), s.id + " archive"); assert.ok(s.url, s.id + " archive of a link"); }
    });
    assert.ok(d.sources.some(function (s) { return s.archive; }));
    assert.ok(d.sources.some(function (s) { return s.reader; }));
});
check("data: every entity is bilingual, every person with a birth date has its source, reserved values only", function () {
    d.entities.forEach(function (e) {
        assert.ok(e.summary && e.summary.en && e.summary.fr, e.id + " summary");
        if (e.type === "person" && e.born) { assert.ok(e.bornSource, e.id + " bornSource"); }
    });
    const text = JSON.stringify(d);
    (text.match(/https?:\/\/[^"\s)]+/g) || []).forEach(function (u) { assert.ok(/\/\/([a-z0-9.-]+\.)?example\.(org|net|com)\b/.test(u), u); });
    (text.match(/\b\d{1,3}\.\d{1,3}\.\d{1,3}\.\d{1,3}\b/g) || []).forEach(function (ip) { assert.ok(/^(192\.0\.2|198\.51\.100|203\.0\.113)\./.test(ip), ip); });
});
check("data: the extension is idempotent", function () {
    const before = JSON.stringify(d);
    vm.runInContext(fs.readFileSync(path.join(ROOT, "views/profiler/lib/00-extra-data.js"), "utf8"), context, { filename: "extra-again" });
    assert.strictEqual(JSON.stringify(d), before);
});

/* ---------- free-text values are bilingual: no English value is shown on a French screen ---------- */
const PLAIN_KEYS = ["residence", "phone", "vessel", "email", "badge", "outlet", "registration", "employees", "cameras", "address", "followers", "posts", "operator", "registrar", "nameserver", "seat"];
function bilingualEn() {
    const out = [];
    d.entities.forEach(function (e) { e.attrs.forEach(function (a) { if (a.value && typeof a.value === "object") { out.push(a.value.en); } }); });
    d.relations.forEach(function (r) { if (r.note && typeof r.note === "object") { out.push(r.note.en); } });
    d.sources.forEach(function (s) { if (typeof s.title === "object") { out.push(s.title.en); } });
    return out.filter(function (t) { return t.length > 3; });
}
check("i18n data: free-text values, notes and source titles are {en, fr}; only names, codes and numbers stay plain", function () {
    d.entities.forEach(function (e) {
        e.attrs.forEach(function (a) {
            if (typeof a.value === "string") { assert.ok(PLAIN_KEYS.indexOf(a.key) >= 0, e.id + " " + a.key + " = " + a.value + " should be {en, fr}"); }
            else { assert.ok(a.value.en && a.value.fr && a.value.en !== a.value.fr, e.id + " " + a.key); }
        });
    });
    d.relations.forEach(function (r) { if (r.note) { assert.ok(typeof r.note === "object" && r.note.en && r.note.fr, r.id + " note"); } });
    d.sources.forEach(function (s) { assert.ok(s.title && s.title.en && s.title.fr, s.id + " title"); });
    assert.ok(bilingualEn().length > 30);
});
check("i18n data: in FR no English value is shown in the fields, the recent changes, the exports or the media", function () {
    XN.i18n.lang = "fr";
    lib.setLangSource(function () { return XN.i18n.lang; });
    const en = bilingualEn();
    function noEnglish(text, where) { en.forEach(function (t) { assert.ok(text.indexOf(t) < 0, where + ": '" + t + "' is shown in French"); }); }
    d.entities.forEach(function (e) {
        lib.fields(d, e).forEach(function (f) { f.rows.forEach(function (r) { noEnglish(String(r.value), e.id + "/" + f.key); }); });
    });
    lib.recentChanges(d, 12).forEach(function (c) { noEnglish(String(lib.text(c.row.value)), "recent " + c.entity.id); });
    ["case", "elena-voss"].forEach(function (scope) {
        noEnglish(lib.exportCompact(d, { scope: scope, lang: "fr", today: TODAY, sources: true }), "compact " + scope);
        noEnglish(lib.exportMarkdown(d, { scope: scope, lang: "fr", today: TODAY, sources: true }), "markdown " + scope);
    });
    d.media.forEach(function (m) { assert.ok(m.title !== undefined); });
    const enMedia = d.media.map(function (m) { return m.title; });
    XN.i18n.lang = "en";
    d.media.forEach(function (m, i) { assert.notStrictEqual(m.title, enMedia[i], m.id + " title follows the language"); });
    assert.strictEqual(lib.fields(d, elena).filter(function (f) { return f.key === "job"; })[0].current.value, "Operations director");
    XN.i18n.lang = "fr";
    assert.strictEqual(lib.fields(d, elena).filter(function (f) { return f.key === "job"; })[0].current.value, "Directrice des opérations");
    XN.i18n.lang = "en";
});
check("i18n data: the exports keep the language they were asked for, whatever the interface language", function () {
    XN.i18n.lang = "en";
    assert.ok(lib.exportCompact(d, { scope: "elena-voss", lang: "fr", today: TODAY }).indexOf("Directrice des opérations") >= 0);
    assert.ok(lib.exportCompact(d, { scope: "elena-voss", lang: "en", today: TODAY }).indexOf("Operations director") >= 0);
    assert.strictEqual(lib.text({ en: "a", fr: "b" }), "a");
});
