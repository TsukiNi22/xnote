/* Live Server settings (node, no dependency): node web/tests/app/serverlive.test.js
   The rights of a paired device: given on the computer only, a refusal says where. */
"use strict";

const assert = require("assert");
const fs = require("fs");
const path = require("path");
const vm = require("vm");
const boot = require("../boot.js");

const VIEW = path.resolve(__dirname, "../../js/views/app/system/07b-server-live.js");

async function check(name, fn) {
    try { await fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}
function turn() { return new Promise(function (done) { setImmediate(done); }); }

/* the live view over a fake server; `next` is only sent to the computer which runs xnote */
async function open(lang, local, sent) {
    const env = boot({ lang: lang });
    const rights = { tools: false, route: false };
    const server = { enabled: true, mode: "lan", url: "http://192.0.2.1:7777", code: local ? "ABCD-EFGH" : null };
    if (local) { server.next = { tools: false, route: false }; }
    env.XN.api.use({ name: "fake", request: function (req) {
        if (req.method !== "GET") { sent.push([req.method, req.path, JSON.stringify(req.body)]); return Promise.resolve({ status: 200, body: { data: {} } }); }
        const data = req.path.indexOf("/devices") > 0 ? { devices: [{ id: "a1", name: "phone", paired: "2026-12-24T10:00:00Z", seen: "2026-12-24T10:00:00Z", rights: rights }] } : server;
        return Promise.resolve({ status: 200, body: { data: data } });
    } });
    env.XN.store.isLive = true;
    vm.runInContext(fs.readFileSync(VIEW, "utf8"), env.window, { filename: "07b-server-live.js" });
    env.go("#/app/settings/server");
    await turn();
    await turn();
    env.flush();
    return env;
}
function change(env, box) { box.checked = true; box.dispatchEvent({ type: "change", target: box }); }

(async function () {
    await check("on the computer: two boxes per device and two for the next pairing, all off", async function () {
        const sent = [];
        const env = await open("en", true, sent);
        const boxes = env.all("input").filter(function (i) { return i.getAttribute("data-right"); });
        assert.strictEqual(boxes.length, 4);
        assert.ok(boxes.every(function (b) { return !b.checked; }));
        change(env, boxes[0]);
        change(env, boxes[3]);
        await turn();
        assert.deepStrictEqual(sent, [["PUT", "/api/v1/server", "{\"next\":{\"tools\":true}}"], ["PUT", "/api/v1/devices/a1", "{\"route\":true}"]]);
    });
    await check("on a paired device: the rights are read, never changed", async function () {
        const env = await open("en", false, []);
        assert.strictEqual(env.all("input").filter(function (i) { return i.getAttribute("data-right"); }).length, 0);
        assert.ok(env.text().indexOf("Nothing more") >= 0);
    });
    await check("a refusal says where to allow it, in the language of the page", async function () {
        for (const row of [["en", /Settings > Server > paired devices/], ["fr", /Réglages > Serveur > appareils associés/]]) {
            const env = await open(row[0], false, []);
            for (const code of ["server.right_tools", "server.right_route"]) {
                env.XN.api.use({ name: "fake", request: function () { return Promise.resolve({ status: 403, body: { error: { code: code, message: "raw" } } }); } });
                const err = await env.XN.api.post("/b/main/osint/run", {}).then(function () { return null; }, function (e) { return e; });
                assert.strictEqual(err.status, 403);
                assert.ok(row[1].test(err.message), err.message);
            }
        }
    });
    await check("a protection a paired device may not lower: said in the language of the page", async function () {
        for (const row of [["en", /computer that runs xnote/], ["fr", /l'ordinateur qui exécute xnote/]]) {
            const env = await open(row[0], false, []);
            env.XN.api.use({ name: "fake", request: function () { return Promise.resolve({ status: 403, body: { error: { code: "server.protection_host_only", message: "raw" } } }); } });
            const err = await env.XN.api.put("/bases/main/settings", { maxFailures: 0 }).then(function () { return null; }, function (e) { return e; });
            assert.ok(err && row[1].test(err.message), err && err.message);
        }
    });
})();
