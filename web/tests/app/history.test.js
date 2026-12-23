/* History, trash and purge (node, no dependency): node web/tests/app/history.test.js
   XN.history on the fake backend (docs/dev/api/M4-4D.md): the versions, the line diff, the revert, the restore of a deleted record, the plan and the purge job,
   and the panels of 11i-history-ui.js. */
"use strict";

const assert = require("assert");
const boot = require("../boot.js");

let chain = Promise.resolve();
function check(name, fn) {
    chain = chain.then(fn).then(function () { console.log("ok   " + name); }, function (e) {
        process.exitCode = 1;
        console.error("FAIL " + name + ": " + (e && e.stack ? e.stack.split("\n").slice(0, 6).join(" | ") : e));
    });
}
function settle() { return new Promise(function (r) { setImmediate(function () { setImmediate(function () { setImmediate(r); }); }); }); }
function plain(v) { return JSON.parse(JSON.stringify(v)); }

check("diff: the lines that stayed, the lines that went and the ones that came", function () {
    const XN = boot().XN;
    const d = plain(XN.history.diff(["a", "b", "c", "d"], ["a", "c", "x", "d"]));
    assert.strictEqual(d.map(function (l) { return (l.op === "add" ? "+" : l.op === "del" ? "-" : " ") + l.text; }).join(","), " a,-b, c,+x, d");
    assert.strictEqual(plain(XN.history.diff([], ["x"]))[0].op, "add");
    assert.strictEqual(plain(XN.history.diff(["x"], ["x"]))[0].op, "same");
    const big = new Array(3500).fill("l");
    assert.strictEqual(XN.history.diff(big, big.concat(["new"])).filter(function (l) { return l.op === "del"; }).length, 3500, "a text too long is a whole replacement");
});

check("text: the title first, the long members as sections, a deleted snapshot is empty", function () {
    const XN = boot().XN;
    const lines = XN.history.text("pages", { body: "one\ntwo", tags: ["a"], title: "T" });
    assert.strictEqual(lines[0], "title: T");
    assert.strictEqual(lines.indexOf("## body"), lines.length - 3);
    assert.strictEqual(XN.history.text("pages", null).length, 0);
});

check("list, get, revert and the restore of a deleted record", function () {
    const XN = boot().XN;
    const api = XN.api;
    let current;
    return api.patch("/b/notebook/pages/home", { author: "Ada", data: { title: "First" } }, 1).then(function (res) {
        return api.patch("/b/notebook/pages/home", { author: "Bob", data: { title: "Second" } }, res.data.rev);
    }).then(function (res) {
        current = res.data.rev;
        return XN.history.list("notebook", "pages", "home");
    }).then(function (res) {
        assert.strictEqual(res.items.map(function (r) { return r.rev; }).join(), "3,2,1");
        return XN.history.get("notebook", "pages", "home", 2);
    }).then(function (v) {
        assert.strictEqual(v.data.title, "First");
        assert.strictEqual(v.current, 3);
        return XN.history.revert("notebook", "pages", "home", current, 2);
    }).then(function (rec) {
        assert.strictEqual(rec.data.title, "First");
        assert.strictEqual(rec.rev, 4);
        return api.del("/b/notebook/pages/home", 4, { author: "Ada" });
    }).then(function () { return XN.history.trash("notebook"); }).then(function (rows) {
        const row = rows.filter(function (r) { return r.id === "home"; })[0];
        assert.ok(row && row.label === "First");
        return XN.history.revert("notebook", "pages", "home", row.rev);
    }).then(function (rec) { assert.strictEqual(rec.data.title, "First"); });
});

check("plan then purge: a job that ends done, the history shortened", function () {
    const XN = boot().XN;
    const api = XN.api;
    return api.patch("/b/notebook/pages/home", { author: "Ada", data: { title: "A" } }, 1).then(function () {
        return XN.history.plan("notebook", { keep: 1 });
    }).then(function (plan) {
        assert.ok(plan.revisions >= 1);
        return XN.history.purge("notebook", { keep: 1 });
    }).then(function (job) {
        assert.strictEqual(job.kind, "purge");
        assert.strictEqual(job.state, "done");
        return XN.history.last("notebook");
    }).then(function (job) {
        assert.strictEqual(job.state, "done");
        return XN.history.list("notebook", "pages", "home");
    }).then(function (res) { assert.strictEqual(res.items.length, 1); });
});

check("the drawer lists the versions and shows the changes; the panels render", function () {
    const env = boot();
    const XN = env.XN;
    return XN.api.patch("/b/notebook/pages/home", { author: "Ada", data: { title: "Changed" } }, 1).then(function () {
        XN.ui.historyDrawer({ base: "notebook", kind: "pages", id: "home", title: "Home" });
        return settle();
    }).then(function () {
        const rows = env.all(".hist-row");
        assert.strictEqual(rows.length, 2);
        assert.ok(env.text(env.root).indexOf("Restore version") >= 0 || env.text().indexOf("Version") >= 0);
        const trash = XN.ui.trashPanel({ base: "notebook" });
        const purge = XN.ui.purgePanel({ base: "notebook" });
        assert.ok(trash && purge);
        return settle();
    });
});

check("the strings of the history exist in both languages", function () {
    ["en", "fr"].forEach(function (lang) {
        const XN = boot({ lang: lang }).XN;
        ["hist.button", "hist.title", "hist.restore", "hist.purge_confirm_text", "hist.purge_stage.vacuum", "hist.op.revert", "hist.trash_empty"].forEach(function (k) { assert.notStrictEqual(XN.t(k), k, lang + " " + k); });
    });
});
