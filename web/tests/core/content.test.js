/* Content languages and author of a base (node, no dependency): node web/tests/core/content.test.js
   XN.contentSync against the fake backend: the base's settings fill the preferences, a change is one PUT with the revision, a stale revision takes the base's version. */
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
function served() {
    const env = boot();
    const XN = env.XN;
    const server = XN.fakeApi.create({ notebook: JSON.parse(JSON.stringify(XN.demo.get("notebook"))) });
    XN.store.forget("notebook");
    XN.api.use(server.transport);
    return XN.store.load("notebook").then(function () { return XN.contentSync.flush(); }).then(function () { return { env: env, XN: XN, server: server }; });
}

check("the settings of the base fill the preferences when the Notebook loads", function () {
    return served().then(function (t) {
        assert.ok(t.XN.contentSync.active());
        assert.strictEqual(t.XN.contentSync.rev(), 0, "no record yet: the defaults, revision 0");
        assert.strictEqual(t.XN.state.get("content.defaultLang"), "en");
        assert.ok(t.XN.contentSync.known().length >= 1, "the names the pages mention");
        assert.ok(t.XN.author.known().indexOf(t.XN.contentSync.known()[0]) >= 0);
    });
});

check("changing a preference is one PUT with If-Match, and the base keeps it", function () {
    return served().then(function (t) {
        t.XN.state.set({ "content.fallback": "any", "content.langs": ["fr", "en", "de"], "content.defaultLang": "fr", "author.default": "Ada Example" });
        return t.XN.contentSync.flush().then(function () {
            const put = t.server.log.filter(function (l) { return l.method === "PUT" && /settings\/content/.test(l.path); }).pop();
            assert.ok(put, "a PUT");
            assert.strictEqual(put.ifMatch, "0");
            assert.strictEqual(put.body.data.content.fallback, "any");
            assert.strictEqual(put.body.data.author.name, "Ada Example");
            const rec = t.server.records("notebook", "settings")[0];
            assert.strictEqual(rec.id, "content");
            assert.strictEqual(JSON.stringify(rec.data.content.langs), '["fr","en","de"]');
            assert.strictEqual(t.XN.contentSync.rev(), 1);
        });
    });
});

check("a change the server did not answer is kept and sent again", function () {
    return served().then(function (t) {
        t.XN.api.use({ request: function () { return Promise.reject(new Error("cut")); } });
        t.XN.state.set({ "content.fallback": "any" });
        return t.XN.contentSync.flush().then(function () {
            assert.strictEqual(t.XN.state.get("content.fallback"), "any", "not reverted");
            t.XN.api.use(t.server.transport);
            return t.XN.contentSync.flush();
        }).then(function () {
            assert.strictEqual(t.server.records("notebook", "settings")[0].data.content.fallback, "any");
        });
    });
});

check("a rule refused by the base leaves its version in the preferences", function () {
    return served().then(function (t) {
        t.XN.state.set({ "content.langs": ["en", "fr"], "content.defaultLang": "de" }); // the default language is not in the list
        return t.XN.contentSync.flush().then(function () {
            assert.strictEqual(t.XN.state.get("content.defaultLang"), "en");
            assert.strictEqual(t.server.records("notebook", "settings").length, 0);
        });
    });
});

check("a lock drops the settings of the page", function () {
    return served().then(function (t) {
        t.XN.bus.emit("api-event", { type: "lock", data: { base: "notebook" } });
        assert.strictEqual(t.XN.contentSync.active(), false);
        assert.strictEqual(t.XN.contentSync.known().length, 0);
    });
});
