/* M4 routes against the fake backend (node, no dependency): node web/tests/core/m4api.test.js
   The routes of docs/dev/api/M4-4A.md to M4-4D.md as the web uses them: Notebook kinds and their rules, backlinks, the calendar range,
   the task and journal filters, template use, content settings, blobs, tables (rows, query, columns), graph, history, revert, trash, purge. */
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
function fresh() {
    const env = boot();
    const XN = env.XN;
    const server = XN.fakeApi.create({ notebook: JSON.parse(JSON.stringify(XN.demo.get("notebook"))) });
    XN.api.use(server.transport);
    return { XN: XN, api: XN.api, server: server };
}
function code(promise) { return promise.then(function () { return null; }, function (e) { return e.code; }); }
const B = "/b/notebook";

check("snippets use syntax, tasks get doneAt, bookmarks get site and saved, calendar needs no allDay", function () {
    const t = fresh();
    return t.api.post(B + "/tasks", { author: "Ada", data: { title: "Done thing", done: true } }).then(function (res) {
        assert.strictEqual(res.data.data.priority, 2);
        assert.ok(/^\d{4}-\d{2}-\d{2}$/.test(res.data.data.doneAt));
        return t.api.post(B + "/bookmarks", { author: "Ada", data: { url: "https://www.Example.org:8080/a", title: "" } });
    }).then(function (res) {
        assert.strictEqual(res.data.data.site, "example.org");
        assert.strictEqual(res.data.data.title, "example.org");
        assert.strictEqual(res.data.data.preview, null);
        return code(t.api.post(B + "/bookmarks", { author: "Ada", data: { url: "javascript:alert(1)" } }));
    }).then(function (c) {
        assert.strictEqual(c, "notebook.invalid");
        return t.api.post(B + "/snippets", { author: "Ada", data: { title: "S" } });
    }).then(function (res) {
        assert.strictEqual(res.data.data.syntax, "text");
        return code(t.api.post(B + "/calendar", { author: "Ada", data: { title: "E", date: "2026-02-30" } }));
    }).then(function (c) { assert.strictEqual(c, "notebook.invalid"); });
});

check("a journal entry is keyed by its day: a second one is a conflict", function () {
    const t = fresh();
    return t.api.post(B + "/journal", { author: "Ada", data: { date: "2027-03-01", body: "x" } }).then(function (res) {
        assert.strictEqual(res.data.id, "2027-03-01");
        return code(t.api.post(B + "/journal", { author: "Ada", data: { date: "2027-03-01", body: "y" } }));
    }).then(function (c) { assert.strictEqual(c, "storage.conflict"); });
});

check("calendar range, task filter and journal filter", function () {
    const t = fresh();
    return t.api.get(B + "/calendar", { from: "2026-12-01", to: "2026-12-31" }).then(function (res) {
        assert.ok(res.data.events.length > 2 && res.data.tasks.length > 2);
        assert.ok(res.data.events.every(function (e) { return e.data.date >= "2026-12-01" && e.data.date <= "2026-12-31"; }));
        return code(t.api.get(B + "/calendar", { from: "2026-12-31", to: "2026-12-01" }));
    }).then(function (c) {
        assert.strictEqual(c, "api.bad_request");
        return t.api.get(B + "/tasks", { state: "overdue", today: "2026-12-05" });
    }).then(function (res) {
        assert.ok(res.data.length > 0 && res.data.every(function (r) { return !r.data.done && r.data.due < "2026-12-05"; }));
        assert.strictEqual(res.total, res.data.length);
        return code(t.api.get(B + "/tasks", { state: "nope" }));
    }).then(function (c) {
        assert.strictEqual(c, "api.bad_request");
        return t.api.get(B + "/journal", { order: "asc" });
    }).then(function (res) {
        const dates = res.data.map(function (r) { return r.data.date; });
        assert.strictEqual(JSON.stringify(dates), JSON.stringify(dates.slice().sort()));
    });
});

