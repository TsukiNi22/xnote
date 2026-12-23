/* xnote POC - live force layout and "categories only" model of the graph renderer, pure (tests/profiler/graph.test.js). Reusable by any mode.
   XN.graphview.tick(sim) moves one step of {nodes: [{id, kind, r}], edges, at: {id: {x, z, vx, vz}}, fixed: {id: true}, alpha,
   strength, distance, cluster}: the nodes push each other away, the links pull, then friction. -> false when at rest.
   XN.graphview.categorize(nodes, edges, open, names) -> {nodes, edges}: one node per kind (id "cat:<kind>", with its count) and the
   links between them; the kinds of `open` keep their own nodes. */
(function () {
    "use strict";

    const XN = window.XN;
    const gv = XN.graphview = XN.graphview || {};
    const REPULSION = 700;
    const GAP = 24;
    const REST = 0.004;
    gv.PHYSICS = { on: true, strength: 1, distance: 120, cluster: false, frozen: false };

    function repel(list, sim) {
        const strength = REPULSION * sim.strength * sim.alpha;
        for (let i = 0; i < list.length; i += 1) {
            const a = list[i];
            for (let j = i + 1; j < list.length; j += 1) {
                const b = list[j];
                let dx = a.p.x - b.p.x;
                let dz = a.p.z - b.p.z;
                let d2 = dx * dx + dz * dz;
                if (d2 > 62500) { continue; }
                if (d2 < 0.01) { dx = Math.cos(i + j * 2.4); dz = Math.sin(i + j * 2.4); d2 = 1; }
                let f = strength / Math.max(25, d2);
                /* collision: the nodes don't overlap */
                const min = a.r + b.r + GAP;
                if (d2 < min * min) { f += 0.5 * (min - Math.sqrt(d2)) / Math.sqrt(d2); }
                a.p.vx += dx * f; a.p.vz += dz * f; b.p.vx -= dx * f; b.p.vz -= dz * f;
            }
        }
    }
    /* d3-like springs: the node with the fewest links moves the most */
    function pull(byId, sim) {
        const degree = {};
        sim.edges.forEach(function (e) { degree[e.from] = (degree[e.from] || 0) + 1; degree[e.to] = (degree[e.to] || 0) + 1; });
        sim.edges.forEach(function (e) {
            const a = byId[e.from];
            const b = byId[e.to];
            if (!a || !b) { return; }
            const dx = b.p.x - a.p.x;
            const dz = b.p.z - a.p.z;
            const d = Math.sqrt(dx * dx + dz * dz) || 1;
            const length = sim.distance * (e.weak ? 1.3 : 1);
            const k = (d - length) / d * sim.alpha * 0.7 / Math.max(1, Math.min(degree[e.from], degree[e.to]));
            const bias = degree[e.from] / (degree[e.from] + degree[e.to]);
            b.p.vx -= dx * k * bias; b.p.vz -= dz * k * bias;
            a.p.vx += dx * k * (1 - bias); a.p.vz += dz * k * (1 - bias);
        });
    }
    function gather(list, sim) {
        const groups = {};
        list.forEach(function (n) {
            const g = groups[n.kind] = groups[n.kind] || { x: 0, z: 0, n: 0 };
            g.x += n.p.x; g.z += n.p.z; g.n += 1;
        });
        list.forEach(function (n) {
            const g = groups[n.kind];
            n.p.vx += (g.x / g.n - n.p.x) * 0.06 * sim.alpha; n.p.vz += (g.z / g.n - n.p.z) * 0.06 * sim.alpha;
        });
    }
    gv.tick = function (sim) {
        if (!sim.nodes.length || sim.alpha < REST) { return false; }
        const byId = {};
        const list = sim.nodes.map(function (n) {
            const p = sim.at[n.id];
            p.vx = p.vx || 0; p.vz = p.vz || 0;
            byId[n.id] = { p: p, r: n.r || 14, kind: n.kind || "other", fixed: !!(sim.fixed && sim.fixed[n.id]) };
            return byId[n.id];
        });
        repel(list, sim);
        pull(byId, sim);
        if (sim.cluster) { gather(list, sim); }
        list.forEach(function (n) {
            const p = n.p;
            if (n.fixed) { p.vx = 0; p.vz = 0; return; }
            /* a light pull to the middle (stronger in depth: the canvas is wide), then friction */
            p.vx = (p.vx - p.x * 0.018 * sim.alpha) * 0.6; p.vz = (p.vz - p.z * 0.045 * sim.alpha) * 0.6;
            const speed = Math.hypot(p.vx, p.vz);
            if (speed > 40) { p.vx *= 40 / speed; p.vz *= 40 / speed; }
            p.x += p.vx; p.z += p.vz;
        });
        sim.alpha *= 0.985;
        return true;
    };

    gv.categorize = function (nodes, edges, open, names) {
        const kinds = {};
        const of = {};
        nodes.forEach(function (n) {
            const kind = n.kind || "other";
            (kinds[kind] = kinds[kind] || []).push(n);
        });
        const out = [];
        Object.keys(kinds).forEach(function (kind) {
            const members = kinds[kind];
            if (open && open[kind]) {
                members.forEach(function (n) { of[n.id] = n.id; out.push(n); });
                return;
            }
            const id = "cat:" + kind;
            const name = (names && names[kind]) || kind;
            const layer = Math.min.apply(null, members.map(function (n) { return n.layer; }));
            members.forEach(function (n) { of[n.id] = id; });
            out.push({ id: id, label: name + " (" + members.length + ")", title: name + " (" + members.length + ")", layer: layer, kind: kind,
                shape: members[0].shape, icon: members[0].icon, category: kind, count: members.length, members: members.map(function (n) { return n.id; }) });
        });
        const links = {};
        const list = [];
        edges.forEach(function (e) {
            const a = of[e.from];
            const b = of[e.to];
            if (!a || !b || a === b) { return; }
            if (a === e.from && b === e.to) { list.push(e); return; }
            const key = a < b ? a + "\n" + b : b + "\n" + a;
            if (!links[key]) { links[key] = { from: a, to: b, weak: true, count: 0 }; list.push(links[key]); }
            links[key].count += 1;
            links[key].weak = links[key].weak && !!e.weak;
        });
        Object.keys(links).forEach(function (key) { links[key].label = "× " + links[key].count; });
        return { nodes: out, edges: list };
    };
})();
