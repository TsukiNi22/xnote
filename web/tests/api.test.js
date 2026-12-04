/* XN.api test (node, no dependency): node web/tests/api.test.js
   The JSON client against the fake backend of demo/fake-api.js: envelopes, If-Match, errors mapped to XN.api.Error, no answer,
   the E2E hook of the server mode, cursor lists, the SSE stream. */
"use strict";

const assert = require("assert");
const boot = require("./boot.js");

const results = [];
function check(name, fn) {
    results.push(Promise.resolve().then(fn).then(function () { console.log("ok   " + name); }, function (e) {
        process.exitCode = 1;
        console.error("FAIL " + name + ": " + (e && e.stack ? e.stack.split("\n").slice(0, 4).join(" | ") : e));
    }));
}
function setup(opts) {
    const env = boot();
    const server = env.XN.fakeApi.create({ notebook: env.XN.demo.get("notebook") }, opts);
    env.XN.api.use(server.transport);
    return { XN: env.XN, api: env.XN.api, server: server };
}
function rejected(promise) { return promise.then(function () { throw new Error("should have been refused"); }, function (e) { return e; }); }

check("the demo page uses the fake backend, a served page the fetch transport", function () {
    const env = boot();
    assert.strictEqual(env.XN.fakeApi.active, true);
    assert.strictEqual(env.XN.api.transport().name, "fake");
    assert.strictEqual(typeof env.XN.api.fetchTransport().request, "function");
    assert.strictEqual(env.XN.api.fetchTransport().name, "http");
});

check("GET /bases and /session answer the envelope {data, rev}", function () {
    const t = setup();
    return t.api.get("/bases").then(function (res) {
        assert.strictEqual(res.status, 200);
        assert.strictEqual(res.data[0].mode, "notebook");
        assert.strictEqual(res.data[0].locked, false);
        return t.api.get("/session");
    }).then(function (res) { assert.strictEqual(res.data.role, "owner"); });
});

check("a list is paged by cursor and carries the records as {id, rev, data}", function () {
    const t = setup();
    const all = [];
    const next = function (cursor) {
        return t.api.get("/b/notebook/pages", { limit: 5, cursor: cursor }).then(function (res) {
            assert.ok(res.data.length <= 5);
            all.push.apply(all, res.data);
            return res.next ? next(res.next) : null;
        });
    };
    return next(null).then(function () {
        assert.strictEqual(all.length, t.XN.demo.get("notebook").pages.length);
        assert.strictEqual(all[0].rev, 1);
        assert.strictEqual(all[0].data.id, undefined);
        assert.ok(all[0].data.title);
        assert.ok(t.server.log.every(function (l) { return l.path.indexOf("/api/v1/") === 0; }));
    });
});

check("create, replace with If-Match, merge patch and delete", function () {
    const t = setup();
    return t.api.post("/b/notebook/snippets", { author: "Ines Calder", id: "sn-test", data: { title: "T", body: "x" } }).then(function (res) {
        assert.strictEqual(res.status, 201);
        assert.strictEqual(res.data.id, "sn-test");
        assert.strictEqual(res.rev, 1);
        return t.api.put("/b/notebook/snippets/sn-test", { author: "Ines Calder", data: { title: "T2", body: "y" } }, 1);
    }).then(function (res) {
        assert.strictEqual(res.rev, 2);
        assert.strictEqual(t.server.log[t.server.log.length - 1].ifMatch, "1");
        return t.api.patch("/b/notebook/snippets/sn-test", { author: "Ines Calder", data: { body: "z" } }, 2);
    }).then(function (res) {
        assert.strictEqual(res.data.data.title, "T2");
        assert.strictEqual(res.data.data.body, "z");
        return t.api.del("/b/notebook/snippets/sn-test", 3);
    }).then(function () { return rejected(t.api.get("/b/notebook/snippets/sn-test")); }).then(function (e) { assert.strictEqual(e.status, 404); });
});

