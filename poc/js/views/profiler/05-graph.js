/* xnote POC - Profiler > Graph: the case as three depth layers (persons and organizations / accounts, places and identifiers /
   media and sources), seen as tilted planes or flat. Nodes show a photo, a logo, a thumbnail or a 3D badge; selecting one lights
   its neighbours and shows it in the side panel (the 3D models are simulated). Renderer: 05a-graph-renderer.js (XN.graphview).
   Route: #/profiler/graph[/<node id>]. View id: profiler.graph */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const s = XN.s;
    const ui = XN.ui;
    const pr = XN.profiler;
    const lib = pr.lib;
    const MAIN = { person: true, org: true };
    const SHAPE = { person: "circle", org: "square", place: "diamond", account: "hex", email: "hex", phone: "hex", domain: "hex", ip: "hex" };
    const KIND = { person: "person", org: "org", place: "place", account: "digital", email: "digital", phone: "digital", domain: "digital", ip: "digital" };
    const MODELS = { "warehouse-12": "warehouse", "marlowe-harbour": "crane", "phone-voss": "handset" };

    /* a simulated logo (organization) or map thumbnail (place), 40 x 40 */
    function logo(entity) {
        const rnd = XN.util.rng("logo-" + entity.id);
        const tone = ["var(--accent)", "var(--warn)", "var(--ok)", "var(--line)"][Math.floor(rnd() * 4)];
        const letters = entity.name.split(/[\s-]+/).map(function (w) { return w.charAt(0); }).join("").slice(0, 2).toUpperCase();
        return s("svg", { viewBox: "0 0 40 40" }, s("rect", { width: 40, height: 40, fill: "var(--surface-head)" }), s("rect", { x: 0, y: 28 + rnd() * 4, width: 40, height: 14, fill: tone }),
            s("text", { x: 20, y: 24, "text-anchor": "middle", "font-size": 15, "font-weight": 700, fill: "var(--text)" }, letters));
    }
    function thumb(seed) {
        const rnd = XN.util.rng("thumb-" + seed);
        const back = ["var(--accent-soft)", "var(--warn-soft)", "var(--code-bg)", "var(--ok-soft)"][Math.floor(rnd() * 4)];
        const hill = 18 + rnd() * 12;
        return s("svg", { viewBox: "0 0 40 40" }, s("rect", { width: 40, height: 40, fill: back }), s("circle", { cx: 10 + rnd() * 20, cy: 12, r: 4, fill: "var(--warn)" }),
            s("path", { d: "M0 40 L0 " + (hill + 6).toFixed(0) + " L14 " + hill.toFixed(0) + " L24 " + (hill + 9).toFixed(0) + " L31 " + (hill + 2).toFixed(0) + " L40 " + (hill + 8).toFixed(0) + " L40 40 Z", fill: "var(--muted)" }));
    }

    /* the graph of a case: entities (layers 0 and 1), then media and sources as leaves (layer 2) */
    function model(d, hiddenKinds) {
        const nodes = [];
        const edges = [];
        d.entities.forEach(function (e) {
            if (hiddenKinds[KIND[e.type]]) { return; }
            const profile = d.profiles && d.profiles[e.id];
            const photo = profile ? pr.profile.mainPhoto(profile) : null;
            const image = e.type === "person" && photo ? function () { return pr.portrait(photo.seed); }
                : e.type === "org" ? function () { return logo(e); }
                : e.type === "place" && !MODELS[e.id] ? function () { return thumb(e.id); } : null;
            nodes.push({ id: e.id, label: e.name, layer: MAIN[e.type] ? 0 : 1, kind: KIND[e.type], shape: SHAPE[e.type], icon: pr.typeIcon(e.type), image: image, badge: MODELS[e.id] ? "3D" : "", title: e.name + " - " + pr.typeLabel(e.type), entity: e });
        });
        d.relations.forEach(function (r) { edges.push({ from: r.from, to: r.to, label: pr.relLabel(r.type), rel: r }); });
        if (!hiddenKinds.media) {
            (d.media || []).forEach(function (m) {
                nodes.push({ id: "m:" + m.id, label: m.title, layer: 2, kind: "media", shape: "square", image: function () { return thumb(m.id); }, title: m.title + " - " + XN.t("media.type." + m.type), media: m });
                m.entities.forEach(function (id) { edges.push({ from: "m:" + m.id, to: id, weak: true }); });
            });
        }
        if (!hiddenKinds.source) {
            d.sources.forEach(function (src) {
                const cited = {};
                d.relations.forEach(function (r) { if (r.source === src.id) { cited[r.from] = true; cited[r.to] = true; } });
                nodes.push({ id: "s:" + src.id, label: src.id, layer: 2, kind: "source", shape: "square", icon: "archive", title: pr.pick(src.title) + " - " + XN.t("profiler.reliability." + src.reliability), source: src });
                Object.keys(cited).forEach(function (id) { edges.push({ from: "s:" + src.id, to: id, weak: true }); });
            });
        }
        const ids = {};
        nodes.forEach(function (n) { ids[n.id] = n; });
        return { nodes: nodes, edges: edges.filter(function (e) { return ids[e.from] && ids[e.to]; }), byId: ids };
    }
    pr.graphModel = model;

    function neighbours(m, id) {
        const out = [];
        m.edges.forEach(function (e) {
            if (e.from === id || e.to === id) { out.push({ node: m.byId[e.from === id ? e.to : e.from], label: e.label || "", out: e.from === id }); }
        });
        return out;
    }
    function hrefOf(node) {
        if (node.entity) { return XN.router.href("profiler.entity", node.entity.id); }
        if (node.source) { return XN.router.href("profiler.sources", node.source.id); }
        return XN.router.href("profiler.entity", node.media.entities[0]);
    }

    XN.views.register("profiler.graph", {
        titleKey: "pr.nav.graph", icon: "graph", section: "main", order: 20, wide: true, count: function (ctx) { return ctx.data.relations.length; },
        render: function (ctx) {
            const d = ctx.data;
            const st = ctx.local;
            st.camera = st.camera || {};
            st.hidden = st.hidden || {};
            st.layers = st.layers || {};
            /* the nodes dragged by hand, kept until "re-arrange" */
            st.pins = st.pins || {};
            let centre = false;
            if (ctx.params[0] !== st.appliedParam) {
                st.appliedParam = ctx.params[0];
                if (ctx.params[0]) { st.selected = ctx.params[0]; centre = true; }
            }
            if (!st.selected) { st.selected = pr.person().id; }
            let full = model(d, st.hidden);
            /* "focus": only the selected node and its neighbours */
            if (st.focus && full.byId[st.focus]) {
                const keep = {};
                keep[st.focus] = true;
                neighbours(full, st.focus).forEach(function (x) { keep[x.node.id] = true; });
                full = { nodes: full.nodes.filter(function (n) { return keep[n.id]; }), edges: full.edges.filter(function (e) { return keep[e.from] && keep[e.to]; }), byId: full.byId };
            }
            const m = full;
            const narrow = window.innerWidth < 600;
            const width = narrow ? Math.max(320, Math.min(window.innerWidth - 28, 560)) : 1000;
            const height = narrow ? 460 : 720;
            const key = m.nodes.map(function (n) { return n.id; }).join(",");
            if (st.key !== key) { st.key = key; st.positions = XN.graphview.layout(m.nodes, m.edges, "xnote-graph"); st.camera.fitted = false; }

            let table = null;
            const info = h("div.stack-l.pr-ginfo");
            function open(id) { const node = m.byId[id]; if (node) { ctx.go(hrefOf(node)); } }
            function drawInfo(id) {
                st.selected = id;
                if (table) { table.stop(); table = null; }
                XN.clear(info);
                const node = m.byId[id];
                if (!node) { info.appendChild(ui.state({ kind: "empty", icon: "graph", title: XN.t("pr.graph.hint") })); return; }
                const near = neighbours(m, id);
                const head = [h("div.cluster", node.entity ? XN.icon(pr.typeIcon(node.entity.type)) : XN.icon(node.source ? "archive" : "image"), h("h3.pr-gtitle", node.source ? pr.pick(node.source.title) : node.label))];
                if (MODELS[id]) {
                    table = XN.graphview.turntable(MODELS[id], 240);
                    const play = ui.action({ label: XN.t("pr.graph.spin"), icon: "refresh", sm: true, onClick: function () { table.toggle(); } });
                    head.push(h("div.pr-gmodel", table.el, h("div.cluster", ui.tag("3D", "accent"), h("span.xs.muted", XN.t("pr.graph.model_sim")), play)));
                } else if (node.image) { const img = node.image(); img.setAttribute("class", "pr-gpic"); head.push(img); }
                const rows = [];
                if (node.entity) { rows.push({ k: XN.t("pr.sheet.kind"), v: pr.typeLabel(node.entity.type) }, { k: XN.t("pr.sheet.reliability"), v: pr.entRel(node.entity) }); }
                if (node.source) { rows.push({ k: XN.t("pr.sheet.kind"), v: XN.t("pr.graph.source") + " " + node.source.id }, { k: XN.t("pr.sheet.reliability"), v: pr.relBadge(node.source.reliability) }, { k: XN.t("pr.pf.date"), v: pr.date(node.source.date) }); }
                if (node.media) { rows.push({ k: XN.t("pr.sheet.kind"), v: XN.t("media.type." + node.media.type) }); }
                rows.push({ k: XN.t("pr.graph.layer"), v: XN.t("pr.graph.layer." + node.layer) }, { k: XN.t("pr.graph.links_label"), v: pr.plural("pr.graph.links", near.length) });
                head.push(ui.props(rows));
                if (node.entity) { head.push(h("p.small.muted.pr-gsum", pr.pick(node.entity.summary))); }
                head.forEach(function (x) { info.appendChild(x); });
                info.appendChild(h("div.cluster",
                    ui.action({ label: XN.t("pr.graph.open"), icon: "user", primary: true, href: hrefOf(node) }),
                    node.entity && node.entity.type === "person" && pr.person().id !== id ? ui.action({ label: XN.t("pr.sheet.set_current"), icon: "user", onClick: function () { pr.switchTo(id); } }) : null,
                    ui.action({ label: st.focus ? XN.t("pr.graph.show_all") : XN.t("pr.graph.focus"), icon: "filter", onClick: function () { st.focus = st.focus ? "" : id; ctx.refresh(); } })));
                info.appendChild(ui.list(near.map(function (x) {
                    return { title: x.node.label, sub: x.label || XN.t("pr.graph.layer." + x.node.layer), icon: x.out ? "right" : "left", onClick: function () { view.select(x.node.id, true); view.focusSelected(); } };
                }), { dense: true }));
            }

            const view = XN.graphview.create({
                nodes: m.nodes, edges: m.edges, positions: st.positions, pins: st.pins, camera: st.camera, hidden: st.layers, selected: st.selected, width: width, height: height,
                layerNames: [0, 1, 2].map(function (i) { return XN.t("pr.graph.layer." + i); }), ariaLabel: XN.t("pr.graph.aria"), onSelect: drawInfo, onOpen: open,
            });
            if (centre) { view.select(st.selected, true); } else { drawInfo(st.selected); }

            const modeBox = h("span");
            function drawMode(focus) {
                XN.clear(modeBox);
                modeBox.appendChild(ui.seg([{ value: "layers", label: XN.t("pr.graph.mode.layers") }, { value: "flat", label: XN.t("pr.graph.mode.flat") }], st.camera.mode, function (v) { view.setMode(v); drawMode(true); }, XN.t("pr.graph.mode")));
                if (focus) { const on = modeBox.querySelector("button.on"); if (on) { on.focus(); } }
            }
            drawMode(false);
            function tool(icon, key, onClick) { return h("button.icon-btn.sq", { type: "button", "aria-label": XN.t(key), title: XN.t(key), onclick: onClick }, XN.icon(icon)); }
            const layers = h("fieldset.pr-glayers", h("legend.sr", XN.t("pr.graph.layers")), [0, 1, 2].map(function (i) {
                return h("label.pr-check", h("input", { type: "checkbox", checked: !st.layers[i], onchange: function (ev) { view.setLayer(i, ev.target.checked); } }), h("span", XN.t("pr.graph.layer." + i)));
            }));
            const bar = h("div.pr-gbar", modeBox, layers, h("span.grow"),
                tool("left", "pr.graph.turn_left", function () { view.rotate(-15, 0); }), tool("right", "pr.graph.turn_right", function () { view.rotate(15, 0); }),
                tool("up", "pr.graph.tilt_up", function () { view.rotate(0, 8); }), tool("down", "pr.graph.tilt_down", function () { view.rotate(0, -8); }),
                tool("zoomout", "viewer.zoom_out", function () { view.zoom(1 / 1.25); }), tool("zoomin", "viewer.zoom_in", function () { view.zoom(1.25); }),
                tool("fullscreen", "viewer.fit", function () { view.fit(); }),
                tool("refresh", "pr.graph.relayout", function () { st.pins = {}; st.camera.fitted = false; ctx.refresh(); }));

            /* legend: the kinds, each one a filter */
            const KINDS = [["person", "circle", XN.t("profiler.type.person")], ["org", "square", XN.t("profiler.type.org")], ["place", "diamond", XN.t("profiler.type.place")],
                ["digital", "hex", XN.t("pr.graph.digital")], ["media", "square", XN.t("pr.graph.media")], ["source", "square", XN.t("pr.graph.sources")]];
            const legend = h("div.pr-glegend", { role: "group", "aria-label": XN.t("pr.graph.legend") }, KINDS.map(function (k) {
                return h("button.chip" + (st.hidden[k[0]] ? "" : ".on"), { type: "button", "aria-pressed": st.hidden[k[0]] ? "false" : "true", onclick: function () { st.hidden[k[0]] = !st.hidden[k[0]]; ctx.refresh(); } },
                    h("span.pr-key." + k[1] + ".gv-k-" + k[0]), k[2]);
            }), h("span.small.muted", ui.tag("3D", "accent"), " " + XN.t("pr.graph.has_model")));

            return pr.page({ title: XN.t("pr.nav.graph"), lead: XN.t("pr.graph.lead"), wide: true }, bar,
                ui.split({ sidePosition: "right", sideBox: false, sideWidth: "320px", main: ui.panel({ flush: true, title: XN.t("pr.nav.graph"), icon: "graph", footer: XN.t("pr.graph.gesture") }, view.el, legend),
                    side: [ui.panel({ title: XN.t("pr.graph.selection"), icon: "user" }, info)] }));
        },
    });
})();
