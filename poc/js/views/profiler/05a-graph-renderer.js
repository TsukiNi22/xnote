/* xnote POC - graph renderer (SVG, no library), reusable by any mode. Geometry: 00-graph-lib.js.
   XN.graphview.create({
       nodes: [{id, label, layer: 0 | 1 | 2, kind (css class), shape: circle | square | diamond | hex, icon, image() -> svg 40x40, badge, title}],
       edges: [{from, to, label, weak}], layerNames: [..], camera (kept by the caller, changed in place), selected, width, height,
       hidden: {layer: true}, ariaLabel, onSelect(id), onOpen(id) })
   -> {el, select(id, centre), fit(), setMode("flat" | "layers"), rotate(dYaw, dTilt), zoom(factor), setLayer(i, visible), points()}
   Pointer: drag turns the planes (pans in flat mode, or with Shift / right button), wheel and pinch zoom.
   Keys on a node: Tab and arrows move between nodes, Enter opens; Shift+arrows pan, + / - zoom, 0 fits, q / e turn, w / s tilt.
   XN.graphview.turntable(model, size) -> {el, turn(deg), toggle()}: a simulated 3D model preview (wireframe). */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const s = XN.s;
    const gv = XN.graphview = XN.graphview || {};
    const RADIUS = [19, 14, 11];
    const CHAR_W = 6.3;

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

    gv.create = function (opts) {
        const W = opts.width || 1000;
        const H = opts.height || 640;
        const cam = opts.camera || {};
        if (cam.mode === undefined) { Object.assign(cam, { mode: "layers", yaw: -18, tilt: 52, zoom: 1, panX: 0, panY: 0, fitted: false }); }
        const hidden = opts.hidden || {};
        const nodes = opts.nodes;
        const byId = {};
        nodes.forEach(function (n) { byId[n.id] = n; });
        const edges = opts.edges.filter(function (e) { return byId[e.from] && byId[e.to]; });
        const near = {};
        nodes.forEach(function (n) { near[n.id] = {}; });
        edges.forEach(function (e) { near[e.from][e.to] = true; near[e.to][e.from] = true; });
        const pos = opts.positions || gv.layout(nodes, edges, "xnote-graph");
        let selected = byId[opts.selected] ? opts.selected : "";
        let hover = "";
        const points = {};

        const svg = s("svg", { class: "gv-svg", viewBox: (-W / 2) + " " + (-H / 2) + " " + W + " " + H, role: "group", "aria-label": opts.ariaLabel || "" });
        const planeLayer = s("g", { class: "gv-planes", "aria-hidden": "true" });
        const edgeLayer = s("g", { "aria-hidden": "true" });
        /* one group per layer, deepest first: the order never changes, so the focused node keeps the focus */
        const nodeLayers = [s("g"), s("g"), s("g")];
        const labelLayer = s("g", { class: "gv-labels", "aria-hidden": "true" });
        [planeLayer, edgeLayer, nodeLayers[2], nodeLayers[1], nodeLayers[0], labelLayer].forEach(function (g) { svg.appendChild(g); });

        const planes = [2, 1, 0].map(function (layer) {
            const poly = s("polygon", { class: "gv-plane" });
            const text = s("text", { class: "gv-plane-name" }, (opts.layerNames || [])[layer] || "");
            planeLayer.appendChild(poly);
            planeLayer.appendChild(text);
            return { layer: layer, poly: poly, text: text };
        });
        const edgeEls = edges.map(function (e) {
            const line = s("line", { class: "gv-edge" + (e.weak ? " weak" : "") });
            edgeLayer.appendChild(line);
            return { e: e, line: line };
        });
        const order = nodes.slice().sort(function (a, b) { return a.layer - b.layer || a.label.localeCompare(b.label); });
        const nodeEls = {};
        order.forEach(function (n) {
            const r = RADIUS[n.layer] || RADIUS[2];
            const g = s("g", { class: "gv-node gv-k-" + (n.kind || "other"), tabindex: "0", role: "button", "aria-label": n.title || n.label, "data-id": n.id });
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
            nodeLayers[n.layer].appendChild(g);
            nodeEls[n.id] = g;
            g.addEventListener("click", function () { if (!moved) { select(n.id); } });
            g.addEventListener("dblclick", function () { if (opts.onOpen) { opts.onOpen(n.id); } });
            g.addEventListener("focus", function () { if (selected !== n.id) { select(n.id); } });
            g.addEventListener("mouseenter", function () { hover = n.id; draw(); });
            g.addEventListener("mouseleave", function () { hover = ""; draw(); });
        });

        function visible(n) { return !hidden[n.layer]; }
        function planeCorners() {
            const b = gv.bounds(nodes.map(function (n) { return { x: pos[n.id].x, y: pos[n.id].z }; }));
            const m = 30;
            return [{ x: b.x0 - m, z: b.y0 - m }, { x: b.x1 + m, z: b.y0 - m }, { x: b.x1 + m, z: b.y1 + m }, { x: b.x0 - m, z: b.y1 + m }];
        }
        const corners = planeCorners();

        function draw() {
            const focus = hover || selected;
            Object.keys(points).forEach(function (k) { delete points[k]; });
            const circles = [];
            order.forEach(function (n) {
                const g = nodeEls[n.id];
                if (!visible(n)) { g.setAttribute("display", "none"); return; }
                const p = gv.project(pos[n.id], n.layer, cam);
                const k = XN.util.clamp(Math.pow(p.scale, 0.35), 0.8, 1.5);
                points[n.id] = p;
                g.removeAttribute("display");
                g.setAttribute("transform", "translate(" + p.x.toFixed(1) + " " + p.y.toFixed(1) + ") scale(" + k.toFixed(3) + ")");
                g.classList.toggle("sel", n.id === selected);
                g.classList.toggle("dim", !!focus && n.id !== focus && !near[focus][n.id]);
                circles.push({ id: n.id, x: p.x, y: p.y, r: (RADIUS[n.layer] || RADIUS[2]) * k });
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
            planes.forEach(function (pl) {
                const show = cam.mode === "layers" && !hidden[pl.layer] && nodes.some(function (n) { return n.layer === pl.layer; });
                pl.poly.setAttribute("display", show ? "inline" : "none");
                pl.text.setAttribute("display", show ? "inline" : "none");
                if (!show) { return; }
                const q = corners.map(function (c) { return gv.project(c, pl.layer, cam); });
                pl.poly.setAttribute("points", q.map(function (p) { return p.x.toFixed(1) + "," + p.y.toFixed(1); }).join(" "));
                const left = q.slice().sort(function (a, b) { return a.x - b.x; })[0];
                pl.text.setAttribute("x", (left.x + 8).toFixed(1));
                pl.text.setAttribute("y", (left.y - 6).toFixed(1));
                const width = String(pl.text.textContent || "").length * CHAR_W * 1.3;
                names.push({ id: "plane:" + pl.layer, x0: left.x + 8, y0: left.y - 17, x1: left.x + 8 + width, y1: left.y - 3 });
            });
            drawLabels(focus, circles, names);
        }
        function drawLabels(focus, circles, names) {
            const items = circles.map(function (c) {
                const n = byId[c.id];
                const text = clipped(n.label, c.id === focus ? 40 : 22);
                const rank = c.id === focus ? 1000 : focus && near[focus][c.id] ? 500 : (2 - n.layer) * 50;
                return { id: c.id, text: text, x: c.x, y: c.y, r: c.r, w: text.length * CHAR_W + 6, h: 14, priority: rank + Object.keys(near[c.id]).length, dim: !!focus && c.id !== focus && !near[focus][c.id] };
            });
            if (focus && points[focus]) {
                edges.forEach(function (e, i) {
                    if (!e.label || (e.from !== focus && e.to !== focus) || !points[e.from] || !points[e.to]) { return; }
                    const a = points[e.from];
                    const b = points[e.to];
                    items.push({ id: "edge:" + i, text: e.label, x: (a.x + b.x) / 2, y: (a.y + b.y) / 2, r: 0, w: e.label.length * CHAR_W, h: 12, priority: 300, edge: true });
                });
            }
            /* a dimmed node gets a label only where there is room left */
            items.forEach(function (it) { if (it.dim) { it.priority -= 2000; } });
            const placed = gv.placeLabels(items, circles.concat(names));
            XN.clear(labelLayer);
            items.forEach(function (it) {
                const at = placed[it.id];
                if (!at) { return; }
                labelLayer.appendChild(s("text", { class: "gv-label" + (it.edge ? " edge" : "") + (it.dim ? " dim" : "") + (it.id === focus ? " focus" : ""), x: at.x.toFixed(1), y: (at.y + 4).toFixed(1), "text-anchor": "middle" }, it.text));
            });
        }

        function select(id, centre) {
            if (!byId[id]) { return; }
            selected = id;
            if (centre && points[id]) { cam.panX -= points[id].x; cam.panY -= points[id].y; }
            draw();
            if (opts.onSelect) { opts.onSelect(id); }
        }
        function fit() {
            const shown = nodes.filter(visible);
            let items = shown.map(function (n) { return { p: pos[n.id], layer: n.layer }; });
            /* with the planes, their corners are framed too */
            if (cam.mode === "layers") {
                [0, 1, 2].forEach(function (layer) {
                    if (shown.some(function (n) { return n.layer === layer; })) { items = items.concat(corners.map(function (c) { return { p: c, layer: layer }; })); }
                });
            }
            Object.assign(cam, gv.fit(items, cam, W, H, cam.mode === "layers" ? 20 : 70), { fitted: true });
            draw();
        }
        function zoom(factor, at) {
            const next = XN.util.clamp(cam.zoom * factor, 0.25, 4);
            const real = next / cam.zoom;
            const c = at || { x: 0, y: 0 };
            cam.panX = c.x - (c.x - cam.panX) * real;
            cam.panY = c.y - (c.y - cam.panY) * real;
            cam.zoom = next;
            draw();
        }
        function rotate(dyaw, dtilt) {
            cam.yaw = (cam.yaw + dyaw) % 360;
            cam.tilt = XN.util.clamp(cam.tilt + dtilt, 15, 75);
            draw();
        }
        function pan(dx, dy) { cam.panX += dx; cam.panY += dy; draw(); }

        svg.addEventListener("keydown", function (ev) {
            const id = ev.target.getAttribute ? ev.target.getAttribute("data-id") : "";
            const arrow = ev.key.indexOf("Arrow") === 0;
            if (ev.ctrlKey || ev.metaKey || ev.altKey) { return; }
            if (arrow && ev.shiftKey) { pan(ev.key === "ArrowLeft" ? 60 : ev.key === "ArrowRight" ? -60 : 0, ev.key === "ArrowUp" ? 60 : ev.key === "ArrowDown" ? -60 : 0); }
            else if (arrow) { const next = gv.toward(points, id, ev.key); if (next) { select(next); nodeEls[next].focus(); } }
            else if (ev.key === "Enter" || ev.key === " ") { if (!id) { return; } if (opts.onOpen) { opts.onOpen(id); } }
            else if (ev.key === "+" || ev.key === "=") { zoom(1.2); }
            else if (ev.key === "-") { zoom(1 / 1.2); }
            else if (ev.key === "0") { fit(); }
            else if (ev.key === "q" || ev.key === "e") { rotate(ev.key === "q" ? -10 : 10, 0); }
            else if (ev.key === "w" || ev.key === "s") { rotate(0, ev.key === "w" ? 5 : -5); }
            else { return; }
            ev.preventDefault();
        });
        const pointers = {};
        let pinch = 0;
        let moved = false;
        let travel = 0;
        function at(ev) {
            const box = svg.getBoundingClientRect();
            const k = Math.min((box.width || W) / W, (box.height || H) / H) || 1;
            return { x: (ev.clientX - box.left - box.width / 2) / k, y: (ev.clientY - box.top - box.height / 2) / k, k: k };
        }
        svg.addEventListener("pointerdown", function (ev) {
            pointers[ev.pointerId] = { x: ev.clientX, y: ev.clientY };
            pinch = 0;
            travel = 0;
            moved = false;
        });
        svg.addEventListener("pointermove", function (ev) {
            const p = pointers[ev.pointerId];
            if (!p) { return; }
            const dx = ev.clientX - p.x;
            const dy = ev.clientY - p.y;
            travel += Math.abs(dx) + Math.abs(dy);
            if (travel < 5) { return; }
            /* captured only once it really moves, so a click still reaches the node */
            if (!moved && svg.setPointerCapture) { svg.setPointerCapture(ev.pointerId); }
            moved = true;
            p.x = ev.clientX;
            p.y = ev.clientY;
            const ids = Object.keys(pointers);
            if (ids.length >= 2) {
                const a = pointers[ids[0]];
                const b = pointers[ids[1]];
                const dist = Math.hypot(a.x - b.x, a.y - b.y);
                if (pinch) { zoom(dist / pinch, at({ clientX: (a.x + b.x) / 2, clientY: (a.y + b.y) / 2 })); }
                pinch = dist;
                return;
            }
            if (cam.mode === "flat" || ev.shiftKey || ev.buttons === 2 || ev.buttons === 4) { const k = at(ev).k; pan(dx / k, dy / k); }
            else { rotate(dx * 0.35, -dy * 0.25); }
        });
        function release(ev) { delete pointers[ev.pointerId]; pinch = 0; }
        svg.addEventListener("pointerup", release);
        svg.addEventListener("pointercancel", release);
        svg.addEventListener("pointerleave", release);
        svg.addEventListener("contextmenu", function (ev) { ev.preventDefault(); });
        svg.addEventListener("wheel", function (ev) { ev.preventDefault(); zoom(ev.deltaY < 0 ? 1.12 : 1 / 1.12, at(ev)); }, { passive: false });

        if (cam.fitted) { draw(); } else { fit(); }
        return {
            el: h("div.gv", svg),
            select: select,
            fit: fit,
            zoom: zoom,
            rotate: rotate,
            setMode: function (mode) { cam.mode = mode; fit(); },
            setLayer: function (layer, show) { hidden[layer] = !show; draw(); },
            points: function () { return points; },
            focusSelected: function () { if (nodeEls[selected]) { nodeEls[selected].focus(); } },
        };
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
