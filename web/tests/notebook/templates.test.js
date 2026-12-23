/* Templates on the server (node, no dependency): node web/tests/notebook/templates.test.js
   nb.useTemplate against the fake backend: a page, a journal entry, the append after a conflict, the dry run. docs/dev/api/M4-4A.md */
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

check("a template makes a page: the server writes it, the data set has it", function () {
    const env = boot();
    const XN = env.XN;
    const tpl = XN.data.get("notebook").templates[0];
    const before = XN.data.get("notebook").pages.length;
    return XN.notebook.useTemplate(tpl.id, { into: "pages", title: "Harbour Plan", date: "2026-12-05" }).then(function (made) {
        assert.strictEqual(made.kind, "pages");
        assert.strictEqual(made.record.id, "harbour-plan");
        assert.strictEqual(XN.data.get("notebook").pages.length, before + 1);
        const page = XN.notebook.page("harbour-plan");
        assert.strictEqual(page.title, "Harbour Plan");
        assert.strictEqual(page.template, tpl.id);
        assert.ok(page.body.indexOf("{{") < 0 || tpl.body.indexOf("{{ ") >= 0, "the variables are replaced by the server");
    });
});

check("a journal entry from a template: a second use of the day asks, then appends with the revision", function () {
    const env = boot();
    const XN = env.XN;
    const kinds = XN.data.get("notebook").templates.filter(function (t) { return (t.kinds || []).indexOf("journal") >= 0; });
    const id = kinds.length ? kinds[0].id : "blank";
    XN.fakeApi.server.external("notebook", "templates", "daily", { name: "Daily", body: "## {{date}} ({{week}})\n", kinds: ["journal"] }, "Ada");
    return new Promise(function (r) { setImmediate(r); }).then(function () {
        return XN.notebook.useTemplate("daily", { into: "journal", date: "2027-01-04" });
    }).then(function (made) {
        assert.strictEqual(made.record.id, "2027-01-04");
        assert.strictEqual(made.record.data.body, "## 2027-01-04 (2027-W01)\n");
        return XN.notebook.useTemplate("daily", { into: "journal", date: "2027-01-04" }).then(function () { assert.fail("no conflict"); }, function (err) {
            assert.strictEqual(err.code, "storage.conflict");
            return XN.notebook.useTemplate("daily", { into: "journal", date: "2027-01-04", append: err.info.rev });
        });
    }).then(function (made) {
        assert.ok(/\n\n## 2027-01-04/.test(made.record.data.body), "appended after a blank line");
        assert.strictEqual(XN.data.get("notebook").journal.filter(function (j) { return j.date === "2027-01-04"; }).length, 1);
    });
});

check("a dry run writes nothing", function () {
    const env = boot();
    const XN = env.XN;
    const before = XN.data.get("notebook").pages.length;
    return XN.notebook.useTemplate("blank", { into: "pages", title: "Just a look", dryRun: true }).then(function (res) {
        assert.strictEqual(res.record.kind, "pages");
        assert.strictEqual(XN.data.get("notebook").pages.length, before);
    });
});

check("templateBody reads a universal string and a language object", function () {
    const XN = boot().XN;
    assert.strictEqual(XN.notebook.templateBody({ body: "# x" }), "# x");
    assert.strictEqual(XN.notebook.templateBody({ body: { en: "# en", fr: "# fr" } }), "# en");
    assert.strictEqual(JSON.stringify(XN.notebook.templateKinds({})), '["pages"]');
});
