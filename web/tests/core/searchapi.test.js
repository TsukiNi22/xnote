/* M5 search on the API (node, no dependency): node web/tests/core/searchapi.test.js
   The routes of docs/dev/api/M5-5A.md and M5-5B.md as the fake backend serves them (shapes, limits, scope of GET /search), then the
   web on top of them: the palette (server groups, other bases, recents in the RAM of the server, related items), the completion of
   the search fields (GET /b/{b}/complete) and the list filters ranked by the server. */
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
    const env = boot({ lang: "en" });
    const XN = env.XN;
    const server = XN.fakeApi.create({ notebook: JSON.parse(JSON.stringify(XN.demo.get("notebook"))) });
    XN.api.use(server.transport);
    return { env: env, XN: XN, api: XN.api, server: server };
}
/* the queued timers and the promises they start, until nothing is left */
function settle(env) {
    let round = 0;
    function step() {
        env.flush();
        round += 1;
        return new Promise(function (resolve) { setImmediate(resolve); }).then(function () { return round < 12 ? step() : null; });
    }
    return step();
}
/* values made in the vm of boot.js have its prototypes: compare their JSON */
function same(actual, expected, msg) { assert.deepStrictEqual(JSON.parse(JSON.stringify(actual)), expected, msg); }
function code(promise) { return promise.then(function () { return null; }, function (e) { return e.code; }); }
const B = "/b/notebook";
const PAGE = { title: "Darkroom zylophone log", body: "Notes on the zylophone tuning.", tags: ["zylo"], folder: "Lab" };

check("GET /b/{b}/search: shapes, groups by kind, facets of every kind, cursor, limits and errors", function () {
    const t = fresh();
    t.server.external("notebook", "pages", "zy1", PAGE, "Ada");
    t.server.external("notebook", "tasks", "zy2", { title: "Tune the zylophone", tags: ["zylo"] }, "Ada");
    return t.api.get(B + "/search", { q: "zylophone" }).then(function (res) {
        const d = res.data;
        assert.strictEqual(d.total, 2);
        same(Object.keys(d.facets.kinds).sort(), ["pages", "tasks"]);
        const r = d.results[0];
        ["kind", "id", "rev", "updated", "lang", "tier", "score", "title", "highlights", "tags"].forEach(function (k) { assert.ok(k in r, k); });
        assert.ok(r.title.ranges.length && typeof r.title.text === "string");
        assert.strictEqual(res.next, null);
        return t.api.get(B + "/search", { q: "zylophone", group: "kind" });
    }).then(function (res) {
        assert.strictEqual(res.data.results.length, 0);
        same(res.data.groups.map(function (g) { return g.kind; }).sort(), ["pages", "tasks"]);
        return t.api.get(B + "/search", { q: "zylophone", kinds: "tasks" });
    }).then(function (res) {
        same(res.data.results.map(function (r) { return r.kind; }), ["tasks"]);
        assert.ok(res.data.facets.kinds.pages, "a kinds filter keeps the facets of every kind");
        return t.api.get(B + "/search", { q: "zylophone", limit: 1 });
    }).then(function (res) {
        assert.strictEqual(res.data.results.length, 1);
        assert.ok(res.next);
        return t.api.get(B + "/search", { q: "zylophone", limit: 1, cursor: res.next });
    }).then(function (res) {
        assert.strictEqual(res.data.results.length, 1);
        return Promise.all([code(t.api.get(B + "/search", { q: "x".repeat(257) })), code(t.api.get(B + "/search", { q: "a", kinds: "Bad!" })),
            code(t.api.get(B + "/search", { q: "a", limit: "x" })), code(t.api.get(B + "/search", { q: "a", cursor: "zz" })), t.api.get(B + "/search", { q: "  " })]);
    }).then(function (out) {
        same(out.slice(0, 4), ["search.invalid_query", "storage.invalid_kind", "api.bad_request", "search.invalid_cursor"]);
        assert.strictEqual(out[4].data.total, 0);
    });
});

check("search: suggestion of a typo, ghost completion, OR fallback, #tag and in: filters", function () {
    const t = fresh();
    t.server.external("notebook", "pages", "zy1", PAGE, "Ada");
    return t.api.get(B + "/search", { q: "zylofone" }).then(function (res) {
        assert.ok(res.data.total > 0 || res.data.suggestion === "zylophone", JSON.stringify(res.data.suggestion));
        return t.api.get(B + "/search", { q: "zylop" });
    }).then(function (res) {
        assert.strictEqual(res.data.completion, "hone");
        return t.api.get(B + "/search", { q: "zylophone qwxkjv" });
    }).then(function (res) {
        assert.ok(res.data.orFallback && res.data.total >= 1);
        same(res.data.index, { state: "ready", pending: 0, progress: 100 }); // 5.Z: "building" while the migration fill runs
        return t.api.get(B + "/search", { q: "#zylo in:pages" });
    }).then(function (res) {
        same(res.data.results.map(function (r) { return r.id; }), ["zy1"]);
    });
});