check("template use: a page, a journal entry (conflict, append), dry run and the variables", function () {
    const t = fresh();
    return t.api.post(B + "/templates", { author: "Ada", id: "myweek", data: { name: "Weekly", body: "# {{title}} {{week}} {{date}} {{author}} {{nope}}", kinds: ["pages", "journal"] } }).then(function () {
        return t.api.post(B + "/templates/myweek/use", { author: "Ada", into: "pages", title: "Week 49", date: "2026-12-05" });
    }).then(function (res) {
        assert.strictEqual(res.status, 201);
        assert.strictEqual(res.data.id, "week-49");
        assert.strictEqual(res.data.data.body, "# Week 49 2026-W49 2026-12-05 Ada {{nope}}");
        assert.strictEqual(res.data.data.folder, "Inbox");
        return t.api.post(B + "/templates/myweek/use", { author: "Ada", into: "journal", date: "2027-05-01" });
    }).then(function (res) {
        assert.strictEqual(res.status, 201);
        return code(t.api.post(B + "/templates/myweek/use", { author: "Ada", into: "journal", date: "2027-05-01" }));
    }).then(function (c) {
        assert.strictEqual(c, "storage.conflict");
        return t.api.request("POST", B + "/templates/myweek/use", { body: { author: "Ada", into: "journal", date: "2027-05-01" }, rev: 1 });
    }).then(function (res) {
        assert.strictEqual(res.status, 200);
        assert.ok(/\n\n/.test(res.data.data.body));
        return t.api.post(B + "/templates/myweek/use", { author: "Ada", into: "pages", title: "Dry", dryRun: true });
    }).then(function (res) {
        assert.strictEqual(res.data.kind, "pages");
        assert.strictEqual(t.server.records("notebook", "pages").filter(function (p) { return p.id === "dry"; }).length, 0);
        return code(t.api.post(B + "/templates/myweek/use", { author: "Ada", into: "bookmarks", title: "x" }));
    }).then(function (c) { assert.strictEqual(c, "notebook.invalid"); });
});

check("backlinks list every Notebook record that links to a page, a ghost page included", function () {
    const t = fresh();
    return t.api.get(B + "/pages/home/backlinks").then(function (res) {
        assert.ok(Array.isArray(res.data));
        res.data.forEach(function (b) { assert.ok(b.kind && b.id && b.edge); });
        return code(t.api.get(B + "/media/m-hull-3d/backlinks"));
    }).then(function () { return code(t.api.get("/b/notebook/nonsense/home/backlinks")); }).then(function (c) { assert.strictEqual(c, "notebook.unknown_kind"); });
});

check("content settings: defaults at revision 0, a partial PUT with If-Match, the rules", function () {
    const t = fresh();
    return t.api.get(B + "/settings/content").then(function (res) {
        assert.strictEqual(res.rev, 0);
        assert.strictEqual(JSON.stringify(res.data.content.langs), "[\"en\",\"fr\"]");
        assert.strictEqual(res.data.author.name, "Anonymous");
        return code(t.api.request("PUT", B + "/settings/content", { body: { author: "Ada", data: {} } }));
    }).then(function (c) {
        assert.strictEqual(c, "api.precondition_required");
        return t.api.put(B + "/settings/content", { author: "Ada", data: { content: { langs: ["fr", "en", "de"], defaultLang: "fr" }, author: { name: "Ada" } } }, 0);
    }).then(function (res) {
        assert.strictEqual(JSON.stringify(res.data.content.langs), "[\"fr\",\"en\",\"de\"]");
        assert.strictEqual(res.data.author.name, "Ada");
        assert.strictEqual(res.rev, 1);
        return code(t.api.put(B + "/settings/content", { author: "Ada", data: { content: { defaultLang: "xx" } } }, 1));
    }).then(function (c) {
        assert.strictEqual(c, "notebook.invalid");
        return code(t.api.post(B + "/settings", { author: "Ada", data: {} }));
    }).then(function (c) { assert.strictEqual(c, "notebook.unknown_kind"); });
});

check("blobs: upload with progress, the type table, reuse, info, delete refused while a media uses it", function () {
    const t = fresh();
    const seen = [];
    const png = { name: "a.png", type: "image/png", size: 1200 };
    return t.api.upload(B + "/blobs", png, { onProgress: function (a, b) { seen.push([a, b]); } }).then(function (res) {
        assert.strictEqual(res.status, 201);
        assert.strictEqual(res.data.type, "image");
        assert.strictEqual(seen[seen.length - 1].join(), "1200,1200");
        t.blob = res.data.id;
        return t.api.upload(B + "/blobs", png);
    }).then(function (res) {
        assert.strictEqual(res.status, 200);
        assert.strictEqual(res.data.reused, true);
        assert.strictEqual(res.data.id, t.blob);
        return code(t.api.upload(B + "/blobs", { name: "x.svg", type: "image/svg+xml", size: 10 }));
    }).then(function (c) {
        assert.strictEqual(c, "storage.blob_mime");
        return t.api.get(B + "/blobs/" + t.blob + "/info");
    }).then(function (res) {
        assert.strictEqual(res.data.size, 1200);
        return t.api.post(B + "/media", { author: "Ada", data: { blob: t.blob, type: "image", title: "Fake" } });
    }).then(function () { return code(t.api.del(B + "/blobs/" + t.blob)); }).then(function (c) {
        assert.strictEqual(c, "storage.blob_in_use");
        return code(t.api.post(B + "/media", { author: "Ada", data: { blob: "0".repeat(32), type: "image", title: "Missing" } }));
    }).then(function (c) {
        assert.strictEqual(c, "storage.blob_not_found");
        return code(t.api.post(B + "/media", { author: "Ada", data: { blob: t.blob, type: "pdf", title: "Wrong" } }));
    }).then(function (c) { assert.strictEqual(c, "notebook.invalid"); });
});

