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
    function boxAt(x, y, w, hh, limits) {
        const cx = limits ? Math.max(limits.x0 + w / 2, Math.min(limits.x1 - w / 2, x)) : x;
        const cy = limits ? Math.max(limits.y0 + hh / 2, Math.min(limits.y1 - hh / 2, y)) : y;
        return { x0: cx - w / 2, y0: cy - hh / 2, x1: cx + w / 2, y1: cy + hh / 2 };
    }
    /* the area of `box` over the obstacles; covering another text counts more than covering a node */
    function covered(box, taken) {
        return taken.reduce(function (sum, t) {
            if (!hits(box, t)) { return sum; }
            return sum + (Math.min(box.x1, t.x1) - Math.max(box.x0, t.x0)) * (Math.min(box.y1, t.y1) - Math.max(box.y0, t.y0)) * (t.text ? 4 : 1);
        }, 0);
    }
    /* an obstacle is a node {id, x, y, r} or a box {x0, y0, x1, y1} */
    function boxes(circles) {
        return (circles || []).map(function (c) { return c.x0 !== undefined ? c : { id: c.id, x0: c.x - c.r, y0: c.y - c.r, x1: c.x + c.r, y1: c.y + c.r }; });
    }
    /* the first of the centres `spots` where a w x hh box covers nothing, else the one covering the least. -> {x0, y0, x1, y1} */
    gv.freeSpot = function (spots, w, hh, obstacles, limits) {
        const taken = boxes(obstacles);
        let best = null;
        let least = Infinity;
        for (let i = 0; i < spots.length && least > 0; i += 1) {
            const box = boxAt(spots[i][0], spots[i][1], w, hh, limits);
            const area = covered(box, taken);
            if (area < least) { best = box; least = area; }
        }
        return best;
    };
    /* centres of a label of width w: below / above / right / left of its node, then, for a kept label, further away */
    function near(it, w) {
        const dy = it.r + it.h / 2 + 2;
        const dx = it.r + w / 2 + 3;
        return it.r ? [[it.x, it.y + dy], [it.x, it.y - dy], [it.x + dx, it.y], [it.x - dx, it.y]] : [[it.x, it.y]];
    }
    function further(it, w) {
        const out = [];
        for (let k = 0; k <= 4; k += 1) {
            const dy = it.r + it.h / 2 + 2 + k * (it.h + 1);
            [0, -w / 2, w / 2].forEach(function (dx) { out.push([it.x + dx, it.y + dy], [it.x + dx, it.y - dy]); });
            const side = it.r + w / 2 + 3 + k * 8;
            [-1, 1].forEach(function (up) { out.push([it.x + side, it.y + up * (k + 1) * it.h * 0.7], [it.x - side, it.y + up * (k + 1) * it.h * 0.7]); });
        }
        return out;
    }
    /* labels that never overlap: items [{id, x, y, r, w, h, priority, keep, widths}] (r = 0: a label of an edge, centred only).
       Highest priority first, below / above / right / left of its node; a label that fits nowhere is left out.
       `circles` are the nodes, no label covers one. With `limits` {x0, y0, x1, y1} every label stays inside, and a node outside
       the limits has none. A `keep` label is never left out: it takes a shorter width of `widths`, then moves away, then goes
       where it covers the least. -> {id: {x, y, box, cut: index in widths, away: moved from its node}} */
    gv.placeLabels = function (items, circles, limits) {
        const taken = boxes(circles);
        const out = {};
        items.slice().sort(function (a, b) { return b.priority - a.priority; }).forEach(function (it) {
            if (limits && (it.x < limits.x0 || it.x > limits.x1 || it.y < limits.y0 || it.y > limits.y1)) { return; }
            const widths = it.keep && it.widths ? it.widths : [it.w];
            let found = null;
            let least = Infinity;
            [near, it.keep ? further : null].forEach(function (spots, away) {
                widths.forEach(function (w, cut) {
                    (spots && least > 0 ? spots(it, w) : []).forEach(function (c) {
                        if (least === 0) { return; }
                        const box = boxAt(c[0], c[1], w, it.h, limits);
                        const area = covered(box, taken);
                        /* only a kept label may cover something, and then the shortest one */
                        if (area > 0 && (!it.keep || cut < widths.length - 1)) { return; }
                        if (area < least) { least = area; found = { x: (box.x0 + box.x1) / 2, y: (box.y0 + box.y1) / 2, box: box, cut: cut, away: !!away }; }
                    });
                });
            });
            if (!found) { return; }
            taken.push({ id: "label:" + it.id, text: true, x0: found.box.x0, y0: found.box.y0, x1: found.box.x1, y1: found.box.y1 });
            out[it.id] = found;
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
