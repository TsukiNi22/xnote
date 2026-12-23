/* xnote - tests of the timeline model and view. node web/tests/profiler/timeline.test.js */
"use strict";
const assert = require("assert");
const boot = require("../boot.js");

const env = boot({ lang: "en" });
const XN = env.XN;
const tm = XN.profiler.timelineLib;
let failed = 0;
function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { failed += 1; console.log("FAIL " + name + "\n" + e.stack); }
}
function ev(id, date, extra) { return Object.assign({ id: id, date: date, kind: "meet", who: [], whereId: "", source: "s1", confidence: "verified" }, extra || {}); }
const events = [ev("a", "1981-06-14", { kind: "life", source: "", confidence: "probable", who: ["p"] }), ev("b", "2024-10-17", { who: ["p", "q"] }),
    ev("c", "2024-10-18", { who: ["q"], whereId: "port" }), ev("d", "2024-11-30", { who: ["r"], confidence: "rumor" })];
const ext = tm.extent(events, ["2026-12-02"]);

check("extent covers whole years", function () {
    assert.strictEqual(tm.iso(ext.a), "1981-01-01");
    assert.strictEqual(tm.iso(ext.b), "2026-12-31");
});
check("windowFor: all, decade, year, month, and a date outside the data", function () {
    const w = function (level) { const x = tm.windowFor(level, "2024-02-17", ext); return tm.iso(x.a) + " " + tm.iso(x.b); };
    assert.strictEqual(w("all"), "1981-01-01 2026-12-31");
    assert.strictEqual(w("decade"), "2020-01-01 2026-12-31");
    assert.strictEqual(w("year"), "2024-01-01 2024-12-31");
    assert.strictEqual(w("month"), "2024-02-01 2024-02-29");
    assert.strictEqual(tm.iso(tm.windowFor("year", "1700-05-01", ext).a), "1700-01-01");
});
check("zoom and pan stay inside the extent and never below two weeks", function () {
    const year = tm.windowFor("year", "2024-01-01", ext);
    assert.strictEqual(tm.span(tm.zoom(year, 0.5, 0.5, ext)), 183);
    assert.strictEqual(tm.span(tm.zoom(year, 0.0001, 0.5, ext)), 14);
    assert.deepStrictEqual(Object.assign({}, tm.zoom(year, 1000, 0.5, ext)), Object.assign({}, ext));
    assert.strictEqual(tm.pan(ext, -1, ext).a, ext.a);
    assert.strictEqual(tm.pan(year, 100, ext).b, ext.b);
});
check("unit and ticks follow the span", function () {
    assert.strictEqual(tm.unitOf(ext), "year");
    assert.strictEqual(tm.unitOf(tm.windowFor("year", "2024-01-01", ext)), "month");
    assert.strictEqual(tm.unitOf(tm.windowFor("month", "2024-01-01", ext)), "day");
    ["all", "decade", "year", "month"].forEach(function (level) {
        const n = tm.ticks(tm.windowFor(level, "2024-03-01", ext)).length;
        assert.ok(n >= 3 && n <= 17, level + " " + n);
    });
});
check("filters: kind, entity or place, source, confidence", function () {
    const ids = function (f) { return tm.filter(events, f).map(function (e) { return e.id; }).join(""); };
    assert.strictEqual(ids({}), "abcd");
    assert.strictEqual(ids({ kind: "life" }), "a");
    assert.strictEqual(ids({ entity: "q" }), "bc");
    assert.strictEqual(ids({ entity: "port" }), "c");
    assert.strictEqual(ids({ source: "none" }), "a");
    assert.strictEqual(ids({ confidence: "rumor" }), "d");
});
check("lanes by kind and by entity, the current person first and the rest together", function () {
    assert.strictEqual(tm.lanes(events, "kind").map(function (l) { return l.id; }).join(), "meet,life");
    const by = tm.lanes(events, "entity", { first: "r", max: 2 });
    assert.strictEqual(by[0].id, "r");
    assert.strictEqual(by[1].id, "");
    assert.strictEqual(by[1].events.length, 3);
});
check("dense events share a mark; events outside the window are left out", function () {
    const c = tm.cluster(events, ext, 0.02);
    assert.strictEqual(c.length, 2);
    assert.strictEqual(c[1].events.length, 3);
    assert.strictEqual(tm.cluster(events, tm.windowFor("month", "2024-10-01", ext), 0.02).length, 2);
});
check("months group the sorted events; the histogram counts every one", function () {
    assert.strictEqual(tm.months(events).map(function (g) { return g.key + ":" + g.events.length; }).join(), "1981-06:1,2024-10:2,2024-11:1");
    assert.strictEqual(tm.histogram(events, ext, 10).reduce(function (a, b) { return a + b; }, 0), 4);
});
check("the view shows the axis, the grouped list and the detail of an event of the route", function () {
    env.go("#/profiler/timeline");
    env.flush();
    assert.ok(env.all(".pr-ax-mark").length > 0, "no mark");
    assert.strictEqual(env.all(".pr-ax-mark[tabindex='0']").length, 1);
    assert.ok(env.one(".pr-brush[role='slider']"));
    env.go("#/profiler/timeline/life.elena-voss." + XN.data.get("profiler").profiles["elena-voss"].life[0].id);
    env.flush();
    assert.ok(env.one(".drawer .pr-tl-title"), "no detail panel");
});

if (failed) { console.log(failed + " failed"); process.exit(1); }
