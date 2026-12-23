/* Media library test (node, no dependency): node web/tests/core/media.test.js
   XN.media on the fake backend: the upload and the record, the route URLs (never a blob: URL), the real viewers, the release at lock, the errors, the view. */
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
    const sets = { notebook: JSON.parse(JSON.stringify(XN.demo.get("notebook"))) };
    XN.store.forget("notebook");
    const server = XN.fakeApi.create(sets);
    server.transport.name = "http"; // a page served by the real server
    XN.api.use(server.transport);
    return XN.store.load("notebook").then(function () { return { env: env, XN: XN, server: server }; });
}
function walk(node, fn) { fn(node); (node.children || []).forEach(function (c) { walk(c, fn); }); }
function find(node, pred) { let out = null; walk(node, function (n) { if (!out && pred(n)) { out = n; } }); return out; }

check("typeOf follows the type table; 3d is model", function () {
    return served().then(function (t) {
        const m = t.XN.media;
        assert.strictEqual(m.typeOf({ name: "a.png", type: "image/png" }), "image");
        assert.strictEqual(m.typeOf({ name: "a.gif", type: "" }), "gif");
        assert.strictEqual(m.typeOf({ name: "a.glb", type: "" }), "model");
        assert.strictEqual(m.typeOf({ name: "a.svg", type: "image/svg+xml" }), null);
        assert.strictEqual(m.typeOf({ name: "a.exe", type: "application/x-msdownload" }), null);
        assert.deepStrictEqual(Array.from(t.XN.viewers.types), ["image", "gif", "video", "audio", "pdf", "model"]);
    });
});

check("add: the file is uploaded with its progress, then the record is created through the store", function () {
    return served().then(function (t) {
        const seen = [];
        const before = t.XN.data.get("notebook").media.length;
        return t.XN.media.add({ name: "basin.png", type: "image/png", size: 5000 }, { onProgress: function (a, b) { seen.push(a + "/" + b); }, tags: ["x"] }).then(function (rec) {
            assert.strictEqual(seen.join(), "5000/5000");
            assert.strictEqual(rec.type, "image");
            assert.strictEqual(rec.title, "basin");
            assert.ok(/^[0-9a-f]{32}$/.test(rec.blob));
            assert.strictEqual(t.XN.data.get("notebook").media.length, before + 1);
            const stored = t.server.records("notebook", "media").filter(function (r) { return r.data.blob === rec.blob; })[0];
            assert.ok(stored, "the media record reached the server");
            assert.strictEqual(stored.data.size, undefined, "the size is the blob's, not stored in the record");
            assert.strictEqual(t.XN.media.storage() >= 5000, true);
            return t.XN.media.remove(rec);
        }).then(function () {
            assert.strictEqual(t.XN.data.get("notebook").media.length, before);
            assert.strictEqual(Object.keys(t.server.m4.blobs.notebook).length, 0, "the blob went with its record");
        });
    });
});

check("a refused type is an error the view can name, nothing is created", function () {
    return served().then(function (t) {
        const before = t.XN.data.get("notebook").media.length;
        return t.XN.media.add({ name: "x.svg", type: "image/svg+xml", size: 10 }, {}).then(function () { assert.fail("accepted"); }, function (err) {
            assert.strictEqual(err.code, "storage.blob_mime");
            assert.strictEqual(t.XN.data.get("notebook").media.length, before);
        });
    });
});