check("GET /b/{b}/complete: words, titles, tags, sections, values; field and value rules", function () {
    const t = fresh();
    t.server.external("notebook", "pages", "zy1", PAGE, "Ada");
    return Promise.all([
        t.api.get(B + "/complete", { q: "notes on the zylo" }), t.api.get(B + "/complete", { q: "darkroom z", field: "title" }),
        t.api.get(B + "/complete", { q: "zy", field: "tag" }), t.api.get(B + "/complete", { field: "section" }),
        t.api.get(B + "/complete", { q: "La", field: "value", kinds: "pages", prop: "folder" }),
        code(t.api.get(B + "/complete", { q: "a", field: "nope" })), code(t.api.get(B + "/complete", { q: "a", field: "value", prop: "folder" })),
    ]).then(function (out) {
        assert.strictEqual(out[0].data.items[0].text, "zylophone");
        same(out[0].data.items[0].ranges, [[0, 4]]);
        assert.ok(out[1].data.items.some(function (it) { return it.id === "zy1" && it.kind === "pages"; }));
        assert.strictEqual(out[2].data.items[0].text, "zylo");
        assert.ok(out[3].data.items.some(function (it) { return it.text === "pages" && it.count > 0; }));
        assert.ok(out[4].data.items.some(function (it) { return it.text === "Lab"; }));
        same(out.slice(5), ["api.bad_request", "api.bad_request"]);
    });
});

check("related, classify, recents: shapes and rules", function () {
    const t = fresh();
    t.server.external("notebook", "pages", "zy1", PAGE, "Ada");
    t.server.external("notebook", "pages", "zy3", { title: "Zylophone repair", body: "", tags: ["zylo"], folder: "Lab" }, "Ada");
    return t.api.get(B + "/search/related", { kind: "pages", id: "zy1" }).then(function (res) {
        assert.ok(res.data.results.some(function (r) { return r.id === "zy3"; }));
        assert.ok(!res.data.results.some(function (r) { return r.id === "zy1"; }), "never itself");
        return Promise.all([code(t.api.get(B + "/search/related", { kind: "pages", id: "missing" })), t.api.post(B + "/search/classify", { text: "the zylophone tuning" }),
            t.api.post(B + "/search/classify", { text: "qwxkjv" }), code(t.api.post(B + "/search/classify", { text: "x".repeat(65537) }))]);
    }).then(function (out) {
        assert.strictEqual(out[0], "storage.not_found");
        assert.strictEqual(out[1].data.section, "pages");
        assert.strictEqual(out[2].data.section, null);
        assert.strictEqual(out[3], "server.payload_too_large");
        return t.api.put(B + "/palette/recents", { items: ["notebook:page:zy1", "notebook:page:zy1", "app:cmd:notebook.tasks"] });
    }).then(function (res) {
        same(res.data.items, ["notebook:page:zy1", "app:cmd:notebook.tasks"]);
        return Promise.all([t.api.get(B + "/palette/recents"), code(t.api.put(B + "/palette/recents", { items: new Array(9).fill("a") })), code(t.api.put(B + "/palette/recents", { items: ["a\u0001"] }))]);
    }).then(function (out) {
        assert.strictEqual(out[0].data.items.length, 2);
        same(out.slice(1), ["api.bad_request", "api.bad_request"]);
    });
});

check("GET /search: an Open base sees the Open bases only, a sensitive one sees every unlocked base, a locked base is skipped by alias", function () {
    const t = fresh();
    t.server.external("notebook", "pages", "zy1", PAGE, "Ada");
    const open2 = t.server.addSealed({ alias: "Second", mode: "notebook", level: 0, locked: false, name: "Second notes" });
    const secret = t.server.addSealed({ alias: "Quiet", mode: "notebook", level: 2, locked: false, name: "Quiet notes" });
    const locked = t.server.addSealed({ alias: "Shut", mode: "notebook", level: 1, pass: "x", name: "Shut notes" });
    t.server.external(open2, "pages", "s1", { title: "Zylophone in the second base", tags: [] }, "Ada");
    t.server.external(secret, "pages", "q1", { title: "Zylophone in the quiet base", tags: [] }, "Ada");
    return t.api.get("/search", { from: "notebook", q: "zylophone" }).then(function (res) {
        const bases = res.data.bases.map(function (b) { return b.base; });
        same(bases.sort(), ["notebook", open2].sort());
        assert.ok(res.data.results.every(function (r) { return r.base !== secret; }), "an Open window never sees a sensitive base");
        assert.ok(res.data.skipped.every(function (s) { return s.base !== locked; }), "nor lists a sealed one");
        assert.strictEqual(res.rev, null);
        return t.api.get("/search", { from: secret, q: "zylophone" });
    }).then(function (res) {
        assert.strictEqual(res.data.results[0].base === secret || res.data.results.some(function (r) { return r.base === secret; }), true);
        assert.ok(res.data.results.some(function (r) { return r.base === "notebook"; }));
        same(res.data.skipped, [{ base: locked, alias: "Shut", reason: "locked" }]);
        return Promise.all([code(t.api.get("/search", { q: "a" })), code(t.api.get("/search", { from: "nope", q: "a" })), code(t.api.get("/search", { from: locked, q: "a" }))]);
    }).then(function (out) {
        same(out, ["api.bad_request", "api.base_not_found", "api.base_locked"]);
    });
});