check("tables: the rows are their own records, the query filters, sorts, groups and sums on the server", function () {
    const t = fresh();
    return t.api.get(B + "/tables/projects").then(function (res) {
        assert.strictEqual(res.data.data.rows, undefined);
        return t.api.get(B + "/tables/projects/rows", { sort: "budget:desc", sum: "budget:sum", group: "status", limit: 3 });
    }).then(function (res) {
        assert.strictEqual(res.data.length, 3);
        assert.ok(res.next);
        assert.strictEqual(res.tableRows, 9);
        assert.ok(res.data[0].data.cells.budget >= res.data[1].data.cells.budget);
        assert.strictEqual(res.summaries.budget, 1610);
        assert.ok(res.groups.length >= 4);
        assert.ok(/^projects\./.test(res.data[0].id));
        return t.api.request("GET", B + "/tables/projects/rows?filter=status%3Ais%3ADone&filter=budget%3Agt%3A10", {});
    }).then(function (res) {
        assert.strictEqual(res.total, 1);
        return code(t.api.request("GET", B + "/tables/projects/rows?filter=budget%3Acontains%3Ax", {}));
    }).then(function (c) {
        assert.strictEqual(c, "notebook.table_query");
        return code(t.api.request("GET", B + "/tables/projects/rows?filter=nope%3Aeq%3Ax", {}));
    }).then(function (c) {
        assert.strictEqual(c, "notebook.table_column");
        return t.api.get(B + "/tables/projects/rows", { q: "firmware" });
    }).then(function (res) {
        assert.strictEqual(res.total, 1);
        return t.api.patch(B + "/rows/projects.r1", { author: "Ada", data: { cells: { budget: null, status: "Done" } } }, 1);
    }).then(function (res) {
        assert.strictEqual(res.data.data.cells.status, "Done");
        return code(t.api.patch(B + "/rows/projects.r1", { author: "Ada", data: { cells: { nope: 1 } } }, 2));
    }).then(function (c) {
        assert.strictEqual(c, "notebook.table_column");
        return code(t.api.patch(B + "/rows/projects.r1", { author: "Ada", data: { cells: { budget: "many" } } }, 2));
    }).then(function (c) { assert.strictEqual(c, "notebook.table_cell"); });
});

check("table columns: a dry run counts what a type change loses, the change is one bulk write with one table event", function () {
    const t = fresh();
    const events = [];
    t.XN.api.events(function (ev) { events.push(ev); });
    return t.api.get(B + "/tables/projects").then(function (res) {
        t.rev = res.data.rev;
        return t.api.request("POST", B + "/tables/projects/columns/status/type", { body: { author: "Ada", type: "number", dryRun: true }, rev: t.rev });
    }).then(function (res) {
        assert.strictEqual(res.data.rows, 9);
        assert.strictEqual(res.data.cleared, 9);
        assert.strictEqual(res.data.samples.length, 5);
        assert.strictEqual(t.server.records("notebook", "tables")[0].rev, t.rev);
        return code(t.api.request("POST", B + "/tables/projects/columns/name/type", { body: { author: "Ada", type: "number" }, rev: t.rev }));
    }).then(function (c) {
        assert.strictEqual(c, "notebook.table_column");
        return t.api.request("POST", B + "/tables/projects/columns/budget/type", { body: { author: "Ada", type: "text" }, rev: t.rev });
    }).then(function (res) {
        assert.strictEqual(res.data.rows, 9);
        assert.strictEqual(res.data.table.data.columns[4].type, "text");
        assert.strictEqual(events.filter(function (e) { return e.type === "table"; }).length, 1);
        return t.api.request("DELETE", B + "/tables/projects/columns/tags", { rev: res.data.table.rev, query: { author: "Ada" } });
    }).then(function (res) {
        assert.ok(!res.data.table.data.columns.some(function (c) { return c.id === "tags"; }));
        return code(t.api.request("POST", B + "/tables/projects/columns/budget/type", { body: { author: "Ada", type: "number" }, rev: 1 }));
    }).then(function (c) { assert.strictEqual(c, "storage.conflict"); });
});