check("real viewers point at the route URL, never a blob: URL; release drops them at lock", function () {
    return served().then(function (t) {
        const rec = { id: "m-real", blob: "a".repeat(32), type: "video", title: "Clip", poster: "b".repeat(32) };
        const url = t.XN.media.url(rec);
        assert.strictEqual(url, "/api/v1/b/notebook/blobs/" + rec.blob);
        assert.ok(url.indexOf("blob:") < 0);
        const frame = t.XN.viewers.frame(rec);
        const video = find(frame, function (n) { return n.tagName && n.tagName.toLowerCase() === "video"; });
        assert.ok(video, "a video element");
        assert.strictEqual(video.getAttribute("src"), url);
        assert.strictEqual(video.getAttribute("poster"), "/api/v1/b/notebook/blobs/" + rec.poster);
        const img = t.XN.viewers.thumb({ id: "m-i", blob: "c".repeat(32), type: "image", title: "Pic" });
        assert.ok(find(img, function (n) { return n.tagName && n.tagName.toLowerCase() === "img"; }));
        t.XN.bus.emit("api-event", { type: "lock", data: { base: "notebook" } });
        assert.strictEqual(video.getAttribute("src"), null, "the source is dropped at lock");
        assert.strictEqual(t.XN.media.size({ blob: rec.blob }), 0);
    });
});

check("on the demo backend a media without a blob keeps its drawn placeholder", function () {
    const env = boot();
    const XN = env.XN;
    const m = XN.data.get("notebook").media[0];
    assert.strictEqual(XN.media.live(m), false);
    assert.strictEqual(XN.media.frame(m), null);
    assert.ok(XN.viewers.frame(m));
});

check("the strings of the media view exist in both languages", function () {
    ["en", "fr"].forEach(function (lang) {
        const env = boot({ lang: lang });
        ["nb.media.storage", "nb.media.delete", "nb.media.decoy_text", "nb.media.err.mime", "nb.media.err.busy", "nb.media.no_viewer", "media.type.model"].forEach(function (key) {
            assert.notStrictEqual(env.XN.t(key), key, lang + " " + key);
        });
    });
});

check("the duress flag comes from GET blobs/usage only, never from the listing of the bases", function () {
    const store = require("fs").readFileSync(require("path").join(__dirname, "..", "..", "js", "core", "data", "11f-store.js"), "utf8");
    assert.ok(!/duress: base\.duress/.test(store), "the store does not copy a duress flag of the listing");
    return served().then(function (t) {
        const id = t.XN.store.baseId("notebook");
        return t.XN.api.get("/bases").then(function (res) {
            assert.ok(!JSON.stringify(res).includes("duress"), "the listing of the bases never carries the flag");
            assert.ok(!("duress" in (t.XN.store.data("notebook").base || {})));
            return t.XN.api.get("/b/" + id + "/blobs/usage");
        }).then(function (res) {
            assert.deepStrictEqual(Object.keys(res.data).sort(), ["bytes", "count", "duress"]);
            assert.strictEqual(res.data.duress, false);
        });
    });
});

check("a 3D file without a browser type is sent with the type of its extension (the server cannot sniff .obj and .stl)", function () {
    return served().then(function (t) {
        const api = t.XN.api;
        assert.strictEqual(api.typeOfName("hull.OBJ"), "model/obj");
        assert.strictEqual(api.typeOfName("part.stl"), "model/stl");
        assert.strictEqual(api.typeOfName("a.gltf"), "model/gltf+json");
        assert.strictEqual(api.typeOfName("a.glb"), "model/gltf-binary");
        assert.strictEqual(api.typeOfName("a.bin"), "application/octet-stream");
        assert.strictEqual(api.typeOfName(""), "application/octet-stream");
    });
});

check("a record the server stores without its empty lists is loaded with them (tags, authors)", function () {
    return served().then(function (t) {
        const XN = t.XN;
        return XN.api.post("/b/notebook/tasks", { author: "Ada Example", id: "t-bare", data: { title: "Bare task" } }).then(function () {
            XN.store.forget("notebook");
            return XN.store.load("notebook");
        }).then(function (set) {
            const task = set.tasks.filter(function (x) { return x.id === "t-bare"; })[0];
            assert.ok(task, "the task is loaded");
            assert.ok(Array.isArray(task.tags));
            set.pages.forEach(function (p) { assert.ok(Array.isArray(p.tags) && Array.isArray(p.authors), p.id); });
        });
    });
});
