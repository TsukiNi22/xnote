/* xnote POC - graph renderer (SVG, no library), reusable by any mode. Geometry: 00-graph-lib.js, forces and categories:
   00c-graph-physics.js, controls and fullscreen: 05b-graph-controls.js. Camera and gestures of the /doc project graph.
   XN.graphview.create({
       nodes: [{id, label, layer: 0 | 1 | 2, kind (css class and category), shape: circle | square | diamond | hex, icon, image() -> svg 40x40, badge, title}],
       edges: [{from, to, label, weak}], layerNames: [..], camera (kept by the caller, changed in place), selected, width, height,
       hidden: {layer: true}, ariaLabel, onSelect(id), onOpen(id), positions: {id: {x, z}},
       layerGap: 360 (height between two layers), spread: 1 | {x, z} (scales the positions inside a layer),
       pins: {} (kept by the caller: a dragged node stays there; empty it to re-arrange), onMove(id, {x, z}),
       maxLabels (labels at the fitted view besides the focused node and its neighbours, by degree; more appear on zoom),
       edgeFade: true (light edges, except those of the focused node),
       physics: {} (kept by the caller: live force layout; {on, strength, distance, cluster, frozen, at}),
       categories: {} (kept by the caller: {on, open: {kind: true}}, one node per kind with its count), categoryNames: {kind: label},
       controls: {} (kept by the caller: {full, panel, names, isolate, query}; toolbar, options panel, axes and fullscreen),
       filters: [elements added to the options panel], onRearrange() })
   Nodes never overlap on screen; plane names and labels stay inside the canvas, clear of the nodes and of each other. The
   focused node (and with maxLabels its neighbours) always has a label: shortened or moved away (with a leader line) when needed.
   -> {el, select(id, centre), fit(), reset(), resetAngle(), focusNode(id), setMode("flat" | "layers"), rotate(dYaw, dTilt),
       zoom(factor, at), pan(dx, dy), setLayer(i, visible), moveNode(id, dx, dy), points(), focusSelected(), step(n),
       setPhysics(patch), rearrange(), setCategories(on), toggleCategory(kind), setShow({names, isolate, query}), search(query),
       setFullscreen(on), onDraw(fn), camera, physics, categories, show, model()}
   Pointer: drag turns the view (pans in flat mode, or with Shift / right button), a node is dragged on its plane, the wheel zooms
   towards the pointer (towards the node picked by the user, if any), two fingers pinch and pan, a click on the background unselects.
   Keys in the graph: arrows and W A S D (Z Q S D in French) move the view, Q / E (A / E) go down / up (zoom in flat mode), Shift
   faster, F centres on the selection, R resets the view, + / - zoom, 0 fits, Tab moves between nodes, Enter opens, Ctrl+arrows
   move a node, Backspace closes an opened category, Escape leaves fullscreen.
   XN.graphview.turntable(model, size) -> {el, turn(deg), toggle()}: a simulated 3D model preview (wireframe). */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const s = XN.s;
    const gv = XN.graphview = XN.graphview || {};
    const RADIUS = [19, 14, 11];
    const CHAR_W = 6.3;
    const DRAG_TURN = 0.344; // degrees per pixel, as the /doc graph (0.006 rad)
    const KEY_STEP = 27;
    const HOME = { yaw: 9, tilt: 52 };

    function shape(kind, r) {
        if (kind === "square") { return s("rect", { class: "gv-shape", x: -r * 0.92, y: -r * 0.92, width: r * 1.84, height: r * 1.84, rx: 4 }); }
        if (kind === "diamond") { return s("polygon", { class: "gv-shape", points: "0," + (-r * 1.2) + " " + (r * 1.2) + ",0 0," + (r * 1.2) + " " + (-r * 1.2) + ",0" }); }
        if (kind === "hex") {
            const pts = [];
            for (let i = 0; i < 6; i += 1) { pts.push((Math.cos(Math.PI / 3 * i) * r * 1.08).toFixed(1) + "," + (Math.sin(Math.PI / 3 * i) * r * 1.08).toFixed(1)); }
            return s("polygon", { class: "gv-shape", points: pts.join(" ") });
        }
        return s("circle", { class: "gv-shape", r: r });
    }
    function clipped(text, max) { return text.length > max ? text.slice(0, max - 1) + "…" : text; }
    /* where the name of a plane may go, as box centres: its left, right, top then bottom corner, else above or below them */
    function nameSpots(corners, w) {
        const byX = corners.slice().sort(function (a, b) { return a.x - b.x; });
        const byY = corners.slice().sort(function (a, b) { return a.y - b.y; });
        const left = byX[0];
        const right = byX[byX.length - 1];
        const sides = [[left.x + 8 + w / 2, left.y], [right.x - 8 - w / 2, right.y]];
        const out = [];
        sides.forEach(function (c) { out.push([c[0], c[1] - 10], [c[0], c[1] + 10]); });
        [byY[0], byY[byY.length - 1]].forEach(function (c) { out.push([c.x, c.y - 10], [c.x, c.y + 10]); });
        for (let k = 2; k <= 16; k += 1) {
            sides.forEach(function (c) { out.push([c[0], c[1] - k * 9], [c[0], c[1] + k * 9]); });
        }
        /* when the plane is packed: anywhere on it or just around, the nearest to its left corner first */
        const around = [];
        for (let y = byY[0].y - 40; y <= byY[byY.length - 1].y + 40; y += 10) {
            for (let x = left.x + w / 2 - 40; x <= right.x - w / 2 + 40; x += 14) { around.push([x, y]); }
        }
        around.sort(function (a, b) { return Math.hypot(a[0] - left.x - w / 2, a[1] - left.y) - Math.hypot(b[0] - left.x - w / 2, b[1] - left.y); });
        return out.concat(around);
    }

    function raf(fn) { if (window.requestAnimationFrame) { window.requestAnimationFrame(fn); return true; } return false; }
    /* the movement of a key, from its physical place (W A S D Q E) else from its character on the layout of the language */
    function moveKey(ev) {
        if (ev.key.indexOf("Arrow") === 0) { return ev.key; }
        if (/^Key[WASDQE]$/.test(ev.code || "")) { return ev.code.slice(3); }
        if (ev.code && ev.code !== "Unidentified") { return ""; }
        const french = XN.state.get("lang") === "fr";
        const map = french ? { z: "W", q: "A", s: "S", d: "D", a: "Q", e: "E" } : { w: "W", a: "A", s: "S", d: "D", q: "Q", e: "E" };
        return map[String(ev.key).toLowerCase()] || "";
    }

    gv.create = function (opts) {
        let W = opts.width || 1000;
        let H = opts.height || 640;
        let small = W < 600;
        const cam = opts.camera || {};
        if (cam.mode === undefined) { Object.assign(cam, { mode: "layers", yaw: HOME.yaw, tilt: HOME.tilt, zoom: 1, panX: 0, panY: 0, fitted: false }); }
        /* the angle R comes back to: the one the caller started with */
        if (!cam.home) { cam.home = { yaw: cam.yaw, tilt: cam.tilt }; }
        const hidden = opts.hidden || {};
        const pins = opts.pins || null;
        const physics = opts.physics || null;
        if (physics) {
            Object.keys(gv.PHYSICS).forEach(function (k) { if (physics[k] === undefined) { physics[k] = gv.PHYSICS[k]; } });
            physics.at = physics.at || {};
        }
        const categories = opts.categories || null;
        if (categories) { categories.open = categories.open || {}; }
        const show = opts.controls || {};
        if (show.names === undefined) { show.names = true; }
        const allIds = {};
        opts.nodes.forEach(function (n) { allIds[n.id] = n; });
        const allEdges = opts.edges.filter(function (e) { return allIds[e.from] && allIds[e.to]; });
        const laid = opts.positions || gv.layout(opts.nodes, allEdges, "xnote-graph");
        const gap = opts.layerGap === undefined ? gv.LAYER_GAP : opts.layerGap;
        const spread = typeof opts.spread === "number" ? { x: opts.spread, z: opts.spread } : Object.assign({ x: 1, z: 1 }, opts.spread);
        /* the places on the planes before `spread`; kept by the caller with `physics`, so a redraw does not start over */
        const at = physics ? physics.at : {};
        const pos = {};
        const limits = { x0: -W / 2 + 3, y0: -H / 2 + 3, x1: W / 2 - 3, y1: H / 2 - 3 };
        let selected = "";
        let hover = "";
        let lock = "";
        let picked = false; // the selection was made by the user: the wheel zooms towards it
        let dragged = "";
        let moved = false;
        let alpha = 0;
        let running = false;
        let matches = null;
        const points = {};
        const hooks = [];
        let nodes = [];
        let edges = [];
        let byId = {};
        let near = {};
        let nodeEls = {};
        let edgeEls = [];
        let corners = [];

        const svg = s("svg", { class: "gv-svg" + (opts.edgeFade ? " gv-faded" : ""), viewBox: (-W / 2) + " " + (-H / 2) + " " + W + " " + H, role: "group", "aria-label": opts.ariaLabel || "", tabindex: "0" });
        const planeLayer = s("g", { class: "gv-planes", "aria-hidden": "true" });
        const edgeLayer = s("g", { "aria-hidden": "true" });
        /* one group per layer, deepest first: the order never changes, so the focused node keeps the focus */
        const nodeLayers = [s("g"), s("g"), s("g")];
        /* the plane names are above the planes, links and nodes: nothing paints over them */
        const nameLayer = s("g", { class: "gv-names", "aria-hidden": "true" });
        const labelLayer = s("g", { class: "gv-labels", "aria-hidden": "true" });
        [planeLayer, edgeLayer, nodeLayers[2], nodeLayers[1], nodeLayers[0], nameLayer, labelLayer].forEach(function (g) { svg.appendChild(g); });
        const planes = [2, 1, 0].map(function (layer) {
            const poly = s("polygon", { class: "gv-plane" });
            const text = s("text", { class: "gv-plane-name" }, (opts.layerNames || [])[layer] || "");
            planeLayer.appendChild(poly);
            nameLayer.appendChild(text);
            return { layer: layer, poly: poly, text: text };
        });

        /* ---------- the model shown: every node, or one per category ---------- */
        function grouped() { return !!categories && !!categories.on; }
        function radius(n) { return (RADIUS[n.layer] || RADIUS[2]) * (n.category ? 1.35 : 1); }
        function place(id) {
            const p = at[id];
            pos[id] = { x: p.x * spread.x, z: p.z * spread.z };
        }
        function seed(n) {
            const from = n.members ? n.members : [n.id];
            const sum = from.reduce(function (a, id) { const p = (at[id] || laid[id]); return { x: a.x + p.x / from.length, z: a.z + p.z / from.length }; }, { x: 0, z: 0 });
            return { x: sum.x, z: sum.z };
        }
        function nodeElement(n) {
            const r = radius(n);
            const g = s("g", { class: "gv-node gv-k-" + (n.kind || "other") + (n.category ? " gv-cat" : ""), tabindex: "0", role: "button", "aria-label": n.title || n.label, "data-id": n.id });
            g.appendChild(shape(n.image ? "circle" : n.shape, r));
            if (n.image) {
                const img = n.image();
                img.setAttribute("x", String(-r)); img.setAttribute("y", String(-r)); img.setAttribute("width", String(2 * r)); img.setAttribute("height", String(2 * r));
                img.setAttribute("class", "gv-img");
                g.appendChild(img);
                g.appendChild(s("circle", { class: "gv-ring", r: r }));
            } else if (n.icon && XN.icon(n.icon)) {
                const icon = XN.icon(n.icon);
                const side = r * 1.1;
                icon.setAttribute("x", String(-side / 2)); icon.setAttribute("y", String(-side / 2)); icon.setAttribute("width", String(side)); icon.setAttribute("height", String(side));
                icon.setAttribute("class", "gv-icon");
                g.appendChild(icon);
            }
            if (n.badge) {
                g.appendChild(s("rect", { class: "gv-badge", x: r * 0.35, y: -r - 4, width: 20, height: 12, rx: 3 }));
                g.appendChild(s("text", { class: "gv-badge-text", x: r * 0.35 + 10, y: -r + 5, "text-anchor": "middle" }, n.badge));
            }
            g.addEventListener("click", function () { if (!moved) { activate(n.id); } });
            g.addEventListener("dblclick", function () { if (!n.category && opts.onOpen) { opts.onOpen(n.id); } });
            g.addEventListener("focus", function () { if (selected !== n.id) { picked = true; select(n.id); } });
            g.addEventListener("mouseenter", function () { hover = n.id; draw(); });
            g.addEventListener("mouseleave", function () { hover = ""; draw(); });
            return g;
        }
        function setModel() {
            const m = grouped() ? gv.categorize(opts.nodes, allEdges, categories.open, opts.categoryNames) : { nodes: opts.nodes, edges: allEdges };
            nodes = m.nodes;
            edges = m.edges;
            byId = {};
            near = {};
            nodes.forEach(function (n) { byId[n.id] = n; near[n.id] = {}; });
            edges.forEach(function (e) { near[e.from][e.to] = true; near[e.to][e.from] = true; });
            nodes.forEach(function (n) {
                if (pins && pins[n.id]) { at[n.id] = { x: pins[n.id].x, z: pins[n.id].z }; }
                else if (!physics || !at[n.id]) { at[n.id] = seed(n); }
                place(n.id);
            });
            XN.clear(edgeLayer);
            nodeLayers.forEach(function (g) { XN.clear(g); });
            edgeEls = edges.map(function (e) {
                const line = s("line", { class: "gv-edge" + (e.weak ? " weak" : "") });
                edgeLayer.appendChild(line);
                return { e: e, line: line };
            });
            nodeEls = {};
            nodes.slice().sort(function (a, b) { return a.layer - b.layer || a.label.localeCompare(b.label); }).forEach(function (n) {
                nodeEls[n.id] = nodeElement(n);
                nodeLayers[n.layer].appendChild(nodeEls[n.id]);
            });
            if (!byId[selected]) { selected = ""; picked = false; }
            if (!byId[lock]) { lock = ""; }
            matches = null;
            corners = planeCorners();
        }

        function visible(n) {
            if (hidden[n.layer]) { return false; }
            return !show.isolate || !selected || n.id === selected || !!near[selected][n.id];
        }
        function planeCorners() {
            const b = gv.bounds(nodes.map(function (n) { return { x: pos[n.id].x, y: pos[n.id].z }; }));
            const m = 30;
            return [{ x: b.x0 - m, z: b.y0 - m }, { x: b.x1 + m, z: b.y0 - m }, { x: b.x1 + m, z: b.y1 + m }, { x: b.x0 - m, z: b.y1 + m }];
        }

        /* ---------- drawing ---------- */
        function draw() {
            const focus = byId[hover] ? hover : selected;
            Object.keys(points).forEach(function (k) { delete points[k]; });
            const circles = [];
            nodes.forEach(function (n) {
                if (!visible(n)) { nodeEls[n.id].setAttribute("display", "none"); return; }
                const p = gv.project(pos[n.id], n.layer, cam, gap);
                const k = XN.util.clamp(Math.pow(p.scale, 0.35), small ? 0.6 : 0.8, 1.5);
                points[n.id] = p;
                circles.push({ id: n.id, x: p.x, y: p.y, k: k, r: radius(n) * k * (n.badge ? 1.15 : 1), fixed: n.id === dragged || !!(pins && pins[n.id]) });
            });
            /* what the projection puts on top of each other is pushed apart on screen */
            gv.separate(circles, 3, limits);
            circles.forEach(function (c) {
                const g = nodeEls[c.id];
                points[c.id].x = c.x;
                points[c.id].y = c.y;
                g.removeAttribute("display");
                g.setAttribute("transform", "translate(" + c.x.toFixed(1) + " " + c.y.toFixed(1) + ") scale(" + c.k.toFixed(3) + ")");
                g.classList.toggle("sel", c.id === selected);
                g.classList.toggle("dim", (!!focus && c.id !== focus && !near[focus][c.id]) || (!!matches && !matches[c.id]));
                g.classList.toggle("found", !!matches && !!matches[c.id]);
            });
            edgeEls.forEach(function (x) {
                const a = points[x.e.from];
                const b = points[x.e.to];
                if (!a || !b) { x.line.setAttribute("display", "none"); return; }
                x.line.removeAttribute("display");
                x.line.setAttribute("x1", a.x.toFixed(1)); x.line.setAttribute("y1", a.y.toFixed(1));
                x.line.setAttribute("x2", b.x.toFixed(1)); x.line.setAttribute("y2", b.y.toFixed(1));
                const hot = !!focus && (x.e.from === focus || x.e.to === focus);
                x.line.classList.toggle("hot", hot);
                x.line.classList.toggle("dim", !!focus && !hot);
            });
            const names = [];
            /* a name stays off the nodes (their widest shape and a small gap) and, when it can, off the highlighted links */
            const around = circles.map(function (c) { return { id: c.id, x: c.x, y: c.y, r: c.r * 1.2 + 2 }; });
            const hot = edgeEls.filter(function (x) { return !!focus && (x.e.from === focus || x.e.to === focus) && points[x.e.from] && points[x.e.to]; })
                .map(function (x) { return { x1: points[x.e.from].x, y1: points[x.e.from].y, x2: points[x.e.to].x, y2: points[x.e.to].y }; });
            planes.forEach(function (pl) {
                const on = cam.mode === "layers" && !hidden[pl.layer] && nodes.some(function (n) { return n.layer === pl.layer; });
                pl.poly.setAttribute("display", on ? "inline" : "none");
                pl.text.setAttribute("display", on ? "inline" : "none");
                if (!on) { return; }
                const q = corners.map(function (c) { return gv.project(c, pl.layer, cam, gap); });
                pl.poly.setAttribute("points", q.map(function (p) { return p.x.toFixed(1) + "," + p.y.toFixed(1); }).join(" "));
                const width = String(pl.text.textContent || "").length * CHAR_W * 1.3;
                const box = gv.freeSpot(nameSpots(q, width), width, 14, around.concat(names), limits, hot);
                pl.text.setAttribute("x", box.x0.toFixed(1));
                pl.text.setAttribute("y", (box.y0 + 11).toFixed(1));
                names.push({ id: "plane:" + pl.layer, text: true, x0: box.x0, y0: box.y0, x1: box.x1, y1: box.y1 });
            });
            drawLabels(focus, circles, names);
            hooks.forEach(function (fn) { fn(); });
        }
        function drawLabels(focus, circles, names) {
            /* the stylesheet draws bigger labels on a phone */
            const phone = window.innerWidth <= 600;
            const charW = phone ? CHAR_W * 14 / 11.5 : CHAR_W;
            const lineH = phone ? 17 : 14;
            const wanted = show.names ? circles : circles.filter(function (c) { return c.id === focus; });
            const items = wanted.map(function (c) {
                const n = byId[c.id];
                const max = c.id === focus ? (phone ? 30 : 40) : 22;
                const text = clipped(n.label, max);
                const degree = Object.keys(near[c.id]).length;
                const close = c.id === focus || (!!focus && near[focus][c.id]) || (!!matches && !!matches[c.id]);
                /* a dense graph ranks by degree, else the upper layers come first */
                const rank = c.id === focus ? 10000 : close ? 5000 + degree : n.category ? 3000 + n.count : opts.maxLabels ? degree * 3 + 2 - n.layer : (2 - n.layer) * 50 + degree;
                /* the guaranteed labels, with the shorter texts they may fall back to */
                const keep = !!n.category || c.id === focus || (!!opts.maxLabels && !!close);
                const texts = keep ? [max, 15, 11, 8].map(function (m) { return clipped(n.label, Math.min(m, max)); }) : [text];
                const widths = texts.map(function (v) { return v.length * charW + 6; });
                return { id: c.id, text: text, texts: texts, widths: widths, keep: keep, x: c.x, y: c.y, r: c.r, w: widths[0], h: lineH, priority: rank, close: close, dim: !!focus && !close };
            });
            if (focus && points[focus] && show.names) {
                edges.forEach(function (e, i) {
                    if (!e.label || (e.from !== focus && e.to !== focus) || !points[e.from] || !points[e.to]) { return; }
                    const a = points[e.from];
                    const b = points[e.to];
                    items.push({ id: "edge:" + i, text: e.label, x: (a.x + b.x) / 2, y: (a.y + b.y) / 2, r: 0, w: e.label.length * charW, h: lineH - 2, priority: 300, edge: true });
                });
            }
            /* a dimmed node gets a label only where there is room left */
            items.forEach(function (it) { if (it.dim) { it.priority -= 2000; } });
            const placed = gv.placeLabels(items, circles.concat(names), limits);
            if (opts.maxLabels) {
                const ratio = cam.zoom / (cam.fitZoom || cam.zoom);
                /* counted on what found room: the best nodes of a packed cluster often have none */
                items.filter(function (it) { return !it.close && !it.edge && placed[it.id]; }).sort(function (a, b) { return b.priority - a.priority; })
                    .slice(Math.round(opts.maxLabels * ratio * ratio)).forEach(function (it) { delete placed[it.id]; });
            }
            XN.clear(labelLayer);
            /* a label moved away is tied to the border of its node, under every text */
            items.forEach(function (it) {
                const spot = placed[it.id];
                if (!spot || !spot.away) { return; }
                const x = Math.max(spot.box.x0, Math.min(spot.box.x1, it.x));
                const y = Math.max(spot.box.y0, Math.min(spot.box.y1, it.y));
                const from = Math.min(1, it.r / (Math.hypot(x - it.x, y - it.y) || 1));
                labelLayer.appendChild(s("line", { class: "gv-leader", x1: (it.x + (x - it.x) * from).toFixed(1), y1: (it.y + (y - it.y) * from).toFixed(1), x2: x.toFixed(1), y2: y.toFixed(1) }));
            });
            items.forEach(function (it) {
                const spot = placed[it.id];
                if (!spot) { return; }
                labelLayer.appendChild(s("text", { class: "gv-label" + (it.edge ? " edge" : "") + (it.dim ? " dim" : "") + (it.id === focus ? " focus" : ""), x: spot.x.toFixed(1), y: (spot.y + 4).toFixed(1), "text-anchor": "middle" }, it.texts ? it.texts[spot.cut] : it.text));
            });
        }

        /* ---------- the live force layout ---------- */
        function alive() { return !!physics && physics.on && !physics.frozen; }
        function tick() {
            const shown = nodes.filter(function (n) { return !hidden[n.layer]; });
            const fixed = Object.assign({}, pins);
            if (dragged) { fixed[dragged] = true; }
            const sim = { nodes: shown.map(function (n) { return { id: n.id, kind: n.kind, r: radius(n) }; }), edges: edges.filter(function (e) { return !hidden[byId[e.from].layer] && !hidden[byId[e.to].layer]; }),
                at: at, fixed: fixed, alpha: alpha, strength: physics.strength, distance: physics.distance, cluster: physics.cluster };
            const ran = gv.tick(sim);
            alpha = sim.alpha;
            return ran;
        }
        function redrawPlaces() {
            nodes.forEach(function (n) { place(n.id); });
            corners = planeCorners();
            draw();
            if (lock && points[lock] && !dragged) { cam.panX -= points[lock].x; cam.panY -= points[lock].y; draw(); }
        }
        function step(count) {
            let ran = false;
            for (let i = 0; i < (count || 1) && alive(); i += 1) { ran = tick() || ran; }
            if (ran) { redrawPlaces(); }
            return ran;
        }
        function run() {
            if (running || !alive()) { return; }
            running = raf(function frame() {
                if (svg.isConnected === false || !step(1)) { running = false; return; }
                if (!raf(frame)) { running = false; }
            });
        }
        function heat(value) { alpha = Math.max(alpha, value); run(); }
        /* run the forces to rest at once, so that a fit frames where the nodes end up */
        function settle(from) {
            alpha = from;
            let ran = alive();
            for (let i = 0; i < 600 && ran; i += 1) { ran = tick(); }
            nodes.forEach(function (n) { place(n.id); });
            corners = planeCorners();
        }

        /* ---------- selection and camera ---------- */
        function select(id, centre) {
            if (id && !byId[id]) { return; }
            selected = id;
            if (!id) { picked = false; lock = ""; }
            if (centre && points[id]) { cam.panX -= points[id].x; cam.panY -= points[id].y; }
            draw();
            if (opts.onSelect && !(byId[id] && byId[id].category)) { opts.onSelect(id); }
        }
        /* a click on a node: a category opens, a node is selected */
        function activate(id) {
            if (byId[id] && byId[id].category) { toggleCategory(byId[id].category); return; }
            picked = true;
            select(id);
        }
        function framed() {
            const shown = nodes.filter(visible);
            let items = shown.map(function (n) { return { p: pos[n.id], layer: n.layer }; });
            /* with the planes, their corners are framed too; a narrow canvas keeps that room for the nodes */
            if (cam.mode === "layers" && !small) {
                [0, 1, 2].forEach(function (layer) {
                    if (shown.some(function (n) { return n.layer === layer; })) { items = items.concat(corners.map(function (c) { return { p: c, layer: layer }; })); }
                });
            }
            /* category nodes are big and carry their count under them */
            const margin = cam.mode === "layers" ? 30 : Math.min(70, W / 10);
            return gv.fit(items, cam, W, H, grouped() ? Math.max(60, margin) : margin, gap);
        }
        function fit() {
            lock = "";
            const to = framed();
            Object.assign(cam, { zoom: to.zoom, panX: to.panX, panY: to.panY, fitted: true, fitZoom: to.zoom });
            draw();
        }
        /* eased move of the camera to the fields of `to`, about a third of a second */
        let anim = 0;
        function animate(to) {
            const id = anim += 1;
            const from = {};
            Object.keys(to).forEach(function (k) { from[k] = cam[k]; });
            const still = window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches;
            let frames = 0;
            function frame() {
                if (id !== anim) { return; }
                frames += 1;
                const k = still || !window.requestAnimationFrame ? 1 : Math.min(1, frames / 20);
                const e = 1 - Math.pow(1 - k, 3);
                Object.keys(to).forEach(function (f) { cam[f] = from[f] + (to[f] - from[f]) * e; });
                draw();
                if (k < 1 && svg.isConnected !== false) { raf(frame); }
            }
            frame();
        }
        function reset() {
            lock = "";
            const was = Object.assign({}, cam);
            Object.assign(cam, cam.home);
            const to = framed();
            Object.assign(cam, was);
            cam.fitZoom = to.zoom;
            animate({ yaw: cam.home.yaw, tilt: cam.home.tilt, zoom: to.zoom, panX: to.panX, panY: to.panY });
        }
        function resetAngle() {
            const copy = Object.assign({}, cam);
            const turn = ((cam.home.yaw - cam.yaw) % 360 + 540) % 360 - 180;
            gv.orbit(copy, turn, cam.home.tilt - cam.tilt);
            animate({ yaw: cam.yaw + turn, tilt: cam.home.tilt, panX: copy.panX, panY: copy.panY });
        }
        function focusNode(id) {
            const target = id || selected;
            if (!points[target]) { return; }
            lock = target;
            const next = Math.max(cam.zoom, (cam.fitZoom || cam.zoom) * 1.8);
            const real = next / cam.zoom;
            animate({ zoom: next, panX: (cam.panX - points[target].x) * real, panY: (cam.panY - points[target].y) * real });
        }
        function zoom(factor, point) {
            const next = XN.util.clamp(cam.zoom * factor, 0.08, 8);
            const real = next / cam.zoom;
            const c = (lock && points[lock]) || (picked && points[selected]) || point || { x: 0, y: 0 };
            cam.panX = c.x - (c.x - cam.panX) * real;
            cam.panY = c.y - (c.y - cam.panY) * real;
            cam.zoom = next;
            draw();
        }
        function rotate(dyaw, dtilt) {
            if (cam.mode === "flat") { return; }
            gv.orbit(cam, dyaw, dtilt);
            draw();
        }
        function pan(dx, dy) { lock = ""; cam.panX += dx; cam.panY += dy; draw(); }
        /* one step of the movement keys: the view moves, so the scene goes the other way */
        function travelKeys(key, fast, amount) {
            const sp = amount * (fast ? 3 : 1);
            const flat = cam.mode === "flat";
            if (key === "ArrowLeft" || key === "A") { pan(sp, 0); }
            else if (key === "ArrowRight" || key === "D") { pan(-sp, 0); }
            else if (key === "ArrowUp" || (key === "W" && flat) || (key === "E" && !flat)) { pan(0, sp); }
            else if (key === "ArrowDown" || (key === "S" && flat) || (key === "Q" && !flat)) { pan(0, -sp); }
            else { zoom(Math.exp((key === "W" || key === "E" ? sp : -sp) * 0.004)); }
        }
        /* a node moved by (dx, dy) canvas units on its plane; placed() once the move is over */
        function moveNode(id, dx, dy) {
            if (!points[id] || (!pins && !physics)) { return; }
            const by = gv.unproject(dx, dy, cam, points[id].scale);
            const target = { x: at[id].x + by.x / (spread.x || 1), z: at[id].z + by.z / (spread.z || 1) };
            at[id] = target;
            if (pins) { pins[id] = { x: target.x, z: target.z }; }
            place(id);
            if (physics) { heat(0.25); }
            draw();
        }
        function placed(id) {
            if (!byId[id]) { return; }
            corners = planeCorners();
            draw();
            if (opts.onMove && pins && pins[id]) { opts.onMove(id, pins[id]); }
        }
        function toggleCategory(kind) {
            if (!categories) { return; }
            const had = svg.contains(document.activeElement);
            categories.on = true;
            categories.open[kind] = !categories.open[kind];
            setModel();
            if (physics) { settle(0.3); }
            fit();
            const first = categories.open[kind] ? nodes.filter(function (n) { return n.kind === kind; })[0] : byId["cat:" + kind];
            if (had && first) { nodeEls[first.id].focus(); }
        }
        function setSearch(query) {
            show.query = query || "";
            const found = show.query ? XN.search.filter(nodes, show.query, { fields: ["label"] }) : [];
            matches = null;
            if (show.query) { matches = {}; found.forEach(function (n) { matches[n.id] = true; }); }
            draw();
            return found.map(function (n) { return n.id; });
        }

        /* ---------- keys and pointer ---------- */
        function nodeOf(target) {
            for (let el = target; el && el !== svg; el = el.parentNode) {
                const id = el.getAttribute ? el.getAttribute("data-id") : "";
                if (id) { return id; }
            }
            return "";
        }
        const held = {};
        let fast = false;
        let moving = false;
        function glide() {
            const keys = Object.keys(held);
            if (!keys.length || svg.isConnected === false) { moving = false; return; }
            keys.forEach(function (k) { travelKeys(k, fast, KEY_STEP / 3); });
            raf(glide);
        }
        svg.addEventListener("keydown", function (ev) {
            const id = nodeOf(ev.target);
            const key = moveKey(ev);
            const arrow = ev.key.indexOf("Arrow") === 0;
            fast = !!ev.shiftKey;
            if (ev.ctrlKey && !ev.metaKey && !ev.altKey && arrow && (pins || physics) && id) {
                moveNode(id, ev.key === "ArrowLeft" ? -20 : ev.key === "ArrowRight" ? 20 : 0, ev.key === "ArrowUp" ? -20 : ev.key === "ArrowDown" ? 20 : 0);
                placed(id);
            } else if (ev.ctrlKey || ev.metaKey || ev.altKey) { return; }
            else if (key) {
                /* one step at once, then a smooth move while the key is held */
                if (!held[key]) {
                    travelKeys(key, fast, KEY_STEP);
                    held[key] = true;
                    if (!moving && !ev.repeat) { moving = !!window.requestAnimationFrame; if (moving) { raf(glide); } }
                }
            }
            else if (ev.key === "Enter" || ev.key === " ") {
                if (!id) { return; }
                if (byId[id].category) { toggleCategory(byId[id].category); } else if (opts.onOpen) { opts.onOpen(id); }
            }
            else if (ev.key === "Backspace" && id && grouped() && categories.open[byId[id].kind]) { toggleCategory(byId[id].kind); }
            else if (ev.key === "+" || ev.key === "=") { zoom(1.2); }
            else if (ev.key === "-") { zoom(1 / 1.2); }
            else if (ev.key === "0") { fit(); }
            else if (ev.key === "r" || ev.key === "R") { reset(); }
            else if (ev.key === "f" || ev.key === "F") { focusNode(id || selected); }
            else { return; }
            ev.preventDefault();
        });
        function release() { Object.keys(held).forEach(function (k) { delete held[k]; }); }
        svg.addEventListener("keyup", function (ev) { delete held[moveKey(ev)]; fast = !!ev.shiftKey; });
        svg.addEventListener("focusout", release);

        const pointers = {};
        let pinch = null;
        let travel = 0;
        let press = null;
        function point(ev) {
            const box = svg.getBoundingClientRect();
            const k = Math.min((box.width || W) / W, (box.height || H) / H) || 1;
            return { x: (ev.clientX - box.left - box.width / 2) / k, y: (ev.clientY - box.top - box.height / 2) / k, k: k };
        }
        svg.addEventListener("pointerdown", function (ev) {
            pointers[ev.pointerId] = { x: ev.clientX, y: ev.clientY };
            pinch = null;
            travel = 0;
            moved = false;
            const node = nodeOf(ev.target);
            press = { node: node, pan: !!ev.shiftKey || ev.button === 2 || ev.button === 1 };
            dragged = node && !press.pan && !ev.button && (pins || physics) && Object.keys(pointers).length === 1 ? node : "";
        });
        svg.addEventListener("pointermove", function (ev) {
            const p = pointers[ev.pointerId];
            if (!p) { return; }
            const dx = ev.clientX - p.x;
            const dy = ev.clientY - p.y;
            travel += Math.abs(dx) + Math.abs(dy);
            if (travel < 4) { return; }
            /* captured only once it really moves, so a click still reaches the node */
            if (!moved && svg.setPointerCapture) { svg.setPointerCapture(ev.pointerId); }
            moved = true;
            p.x = ev.clientX;
            p.y = ev.clientY;
            const ids = Object.keys(pointers);
            if (ids.length >= 2) {
                const a = pointers[ids[0]];
                const b = pointers[ids[1]];
                const now = { d: Math.max(1, Math.hypot(a.x - b.x, a.y - b.y)), x: (a.x + b.x) / 2, y: (a.y + b.y) / 2 };
                if (pinch) {
                    zoom(now.d / pinch.d, point({ clientX: now.x, clientY: now.y }));
                    const k = point(ev).k;
                    pan((now.x - pinch.x) / k, (now.y - pinch.y) / k);
                }
                pinch = now;
                dragged = "";
                return;
            }
            const k = point(ev).k;
            if (dragged) { moveNode(dragged, dx / k, dy / k); return; }
            if (cam.mode === "flat" || (press && press.pan) || ev.shiftKey) { pan(dx / k, dy / k); }
            else { lock = ""; rotate(dx * DRAG_TURN, -dy * DRAG_TURN); }
        });
        function up(ev) {
            const down = pointers[ev.pointerId];
            delete pointers[ev.pointerId];
            pinch = null;
            if (down && dragged && moved) { const id = dragged; dragged = ""; placed(id); }
            else if (down && ev.type === "pointerup" && !moved && press && !press.node && !press.pan && selected) { select(""); }
            dragged = "";
        }
        svg.addEventListener("pointerup", up);
        svg.addEventListener("pointercancel", up);
        svg.addEventListener("pointerleave", up);
        svg.addEventListener("contextmenu", function (ev) { ev.preventDefault(); });
        svg.addEventListener("wheel", function (ev) {
            ev.preventDefault();
            /* a touchpad sends many small steps: damped, and both are capped */
            const pad = !ev.deltaMode && Math.abs(ev.deltaY) < 50;
            const dy = Math.max(-120, Math.min(120, ev.deltaY)) * (pad ? 0.35 : 1);
            zoom(Math.exp(-dy * 0.0015), point(ev));
        }, { passive: false });

        /* ---------- start ---------- */
        const fresh = !!physics && !Object.keys(physics.at).length;
        setModel();
        selected = byId[opts.selected] ? opts.selected : "";
        if (fresh) { settle(1); } else if (physics && !cam.fitted) { settle(0.5); } else if (physics) { alpha = 0.02; }
        corners = planeCorners();
        if (cam.fitted) { draw(); } else { fit(); }
        run();

        const api = {
            el: null,
            svg: svg,
            camera: cam,
            physics: physics,
            categories: categories,
            show: show,
            model: function () { return { nodes: nodes, edges: edges }; },
            onDraw: function (fn) { hooks.push(fn); fn(); },
            select: select,
            fit: fit,
            reset: reset,
            resetAngle: resetAngle,
            focusNode: focusNode,
            zoom: zoom,
            pan: pan,
            rotate: rotate,
            step: step,
            setMode: function (mode) { cam.mode = mode; fit(); },
            setLayer: function (layer, on) { hidden[layer] = !on; if (physics) { heat(0.3); } draw(); },
            points: function () { return points; },
            focusSelected: function () { if (nodeEls[selected]) { nodeEls[selected].focus(); } },
            moveNode: function (id, dx, dy) { moveNode(id, dx, dy); placed(id); },
            setPhysics: function (patch) {
                if (!physics) { return; }
                Object.assign(physics, patch);
                /* off: back to the still layout (the pinned nodes stay) */
                if (patch.on === false) { nodes.forEach(function (n) { if (!(pins && pins[n.id])) { at[n.id] = n.members ? seed(n) : { x: laid[n.id].x, z: laid[n.id].z }; } }); redrawPlaces(); }
                else { if (patch.frozen !== true) { heat(0.6); } draw(); }
            },
            rearrange: function () {
                if (pins) { Object.keys(pins).forEach(function (k) { delete pins[k]; }); }
                Object.keys(at).forEach(function (k) { delete at[k]; });
                setModel();
                if (physics) { settle(1); }
                fit();
                run();
                if (opts.onRearrange) { opts.onRearrange(); }
            },
            setCategories: function (on) {
                if (!categories) { return; }
                categories.on = on;
                setModel();
                if (physics) { settle(0.5); }
                fit();
            },
            toggleCategory: toggleCategory,
            setShow: function (patch) {
                Object.assign(show, patch);
                if (patch.query !== undefined) { setSearch(patch.query); } else { draw(); }
            },
            search: setSearch,
            setFullscreen: function () {},
            /* a new canvas size: the camera keeps what it shows */
            resize: function (width, height) {
                if (width === W && height === H) { return; }
                const k = Math.min(width / W, height / H);
                W = width;
                H = height;
                small = W < 600;
                Object.assign(limits, { x0: -W / 2 + 3, y0: -H / 2 + 3, x1: W / 2 - 3, y1: H / 2 - 3 });
                svg.setAttribute("viewBox", (-W / 2) + " " + (-H / 2) + " " + W + " " + H);
                cam.zoom *= k; cam.panX *= k; cam.panY *= k;
                if (cam.fitZoom) { cam.fitZoom *= k; }
                draw();
            },
        };
        if (show.query) { setSearch(show.query); }
        api.el = h("div.gv", svg);
        /* the camera of a view redrawn in fullscreen or beside the options drawer already fits its size */
        if ((show.full || show.panel) && show.size) { W = show.size.width; H = show.size.height; small = W < 600; Object.assign(limits, { x0: -W / 2 + 3, y0: -H / 2 + 3, x1: W / 2 - 3, y1: H / 2 - 3 }); svg.setAttribute("viewBox", (-W / 2) + " " + (-H / 2) + " " + W + " " + H); draw(); }
        if (opts.controls) { gv.controls(api, opts); }
        return api;
    };

    /* ---------- simulated 3D models: a few wireframes on a turntable ---------- */
    function box(x, y, z, w, hh, d) {
        const v = [];
        [-1, 1].forEach(function (i) { [-1, 1].forEach(function (j) { [-1, 1].forEach(function (k) { v.push([x + i * w / 2, y + j * hh / 2, z + k * d / 2]); }); }); });
        return { v: v, e: [[0, 1], [2, 3], [4, 5], [6, 7], [0, 2], [1, 3], [4, 6], [5, 7], [0, 4], [1, 5], [2, 6], [3, 7]] };
    }
    function merge(parts) {
        const out = { v: [], e: [] };
        parts.forEach(function (p) {
            const base = out.v.length;
            p.v.forEach(function (v) { out.v.push(v); });
            p.e.forEach(function (e) { out.e.push([e[0] + base, e[1] + base]); });
        });
        return out;
    }
    gv.MODELS = {
        warehouse: merge([box(0, 10, 0, 90, 34, 56), { v: [[-45, -7, 0], [45, -7, 0], [-45, 7, -28], [45, 7, -28], [-45, 7, 28], [45, 7, 28]], e: [[0, 1], [0, 2], [0, 4], [1, 3], [1, 5]] }, box(0, 18, 28, 20, 18, 1)]),
        crane: merge([box(-22, 8, 0, 8, 64, 8), box(8, -24, 0, 76, 6, 6), box(-30, 40, 0, 40, 6, 26), box(38, 0, 0, 2, 42, 2), box(38, 26, 0, 14, 10, 10)]),
        handset: merge([box(0, 0, 0, 36, 72, 6), box(0, -3, 3.5, 30, 56, 0.5), box(0, 31, 3.5, 8, 2, 0.5)]),
    };
    gv.turntable = function (name, size) {
        const model = gv.MODELS[name] || gv.MODELS.warehouse;
        const side = size || 220;
        const lines = model.e.map(function () { return s("line", { class: "gv-wire" }); });
        const el = s("svg", { class: "gv-model", viewBox: "-70 -60 140 120", width: side, height: Math.round(side * 6 / 7), tabindex: "0", role: "img", "aria-label": XN.t("gv.model_aria") }, lines);
        let angle = 35;
        let timer = 0;
        function draw() {
            const a = angle * Math.PI / 180;
            const pts = model.v.map(function (v) {
                const x = v[0] * Math.cos(a) - v[2] * Math.sin(a);
                const z = v[0] * Math.sin(a) + v[2] * Math.cos(a);
                const k = 260 / (260 - z * 0.9);
                return [x * k, (v[1] + z * 0.28) * k];
            });
            model.e.forEach(function (e, i) {
                lines[i].setAttribute("x1", pts[e[0]][0].toFixed(1)); lines[i].setAttribute("y1", pts[e[0]][1].toFixed(1));
                lines[i].setAttribute("x2", pts[e[1]][0].toFixed(1)); lines[i].setAttribute("y2", pts[e[1]][1].toFixed(1));
            });
        }
        function turn(delta) { angle = (angle + delta) % 360; draw(); }
        function stop() { if (timer) { clearInterval(timer); timer = 0; } }
        function toggle() {
            if (timer) { stop(); return false; }
            timer = setInterval(function () { if (el.isConnected === false) { stop(); return; } turn(2); }, 60);
            return true;
        }
        el.addEventListener("keydown", function (ev) {
            if (ev.key === "ArrowLeft") { stop(); turn(-12); } else if (ev.key === "ArrowRight") { stop(); turn(12); } else if (ev.key === " " || ev.key === "Enter") { toggle(); } else { return; }
            ev.preventDefault();
        });
        el.addEventListener("pointermove", function (ev) { if (ev.buttons === 1) { stop(); turn(ev.movementX || 0); } });
        draw();
        return { el: el, turn: turn, toggle: toggle, stop: stop, angle: function () { return angle; } };
    };
})();
