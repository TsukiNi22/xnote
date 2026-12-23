/* Profiler profile logic test (node, no dependency): node web/tests/profiler/profile.test.js */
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
["../demo/profiler.js", "views/profiler/lib/00-lib.js", "views/profiler/lib/00-extra-data.js", "views/profiler/lib/00-profile-lib.js", "views/profiler/lib/00-profile-data.js"].forEach(function (f) {
    vm.runInContext(fs.readFileSync(path.join(ROOT, f), "utf8"), context, { filename: f });
});
const prof = XN.profiler.profile;
const d = registry.profiler;

function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}
function same(actual, expected, message) { assert.strictEqual(JSON.stringify(actual), JSON.stringify(expected), message); }

check("a person without data gets a complete empty profile", function () {
    const p = prof.of(d, "nadia-rahal");
    same(prof.order(p), prof.SECTIONS);
    assert.strictEqual(prof.count(p, "passwords"), 0);
    assert.strictEqual(p.speech.formality, 3);
});
check("save adds with a free id, then updates in place with the author", function () {
    const p = prof.empty();
    const a = prof.save(p, "links", { label: "x", url: "https://example.org" }, { author: "A", date: "2026-12-02" });
    const b = prof.save(p, "links", { label: "y" }, { author: "A" });
    assert.notStrictEqual(a.id, b.id);
    prof.save(p, "links", { id: a.id, label: "z" }, { author: "B", date: "2026-12-02" });
    same([p.links.length, p.links[0].label, p.links[0].url, p.links[0].author], [2, "z", "https://example.org", "B"]);
});
check("remove frees the item; an unknown id is refused", function () {
    const p = prof.empty();
    const a = prof.save(p, "custom", { label: "x" });
    assert.strictEqual(prof.remove(p, "custom", "nope"), false);
    assert.strictEqual(prof.remove(p, "custom", a.id), true);
    assert.strictEqual(p.custom.length, 0);
});
check("photos: the first one is the main one, and the main mark survives a removal", function () {
    const p = prof.empty();
    const a = prof.save(p, "photos", { title: "a" });
    const b = prof.save(p, "photos", { title: "b" });
    assert.strictEqual(prof.mainPhoto(p).id, a.id);
    prof.setMainPhoto(p, b.id);
    assert.strictEqual(prof.mainPhoto(p).id, b.id);
    prof.remove(p, "photos", b.id);
    assert.strictEqual(prof.mainPhoto(p).main, true);
});
check("display: move clamps at the ends, hidden sections leave the visible list", function () {
    const p = prof.empty();
    assert.strictEqual(prof.move(p, "life", -1), false);
    assert.strictEqual(prof.move(p, "photos", -1), true);
    same(prof.order(p).slice(0, 2), ["photos", "life"]);
    prof.toggle(p, "photos");
    assert.strictEqual(prof.visible(p)[0], "life");
    p.display.order = ["bogus", "custom", "custom"];
    same([prof.order(p)[0], prof.order(p).length], ["custom", prof.SECTIONS.length]);
});
check("events: case events and life events in one sorted list, with who and where", function () {
    const all = prof.events(d);
    assert.ok(all.length > d.timeline.length);
    for (let i = 1; i < all.length; i += 1) { assert.ok(all[i - 1].date <= all[i].date); }
    const move = all.filter(function (e) { return e.id === "t8"; })[0];
    same([move.who, move.whereId], [["elena-voss"], "marlowe-harbour"]);
    assert.ok(prof.eventsOf(d, "elena-voss").some(function (e) { return e.origin === "life" && e.sub === "birth"; }));
});
check("fake data: sources exist, secrets are obvious placeholders", function () {
    const ids = d.sources.map(function (s) { return s.id; });
    Object.keys(d.profiles).forEach(function (id) {
        d.profiles[id].life.forEach(function (e) { assert.ok(ids.indexOf(e.source) >= 0, e.source); });
        d.profiles[id].passwords.forEach(function (x) { assert.ok(/^demo-/.test(x.secret)); });
        d.profiles[id].apiKeys.forEach(function (x) { assert.ok(/^demo-key-/.test(x.key)); });
    });
});
