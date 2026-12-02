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
check("a moved node stays until re-arrange", function () {
    env.go("#/profiler/graph");
    env.flush();
    const node = env.one(".gv-node");
    const at = node.getAttribute("transform");
    key(node, "ArrowRight", { ctrlKey: true });
    assert.notStrictEqual(node.getAttribute("transform"), at);
    const button = env.all(".pr-gbar button").filter(function (b) { return /Re-arrange/.test(b.getAttribute("title") || b.getAttribute("aria-label") || b.textContent); })[0];
    assert.ok(button, "no re-arrange button");
    button.dispatchEvent({ type: "click", target: button, preventDefault: function () {}, stopPropagation: function () {} });
    env.flush();
    assert.strictEqual(env.one(".gv-node").getAttribute("transform").replace(/translate\([^)]*\)/, ""), at.replace(/translate\([^)]*\)/, ""));
});

check("with limits every label stays inside, sliding under its node; a node outside has none", function () {
    const limits = { x0: -100, y0: -60, x1: 100, y1: 60 };
    const items = [{ id: "edge", x: 96, y: 0, r: 8, w: 80, h: 14, priority: 2 }, { id: "low", x: -96, y: 52, r: 8, w: 80, h: 14, priority: 1 }, { id: "out", x: 300, y: 0, r: 8, w: 40, h: 14, priority: 3 }];
    const placed = gv.placeLabels(items, items.map(function (it) { return { id: it.id, x: it.x, y: it.y, r: it.r }; }), limits);
    assert.ok(placed.edge && placed.low && !placed.out, JSON.stringify(placed));
    [placed.edge, placed.low].forEach(function (p) { assert.ok(p.box.x0 >= -100 && p.box.x1 <= 100 && p.box.y0 >= -60 && p.box.y1 <= 60, JSON.stringify(p.box)); });
});
check("the layer gap is per instance and a drag turns back into the same move", function () {
    const cam = { mode: "layers", yaw: 25, tilt: 50, zoom: 1.3, panX: 4, panY: -2 };
    assert.ok(gv.project({ x: 0, z: 0 }, 2, cam, 500).y > gv.project({ x: 0, z: 0 }, 2, cam, 100).y);
    const a = gv.project({ x: 30, z: -20 }, 1, cam);
    const by = gv.unproject(8, -6, cam, a.scale);
    const b = gv.project({ x: 30 + by.x, z: -20 + by.z }, 1, cam);
    assert.ok(Math.abs(b.x - a.x - 8) < 2 && Math.abs(b.y - a.y + 6) < 2, JSON.stringify([a, b]));
});
const few = [{ id: "a", layer: 0, label: "Alpha" }, { id: "b", layer: 1, label: "Beta" }, { id: "c", layer: 2, label: "Gamma" }];
const far = { a: { x: -300, z: 0 }, b: { x: 0, z: 200 }, c: { x: 300, z: -200 } };
function build(extra) { return gv.create(Object.assign({ nodes: few, edges: edges, positions: far, camera: { mode: "flat", yaw: 0, tilt: 50, zoom: 1, panX: 0, panY: 0, fitted: false } }, extra)); }
check("spread scales the places without touching the positions of the caller", function () {
    const one = build({}).points();
    const wide = build({ spread: { x: 0.5, z: 1 }, camera: { mode: "flat", yaw: 0, tilt: 50, zoom: 1, panX: 0, panY: 0, fitted: true } }).points();
    assert.ok(wide.c.x - wide.a.x < (one.c.x - one.a.x) / one.a.scale * 0.6);
    assert.strictEqual(far.a.x, -300);
});
check("a node is moved by drag or Ctrl+arrows, and the pin keeps it there", function () {
    const pins = {};
    const seen = [];
    const view = build({ pins: pins, spread: 2, onMove: function (id) { seen.push(id); } });
    const before = view.points().a;
    view.moveNode("a", 40, 0);
    assert.ok(Math.abs(view.points().a.x - before.x - 40) < 1, JSON.stringify([before, view.points().a]));
    const node = view.el.querySelectorAll(".gv-node").filter(function (n) { return n.getAttribute("data-id") === "a"; })[0];
    key(node, "ArrowDown", { ctrlKey: true });
    assert.ok(view.points().a.y > before.y + 19);
    assert.deepStrictEqual(seen.join(), "a,a");
    assert.strictEqual(far.a.x, -300);
    assert.ok(pins.a.x > -300 && pins.a.z > 0, JSON.stringify(pins));
    const cam = { mode: "flat", yaw: 0, tilt: 50, zoom: 1, panX: 0, panY: 0, fitted: true };
    const again = build({ pins: pins, spread: 2, camera: cam }).points().a;
    assert.ok(Math.abs(again.x - pins.a.x * 2) < 0.01 && Math.abs(again.y - pins.a.z * 2) < 0.01, JSON.stringify(again));
});
check("maxLabels keeps the best labels at the fitted view and adds the others on zoom", function () {
    const view = build({ maxLabels: 1, edgeFade: true, positions: { a: { x: -100, z: 0 }, b: { x: 0, z: 70 }, c: { x: 100, z: -70 } } });
    assert.deepStrictEqual(view.el.querySelectorAll(".gv-label").map(function (l) { return l.textContent; }), ["Beta"]);
    view.zoom(1.5);
    assert.ok(view.el.querySelectorAll(".gv-label").length > 1);
    assert.ok(view.el.querySelectorAll(".gv-faded").length === 1);
});
check("a kept label is never left out: shorter, further, else over the least", function () {
    const circles = [{ id: "k", x: 0, y: 0, r: 10 }];
    [[0, 24], [0, -24], [44, 0], [-44, 0]].forEach(function (c, i) { circles.push({ id: "w" + i, x: c[0], y: c[1], r: 11 }); });
    const item = { id: "k", x: 0, y: 0, r: 10, w: 120, h: 14, priority: 1 };
    assert.ok(!gv.placeLabels([item], circles).k, "the case does not collide");
    const kept = gv.placeLabels([Object.assign({ keep: true, widths: [120, 60, 30] }, item)], circles).k;
    assert.ok(kept, "left out");
    circles.forEach(function (c) { assert.ok(!(kept.box.x0 < c.x + c.r && kept.box.x1 > c.x - c.r && kept.box.y0 < c.y + c.r && kept.box.y1 > c.y - c.r), "over " + c.id); });
    assert.ok(gv.placeLabels([Object.assign({ keep: true, widths: [120, 30] }, item)], [{ x0: -900, y0: -900, x1: 900, y1: 900 }]).k, "no room at all");
});
check("on a phone every neighbour of a notebook page has a label, and no plane name is under a node", function () {
    const phone = boot({ lang: "en" });
    phone.window.innerWidth = 390;
    ["buoy-hardware", "sensor-calibration", "lanternfish-project", "home"].forEach(function (id) {
        phone.go("#/notebook/graph/" + id);
        phone.flush();
        const shown = phone.all(".gv-node").filter(function (n) { return n.getAttribute("display") !== "none"; });
        const labels = phone.all(".gv-label").filter(function (l) { return !l.classList.contains("edge"); });
        assert.ok(shown.length > 5 && labels.length === shown.length, id + ": " + labels.length + " labels for " + shown.length + " nodes");
        const nodes = shown.map(function (n) { const v = n.getAttribute("transform").match(/-?[\d.]+/g).map(Number); return { x: v[0], y: v[1], r: 11 * v[2] }; });
        phone.all(".gv-plane-name").filter(function (p) { return p.getAttribute("display") !== "none"; }).forEach(function (p) {
            const x = Number(p.getAttribute("x"));
            const y = Number(p.getAttribute("y")) - 11;
            const w = p.textContent.length * 6.3 * 1.3;
            nodes.forEach(function (c) { assert.ok(!(x < c.x + c.r && x + w > c.x - c.r && y < c.y + c.r && y + 14 > c.y - c.r), id + ": " + p.textContent + " under a node"); });
        });
    });
});

if (failed) { console.log(failed + " failed"); process.exit(1); }