check("graph: categories, around a node, categories only, a missing page", function () {
    const t = fresh();
    return t.api.get(B + "/graph").then(function (res) {
        const g = res.data;
        assert.strictEqual(g.mode, "notebook");
        assert.ok(g.nodes.length > 10 && g.edges.length > 10);
        assert.ok(g.categories.some(function (c) { return c.category === "tag"; }));
        assert.ok(g.nodes.every(function (n) { return n.id && n.category && n.layer >= 0; }));
        return t.api.get(B + "/graph", { around: "pages:home", depth: 1 });
    }).then(function (res) {
        assert.ok(res.data.nodes.some(function (n) { return n.id === "pages:home"; }));
        assert.ok(res.data.nodes.length < 40);
        return t.api.get(B + "/graph", { view: "categories", open: "page" });
    }).then(function (res) {
        assert.ok(res.data.nodes.some(function (n) { return n.id === "category:tag" && n.count > 0; }));
        return code(t.api.get(B + "/graph", { around: "pages:nope" }));
    }).then(function (c) { assert.strictEqual(c, "graph.node_not_found"); });
});

check("history, revert, restore from the trash and purge", function () {
    const t = fresh();
    let rev;
    return t.api.patch(B + "/pages/home", { author: "Ada", data: { title: "One" } }, 1).then(function (res) {
        return t.api.patch(B + "/pages/home", { author: "Bob", data: { title: "Two" } }, res.data.rev);
    }).then(function (res) {
        rev = res.data.rev;
        return t.api.get(B + "/pages/home/history");
    }).then(function (res) {
        assert.strictEqual(JSON.stringify(res.data.map(function (r) { return r.rev; })), "[3,2,1]");
        assert.strictEqual(res.data[0].author, "Bob");
        return t.api.get(B + "/pages/home/history/2");
    }).then(function (res) {
        assert.strictEqual(res.data.data.title, "One");
        assert.strictEqual(res.rev, 3);
        return code(t.api.get(B + "/pages/home/history/99"));
    }).then(function (c) {
        assert.strictEqual(c, "storage.revision_not_found");
        return t.api.request("POST", B + "/pages/home/revert", { body: { author: "Ada", rev: 2 }, rev: rev });
    }).then(function (res) {
        assert.strictEqual(res.data.data.title, "One");
        assert.strictEqual(res.data.rev, 4);
        return t.api.del(B + "/pages/home", 4, { author: "Ada" });
    }).then(function () { return t.api.get(B + "/trash"); }).then(function (res) {
        assert.strictEqual(res.data[0].id, "home");
        assert.strictEqual(res.data[0].label, "One");
        return t.api.request("POST", B + "/pages/home/revert", { body: { author: "Ada" }, rev: res.data[0].rev });
    }).then(function (res) {
        assert.strictEqual(res.data.data.title, "One");
        return t.api.get(B + "/trash");
    }).then(function (res) {
        assert.ok(!res.data.some(function (d) { return d.id === "home"; }));
        return code(t.api.post(B + "/purge/plan", { author: "Ada" }));
    }).then(function (c) {
        assert.strictEqual(c, "api.bad_request");
        return t.api.post(B + "/purge/plan", { author: "Ada", keep: 1 });
    }).then(function (plan) {
        assert.ok(plan.data.revisions >= 4);
        return t.api.post(B + "/purge", { author: "Ada", keep: 1 });
    }).then(function (res) {
        assert.strictEqual(res.status, 202);
        assert.strictEqual(res.data.state, "done");
        return t.api.get(B + "/pages/home/history");
    }).then(function (res) { assert.strictEqual(res.data.length, 1); });
});

check("a read-only open refuses the writes of the new routes, the reads stay", function () {
    const t = fresh();
    t.server.readOnly = true;
    return code(t.api.upload(B + "/blobs", { name: "a.png", type: "image/png", size: 1 })).then(function (c) {
        assert.strictEqual(c, "storage.read_only");
        return code(t.api.post(B + "/purge", { author: "Ada", keep: 1 }));
    }).then(function (c) {
        assert.strictEqual(c, "storage.read_only");
        return t.api.get(B + "/graph");
    }).then(function (res) { assert.ok(res.data.nodes.length); });
});
