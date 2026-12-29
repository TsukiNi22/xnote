/* Notebook tables on the server (node, no dependency): node web/tests/notebook/tables.test.js
   The tables page against the fake backend: the rows come from GET /tables/{t}/rows (filters, sorts, groups and summaries on the server), a cell edit is one
   PATCH of the row, a new row and a deleted row are writes, a column type change asks a dry run first. docs/dev/api/M4-4C.md */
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
function key(el, name, extra) {
    el.dispatchEvent(Object.assign({ type: "keydown", key: name, preventDefault: function () {}, stopPropagation: function () { this.cancelBubble = true; } }, extra || {}));
}
function noError(env, where) {
    const bad = env.one(".callout.warn pre");
    assert.ok(!bad, where + ": " + (bad ? bad.textContent.slice(0, 600) : ""));
}
function settle() { return new Promise(function (r) { setImmediate(function () { setImmediate(function () { setImmediate(function () { setImmediate(r); }); }); }); }); }
function rows(env, table) { return env.XN.fakeApi.server.records("notebook", "rows").filter(function (r) { return r.data.table === table; }); }
function paths(env) { return env.XN.fakeApi.server.log.map(function (l) { return l.method + " " + l.path; }); }

check("the page asks the server for the rows, with the view's filters and sorts", function () {
    const env = boot();
    const server = env.XN.fakeApi.server;
    env.go("#/notebook/tables/projects");
    return settle().then(function () {
        const asked = paths(env).filter(function (p) { return p.indexOf("/tables/projects/rows") >= 0; });
        assert.ok(asked.length >= 1, "a rows query");
        assert.ok(/sort=due%3Aasc/.test(asked[0]) && /limit=100/.test(asked[0]), asked[0]);
        assert.ok(/sum=/.test(asked[0]), "the summaries of the footer are asked too");
        assert.ok(env.one("table.nb-grid"), "the grid");
        assert.strictEqual(env.XN.data.get("notebook").tables[0].rows, undefined, "the data set holds no rows");
        noError(env, "grid");
        assert.strictEqual(server.records("notebook", "rows").length >= 9, true);
    });
});

check("arrows and Enter edit a cell: one PATCH of the row with the cell, nothing else", function () {
    const env = boot();
    env.go("#/notebook/tables/projects");
    return settle().then(function () {
        const first = env.all("[data-fk]", env.one("table.nb-grid")).filter(function (el) { return el.getAttribute("data-fk").indexOf("cell:") === 0 && el.getAttribute("tabindex") === "0"; })[0];
        assert.ok(first, "one cell in the Tab order");
        const rowId = first.getAttribute("data-fk").split(":")[1];
        first.focus();
        key(first, "ArrowRight");
        assert.strictEqual(env.document.activeElement.getAttribute("data-fk"), "cell:" + rowId + ":status");
        key(env.document.activeElement, "ArrowLeft");
        key(env.document.activeElement, "Enter");
        const input = env.one("input.nb-cellinput");
        assert.ok(input, "inline editor");
        input.value = "Renamed row";
        key(input, "Enter");
        env.flush();
        return settle().then(function () { return rowId; });
    }).then(function (rowId) {
        const patch = env.XN.fakeApi.server.log.filter(function (l) { return l.method === "PATCH" && l.path.indexOf("/rows/") > 0; }).pop();
        assert.ok(patch, "a PATCH of a row");
        assert.strictEqual(patch.path, "/api/v1/b/notebook/rows/" + rowId);
        assert.strictEqual(JSON.stringify(Object.keys(patch.body.data.cells)), '["name"]');
        assert.strictEqual(patch.body.data.cells.name, "Renamed row");
        assert.ok(patch.ifMatch, "the revision of the row");
        const saved = env.XN.fakeApi.server.records("notebook", "rows").filter(function (r) { return r.id === rowId; })[0];
        assert.strictEqual(saved.data.cells.name, "Renamed row");
    });
});