check("palette on the API: server groups and facets, another base in its own group, recents kept by the server, related in the preview", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    env.go("#/notebook/home");
    const server = XN.fakeApi.server;
    assert.strictEqual(XN.searchApi.base("notebook"), "notebook", "the demo Notebook is an API base");
    server.external("notebook", "pages", "zy1", PAGE, "Ada");
    server.external("notebook", "pages", "zy3", { title: "Zylophone repair", body: "", tags: ["zylo"], folder: "Lab" }, "Ada");
    const other = server.addSealed({ alias: "Second", mode: "notebook", level: 0, locked: false, name: "Second notes" });
    server.external(other, "pages", "s1", { title: "Zylophone elsewhere", tags: [] }, "Ada");
    const before = server.log.length;
    XN.palette.open();
    const input = env.one(".pal input");
    env.type(input, "zylophone");
    return settle(env).then(function () {
        const asked = server.log.slice(before).map(function (l) { return String(l.path || l.url || ""); });
        assert.ok(asked.some(function (p) { return p.indexOf("/api/v1/b/notebook/search?") === 0 && p.indexOf("group=kind") > 0; }), asked.join());
        assert.ok(asked.some(function (p) { return p.indexOf("/api/v1/search?") === 0; }));
        const groups = env.all(".pal-group span:first-child").map(function (s) { return s.textContent; });
        assert.ok(groups.indexOf(XN.t("search.group.pages")) >= 0, groups.join());
        assert.ok(groups.indexOf(XN.t("search.group.base", { name: "Second notes" })) >= 0, groups.join());
        assert.ok(env.all(".pal-item .t").some(function (el) { return /<mark/.test(el.innerHTML); }), "highlights from the server ranges");
        const firstPage = env.all(".pal-item").filter(function (b) { return /Darkroom/.test(b.querySelector(".t").innerHTML); })[0];
        assert.ok(firstPage, "the page row");
                firstPage.onclick ? firstPage.onclick() : firstPage.click();
        return settle(env);
    }).then(function () {
        assert.ok(!XN.palette.isOpen());
        assert.strictEqual(XN.router.current.viewId, "notebook.wiki");
        same(server.m5.recents.notebook, ["notebook:page:zy1"], "the recents are in the RAM of the server");
        XN.palette.open();
        return settle(env);
    }).then(function () {
        assert.strictEqual(env.one(".pal-group span").textContent, XN.t("search.recent_group"));
        XN.palette.close();
    });
});

check("palette on the API: an index still being built says so, with its progress (5.Z, migration 3 fill)", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    env.go("#/notebook/home");
    const server = XN.fakeApi.server;
    server.external("notebook", "pages", "zy1", PAGE, "Ada");
    server.m5.indexes.notebook = { state: "building", pending: 1200, progress: 40 };
    XN.palette.open();
    env.type(env.one(".pal input"), "zylophone");
    return settle(env).then(function () {
        const note = env.one(".pal-note");
        assert.ok(!note.hidden, "the note is shown");
        assert.ok(note.textContent.indexOf(XN.t("search.building", { progress: 40, pending: 1200 })) >= 0, note.textContent);
        delete server.m5.indexes.notebook;
        env.type(env.one(".pal input"), "zylophone tuning");
        return settle(env);
    }).then(function () {
        assert.ok(env.one(".pal-note").textContent.indexOf("40 %") < 0, "gone once the index is ready");
        XN.palette.close();
    });
});

check("list filters and search fields on the API: the server ranks the rows, the popup completes words of the base", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    const server = XN.fakeApi.server;
    server.external("notebook", "bookmarks", "bz1", { url: "https://example.org/z", title: "Zylophone shop", site: "example.org", tags: [], saved: "2026-12-01" }, "Ada");
    env.go("#/notebook/bookmarks");
    return settle(env).then(function () {
        const field = env.all("input").filter(function (i) { return i.getAttribute("placeholder") === XN.t("nb.bm.search"); })[0];
        assert.ok(field, "the bookmark filter");
        const before = server.log.length;
        env.type(field, "zylo");
        return settle(env).then(function () {
            const asked = server.log.slice(before).map(function (l) { return String(l.path || l.url || ""); });
            assert.ok(asked.some(function (p) { return p.indexOf("/api/v1/b/notebook/search?") === 0 && p.indexOf("kinds=bookmarks") > 0; }), asked.join());
            assert.ok(asked.some(function (p) { return p.indexOf("/api/v1/b/notebook/complete?") === 0; }), asked.join());
            assert.ok(env.text().indexOf("Zylophone shop") >= 0);
        });
    });
});

chain.then(function () { if (!process.exitCode) { console.log("all search api tests passed"); } });