check("errors become XN.api.Error with status, code, message and info", function () {
    const t = setup();
    return rejected(t.api.put("/b/notebook/pages/home", { data: { title: "x" } }, 99)).then(function (e) {
        assert.ok(t.api.isError(e, "storage.conflict"));
        assert.strictEqual(e.status, 409);
        assert.strictEqual(e.info.rev, 1);
        assert.ok(/changed since/.test(e.message));
        return rejected(t.api.put("/b/notebook/pages/home", { data: { title: "x" } }));
    }).then(function (e) {
        assert.strictEqual(e.status, 428);
        return rejected(t.api.post("/b/notebook/pages", {}));
    }).then(function (e) {
        assert.strictEqual(e.status, 400);
        return rejected(t.api.get("/b/notebook/nothing"));
    }).then(function (e) { assert.strictEqual(e.status, 404); });
});

check("a read-only base refuses every write with 403 base.read_only, reads still work", function () {
    const t = setup();
    t.server.readOnly = true;
    return rejected(t.api.post("/b/notebook/snippets", { data: { title: "x" } })).then(function (e) {
        assert.strictEqual(e.status, 403);
        assert.strictEqual(e.code, "base.read_only");
        return t.api.get("/b/notebook/pages/home");
    }).then(function (res) { assert.strictEqual(res.data.id, "home"); });
});

check("no answer from the server: net.unreachable (status 0); no transport: net.no_transport", function () {
    const t = setup();
    t.api.use({ request: function () { return Promise.reject(new Error("connection refused")); } });
    return rejected(t.api.get("/session")).then(function (e) {
        assert.strictEqual(e.status, 0);
        assert.strictEqual(e.code, "net.unreachable");
        assert.ok(/refused/.test(e.message));
        t.api.use(null);
        return rejected(t.api.get("/session"));
    }).then(function (e) { assert.strictEqual(e.code, "net.no_transport"); });
});

check("server mode: every body is {e2e: text}, wrapped and unwrapped by XN.api, the routes stay the same", function () {
    const hook = {
        seal: function (text) { return Promise.resolve("sealed:" + Buffer.from(text).toString("base64")); },
        open: function (text) { return Promise.resolve(Buffer.from(text.slice(7), "base64").toString()); },
    };
    const t = setup({ e2e: hook });
    const seen = [];
    const inner = t.server.transport.request;
    t.api.use({ name: "spy", request: function (req) { seen.push(req.body); return inner(req).then(function (res) { seen.push(res.body); return res; }); }, events: t.server.transport.events });
    t.api.setE2E(hook);
    return t.api.post("/b/notebook/snippets", { author: "A", id: "sn-e2e", data: { title: "secret title" } }).then(function (res) {
        assert.strictEqual(res.data.data.title, "secret title");
        assert.strictEqual(Object.keys(seen[0]).join(), "e2e");
        assert.strictEqual(Object.keys(seen[1]).join(), "e2e");
        assert.ok(seen[0].e2e.indexOf("secret") < 0, "the title is not in clear in the request");
        assert.strictEqual(t.server.records("notebook", "snippets").filter(function (r) { return r.id === "sn-e2e"; }).length, 1);
        return t.api.get("/b/notebook/snippets/sn-e2e");
    }).then(function (res) {
        assert.strictEqual(res.data.data.title, "secret title");
        t.api.setE2E(null);
    });
});

check("the event stream gives {type, data} and can be closed", function () {
    const t = setup();
    const got = [];
    const close = t.api.events(function (ev) { got.push(ev); });
    t.server.external("notebook", "snippets", "sn-ev", { title: "E" }, "Tomas Brekke");
    assert.strictEqual(got.length, 1);
    assert.strictEqual(got[0].type, "change");
    assert.deepStrictEqual(JSON.parse(JSON.stringify(got[0].data)), { base: "notebook", kind: "snippets", id: "sn-ev", op: "create", rev: 1, author: "Tomas Brekke" });
    close();
    t.server.external("notebook", "snippets", "sn-ev", null);
    assert.strictEqual(got.length, 1);
});

check("the failure injected by a test answers the next request only", function () {
    const t = setup();
    t.server.failNext(500, "storage.io", "disk full");
    return rejected(t.api.get("/session")).then(function (e) {
        assert.strictEqual(e.status, 500);
        assert.strictEqual(e.code, "storage.io");
        return t.api.get("/session");
    });
});

Promise.all(results).then(function () { if (process.exitCode) { console.error("api.test.js: failures"); } });