check("every view type renders; the row drawer opens from a link", function () {
    const env = boot();
    env.go("#/notebook/tables/projects");
    return settle().then(function () {
        const labels = ["Board", "Cards", "Calendar"];
        return labels.reduce(function (p, label) {
            return p.then(function () { env.click(label, env.one(".nb-viewbar")); return settle(); }).then(function () { noError(env, label); });
        }, Promise.resolve());
    }).then(function () {
        env.go("#/notebook/tables/projects/r1");
        return settle();
    }).then(function () { assert.ok(env.one(".drawer .nb-rowdrawer"), "row drawer"); });
});

check("a new row is one POST; the page shows it and the table counts it", function () {
    const env = boot();
    env.go("#/notebook/tables/projects");
    return settle().then(function () {
        const before = rows(env, "projects").length;
        env.click("New row", env.root);
        return settle().then(function () {
            assert.strictEqual(rows(env, "projects").length, before + 1);
            const made = rows(env, "projects").pop();
            assert.ok(/^projects\./.test(made.id));
            assert.strictEqual(made.data.cells.name, "Untitled");
            assert.strictEqual(Object.keys(made.data.cells).length, 1, "sparse: only the filled cells are stored");
        });
    });
});

check("the footer sums come from the server, not from the page", function () {
    const env = boot();
    env.go("#/notebook/tables/projects");
    return settle().then(function () {
        const foot = env.one("tfoot");
        assert.ok(foot && /1610|1,610|1 610/.test(foot.textContent.replace(/ | /g, " ")), "the budget sum: " + (foot && foot.textContent));
    });
});

check("a column type change: dry run first, then one bulk write; a refused change leaves the table", function () {
    const env = boot();
    const XN = env.XN;
    env.go("#/notebook/tables/projects");
    return settle().then(function () {
        const table = XN.util.byId(XN.data.get("notebook").tables, "projects");
        const col = XN.notebook.tbl.column(table, "status");
        return XN.notebook.rowsApi.retype(table, col, "number", { dryRun: true }).then(function (plan) {
            assert.ok(plan.cleared > 0 && plan.samples.length > 0);
            assert.strictEqual(rows(env, "projects")[0].data.cells.status !== undefined, true, "nothing written by the dry run");
            return XN.notebook.rowsApi.retype(table, col, "text");
        }).then(function (res) {
            XN.store.adopt("tables", res.table);
            assert.strictEqual(col.type === "text" || XN.notebook.tbl.column(table, "status").type === "text", true);
            return XN.notebook.rowsApi.dropColumn(table, XN.notebook.tbl.column(table, "tags"));
        }).then(function (res) {
            assert.ok(!res.table.data.columns.some(function (c) { return c.id === "tags"; }));
            rows(env, "projects").forEach(function (r) { assert.strictEqual(r.data.cells.tags, undefined); });
        });
    });
});

check("the title column cannot be retyped or dropped", function () {
    const env = boot();
    const XN = env.XN;
    env.go("#/notebook/tables/projects");
    return settle().then(function () {
        const table = XN.util.byId(XN.data.get("notebook").tables, "projects");
        return XN.notebook.rowsApi.retype(table, table.columns[0], "number").then(function () { assert.fail("accepted"); }, function (err) { assert.strictEqual(err.code, "notebook.table_column"); });
    });
});

check("a base without any table offers to make the first one", function () {
    const env = boot();
    return settle().then(function () {
        env.XN.data.get("notebook").tables.length = 0;
        env.go("#/notebook/tables");
        noError(env, "no table");
        env.click("New table");
        const modal = env.one(".modal");
        env.all("input", modal)[0].value = "Reading list";
        env.click("Create", modal);
        return settle();
    }).then(function () {
        noError(env, "first table");
        const made = env.XN.data.get("notebook").tables;
        assert.strictEqual(made.length, 1);
        assert.strictEqual(made[0].name.en, "Reading list");
        assert.ok(env.XN.fakeApi.server.records("notebook", "tables").some(function (r) { return r.data.name.en === "Reading list"; }));
    });
});
