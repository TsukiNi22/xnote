/* xnote - tests of the graph geometry, renderer and view. node web/tests/profiler/graph.test.js */
"use strict";
const assert = require("assert");
const boot = require("../boot.js");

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
check("the view draws three layers, the arrows move the view and a node shows the 3D preview", function () {
    env.go("#/profiler/graph/warehouse-12");
    env.flush();
    const all = env.all(".gv-node");
    assert.ok(all.length > 40, String(all.length));
    assert.ok(all.every(function (n) { return n.getAttribute("tabindex") === "0"; }));
    assert.ok(env.one(".gv-model"), "no 3D preview");
    assert.ok(env.all(".gv-node.dim").length > 0);
    const me = env.one(".gv-node.sel");
    assert.strictEqual(me.getAttribute("data-id"), "warehouse-12");
    const x = function () { return Number(me.getAttribute("transform").match(/-?[\d.]+/)[0]); };
    const before = x();
    key(me, "ArrowRight");
    me.dispatchEvent({ type: "keyup", key: "ArrowRight", target: me });
    assert.ok(x() < before - 10, "the view goes right, so the scene goes left");
    assert.strictEqual(env.one(".gv-node.sel"), me);
});
check("a hidden layer and the flat mode", function () {
    env.go("#/profiler/graph");
    env.flush();
    const box = env.one("[data-layer=\"0\"]");
    box.checked = false;
    box.dispatchEvent({ type: "change", target: box });
    assert.ok(env.all(".gv-node").some(function (n) { return n.getAttribute("display") === "none"; }));
    env.click("2D", env.one(".gv-bar"));
    assert.ok(env.all(".gv-plane").every(function (p) { return p.getAttribute("display") === "none"; }));
    env.click("3D", env.one(".gv-bar"));
});
check("a moved node stays until re-arrange", function () {
    env.go("#/profiler/graph");
    env.flush();
    const where = function () { return env.one(".gv-node").getAttribute("transform").match(/-?[\d.]+/g).slice(0, 2).map(Number); };
    env.one("[data-act=rearrange]").click();
    env.flush();
    const start = where();
    for (let i = 0; i < 4; i += 1) { key(env.one(".gv-node"), "ArrowRight", { ctrlKey: true }); }
    env.flush();
    const moved = where();
    assert.ok(moved[0] > start[0] + 30, JSON.stringify([start, moved]));
    env.go("#/profiler/entities");
    env.go("#/profiler/graph");
    assert.ok(Math.abs(where()[0] - moved[0]) < 6, "the pin is lost: " + JSON.stringify([moved, where()]));
    env.one("[data-act=rearrange]").click();
    env.flush();
    assert.ok(Math.abs(where()[0] - start[0]) < 6, JSON.stringify([start, where()]));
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

function pointer(view, type, x, y, extra) { view.svg.dispatchEvent(Object.assign({ type: type, target: view.svg, pointerId: 1, button: 0, clientX: x, clientY: y, preventDefault: function () {}, stopPropagation: function () {} }, extra || {})); }
function drag(view, dx, dy, extra) { pointer(view, "pointerdown", 0, 0, extra); pointer(view, "pointermove", dx, dy, extra); pointer(view, "pointerup", dx, dy, extra); }
/* one node in front of the middle of the planes, one behind */
const depth = { a: { x: 0, z: 150 }, b: { x: 0, z: 0 }, c: { x: 0, z: -150 } };
function turned(extra) { return gv.create(Object.assign({ nodes: few, edges: edges, positions: depth, layerGap: 0, camera: { mode: "layers", yaw: 0, tilt: 50, zoom: 1, panX: 0, panY: 0, fitted: true } }, extra)); }
check("rotation: a drag to the right turns the front to the right, a drag down shows more from above", function () {
    let view = turned();
    let before = Object.assign({}, view.points().a);
    drag(view, 40, 0);
    assert.ok(view.camera.yaw > 0 && view.points().a.x > before.x + 5, "yaw " + view.camera.yaw + " " + before.x + " -> " + view.points().a.x);
    view = turned();
    before = Object.assign({}, view.points().a);
    drag(view, 0, 40);
    assert.ok(view.camera.tilt < 50 && view.points().a.y > before.y + 5, "tilt " + view.camera.tilt + " " + before.y + " -> " + view.points().a.y);
    drag(view, 0, -2000);
    assert.strictEqual(view.camera.tilt, gv.TILT.max);
    view.rotate(15, 0);
    assert.ok(view.camera.yaw > 0, "the turn right button goes the same way as the drag");
});
check("rotation turns round the middle of the view; Shift or the right button pans, with the pointer", function () {
    const view = turned();
    view.pan(80, -30);
    const middle = Object.assign({}, view.camera);
    view.rotate(50, 20);
    assert.ok(view.camera.panX !== middle.panX || view.camera.panY !== middle.panY);
    view.rotate(-50, -20);
    assert.ok(Math.abs(view.camera.panX - middle.panX) < 0.5 && Math.abs(view.camera.panY - middle.panY) < 0.5, JSON.stringify([middle, view.camera]));
    const before = view.points().b.x;
    drag(view, 30, 0, { shiftKey: true });
    assert.ok(Math.abs(view.points().b.x - before - 30) < 0.5 && view.camera.yaw === 0);
});
check("keys move the view as in /doc, R goes back to the start view, the wheel zooms towards the pointer", function () {
    const view = turned();
    const press = function (name, extra) { key(view.svg, name, extra); view.svg.dispatchEvent(Object.assign({ type: "keyup", key: name, target: view.svg }, extra || {})); };
    let before = Object.assign({}, view.camera);
    press("d", { code: "KeyD" });
    assert.ok(view.camera.panX < before.panX);
    press("e", { code: "KeyE" });
    assert.ok(view.camera.panY > before.panY, "up: the scene goes down");
    press("w", { code: "KeyW" });
    assert.ok(view.camera.zoom > before.zoom, "forward");
    view.rotate(60, 10);
    key(view.svg, "r");
    env.flush();
    assert.ok(Math.abs(view.camera.yaw) < 0.01 && Math.abs(view.camera.tilt - 50) < 0.01, JSON.stringify(view.camera));
    before = Object.assign({}, view.points().a);
    view.svg.dispatchEvent({ type: "wheel", target: view.svg, deltaY: -100, deltaMode: 0, clientX: before.x, clientY: before.y, preventDefault: function () {} });
    assert.ok(view.camera.zoom > 1 && Math.abs(view.points().a.x - before.x) < 1 && Math.abs(view.points().a.y - before.y) < 1, "the point under the pointer stays");
});
check("separate: circles never overlap, a fixed one stays", function () {
    const circles = [];
    for (let i = 0; i < 40; i += 1) { circles.push({ x: i % 3, y: i % 2, r: 12, fixed: i === 0 }); }
    gv.separate(circles, 2);
    circles.forEach(function (a, i) { circles.slice(i + 1).forEach(function (b) { assert.ok(Math.hypot(a.x - b.x, a.y - b.y) >= a.r + b.r - 0.5, i + " " + Math.hypot(a.x - b.x, a.y - b.y)); }); });
    assert.deepStrictEqual([circles[0].x, circles[0].y].join(), "0,0");
});
/* the drawn nodes of a view as circles, from their transforms (smallest radius of the layers) */
function drawn(scope) {
    return scope.all(".gv-node").filter(function (n) { return n.getAttribute("display") !== "none"; }).map(function (n) {
        const v = n.getAttribute("transform").match(/-?[\d.]+/g).map(Number);
        return { id: n.getAttribute("data-id"), x: v[0], y: v[1], r: 11 * v[2] };
    });
}
function apart(scope, what) {
    const list = drawn(scope);
    assert.ok(list.length > 3);
    list.forEach(function (a, i) { list.slice(i + 1).forEach(function (b) { assert.ok(Math.hypot(a.x - b.x, a.y - b.y) >= a.r + b.r - 1, what + ": " + a.id + " over " + b.id); }); });
}
check("no node covers another in the Profiler graph: wide, phone, flat and turned", function () {
    [1280, 390].forEach(function (width) {
        const one = boot({ lang: "en" });
        one.window.innerWidth = width;
        one.go("#/profiler/graph");
        apart(one, width + " 3D");
        assert.ok(one.one(".gv-label.focus"), width + ": the selected node keeps its name");
        one.click("2D", one.one(".gv-bar"));
        apart(one, width + " 2D");
        one.click("3D", one.one(".gv-bar"));
        for (let i = 0; i < 6; i += 1) { one.all("button", one.one(".gv-bar")).filter(function (b) { return b.getAttribute("aria-label") === "Turn right"; })[0].click(); }
        apart(one, width + " turned");
    });
});
check("the live forces: links pull, nodes push each other away, a pinned node stays", function () {
    const sim = { nodes: [{ id: "a" }, { id: "b" }, { id: "c" }, { id: "d" }], edges: [{ from: "a", to: "b" }], alpha: 1, strength: 1, distance: 100, fixed: { a: true },
        at: { a: { x: 0, z: 0 }, b: { x: 600, z: 0 }, c: { x: 0, z: 300 }, d: { x: 6, z: 300 } } };
    for (let i = 0; i < 200; i += 1) { gv.tick(sim); }
    assert.ok(sim.at.b.x < 300, "pulled: " + sim.at.b.x);
    assert.ok(Math.hypot(sim.at.c.x - sim.at.d.x, sim.at.c.z - sim.at.d.z) > 40, "pushed");
    assert.deepStrictEqual([sim.at.a.x, sim.at.a.z].join(), "0,0");
});
check("physics of the view: off keeps the still layout, frozen stops, a dragged node pulls its neighbour", function () {
    const physics = {};
    const view = build({ physics: physics, pins: {} });
    assert.strictEqual(physics.on, true);
    view.setPhysics({ frozen: true });
    assert.ok(!view.step(5));
    view.setPhysics({ frozen: false });
    const before = physics.at.b.x;
    view.moveNode("a", -900, 0);
    view.step(60);
    assert.ok(physics.at.b.x < before - 10, before + " -> " + physics.at.b.x);
    view.setPhysics({ on: false });
    assert.strictEqual(physics.at.b.x, far.b.x);
});
const kinds = [{ id: "p1", layer: 0, kind: "person", label: "One" }, { id: "p2", layer: 0, kind: "person", label: "Two" }, { id: "s1", layer: 2, kind: "source", label: "S1" }, { id: "s2", layer: 2, kind: "source", label: "S2" }];
const cites = [{ from: "p1", to: "s1" }, { from: "p2", to: "s1" }, { from: "p2", to: "s2" }, { from: "p1", to: "p2" }];
check("categories: one node per kind with its count and the links between them, a click opens one", function () {
    const m = gv.categorize(kinds, cites, {}, { person: "People", source: "Sources" });
    assert.deepStrictEqual(m.nodes.map(function (n) { return n.label; }).join(), "People (2),Sources (2)");
    assert.deepStrictEqual(m.edges.length, 1);
    assert.strictEqual(m.edges[0].count, 3);
    const open = gv.categorize(kinds, cites, { person: true }, {});
    assert.deepStrictEqual(open.nodes.map(function (n) { return n.id; }).join(), "p1,p2,cat:source");
    assert.strictEqual(open.edges.length, 3);
    const state = { on: true };
    const view = gv.create({ nodes: kinds, edges: cites, categories: state, categoryNames: { person: "People" }, pins: {} });
    const ids = function () { return view.model().nodes.map(function (n) { return n.id; }).join(); };
    assert.strictEqual(ids(), "cat:person,cat:source");
    const node = view.el.querySelectorAll(".gv-node").filter(function (n) { return n.getAttribute("data-id") === "cat:person"; })[0];
    node.dispatchEvent({ type: "click", target: node });
    assert.strictEqual(ids(), "p1,p2,cat:source");
    const member = view.el.querySelectorAll(".gv-node").filter(function (n) { return n.getAttribute("data-id") === "p1"; })[0];
    key(member, "Backspace");
    assert.strictEqual(ids(), "cat:person,cat:source");
    view.setCategories(false);
    assert.strictEqual(view.model().nodes.length, 4);
});
check("the Profiler graph: categories only from the display options", function () {
    const one = boot({ lang: "en" });
    one.go("#/profiler/graph");
    const all = one.all(".gv-node").length;
    const box = one.one("[data-opt=\"gv.cats_only\"]");
    box.checked = true;
    box.dispatchEvent({ type: "change", target: box });
    assert.ok(one.all(".gv-node").length <= 6 && one.all(".gv-node.gv-cat").length === one.all(".gv-node").length);
    one.one("[data-category=person]").click();
    assert.ok(one.all(".gv-node").length > 6 && one.all(".gv-node").length < all);
});
check("fullscreen keeps the plane names, the axes and the options; Escape leaves it; a redraw keeps it", function () {
    const one = boot({ lang: "en" });
    one.go("#/profiler/graph");
    one.one("[data-act=fullscreen]").click();
    one.flush();
    const frame = one.one(".gv-frame");
    assert.ok(frame.classList.contains("full") && frame.getAttribute("aria-modal") === "true");
    [".gv-axes", ".gv-options [data-layer=\"0\"]", ".gv-options [data-opt=\"gv.cats_only\"]", ".gv-options [data-opt=\"gv.strength\"]", ".gv-options .pr-glegend", ".gv-plane-name", ".gv-bar .seg"].forEach(function (sel) {
        assert.ok(one.one(sel, frame), sel);
    });
    one.one(".gv-options .pr-glegend button").click();
    one.flush();
    assert.ok(one.one(".gv-frame").classList.contains("full"), "lost by the redraw of a filter");
    key(one.one(".gv-frame"), "Escape");
    one.flush();
    assert.ok(!one.one(".gv-frame").classList.contains("full") && !one.one(".gv-frame").getAttribute("aria-modal"));
});

/* the view box of a graph -> {w, h} */
function canvas(scope) { const v = scope.one(".gv-svg").getAttribute("viewBox").split(" ").map(Number); return { w: v[2], h: v[3] }; }
check("a fit frames where the forces end: categories only and re-arrange on a phone", function () {
    const phone = boot({ lang: "en" });
    phone.window.innerWidth = 390;
    phone.go("#/notebook/graph");
    phone.flush();
    const spots = function () { return phone.all(".gv-node").map(function (n) { return n.getAttribute("transform"); }).join("|"); };
    const framed = function (what) {
        const box = canvas(phone);
        phone.all(".gv-node").filter(function (n) { return n.getAttribute("display") !== "none"; }).forEach(function (n) {
            const v = n.getAttribute("transform").match(/-?[\d.]+/g).map(Number);
            const r = (n.classList.contains("gv-cat") ? 14 * 1.35 : 11) * v[2];
            assert.ok(Math.abs(v[0]) + r <= box.w / 2 && Math.abs(v[1]) + r <= box.h / 2, what + ": " + n.getAttribute("data-id") + " cut at " + v.join(" "));
        });
        const before = spots();
        phone.flush();
        assert.strictEqual(spots(), before, what + ": the nodes still moved after the fit");
    };
    const box = phone.one("[data-opt=\"gv.cats_only\"]");
    box.checked = true;
    box.dispatchEvent({ type: "change", target: box });
    framed("categories only");
    const tags = phone.all(".gv-node").filter(function (n) { return n.getAttribute("data-id") === "cat:tag"; })[0];
    tags.dispatchEvent({ type: "click", target: tags });
    framed("a category opened");
    phone.one("[data-act=rearrange]").click();
    framed("re-arrange");
});
check("plane names are drawn above the nodes and stay clear of them and of the highlighted links", function () {
    [390, 1280].forEach(function (width) {
        const one = boot({ lang: "en" });
        one.window.innerWidth = width;
        ["", "/buoy-hardware", "/sensor-calibration", "/lanternfish-project", "/home"].forEach(function (id) {
            one.go("#/notebook/graph" + id);
            one.flush();
            const layers = one.one(".gv-svg").children.map(function (g) { return String(g.getAttribute("class") || "").trim(); });
            assert.strictEqual(layers.indexOf("gv-names"), layers.length - 2, "the names are above the planes, links and nodes: " + layers.join());
            const model = one.XN.notebook.graphModel().byId;
            const nodes = drawn(one).map(function (c) { return { id: c.id, x: c.x, y: c.y, r: c.r / 11 * [19, 14, 11][model[c.id].layer] }; });
            const hot = one.all(".gv-edge.hot").filter(function (l) { return l.getAttribute("display") !== "none"; }).map(function (l) {
                const v = {};
                ["x1", "y1", "x2", "y2"].forEach(function (k) { v[k] = Number(l.getAttribute(k)); });
                return v;
            });
            const names = one.all(".gv-plane-name").filter(function (p) { return p.getAttribute("display") !== "none"; });
            assert.strictEqual(names.length, 3);
            names.forEach(function (p) {
                const x = Number(p.getAttribute("x"));
                const y = Number(p.getAttribute("y")) - 11;
                const w = p.textContent.length * 6.3 * 1.3;
                const what = width + " " + id + ": " + p.textContent;
                nodes.forEach(function (c) { assert.ok(Math.hypot(c.x - Math.max(x, Math.min(c.x, x + w)), c.y - Math.max(y, Math.min(c.y, y + 14))) >= c.r, what + " under " + c.id); });
                hot.forEach(function (l) { assert.ok(!gv.crosses(l, { x0: x, y0: y, x1: x + w, y1: y + 14 }), what + " crossed by a highlighted link"); });
            });
        });
    });
});
check("the toolbar is one row: less used buttons under More, the options a drawer closed until asked", function () {
    const one = boot({ lang: "en" });
    one.go("#/profiler/graph");
    const more = one.one(".gv-more");
    assert.ok(more.hidden && ["[data-act=reset]", "[data-act=rearrange]", ".gv-freeze", ".gv-more-turns"].every(function (sel) { return one.one(sel, more); }));
    assert.ok(one.one(".gv-options").hidden && one.one("[data-act=panel]").getAttribute("aria-expanded") === "false");
    one.one("[data-act=more]").click();
    assert.ok(!more.hidden);
    key(one.one(".gv-frame"), "Escape");
    assert.ok(more.hidden);
    one.one("[data-act=panel]").click();
    assert.ok(!one.one(".gv-options").hidden);
    key(one.one(".gv-frame"), "Escape", { target: one.one(".gv-options input") });
    assert.ok(one.one(".gv-options").hidden);
    one.one("[data-act=fullscreen]").click();
    assert.ok(!one.one(".gv-options").hidden, "beside the graph in fullscreen");
    one.one("[data-act=fullscreen]").click();
    assert.ok(one.one(".gv-options").hidden);
});

check("the options drawer and the canvas never share room: one width for the drawer and the margin of the canvas", function () {
    const css = require("fs").readFileSync(require("path").join(__dirname, "../../css/profiler-extra.css"), "utf8");
    const rules = css.slice(0, css.indexOf("@container")).match(/[^{}]+\{[^{}]*\}/g);
    const of = function (re) { return rules.filter(function (r) { return re.test(r.split("{")[0]); }).map(function (r) { return r.split("{")[1]; }).join(" "); };
    assert.ok(/--gv-drawer: min\(290px, 50%\)/.test(of(/\.gv-body/)));
    assert.ok(/\.gv-body\.gv-open \.gv-stage \{ margin-left: var\(--gv-drawer\); \}/.test(css));
    const drawer = of(/\.gv-options(?![\w-])(?! \.)/);
    assert.deepStrictEqual(drawer.match(/(^|[ ;])width: [^;]+/g).map(function (w) { return w.replace(/^[ ;]/, ""); }), ["width: var(--gv-drawer)"], "no other width of the drawer");
    assert.ok(/left: 0/.test(drawer));
    /* below 600px: under the canvas, which keeps its width; in fullscreen a sheet of at most 45% of the height */
    const narrow = css.slice(css.indexOf("@container (max-width: 599.98px)"), css.indexOf("@container (max-width: 420px)"));
    assert.ok(narrow.indexOf(".gv-body.gv-open .gv-stage { margin-left: 0; }") > 0, "the canvas keeps the full width");
    assert.ok(/\.gv-options \{ position: static; order: 1; width: auto;/.test(narrow), "in the flow, after the canvas");
    assert.ok(/\.gv-frame\.full \.gv-options \{ flex: 0 0 auto; max-height: 45%; overflow-y: auto; \}/.test(narrow), "bottom sheet");
    assert.ok(css.indexOf("@container (max-width: 599.98px)") > css.indexOf(".gv-body.gv-open .gv-stage { margin-left: var(--gv-drawer); }"), "the narrow rules win");
    /* the state class must not be one that a component of the app already styles (".drawer" is the side sheet, 420px wide) */
    const dir = require("path").join(__dirname, "../../css");
    require("fs").readdirSync(dir).forEach(function (f) {
        assert.ok(!/(^|[},\s])\.gv-open\s*[{,]/.test(require("fs").readFileSync(dir + "/" + f, "utf8")), f + " styles the state class on its own");
    });
    const view = gv.create({ nodes: few, edges: edges, controls: { panel: true } });
    assert.strictEqual(view.el.querySelector(".gv-body").className.trim(), "gv-body gv-open");
});
check("opening the drawer narrows the canvas at the same height and fits again, in fullscreen too", function () {
    const room = [810, 583, 290];
    const wide = room[0];
    const high = room[1];
    const one = boot({ lang: "en" });
    one.window.innerWidth = 1440;
    one.go("#/notebook/graph");
    one.flush();
    const body = one.one(".gv-body");
    const svg = one.one(".gv-svg");
    const width = function () { return body.classList.contains("gv-open") ? wide - room[2] : wide; };
    one.one(".gv-stage").getBoundingClientRect = function () { return { width: width(), height: high }; };
    svg.getBoundingClientRect = function () { return { width: width(), height: high, left: 0, top: 0 }; };
    const box = function () { return svg.getAttribute("viewBox").split(" ").map(Number); };
    const closed = box();
    const inside = function (what) {
        const v = box();
        drawn(one).forEach(function (c) { assert.ok(Math.abs(c.x) <= v[2] / 2 && Math.abs(c.y) <= v[3] / 2, what + ": " + c.id + " out"); });
    };
    one.one("[data-act=panel]").click();
    one.flush();
    assert.ok(body.classList.contains("gv-open") && !one.one(".gv-options").hidden);
    assert.strictEqual(svg.style.height, high + "px", "the same height");
    assert.ok(Math.abs(box()[2] / box()[3] - (wide - room[2]) / high) < 0.01, "the shape of the room left: " + box().join(" "));
    inside("drawer");
    one.one("[data-kind=tag]").click();
    one.flush();
    assert.ok(one.one(".gv-body").classList.contains("gv-open") && one.one(".gv-svg").style.height === high + "px", "kept by a redraw");
    assert.ok(Number(one.one(".gv-svg").getAttribute("viewBox").split(" ")[2]) < closed[2]);
    one.go("#/notebook/wiki");
    one.go("#/notebook/graph");
    one.flush();
    const again = one.one(".gv-body");
    one.one(".gv-stage").getBoundingClientRect = function () { return { width: again.classList.contains("gv-open") ? wide - room[2] : wide, height: high }; };
    one.one("[data-act=fullscreen]").click();
    one.flush();
    const full = one.one(".gv-svg").getAttribute("viewBox").split(" ").map(Number);
    assert.ok(Math.abs(full[2] / full[3] - (again.classList.contains("gv-open") ? wide - room[2] : wide) / high) < 0.01, "fullscreen: " + full.join(" "));
    assert.ok(again.classList.contains("gv-open"), "open in a wide fullscreen");
    one.one("[data-act=panel]").click();
    one.flush();
    assert.ok(!again.classList.contains("gv-open"));
});
check("on a phone the drawer goes under the canvas, which keeps its shape; in fullscreen the canvas shrinks above the sheet", function () {
    const one = boot({ lang: "en" });
    one.window.innerWidth = 390;
    one.go("#/notebook/graph");
    one.flush();
    const body = one.one(".gv-body");
    const svg = one.one(".gv-svg");
    const sheet = function () { return body.classList.contains("gv-open") && one.one(".gv-frame").classList.contains("full") ? 0.45 : 0; };
    one.one(".gv-stage").getBoundingClientRect = function () { return { width: 354, height: 700 * (1 - sheet()) }; };
    svg.getBoundingClientRect = function () { return { width: 354, height: 460, left: 0, top: 0 }; };
    const closed = svg.getAttribute("viewBox");
    one.one("[data-act=panel]").click();
    one.flush();
    assert.ok(body.classList.contains("gv-open"));
    assert.strictEqual(svg.getAttribute("viewBox"), closed, "same canvas with the drawer open");
    assert.ok(!svg.style.height, "no height forced");
    one.one("[data-act=panel]").click();
    one.flush();
    one.one("[data-act=fullscreen]").click();
    one.flush();
    const shape = function () { const v = svg.getAttribute("viewBox").split(" ").map(Number); return v[2] / v[3]; };
    assert.ok(!body.classList.contains("gv-open") && Math.abs(shape() - 354 / 700) < 0.01, "closed at first in a narrow fullscreen: " + shape());
    one.one("[data-act=panel]").click();
    one.flush();
    assert.ok(Math.abs(shape() - 354 / 385) < 0.01, "the canvas shrinks above the sheet: " + shape());
    drawn(one).forEach(function (c) { const v = svg.getAttribute("viewBox").split(" ").map(Number); assert.ok(Math.abs(c.x) <= v[2] / 2 && Math.abs(c.y) <= v[3] / 2, c.id + " out"); });
});
check("the ? button lists every gesture in a popup, in both languages; Escape closes it", function () {
    ["en", "fr"].forEach(function (lang) {
        const one = boot({ lang: lang });
        one.go("#/notebook/graph");
        const button = one.one("[data-act=help]");
        button.click();
        const pop = one.one(".gv-help");
        assert.ok(pop && pop.parentNode === one.document.body && button.getAttribute("aria-expanded") === "true");
        assert.strictEqual(one.all("dt", pop).length, 14);
        assert.ok(one.all("dt, dd", pop).every(function (el) { return el.textContent && el.textContent.indexOf("gv.") !== 0; }), lang);
        key(pop, "Escape");
        assert.ok(!one.one(".gv-help") && button.getAttribute("aria-expanded") === "false");
        button.click();
        one.go("#/notebook/wiki");
        assert.ok(!one.one(".gv-help"), "closed by another page");
    });
});

if (failed) { console.log(failed + " failed"); process.exit(1); }
