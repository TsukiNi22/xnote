/* xnote POC - graph geometry, pure (tests/graph.test.js): XN.graphview.layout / project / bounds / fit / placeLabels / toward.
   XN.graphview.unproject turns a drag back into a move on a plane. A node is {id, layer}; a position is {x, z} on a plane, the layer gives the depth. A camera is {yaw, tilt (degrees), zoom,
   panX, panY, mode: "flat" | "layers"}. Reusable by any mode (nothing of the Profiler inside). */
(function () {
    "use strict";

    const XN = window.XN;
    const gv = XN.graphview = XN.graphview || {};
    const FOCAL = 1400;
    const RAD = Math.PI / 180;
    gv.LAYER_GAP = 360;

    /* deterministic force layout on one plane (every layer together, so the flat view stays readable): {id: {x, z}} */
    gv.layout = function (nodes, edges, seed, iterations) {
        const rnd = XN.util.rng(seed || "graph");
        const pos = {};
        const list = nodes.map(function (n, i) {
            const a = (i / Math.max(1, nodes.length)) * Math.PI * 2;
            const p = { id: n.id, x: Math.cos(a) * 260 + rnd() * 80, z: Math.sin(a) * 200 + rnd() * 80, vx: 0, vz: 0 };
            pos[n.id] = p;
            return p;
        });
        const links = edges.filter(function (e) { return pos[e.from] && pos[e.to]; });
        /* the main nodes (layer 0) are the biggest and the ones read first: they get more room */
        const main = {};
        nodes.forEach(function (n) { main[n.id] = n.layer === 0; });
        function room(a, b) { return main[a.id] && main[b.id] ? 140 : main[a.id] || main[b.id] ? 80 : 62; }
        const total = iterations || 320;
        for (let it = 0; it < total; it += 1) {
            const alpha = 1 - (it / total) * 0.9;
            for (let i = 0; i < list.length; i += 1) {
                const a = list[i];
                for (let j = i + 1; j < list.length; j += 1) {
                    const b = list[j];
                    const dx = a.x - b.x;
                    const dz = a.z - b.z;
                    const d2 = Math.max(dx * dx + dz * dz, 100);
                    const d = Math.sqrt(d2);
                    const f = Math.min(30, (main[a.id] && main[b.id] ? 90000 : 26000) / d2) * alpha;
                    a.vx += (dx / d) * f; a.vz += (dz / d) * f; b.vx -= (dx / d) * f; b.vz -= (dz / d) * f;
                }
            }
            links.forEach(function (e) {
                const a = pos[e.from];
                const b = pos[e.to];
                const dx = b.x - a.x;
                const dz = b.z - a.z;
                const d = Math.sqrt(dx * dx + dz * dz) || 1;
                const f = (d - (e.weak ? 190 : main[a.id] && main[b.id] ? 210 : 130)) * (e.weak ? 0.006 : 0.025) * alpha;
                a.vx += (dx / d) * f; a.vz += (dz / d) * f; b.vx -= (dx / d) * f; b.vz -= (dz / d) * f;
            });
            list.forEach(function (p) {
                p.vx -= p.x * 0.006 * alpha; p.vz -= p.z * 0.011 * alpha;
                p.x += p.vx; p.z += p.vz;
                p.vx *= 0.75; p.vz *= 0.75;
            });
        }
        /* last pass: every pair keeps its room */
        for (let it = 0; it < 30; it += 1) {
            for (let i = 0; i < list.length; i += 1) {
                for (let j = i + 1; j < list.length; j += 1) {
                    const a = list[i];
                    const b = list[j];
                    const dx = b.x - a.x || 0.1;
                    const dz = b.z - a.z;
                    const d = Math.sqrt(dx * dx + dz * dz);
                    const min = room(a, b);
                    if (d < min) {
                        const push = (min - d) / 2;
                        a.x -= (dx / d) * push; a.z -= (dz / d) * push; b.x += (dx / d) * push; b.z += (dz / d) * push;
                    }
                }
            }
        }
        const out = {};
        list.forEach(function (p) { out[p.id] = { x: Math.round(p.x * 10) / 10, z: Math.round(p.z * 10) / 10 }; });
        return out;
    };

    /* plane point -> {x, y, scale, depth} around (0, 0); deeper layers go down, the flat mode ignores layers and tilt */
    gv.project = function (p, layer, cam, gap) {
        const flat = cam.mode === "flat";
        const yaw = cam.yaw * RAD;
        const x1 = p.x * Math.cos(yaw) - p.z * Math.sin(yaw);
        const z1 = p.x * Math.sin(yaw) + p.z * Math.cos(yaw);
        const tilt = flat ? 0 : cam.tilt * RAD;
        const drop = flat ? 0 : (layer - 1) * (gap === undefined ? gv.LAYER_GAP : gap);
        const up = z1 * Math.cos(tilt) + drop * Math.sin(tilt);
        const depth = flat ? 0 : z1 * Math.sin(tilt) - drop * Math.cos(tilt);
        const scale = FOCAL / Math.max(300, FOCAL - depth);
        return { x: cam.panX + x1 * scale * cam.zoom, y: cam.panY + up * scale * cam.zoom, scale: scale * cam.zoom, depth: depth };
    };
    /* a drag of (dx, dy) canvas units on a node drawn at `scale` -> the move on its plane {x, z} */
    gv.unproject = function (dx, dy, cam, scale) {
        const k = scale || cam.zoom || 1;
        const tilt = cam.mode === "flat" ? 0 : cam.tilt * RAD;
        const x1 = dx / k;
        const z1 = dy / k / Math.max(0.2, Math.cos(tilt));
        const yaw = cam.yaw * RAD;
        return { x: x1 * Math.cos(yaw) + z1 * Math.sin(yaw), z: -x1 * Math.sin(yaw) + z1 * Math.cos(yaw) };
    };
    gv.bounds = function (points) {
        const b = { x0: Infinity, y0: Infinity, x1: -Infinity, y1: -Infinity };
        points.forEach(function (p) { b.x0 = Math.min(b.x0, p.x); b.y0 = Math.min(b.y0, p.y); b.x1 = Math.max(b.x1, p.x); b.y1 = Math.max(b.y1, p.y); });
        return points.length ? b : { x0: 0, y0: 0, x1: 0, y1: 0 };
    };
    /* the camera that frames `items` [{p, layer}] in a width x height canvas centred on (0, 0) */
    gv.fit = function (items, cam, width, height, margin, gap) {
        const base = Object.assign({}, cam, { zoom: 1, panX: 0, panY: 0 });
        const b = gv.bounds(items.map(function (it) { return gv.project(it.p, it.layer, base, gap); }));
        const m = margin === undefined ? 70 : margin;
        const zoom = XN.util.clamp(Math.min((width - 2 * m) / Math.max(1, b.x1 - b.x0), (height - 2 * m) / Math.max(1, b.y1 - b.y0)), 0.12, 1.8);
        return Object.assign(base, { zoom: zoom, panX: -((b.x0 + b.x1) / 2) * zoom, panY: -((b.y0 + b.y1) / 2) * zoom });
    };

    function hits(a, b) { return a.x0 < b.x1 && a.x1 > b.x0 && a.y0 < b.y1 && a.y1 > b.y0; }
    /* labels that never overlap: items [{id, x, y, r, w, h, priority}] (r = 0: a label of an edge, centred only).
       Highest priority first, below / above / right / left of its node; a label that fits nowhere is left out.
       `circles` are the nodes, no label covers one. With `limits` {x0, y0, x1, y1} every label stays inside: below / above its node
       it slides sideways, and a node outside the limits has none. -> {id: {x, y, box}} */
    gv.placeLabels = function (items, circles, limits) {
        /* an obstacle is a node {id, x, y, r} or a box {x0, y0, x1, y1} */
        const taken = (circles || []).map(function (c) { return c.x0 !== undefined ? c : { id: c.id, x0: c.x - c.r, y0: c.y - c.r, x1: c.x + c.r, y1: c.y + c.r }; });
        const out = {};
        items.slice().sort(function (a, b) { return b.priority - a.priority; }).forEach(function (it) {
            const w = it.w / 2;
            const spots = it.r ? [[it.x, it.y + it.r + it.h / 2 + 2], [it.x, it.y - it.r - it.h / 2 - 2], [it.x + it.r + w + 3, it.y], [it.x - it.r - w - 3, it.y]] : [[it.x, it.y]];
            if (limits && (it.x < limits.x0 || it.x > limits.x1 || it.y < limits.y0 || it.y > limits.y1)) { return; }
            for (let i = 0; i < spots.length; i += 1) {
                let x = spots[i][0];
                let y = spots[i][1];
                if (limits) {
                    const cx = Math.max(limits.x0 + w, Math.min(limits.x1 - w, x));
                    const cy = Math.max(limits.y0 + it.h / 2, Math.min(limits.y1 - it.h / 2, y));
                    /* sliding any other way would put the label over its own node */
                    if (it.r && (cy !== y || (i > 1 && cx !== x))) { continue; }
                    x = cx;
                    y = cy;
                }
                const box = { x0: x - w, y0: y - it.h / 2, x1: x + w, y1: y + it.h / 2 };
                if (!taken.some(function (t) { return t.id !== it.id && hits(box, t); })) {
                    taken.push({ id: "label:" + it.id, x0: box.x0, y0: box.y0, x1: box.x1, y1: box.y1 });
                    out[it.id] = { x: x, y: y, box: box };
                    break;
                }
            }
        });
        return out;
    };
    /* arrows: the node of {id: {x, y}} the closest to `from` in a direction ("ArrowLeft"...), null at the edge */
    gv.toward = function (points, from, key) {
        const o = points[from];
        const dir = { ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, -1], ArrowDown: [0, 1] }[key];
        if (!o || !dir) { return null; }
        let best = null;
        let score = Infinity;
        Object.keys(points).forEach(function (id) {
            if (id === from) { return; }
            const dx = points[id].x - o.x;
            const dy = points[id].y - o.y;
            const along = dx * dir[0] + dy * dir[1];
            const across = Math.abs(dx * dir[1] - dy * dir[0]);
            if (along <= 1) { return; }
            const s = along + across * 2.2;
            if (s < score) { score = s; best = id; }
        });
        return best;
    };
})();
