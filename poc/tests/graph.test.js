/* xnote POC - tests of the graph geometry, renderer and view. node poc/tests/graph.test.js */
"use strict";
const assert = require("assert");
const boot = require("./boot.js");

const env = boot({ lang: "en" });
const XN = env.XN;
const gv = XN.graphview;
let failed = 0;
function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { failed += 1; console.log("FAIL " + name + "\n" + e.stack); }
}
function key(el, name, extra) { el.dispatchEvent(Object.assign({ type: "keydown", key: name, target: el, preventDefault: function () {}, stopPropagation: function () {} }, extra || {})); }
const nodes = [{ id: "a", layer: 0 }, { id: "b", layer: 1 }, { id: "c", layer: 2 }];
const edges = [{ from: "a", to: "b" }, { from: "b", to: "c" }];

check("layout is deterministic and keeps the nodes apart", function () {
    const p = gv.layout(nodes, edges, "x");
    assert.deepStrictEqual(JSON.stringify(p), JSON.stringify(gv.layout(nodes, edges, "x")));
    Object.keys(p).forEach(function (i) {
        Object.keys(p).forEach(function (j) { if (i < j) { assert.ok(Math.hypot(p[i].x - p[j].x, p[i].z - p[j].z) >= 55, i + j); } });
    });
});
check("the main nodes keep more room between them", function () {
    const mains = [{ id: "m1", layer: 0 }, { id: "m2", layer: 0 }, { id: "m3", layer: 0 }, { id: "leaf", layer: 2 }];
    const p = gv.layout(mains, [{ from: "m1", to: "m2" }, { from: "m2", to: "m3" }, { from: "m1", to: "m3" }], "x");
    [["m1", "m2"], ["m1", "m3"], ["m2", "m3"]].forEach(function (k) { assert.ok(Math.hypot(p[k[0]].x - p[k[1]].x, p[k[0]].z - p[k[1]].z) >= 125, k.join()); });
});
check("flat ignores the layers; layered puts a deeper layer lower and the camera zooms and pans", function () {
    const cam = { mode: "flat", yaw: 0, tilt: 50, zoom: 1, panX: 0, panY: 0 };
    assert.strictEqual(gv.project({ x: 10, z: 20 }, 0, cam).y, gv.project({ x: 10, z: 20 }, 2, cam).y);
    const deep = Object.assign({}, cam, { mode: "layers" });
    assert.ok(gv.project({ x: 0, z: 0 }, 2, deep).y > gv.project({ x: 0, z: 0 }, 0, deep).y);
    assert.strictEqual(gv.project({ x: 10, z: 0 }, 0, Object.assign({}, cam, { zoom: 2, panX: 5 })).x, 25);
});
check("fit frames every item inside the canvas", function () {
    const items = [{ p: { x: -900, z: -400 }, layer: 0 }, { p: { x: 900, z: 400 }, layer: 2 }];
    const cam = gv.fit(items, { mode: "layers", yaw: 30, tilt: 50 }, 800, 600);
    items.forEach(function (it) {
        const p = gv.project(it.p, it.layer, cam);
        assert.ok(Math.abs(p.x) <= 400 && Math.abs(p.y) <= 300, JSON.stringify(p));
    });
});
check("placed labels never overlap each other nor a node", function () {
    const items = [];
    for (let i = 0; i < 40; i += 1) { items.push({ id: "n" + i, x: (i % 8) * 30, y: Math.floor(i / 8) * 22, r: 10, w: 60, h: 14, priority: i }); }
    const circles = items.map(function (it) { return { id: it.id, x: it.x, y: it.y, r: it.r }; });
    const placed = gv.placeLabels(items, circles);
    const boxes = Object.keys(placed).map(function (id) { return Object.assign({ id: id }, placed[id].box); });
    assert.ok(boxes.length > 0 && placed.n39, "the first priority has no label");
    boxes.forEach(function (a, i) {
        boxes.slice(i + 1).forEach(function (b) { assert.ok(!(a.x0 < b.x1 && a.x1 > b.x0 && a.y0 < b.y1 && a.y1 > b.y0), a.id + " " + b.id); });
        circles.forEach(function (c) { if (c.id !== a.id) { assert.ok(!(a.x0 < c.x + c.r && a.x1 > c.x - c.r && a.y0 < c.y + c.r && a.y1 > c.y - c.r), a.id + " over " + c.id); } });
    });
});
check("arrows go to the closest node in that direction", function () {
    const points = { o: { x: 0, y: 0 }, r: { x: 100, y: 10 }, far: { x: 300, y: 0 }, up: { x: 5, y: -80 } };
    assert.strictEqual(gv.toward(points, "o", "ArrowRight"), "r");
    assert.strictEqual(gv.toward(points, "o", "ArrowUp"), "up");
    assert.strictEqual(gv.toward(points, "o", "ArrowLeft"), null);
});
check("the view draws three layers, selects with the arrows and shows the 3D preview", function () {
    env.go("#/profiler/graph/warehouse-12");
    env.flush();
    const all = env.all(".gv-node");
    assert.ok(all.length > 40, String(all.length));
    assert.ok(all.every(function (n) { return n.getAttribute("tabindex") === "0"; }));
    assert.ok(env.one(".gv-model"), "no 3D preview");
    assert.ok(env.all(".gv-node.dim").length > 0);
    const me = env.one(".gv-node.sel");
    assert.strictEqual(me.getAttribute("data-id"), "warehouse-12");
    ["ArrowLeft", "ArrowRight", "ArrowUp", "ArrowDown"].some(function (k) { key(me, k); return env.one(".gv-node.sel") !== me; });
    assert.notStrictEqual(env.one(".gv-node.sel").getAttribute("data-id"), "warehouse-12");
});
check("a hidden layer and the flat mode", function () {
    env.go("#/profiler/graph");
    env.flush();
    const box = env.one(".pr-glayers input");
    box.checked = false;
    box.dispatchEvent({ type: "change", target: box });
    assert.ok(env.all(".gv-node").some(function (n) { return n.getAttribute("display") === "none"; }));
    env.click("Flat (2D)");
    assert.ok(env.all(".gv-plane").every(function (p) { return p.getAttribute("display") === "none"; }));
});

if (failed) { console.log(failed + " failed"); process.exit(1); }
