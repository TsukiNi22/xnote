/* xnote POC - Profiler > Graph: the relation graph (SVG). Nodes are draggable (pointer events, touch works), the background pans,
   the wheel / two fingers / buttons zoom, a filter by kind hides node types, the neighbours of the hovered / selected node are
   highlighted. Click (tap) selects a node and shows its panel; "Open" (or double click / Enter on a selected node) opens the sheet.
   Route: #/profiler/graph[/<entity id>] preselects and centres a node. View id: profiler.graph */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const s = XN.s;
    const pr = XN.profiler;
    const lib = pr.lib;
    const W = 1000; // viewBox size
    const H = 640;
    const ITER = 300;
    const TYPES = ["person", "org", "place", "account", "email", "phone", "domain", "ip"];
    const SHAPE = { person: "circle", org: "square", place: "diamond", account: "hex", email: "hex", phone: "hex", domain: "hex", ip: "hex" };
    const GROUP = { person: "person", org: "org", place: "place", account: "digital", email: "digital", phone: "digital", domain: "digital", ip: "digital" };

    function initialPositions(nodes, pos) {
        const rnd = XN.util.rng("pr-graph");
        const byType = {};
        TYPES.forEach(function (t, i) { byType[t] = i; });
        nodes.forEach(function (n) {
            if (pos[n.id]) { return; }
            const a = (byType[n.type] / TYPES.length) * Math.PI * 2 + rnd() * 0.9;
            const r = 180 + rnd() * 160;
            pos[n.id] = { x: W / 2 + Math.cos(a) * r * 1.4, y: H / 2 + Math.sin(a) * r, vx: 0, vy: 0 };
        });
    }
    function step(nodes, edges, pos, alpha) {
        for (let i = 0; i < nodes.length; i += 1) {
            const a = pos[nodes[i].id];
            for (let j = i + 1; j < nodes.length; j += 1) {
                const b = pos[nodes[j].id];
                let dx = a.x - b.x;
                let dy = a.y - b.y;
                const d2 = Math.max(dx * dx + dy * dy, 400);
                const d = Math.sqrt(d2);
                const f = (24000 / d2) * alpha;
                dx = (dx / d) * f; dy = (dy / d) * f;
                a.vx += dx; a.vy += dy; b.vx -= dx; b.vy -= dy;
            }
        }
        edges.forEach(function (e) {
            const a = pos[e.from];
            const b = pos[e.to];
            const dx = b.x - a.x;
            const dy = b.y - a.y;
            const d = Math.sqrt(dx * dx + dy * dy) || 1;
            const f = (d - 150) * 0.02 * alpha;
            a.vx += (dx / d) * f; a.vy += (dy / d) * f; b.vx -= (dx / d) * f; b.vy -= (dy / d) * f;
        });
        nodes.forEach(function (n) {
            const p = pos[n.id];
            p.vx += (W / 2 - p.x) * 0.004 * alpha; p.vy += (H / 2 - p.y) * 0.007 * alpha;
            if (!p.fixed) { p.x += p.vx; p.y += p.vy; }
            p.vx *= 0.8; p.vy *= 0.8;
            p.x = XN.util.clamp(p.x, 30, W - 30); p.y = XN.util.clamp(p.y, 30, H - 40);
        });
    }
    /* view that frames every node (padding for the labels), zoom kept readable */
    function bounds(nodes, pos) {
        let x0 = Infinity; let y0 = Infinity; let x1 = -Infinity; let y1 = -Infinity;
        nodes.forEach(function (n) { const p = pos[n.id]; x0 = Math.min(x0, p.x); y0 = Math.min(y0, p.y); x1 = Math.max(x1, p.x); y1 = Math.max(y1, p.y); });
        return { x0: x0, y0: y0, x1: x1, y1: y1 };
    }
    /* view that frames the given nodes in a vw x vh canvas (padding for the labels); the zoom stays within [lo, hi] */
    function framing(nodes, pos, vw, vh, lo, hi) {
        if (!nodes.length) { return { x: 0, y: 0, k: 1 }; }
        const b = bounds(nodes, pos);
        const k = XN.util.clamp(Math.min(vw / (b.x1 - b.x0 + 140), vh / (b.y1 - b.y0 + 120)), lo, hi);
        return { x: vw / 2 - ((b.x0 + b.x1) / 2) * k, y: vh / 2 - ((b.y0 + b.y1) / 2) * k, k: k };
    }
    function shape(kind, r) {
        if (kind === "square") { return s("rect", { x: -r, y: -r, width: r * 2, height: r * 2, rx: 4 }); }
        if (kind === "diamond") { return s("polygon", { points: "0," + (-r * 1.3) + " " + (r * 1.3) + ",0 0," + (r * 1.3) + " " + (-r * 1.3) + ",0" }); }
        if (kind === "hex") {
            const pts = [];
            for (let i = 0; i < 6; i += 1) { pts.push((Math.cos(Math.PI / 3 * i) * r * 1.1).toFixed(1) + "," + (Math.sin(Math.PI / 3 * i) * r * 1.1).toFixed(1)); }
            return s("polygon", { points: pts.join(" ") });
        }
        return s("circle", { r: r });
    }

    XN.views.register("profiler.graph", {
        titleKey: "pr.nav.graph", icon: "graph", section: "main", order: 20, wide: true, count: function (ctx) { return ctx.data.relations.length; },
        render: function (ctx) {
            const d = ctx.data;
            const st = ctx.local;
            st.pos = st.pos || {};
            st.view = st.view || { x: 0, y: 0, k: 1 };
            st.hidden = st.hidden || {};
            if (ctx.params[0] !== st.appliedParam) {
                st.appliedParam = ctx.params[0];
                if (ctx.params[0] && pr.entity(ctx.params[0])) { st.selected = ctx.params[0]; st.centre = true; }
            }
            if (!st.selected) { st.selected = pr.person().id; }
            const sel0 = st.selected;
            const near0 = {};
            near0[sel0] = true;
            lib.neighbours(d, sel0).forEach(function (id) { near0[id] = true; });
            const nodes = d.entities.filter(function (e) { return !st.hidden[e.type] && (!st.focus || near0[e.id]); });
            const ids = {};
            nodes.forEach(function (n) { ids[n.id] = true; });
            const edges = d.relations.filter(function (r) { return ids[r.from] && ids[r.to]; });
            const pos = st.pos;
            /* phone: a canvas of about the screen size (so 1 unit ~ 1 px) opened on the selected node and its neighbours; else the whole graph */
            const narrow = window.innerWidth < 600;
            const vbW = narrow ? Math.max(280, Math.min(window.innerWidth - 28, 560)) : W;
            /* desktop two-column layout: the canvas takes the free height of the viewport (about 250px of chrome around it) */
            const split = window.innerWidth > 860;
            const roomW = window.innerWidth - (window.innerWidth > 1100 ? 196 + 340 + 56 : 196 + 280 + 56);
            const roomH = window.innerHeight - 250;
            let vbH = narrow ? (st.vbH || Math.round(Math.min(window.innerHeight * 0.7, 560))) : (split && roomW > 300 ? Math.round(XN.util.clamp(W * roomH / roomW, 480, 900)) : H);
            function phoneView() {
                if (!narrow) { return framing(nodes, pos, vbW, vbH, 0.5, 1.5); }
                const near = nodes.filter(function (n) { return near0[n.id]; });
                const b = bounds(near, pos);
                vbH = st.vbH = Math.round(XN.util.clamp((b.y1 - b.y0 + 120) * 0.85, 300, Math.round(Math.min(window.innerHeight * 0.7, 560))));
                return framing(near, pos, vbW, vbH, 0.8, 1.1);
            }
            initialPositions(nodes, pos);
            const key = nodes.map(function (n) { return n.id; }).join(",");
            if (st.laidOutKey !== key) { for (let i = 0; i < ITER; i += 1) { step(nodes, edges, pos, 1 - (i / ITER) * 0.85); } st.laidOutKey = key; st.view = phoneView(); }
            const degree = {};
            edges.forEach(function (e) { degree[e.from] = (degree[e.from] || 0) + 1; degree[e.to] = (degree[e.to] || 0) + 1; });

            const svg = s("svg", { class: "pr-gr", viewBox: "0 0 " + vbW + " " + vbH, role: "img", "aria-label": XN.t("pr.graph.aria") });
            svg.appendChild(s("defs", s("marker", { id: "pr-arrow", viewBox: "0 0 10 10", refX: "9", refY: "5", markerWidth: "7", markerHeight: "7", orient: "auto-start-reverse" }, s("path", { d: "M0 0 10 5 0 10z", class: "pr-arrow" }))));
            const view = s("g", { class: "pr-view" });
            svg.appendChild(view);
            const edgeEls = edges.map(function (e) {
                const line = s("line", { class: "pr-edge", "marker-end": "url(#pr-arrow)" });
                const label = s("text", { class: "pr-edge-label", "text-anchor": "middle" }, pr.relLabel(e.type));
                view.appendChild(line);
                return { e: e, line: line, label: label };
            });
            edgeEls.forEach(function (x) { view.appendChild(x.label); });
            const nodeEls = nodes.map(function (n) {
                const r = XN.util.clamp(8 + (degree[n.id] || 0) * 1.4, 9, 20);
                const g = s("g", { class: "pr-node pr-g-" + GROUP[n.type], tabindex: "0", role: "button", "aria-label": n.name + " - " + pr.typeLabel(n.type) });
                g.appendChild(shape(SHAPE[n.type], r));
                g.appendChild(s("text", { y: r + 14, "text-anchor": "middle" }, n.name.length > 22 ? n.name.slice(0, 21) + "…" : n.name));
                view.appendChild(g);
                return { g: g, n: n, r: r };
            });
            const byId = {};
            nodeEls.forEach(function (x) { byId[x.n.id] = x; });

            function applyView() { view.setAttribute("transform", "translate(" + st.view.x.toFixed(1) + " " + st.view.y.toFixed(1) + ") scale(" + st.view.k.toFixed(3) + ")"); }
            function draw() {
                edgeEls.forEach(function (x) {
                    const a = pos[x.e.from];
                    const b = pos[x.e.to];
                    const dx = b.x - a.x;
                    const dy = b.y - a.y;
                    const len = Math.sqrt(dx * dx + dy * dy) || 1;
                    const ra = byId[x.e.from].r;
                    const rb = byId[x.e.to].r + 3;
                    x.line.setAttribute("x1", (a.x + (dx / len) * ra).toFixed(1)); x.line.setAttribute("y1", (a.y + (dy / len) * ra).toFixed(1));
                    x.line.setAttribute("x2", (b.x - (dx / len) * rb).toFixed(1)); x.line.setAttribute("y2", (b.y - (dy / len) * rb).toFixed(1));
                    x.label.setAttribute("x", ((a.x + b.x) / 2).toFixed(1)); x.label.setAttribute("y", ((a.y + b.y) / 2 - 4).toFixed(1));
                });
                nodeEls.forEach(function (x) { const p = pos[x.n.id]; x.g.setAttribute("transform", "translate(" + p.x.toFixed(1) + " " + p.y.toFixed(1) + ")"); });
            }
            function highlight() {
                const focus = st.hover || st.selected;
                const near = {};
                if (focus) { near[focus] = true; edges.forEach(function (e) { if (e.from === focus) { near[e.to] = true; } if (e.to === focus) { near[e.from] = true; } }); }
                const me = pr.person().id;
                nodeEls.forEach(function (x) {
                    x.g.classList.toggle("dim", !!focus && !near[x.n.id]);
                    x.g.classList.toggle("sel", st.selected === x.n.id);
                    x.g.classList.toggle("me", me === x.n.id);
                });
                edgeEls.forEach(function (x) {
                    const hot = !!focus && (x.e.from === focus || x.e.to === focus);
                    x.line.classList.toggle("hot", hot); x.line.classList.toggle("dim", !!focus && !hot); x.label.classList.toggle("show", hot);
                });
            }
            const info = h("div.stack-l");
            function drawInfo() {
                XN.clear(info);
                const e = pr.entity(st.selected);
                if (!e || !ids[e.id]) { info.appendChild(ui.state({ kind: "empty", icon: "graph", title: XN.t("pr.graph.hint") })); return; }
                const rels = lib.relationsOf(d, e.id);
                info.appendChild(h("div.pr-gsel", h("div.cluster", XN.icon(pr.typeIcon(e.type)), h("h3", { style: { margin: 0 } }, e.name)),
                    ui.props([{ k: XN.t("pr.sheet.kind"), v: pr.typeLabel(e.type) }, { k: XN.t("pr.sheet.reliability"), v: pr.entRel(e) }, { k: XN.t("pr.graph.links_label"), v: pr.plural("pr.graph.links", rels.length) }]),
                    h("p.small.muted", { style: { margin: 0 } }, pr.pick(e.summary))));
                info.appendChild(ui.list(rels.map(function (x) { return { title: x.other.name, sub: pr.relLabel(x.rel.type), icon: x.dir === "out" ? "right" : "left", onClick: function () { select(x.other.id, true); } }; }), { dense: true }));
                info.appendChild(h("div.pr-gact", ui.action({ label: XN.t("pr.graph.open"), icon: "user", primary: true, href: XN.router.href("profiler.entity", e.id) }),
                    e.type === "person" && pr.person().id !== e.id ? ui.action({ label: XN.t("pr.sheet.set_current"), icon: "user", onClick: function () { pr.switchTo(e.id); } }) : null,
                    ui.action({ label: st.focus ? XN.t("pr.graph.show_all") : XN.t("pr.graph.focus"), icon: "filter", onClick: function () { st.focus = !st.focus; st.laidOutKey = ""; ctx.refresh(); } })));
            }
            function select(id, centre) {
                st.selected = id;
                if (centre) { centreOn(id); }
                highlight(); drawInfo();
            }
            function centreOn(id) {
                const p = pos[id];
                if (!p) { return; }
                st.view.x = vbW / 2 - p.x * st.view.k;
                st.view.y = vbH / 2 - p.y * st.view.k;
                applyView();
            }
            function toGraph(ev) { const pt = svg.createSVGPoint(); pt.x = ev.clientX; pt.y = ev.clientY; return pt.matrixTransform(view.getScreenCTM().inverse()); }
            function zoomAt(factor, cx, cy) {
                const k = XN.util.clamp(st.view.k * factor, 0.35, 4);
                const real = k / st.view.k;
                st.view.x = cx - (cx - st.view.x) * real;
                st.view.y = cy - (cy - st.view.y) * real;
                st.view.k = k;
                applyView();
            }
            function svgUnits(ev) { const r = svg.getBoundingClientRect(); const pt = svg.createSVGPoint(); pt.x = ev.clientX; pt.y = ev.clientY; const p = pt.matrixTransform(svg.getScreenCTM().inverse()); return { x: p.x, y: p.y, scale: W / (r.width || W) }; }

            /* force animation after a drag */
            let alpha = 0;
            let frame = 0;
            function animate() {
                if (alpha < 0.02 || !svg.isConnected) { frame = 0; return; }
                step(nodes, edges, pos, alpha);
                alpha *= 0.95;
                draw();
                frame = requestAnimationFrame(animate);
            }
            function kick() { alpha = 0.5; if (!frame) { frame = requestAnimationFrame(animate); } }

            /* node drag (pointer events: mouse, pen and touch) */
            nodeEls.forEach(function (x) {
                let drag = null;
                x.g.addEventListener("pointerdown", function (ev) {
                    ev.preventDefault(); ev.stopPropagation();
                    x.g.setPointerCapture(ev.pointerId);
                    drag = { moved: 0, sx: ev.clientX, sy: ev.clientY };
                    pos[x.n.id].fixed = true;
                });
                x.g.addEventListener("pointermove", function (ev) {
                    if (!drag) { return; }
                    drag.moved = Math.max(drag.moved, Math.abs(ev.clientX - drag.sx) + Math.abs(ev.clientY - drag.sy));
                    if (drag.moved < 4) { return; }
                    const p = toGraph(ev);
                    pos[x.n.id].x = p.x; pos[x.n.id].y = p.y; pos[x.n.id].vx = 0; pos[x.n.id].vy = 0;
                    kick(); draw();
                });
                x.g.addEventListener("pointerup", function () {
                    pos[x.n.id].fixed = false;
                    if (drag && drag.moved < 4) { select(x.n.id, false); }
                    drag = null;
                });
                x.g.addEventListener("pointercancel", function () { pos[x.n.id].fixed = false; drag = null; });
                x.g.addEventListener("dblclick", function () { ctx.go(XN.router.href("profiler.entity", x.n.id)); });
                x.g.addEventListener("mouseenter", function () { st.hover = x.n.id; highlight(); });
                x.g.addEventListener("mouseleave", function () { st.hover = null; highlight(); });
                x.g.addEventListener("focus", function () { st.hover = x.n.id; highlight(); });
                x.g.addEventListener("blur", function () { st.hover = null; highlight(); });
                x.g.addEventListener("keydown", function (ev) {
                    if (ev.key === "Enter" || ev.key === " ") { ev.preventDefault(); if (st.selected === x.n.id) { ctx.go(XN.router.href("profiler.entity", x.n.id)); } else { select(x.n.id, false); } }
                });
            });
            /* background: pan with one pointer, pinch with two, wheel zoom */
            const pointers = {};
            let pinch = 0;
            svg.addEventListener("pointerdown", function (ev) {
                pointers[ev.pointerId] = { x: ev.clientX, y: ev.clientY };
                svg.setPointerCapture(ev.pointerId);
                pinch = 0;
            });
            svg.addEventListener("pointermove", function (ev) {
                const p = pointers[ev.pointerId];
                if (!p) { return; }
                const ids2 = Object.keys(pointers);
                const u = svgUnits(ev);
                if (ids2.length >= 2) {
                    const a = pointers[ids2[0]];
                    const b = pointers[ids2[1]];
                    const dist = Math.hypot(a.x - b.x, a.y - b.y);
                    if (pinch) {
                        const c = svgUnits({ clientX: (a.x + b.x) / 2, clientY: (a.y + b.y) / 2 });
                        zoomAt(dist / pinch, c.x, c.y);
                    }
                    pinch = dist;
                    p.x = ev.clientX; p.y = ev.clientY;
                    return;
                }
                st.view.x += (ev.clientX - p.x) * u.scale;
                st.view.y += (ev.clientY - p.y) * u.scale;
                p.x = ev.clientX; p.y = ev.clientY;
                applyView();
            });
            function release(ev) { delete pointers[ev.pointerId]; pinch = 0; }
            svg.addEventListener("pointerup", release);
            svg.addEventListener("pointercancel", release);
            svg.addEventListener("wheel", function (ev) { ev.preventDefault(); const u = svgUnits(ev); zoomAt(ev.deltaY < 0 ? 1.15 : 1 / 1.15, u.x, u.y); }, { passive: false });

            draw();
            applyView();
            if (st.centre) { st.centre = false; centreOn(st.selected); }
            highlight();
            drawInfo();

            const counts = {};
            d.entities.forEach(function (e) { counts[e.type] = (counts[e.type] || 0) + 1; });
            const filters = [h("button.chip" + (!Object.keys(st.hidden).some(function (k) { return st.hidden[k]; }) ? ".on" : ""), { type: "button", onclick: function () { st.hidden = {}; st.laidOutKey = ""; ctx.refresh(); } }, XN.t("ui.all"))].concat(
                TYPES.filter(function (t) { return counts[t]; }).map(function (t) {
                    return h("button.chip.pr-kind-" + GROUP[t] + (st.hidden[t] ? "" : ".on"), { type: "button", "aria-pressed": st.hidden[t] ? "false" : "true", onclick: function () { st.hidden[t] = !st.hidden[t]; st.laidOutKey = ""; ctx.refresh(); } },
                        XN.icon(pr.typeIcon(t)), pr.typeLabel(t) + " " + counts[t]);
                }));
            const tools = ui.toolbar({ chips: filters, chipsLabel: XN.t("pr.graph.legend"), actions: [
                { title: XN.t("viewer.zoom_out"), icon: "zoomout", ghost: true, onClick: function () { zoomAt(1 / 1.25, vbW / 2, vbH / 2); } },
                { title: XN.t("viewer.zoom_in"), icon: "zoomin", ghost: true, onClick: function () { zoomAt(1.25, vbW / 2, vbH / 2); } },
                { title: XN.t("viewer.fit"), icon: "fullscreen", ghost: true, onClick: function () { st.view = framing(nodes, pos, vbW, vbH, 0.3, 1.5); applyView(); } },
                { title: XN.t("pr.graph.relayout"), icon: "refresh", ghost: true, onClick: function () { st.pos = {}; st.laidOutKey = ""; ctx.refresh(); } }] });

            function leg(shapeClass, label, hint) { return h("span.pr-leg", hint ? { title: hint } : null, h("span.pr-key." + shapeClass), label); }
            const legend = h("div.legend.pr-legend", leg("circle", XN.t("profiler.type.person")), leg("square", XN.t("profiler.type.org")), leg("diamond", XN.t("profiler.type.place")),
                leg("hex", XN.t("pr.graph.digital"), XN.t("profiler.type.account") + ", " + XN.t("profiler.type.email") + ", " + XN.t("profiler.type.phone") + ", " + XN.t("profiler.type.domain") + ", " + XN.t("profiler.type.ip")), leg("me", XN.t("pr.graph.current")));
            return pr.page({ title: XN.t("pr.nav.graph"), lead: XN.t("pr.graph.lead"), wide: true }, tools,
                ui.split({ sidePosition: "right", sideBox: false, sideWidth: "340px", main: ui.panel({ flush: true, title: XN.t("pr.nav.graph"), icon: "graph", footer: XN.t("pr.graph.gesture") }, svg),
                    side: [ui.panel({ title: XN.t("pr.graph.selection"), icon: "user" }, info), ui.panel({ title: XN.t("pr.graph.legend"), icon: "info" }, legend)] }));
        },
    });
})();
