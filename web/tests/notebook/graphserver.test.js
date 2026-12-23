/* The link graph on GET /b/{b}/graph (node, no dependency): node web/tests/notebook/graphserver.test.js
   The answer of the server becomes the model of the shared renderer: the view ids, the layers, the legend filters, the covers, a missing page, the refetch after a change. */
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

check("the model of the server keeps the ids and layers the view reads", function () {
    const env = boot();
    const nb = env.XN.notebook;
    return nb.graphLoad().then(function () {
        const m = nb.graphModel();
        assert.ok(m.byId["buoy-hardware"] && m.byId["buoy-hardware"].layer === 0);
        assert.strictEqual(m.byId["s:Projects"].layer, 1);
        assert.strictEqual(m.byId["t:lanternfish"].layer, 2);
        assert.strictEqual(m.byId["t:lanternfish"].label, "#lanternfish");
        assert.strictEqual(m.byId["m:m-hull-3d"].badge, "3D");
        assert.ok(m.edges.length > 10 && m.edges.every(function (e) { return m.byId[e.from] && m.byId[e.to]; }));
        const untagged = nb.graphModel({ tag: true });
        assert.ok(untagged.nodes.every(function (n) { return n.kind !== "tag"; }) && untagged.edges.length < m.edges.length);
        assert.ok(m.byId["buoy-hardware"].page, "a page node carries its page");
    });
});

check("a link to a page that does not exist is a missing node that leads to its creation", function () {
    const env = boot();
    const nb = env.XN.notebook;
    return nb.graphLoad().then(function () {
        const missing = nb.graphModel().nodes.filter(function (n) { return n.kind === "missing"; });
        assert.ok(missing.length >= 1, "the POC pages link to pages that are not written yet");
        assert.strictEqual(missing[0].page, null);
    });
});

check("a change drops the graph: it is asked again", function () {
    const env = boot();
    const nb = env.XN.notebook;
    return nb.graphLoad().then(function () {
        assert.ok(nb.graphData);
        env.XN.bus.emit("data", { mode: "notebook" });
        assert.strictEqual(nb.graphData, null);
        env.XN.bus.emit("api-event", { type: "lock", data: {} });
        assert.strictEqual(nb.graphData, null);
    });
});

check("the view asks the server once and draws its model", function () {
    const env = boot();
    env.go("#/notebook/graph");
    return new Promise(function (r) { setImmediate(function () { setImmediate(r); }); }).then(function () {
        const asked = env.XN.fakeApi.server.log.filter(function (l) { return /\/graph\?/.test(l.path); });
        assert.strictEqual(asked.length, 1);
        assert.ok(env.XN.notebook.graphData);
    });
});
