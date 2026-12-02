/* xnote POC - Notebook > Graph: link graph of the wiki (SVG, force layout, draggable nodes, pointer + touch).
   Click a node = select (neighbours highlighted, side panel), double click or "Open" = open the page.
   Route: #/notebook/graph[/<page id>] preselects a node. View id: notebook.graph */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const s = XN.s;
    const ui = XN.ui;
    const nb = XN.notebook;
    const W = 960; // viewBox size
    const H = 600;
    const MAX_ITER = 260; // initial layout iterations

    function layout(nodes, edges, pos) {
        const byId = {};
        nodes.forEach(function (n, i) {
            byId[n.id] = n;
            if (!pos[n.id]) { const a = (i / nodes.length) * Math.PI * 2; pos[n.id] = { x: W / 2 + Math.cos(a) * 340, y: H / 2 + Math.sin(a) * 230, vx: 0, vy: 0 }; }
        });
        return byId;
    }
    function step(nodes, edges, pos, alpha) {
        for (let i = 0; i < nodes.length; i += 1) {
            const a = pos[nodes[i].id];
            for (let j = i + 1; j < nodes.length; j += 1) {
                const b = pos[nodes[j].id];
                let dx = a.x - b.x;
                let dy = a.y - b.y;
                const d2 = Math.max(dx * dx + dy * dy, 80);
                const f = (11000 / d2) * alpha;
                const d = Math.sqrt(d2);
                dx = (dx / d) * f; dy = (dy / d) * f;
                a.vx += dx; a.vy += dy; b.vx -= dx; b.vy -= dy;
            }
        }
        edges.forEach(function (e) {
            const a = pos[e.from];
            const b = pos[e.to];
            if (!a || !b) { return; }
            const dx = b.x - a.x;
            const dy = b.y - a.y;
            const d = Math.sqrt(dx * dx + dy * dy) || 1;
            const f = (d - 120) * 0.016 * alpha;
            a.vx += (dx / d) * f; a.vy += (dy / d) * f; b.vx -= (dx / d) * f; b.vy -= (dy / d) * f;
        });
        nodes.forEach(function (n) {
            const p = pos[n.id];
            p.vx += (W / 2 - p.x) * 0.0016 * alpha; p.vy += (H / 2 - p.y) * 0.0032 * alpha;
            if (!p.fixed) { p.x += p.vx; p.y += p.vy; }
            p.vx *= 0.82; p.vy *= 0.82;
            p.x = XN.util.clamp(p.x, 60, W - 60); p.y = XN.util.clamp(p.y, 24, H - 36);
        });
    }

    XN.views.register("notebook.graph", {
        titleKey: "nb.nav.graph", icon: "graph", section: "main", order: 20, wide: true,
        render: function (ctx) {
            const st = ctx.local;
            st.pos = st.pos || {};
            if (ctx.params[0]) { st.selected = ctx.params[0]; st.local = true; }
            const full = nb.graph();
            let nodes = full.nodes.filter(function (n) { return (st.missing !== false || !n.missing) && (!st.tag || n.tags.indexOf(st.tag) >= 0 || (n.missing && !st.tag)); });
            if (st.local && st.selected) {
                const near = {};
                near[st.selected] = true;
                full.edges.forEach(function (e) { if (e.from === st.selected) { near[e.to] = true; } if (e.to === st.selected) { near[e.from] = true; } });
                nodes = nodes.filter(function (n) { return near[n.id]; });
            }
            const ids = {};
            nodes.forEach(function (n) { ids[n.id] = true; });
            const edges = full.edges.filter(function (e) { return ids[e.from] && ids[e.to]; });
            const pos = st.pos;
            layout(nodes, edges, pos);
            if (!st.laidOut || st.laidOutCount !== nodes.length) { for (let i = 0; i < MAX_ITER; i += 1) { step(nodes, edges, pos, 1 - i / MAX_ITER * 0.8); } st.laidOut = true; st.laidOutCount = nodes.length; }

            const orphans = {};
            nb.orphans().forEach(function (p) { orphans[p.id] = true; });
            const svg = s("svg", { class: "gr", viewBox: "0 0 " + W + " " + H, role: "img", "aria-label": XN.t("nb.graph.aria") });
            const edgeEls = edges.map(function (e) { const el = s("line", { class: "gr-edge" }); svg.appendChild(el); return { el: el, e: e }; });
            const nodeEls = nodes.map(function (n) {
                const r = XN.util.clamp(6 + n.deg * 1.3, 7, 17);
                const g = s("g", { class: "gr-node" + (n.missing ? " missing" : "") + (orphans[n.id] ? " orphan" : "") + (st.selected === n.id ? " sel" : ""), tabindex: "0", role: "button", "aria-label": n.title });
                g.appendChild(s("circle", { r: r }));
                g.appendChild(s("text", { y: r + 13, "text-anchor": "middle" }, n.title.length > 22 ? n.title.slice(0, 21) + "…" : n.title));
                svg.appendChild(g);
                return { g: g, n: n };
            });
            function draw() {
                edgeEls.forEach(function (x) { const a = pos[x.e.from]; const b = pos[x.e.to]; x.el.setAttribute("x1", a.x); x.el.setAttribute("y1", a.y); x.el.setAttribute("x2", b.x); x.el.setAttribute("y2", b.y); });
                nodeEls.forEach(function (x) { const p = pos[x.n.id]; x.g.setAttribute("transform", "translate(" + p.x.toFixed(1) + " " + p.y.toFixed(1) + ")"); });
            }
            function highlight() {
                const sel = st.hover || st.selected;
                const near = {};
                if (sel) { near[sel] = true; edges.forEach(function (e) { if (e.from === sel) { near[e.to] = true; } if (e.to === sel) { near[e.from] = true; } }); }
                nodeEls.forEach(function (x) { x.g.classList.toggle("dim", !!sel && !near[x.n.id]); x.g.classList.toggle("sel", st.selected === x.n.id); });
                edgeEls.forEach(function (x) { x.el.classList.toggle("dim", !!sel && x.e.from !== sel && x.e.to !== sel); x.el.classList.toggle("hot", !!sel && (x.e.from === sel || x.e.to === sel)); });
            }
            const info = h("div");
            function drawInfo() {
                XN.clear(info);
                const n = nodes.filter(function (x) { return x.id === st.selected; })[0];
                if (!n) { info.appendChild(ui.state({ kind: "empty", icon: "graph", title: XN.t("nb.graph.pick"), text: XN.t("nb.graph.hint") })); return; }
                const page = nb.page(n.id);
                const status = n.missing ? ui.tag(XN.t("nb.wiki.missing"), "warn") : (page && orphans[page.id] ? ui.tag(XN.t("nb.wiki.orphan"), "warn") : ui.tag(XN.t("nb.graph.legend.page"), "ok"));
                info.appendChild(ui.panel({ title: n.title, icon: "wiki", actions: [{ label: st.local ? XN.t("nb.graph.show_all") : XN.t("nb.graph.local"), icon: "graph", ghost: true, sm: true, onClick: function () { st.local = !st.local; st.laidOut = false; ctx.refresh(); } }],
                    footer: h("a.btn.primary.sm", { href: page ? XN.router.href("notebook.wiki", page.id) : XN.router.href("notebook.wiki", "new", n.title) }, XN.icon(page ? "wiki" : "plus"), page ? XN.t("ui.open") : XN.t("ui.create")) },
                    ui.props([{ k: XN.t("nb.wiki.status"), v: status }, { k: XN.t("nb.graph.links_k"), v: n.deg }, page ? { k: XN.t("nb.wiki.id"), v: page.id, mono: true, copy: true } : null])));
            }
            /* pointer drag */
            function toSvg(ev) { const pt = svg.createSVGPoint(); pt.x = ev.clientX; pt.y = ev.clientY; return pt.matrixTransform(svg.getScreenCTM().inverse()); }
            let alpha = 0;
            let frame = 0;
            function animate() {
                if (alpha < 0.02 || !svg.isConnected) { frame = 0; return; }
                step(nodes, edges, pos, alpha);
                alpha *= 0.96;
                draw();
                frame = requestAnimationFrame(animate);
            }
            function kick() { alpha = 0.6; if (!frame) { frame = requestAnimationFrame(animate); } }
            nodeEls.forEach(function (x) {
                let drag = null;
                x.g.addEventListener("pointerdown", function (ev) { ev.preventDefault(); x.g.setPointerCapture(ev.pointerId); drag = { moved: false }; pos[x.n.id].fixed = true; });
                x.g.addEventListener("pointermove", function (ev) { if (!drag) { return; } drag.moved = true; const p = toSvg(ev); pos[x.n.id].x = p.x; pos[x.n.id].y = p.y; kick(); draw(); });
                x.g.addEventListener("pointerup", function () {
                    pos[x.n.id].fixed = false;
                    if (drag && !drag.moved) { st.selected = x.n.id; highlight(); drawInfo(); }
                    drag = null;
                });
                x.g.addEventListener("dblclick", function () { if (!x.n.missing) { ctx.go(XN.router.href("notebook.wiki", x.n.id)); } });
                x.g.addEventListener("mouseenter", function () { st.hover = x.n.id; highlight(); });
                x.g.addEventListener("mouseleave", function () { st.hover = null; highlight(); });
                x.g.addEventListener("keydown", function (ev) { if (ev.key === "Enter") { st.selected = x.n.id; highlight(); drawInfo(); } });
            });
            draw();
            highlight();
            drawInfo();

            const tags = nb.tagCounts();
            const chips = [h("button.chip" + (!st.tag ? ".on" : ""), { type: "button", onclick: function () { st.tag = null; st.laidOut = false; ctx.refresh(); } }, XN.t("ui.all"))].concat(
                Object.keys(tags).sort().slice(0, 6).map(function (tg) { return h("button.chip" + (st.tag === tg ? ".on" : ""), { type: "button", onclick: function () { st.tag = st.tag === tg ? null : tg; st.laidOut = false; ctx.refresh(); } }, "#" + tg); }));
            const bar = ui.toolbar({
                filters: chips,
                count: XN.t("nb.graph.count", { n: nodes.length, e: edges.length }),
                actions: [{ label: XN.t("nb.graph.relayout"), icon: "refresh", sm: true, onClick: function () { st.pos = {}; st.laidOut = false; ctx.refresh(); } }],
            });
            bar.insertBefore(h("label.small.nb-check", h("input", { type: "checkbox", checked: st.missing !== false, onchange: function (ev) { st.missing = ev.target.checked; st.laidOut = false; ctx.refresh(); } }), " " + XN.t("nb.graph.show_missing")), bar.querySelector(".grow"));
            const legend = h("div.legend", h("span.gr-key"), XN.t("nb.graph.legend.page"), h("span.gr-key.missing"), XN.t("nb.graph.legend.missing"), h("span.gr-key.orphan"), XN.t("nb.graph.legend.orphan"));
            return ui.page({ eyebrow: XN.t("mode.notebook"), title: XN.t("nb.nav.graph"), lead: XN.t("nb.graph.lead"), wide: true },
                bar,
                ui.split({ sideWidth: "300px", sideBox: false, side: h("div.nb-side", info), main: ui.panel({ title: XN.t("nb.nav.graph"), icon: "graph", flush: true, footer: legend }, h("div.gr-wrap", svg)) }));
        },
    });
})();
