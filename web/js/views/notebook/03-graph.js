/* xnote POC - Notebook > Graph: the wiki as three depth layers (pages / sections / tags and media) drawn by the shared graph
   renderer (XN.graphview, js/views/profiler/05a-graph-renderer.js) with its toolbar, options panel, forces, categories and
   fullscreen. A click or the focus selects a node (neighbours highlighted, side panel), double click or Enter opens it.
   Route: #/notebook/graph[/<page id>] shows a page and its neighbours. Model: XN.notebook.graphModel(hiddenKinds).
   View id: notebook.graph */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const s = XN.s;
    const t = XN.t;
    const ui = XN.ui;
    const nb = XN.notebook;
    const LAYERS = [0, 1, 2];
    /* the wiki has many links: seen from higher than by default, its three planes stay apart */
    const CAMERA = { mode: "layers", yaw: 10, tilt: 56, zoom: 1, panX: 0, panY: 0, fitted: false };
    const LABELS = 10; // labels of the fitted view, besides the selection and its neighbours
    /* node kinds, each one a legend filter: [kind, shape, icon] */
    const KINDS = [["page", "circle", "wiki"], ["orphan", "circle", "wiki"], ["missing", "circle", "plus"], ["journal", "circle", "journal"],
        ["section", "hex", "folder"], ["tag", "diamond", "tag"], ["media", "square", "image"]];
    const SHAPE = {};
    const ICON = {};
    KINDS.forEach(function (k) { SHAPE[k[0]] = k[1]; ICON[k[0]] = k[2]; });
    const PICTURES = ["image", "gif", "video"];

    /* ---------- Node pictures (svg 40 x 40, fake: drawn from a seed) ---------- */
    function art(seed) {
        const rnd = XN.util.rng("thumb-" + seed);
        const back = ["var(--accent-soft)", "var(--warn-soft)", "var(--code-bg)", "var(--ok-soft)"][Math.floor(rnd() * 4)];
        const hill = 18 + rnd() * 12;
        return s("svg", { viewBox: "0 0 40 40" }, s("rect", { width: 40, height: 40, fill: back }), s("circle", { cx: 10 + rnd() * 20, cy: 12, r: 4, fill: "var(--warn)" }),
            s("path", { d: "M0 40 L0 " + (hill + 6).toFixed(0) + " L14 " + hill.toFixed(0) + " L24 " + (hill + 9).toFixed(0) + " L31 " + (hill + 2).toFixed(0) + " L40 " + (hill + 8).toFixed(0) + " L40 40 Z", fill: "var(--muted)" }));
    }
    function initials(title) {
        const letters = String(title).split(/\s+/).map(function (w) { return w.charAt(0); }).join("").slice(0, 2).toUpperCase();
        return s("svg", { viewBox: "0 0 40 40" }, s("rect", { width: 40, height: 40, fill: "var(--accent-soft)" }),
            s("text", { x: 20, y: 25, "text-anchor": "middle", "font-size": 15, "font-weight": 700, fill: "var(--text)" }, letters));
    }
    /* the media a page embeds, in any of its languages */
    function embedded(page) {
        const bodies = [page.body].concat(Object.keys(page.tr || {}).map(function (l) { return page.tr[l].body; })).join("\n");
        const seen = {};
        return (bodies.match(/\(media:[\w-]+\)/g) || []).map(function (ref) { return ref.slice(7, -1); })
            .filter(function (id) { const fresh = !seen[id]; seen[id] = true; return fresh; }).map(nb.media).filter(Boolean);
    }
    /* the picture of a page: the first one it embeds, the initials of a person page */
    function cover(page) {
        const picture = embedded(page).filter(function (m) { return PICTURES.indexOf(m.type) >= 0; })[0];
        if (picture) { return function () { return art(picture.seed || picture.id); }; }
        return page.folder === "People" ? function () { return initials(page.title); } : null;
    }

    /* ---------- The graph of the server (docs/dev/api/M4-4D.md section 1): GET /b/{b}/graph, asked again after a change ---------- */
    nb.graphData = null;
    nb.graphLoad = function () {
        const base = (XN.store.data("notebook").base || {}).id || "notebook";
        return XN.api.get("/b/" + encodeURIComponent(base) + "/graph", { limit: 2000 }).then(function (res) { nb.graphData = res.data; return res.data; });
    };
    XN.bus.on("data", function () { nb.graphData = null; });
    XN.bus.on("api-event", function (ev) { if (ev && (ev.type === "lock" || ev.type === "wipe")) { nb.graphData = null; } });
    /* a node label: a universal string, or the text of the shown language */
    function labelOf(label, fallback) {
        if (label === null || label === undefined) { return fallback; }
        if (typeof label === "string") { return label; }
        return label[XN.i18n.lang] || label[Object.keys(label)[0]] || fallback;
    }
    /* the ids of the page: a page keeps its id, the other kinds the prefix this view always used */
    function viewId(n) {
        const at = n.id.indexOf(":");
        const rest = n.id.slice(at + 1);
        return n.kind === "pages" ? rest : n.kind === "section" ? "s:" + rest : n.kind === "tag" ? "t:" + rest : n.kind === "media" ? "m:" + rest : n.kind === "journal" ? "j:" + rest : n.id;
    }
    function mediaImage(m) {
        if (XN.media && XN.media.live(m)) { const url = XN.media.url(m); return function () { return s("image", { href: url, width: 40, height: 40, preserveAspectRatio: "xMidYMid slice" }); }; }
        return PICTURES.indexOf(m.type) >= 0 ? function () { return art(m.seed || m.id); } : null;
    }
    nb.graphFromServer = function (graph, hidden) {
        const off = hidden || {};
        const nodes = [];
        const edges = [];
        const byId = {};
        const map = {};
        graph.nodes.forEach(function (n) {
            const id = viewId(n);
            map[n.id] = id;
            if (off[n.category] || byId[id]) { return; }
            const node = { id: id, layer: n.layer, kind: n.category, shape: SHAPE[n.category] || "circle", icon: ICON[n.category] || "wiki", label: labelOf(n.label, n.ref ? n.ref.id : n.id.slice(n.id.indexOf(":") + 1)), weight: n.weight, count: n.count };
            if (n.kind === "pages") {
                node.page = n.category === "missing" ? null : nb.page(n.ref.id);
                const cover = n.info && n.info.cover && String(n.info.cover).indexOf("media:") === 0 ? nb.media(String(n.info.cover).slice(6)) : null;
                node.image = cover ? mediaImage(cover) : (node.page && node.page.folder === "People" ? function () { return initials(node.page.title); } : null);
            } else if (n.kind === "journal") { node.date = n.ref.id; node.icon = "journal"; }
            else if (n.kind === "section") { node.folder = node.label; }
            else if (n.kind === "tag") { node.tag = node.label; node.label = "#" + node.label; }
            else if (n.kind === "media") {
                node.media = nb.media(n.ref.id);
                if (node.media) { node.icon = XN.viewers.icon(node.media.type); node.badge = node.media.type === "model" || node.media.type === "3d" ? "3D" : ""; node.image = mediaImage(node.media); }
            }
            node.title = node.label + " - " + t("nb.graph.legend." + node.kind);
            byId[id] = node;
            nodes.push(node);
        });
        const seen = {};
        graph.edges.forEach(function (e) {
            const from = map[e.from];
            const to = map[e.to];
            const key = from + " " + to;
            if (!byId[from] || !byId[to] || seen[key]) { return; }
            seen[key] = true;
            edges.push({ from: from, to: to, weak: e.weak });
        });
        return { nodes: nodes, edges: edges, byId: byId, truncated: !!graph.truncated, total: graph.total };
    };

    /* ---------- Model: {nodes, edges, byId}; `hidden` is {kind: true} ---------- */
    nb.graphModel = function (hidden) {
        if (nb.graphData) { return nb.graphFromServer(nb.graphData, hidden); }
        const off = hidden || {};
        const base = nb.graph();
        const orphans = {};
        nb.orphans().forEach(function (p) { orphans[p.id] = true; });
        const nodes = [];
        const edges = [];
        const byId = {};
        const seen = {};
        function add(node) {
            if (off[node.kind] || byId[node.id]) { return; }
            node.shape = SHAPE[node.kind];
            node.icon = node.icon || ICON[node.kind];
            node.title = node.label + " - " + t("nb.graph.legend." + node.kind);
            byId[node.id] = node;
            nodes.push(node);
        }
        function link(from, to, weak) {
            const key = from + " " + to;
            if (!byId[from] || !byId[to] || seen[key]) { return; }
            seen[key] = true;
            edges.push({ from: from, to: to, weak: weak });
        }
        base.nodes.forEach(function (n) {
            const page = n.missing ? null : nb.page(n.id);
            add({ id: n.id, label: n.title, layer: 0, kind: n.missing ? "missing" : orphans[n.id] ? "orphan" : "page", image: page ? cover(page) : null, page: page });
        });
        base.edges.forEach(function (e) { link(e.from, e.to, false); });
        nb.data().pages.forEach(function (p) {
            const section = "s:" + p.folder;
            add({ id: section, label: p.folder, layer: 1, kind: "section", folder: p.folder });
            link(p.id, section, true);
            p.tags.forEach(function (tag) {
                add({ id: "t:" + tag, label: "#" + tag, layer: 2, kind: "tag", tag: tag });
                link(p.id, "t:" + tag, true);
            });
            embedded(p).forEach(function (m) {
                add({ id: "m:" + m.id, label: m.title, layer: 2, kind: "media", media: m, icon: XN.viewers.icon(m.type), badge: m.type === "model" || m.type === "3d" ? "3D" : "",
                    image: PICTURES.indexOf(m.type) >= 0 ? function () { return art(m.seed || m.id); } : null });
                link(p.id, "m:" + m.id, true);
            });
        });
        return { nodes: nodes, edges: edges, byId: byId };
    };
    function neighbours(m, id) {
        const found = {};
        m.edges.forEach(function (e) {
            if (e.from === id) { found[e.to] = true; }
            if (e.to === id) { found[e.from] = true; }
        });
        return Object.keys(found).map(function (k) { return m.byId[k]; });
    }
    /* only a node and its neighbours */
    function around(m, id) {
        const keep = {};
        keep[id] = true;
        neighbours(m, id).forEach(function (n) { keep[n.id] = true; });
        return { nodes: m.nodes.filter(function (n) { return keep[n.id]; }), edges: m.edges.filter(function (e) { return keep[e.from] && keep[e.to]; }), byId: m.byId };
    }
    /* where a node leads: {href, state (set before going), create} */
    function target(node) {
        if (node.page) { return { href: XN.router.href("notebook.wiki", node.page.id) }; }
        if (node.media) { return { href: XN.router.href("notebook.media", node.media.id) }; }
        if (node.date) { return { href: XN.router.href("notebook.journal", node.date) }; }
        if (node.folder) { return { href: XN.router.href("notebook.wiki"), state: { nbWikiSection: node.folder } }; }
        if (node.tag) { return { href: XN.router.href("notebook.wiki"), state: { nbWikiTag: node.tag } }; }
        return { href: XN.router.href("notebook.wiki", "new", node.label), create: true };
    }

    XN.views.register("notebook.graph", {
        titleKey: "nb.nav.graph", icon: "graph", section: "main", order: 20, wide: true,
        render: function (ctx) {
            const st = ctx.local;
            st.camera = st.camera || Object.assign({}, CAMERA);
            st.hidden = st.hidden || {};
            st.layers = st.layers || {};
            st.physics = st.physics || {};
            st.categories = st.categories || {};
            st.controls = st.controls || {};
            /* the nodes moved by hand and the places of the forces, kept per shown graph (whole or around a node) until "re-arrange" */
            st.pins = st.pins || {};
            st.places = st.places || {};
            /* the server builds the graph; until it answers (or on a server without the route) the page draws its own */
            if (!nb.graphData && !st.asking) {
                st.asking = true;
                nb.graphLoad().then(function () { st.asking = false; ctx.refresh(); }, function () { st.asking = false; nb.graphData = null; });
            }
            const full = nb.graphModel(st.hidden);
            if (ctx.params[0] !== st.appliedParam) {
                const asked = ctx.params[0];
                st.appliedParam = asked;
                if (asked) {
                    st.selected = asked;
                    st.focus = asked;
                    /* a linked page is never hidden inside its category */
                    if (st.categories.on && full.byId[asked]) { st.categories.open = Object.assign({}, st.categories.open, { [full.byId[asked].kind]: true }); }
                }
            }
            const m = st.focus && full.byId[st.focus] ? around(full, st.focus) : full;
            const narrow = window.innerWidth < 600;
            const width = narrow ? Math.max(320, Math.min(window.innerWidth - 28, 560)) : 1000;
            const height = narrow ? 460 : 720;
            const shown = m === full ? "" : st.focus;
            const pins = (st.pins[shown] = st.pins[shown] || {});
            st.physics.at = (st.places[shown] = st.places[shown] || {});
            const key = m.nodes.map(function (n) { return n.id; }).join(",");
            if (st.key !== key) { st.key = key; st.positions = XN.graphview.layout(m.nodes, m.edges, "xnote-notebook"); st.camera.fitted = false; }

            const info = h("div.stack-l.nb-ginfo");
            let view = null;
            function go(to) {
                /* leaving the view leaves its fullscreen */
                if (st.controls.full) { view.setFullscreen(false); }
                if (to.state) { XN.state.set(to.state); }
                ctx.go(to.href);
            }
            /* a missing page is only created from its button, never by Enter or a double click */
            function open(id) {
                const node = m.nodes.filter(function (n) { return n.id === id; })[0];
                if (node && node.kind !== "missing") { go(target(node)); }
            }
            /* selects a node from the side panel, opening its category first */
            function reveal(node) {
                if (st.categories.on && !st.categories.open[node.kind]) { view.toggleCategory(node.kind); }
                view.select(node.id, true);
                view.focusSelected();
            }
            function drawInfo(id) {
                st.selected = id;
                XN.clear(info);
                const node = m.nodes.filter(function (n) { return n.id === id; })[0];
                if (!node) { info.appendChild(ui.state({ kind: "empty", icon: "graph", title: t("nb.graph.pick"), text: t("nb.graph.hint") })); return; }
                const near = neighbours(m, id);
                const to = target(node);
                info.appendChild(h("div.cluster", XN.icon(node.icon), h("h3.nb-gtitle", node.label)));
                if (node.media) { info.appendChild(h("div.nb-gpic", XN.viewers.thumb(node.media))); }
                info.appendChild(ui.props([
                    { k: t("nb.graph.kind"), v: t("nb.graph.legend." + node.kind) },
                    { k: t("nb.graph.layer"), v: t("nb.graph.layer." + node.layer) },
                    { k: t("nb.graph.links_k"), v: near.length },
                    node.page ? { k: t("nb.wiki.id"), v: node.page.id, mono: true, copy: true } : null,
                ]));
                info.appendChild(h("div.cluster",
                    ui.action({ label: to.create ? t("ui.create") : t("ui.open"), icon: to.create ? "plus" : ICON[node.kind], primary: true, href: to.state ? null : to.href, onClick: to.state ? function () { go(to); } : null }),
                    ui.action({ label: st.focus ? t("nb.graph.show_all") : t("nb.graph.local"), icon: "filter", onClick: function () { st.focus = st.focus ? "" : id; ctx.refresh(); } })));
                info.appendChild(ui.list(near.map(function (n) {
                    return { title: n.label, sub: t("nb.graph.legend." + n.kind), icon: n.icon, onClick: function () { reveal(n); } };
                }), { dense: true }));
            }

            /* legend: the kinds, each one a filter; part of the display options, so it stays in fullscreen */
            const legend = h("div.nb-glegend", { role: "group", "aria-label": t("nb.graph.legend") }, KINDS.map(function (k) {
                return h("button.chip" + (st.hidden[k[0]] ? "" : ".on"), { type: "button", "aria-pressed": st.hidden[k[0]] ? "false" : "true", "data-kind": k[0],
                    onclick: function () { st.hidden[k[0]] = !st.hidden[k[0]]; ctx.refresh(); } }, h("span.nb-key." + k[1] + ".k-" + k[0], { "aria-hidden": "true" }), t("nb.graph.legend." + k[0]));
            }), h("span.small.muted.nb-gcount", t("nb.graph.count", { n: m.nodes.length, e: m.edges.length })));
            const categoryNames = {};
            KINDS.forEach(function (k) { categoryNames[k[0]] = t("nb.graph.legend." + k[0]); });
            /* "re-arrange" also forgets the moves of the other shown graphs */
            function forget() {
                [st.pins, st.places].forEach(function (kept) { Object.keys(kept).forEach(function (k) { if (k !== shown) { delete kept[k]; } }); });
            }

            view = XN.graphview.create({
                nodes: m.nodes, edges: m.edges, positions: st.positions, pins: pins, camera: st.camera, hidden: st.layers, selected: st.selected, width: width, height: height,
                maxLabels: LABELS, edgeFade: true,
                physics: st.physics, categories: st.categories, categoryNames: categoryNames, controls: st.controls, filters: [legend], onRearrange: forget,
                layerNames: LAYERS.map(function (i) { return t("nb.graph.layer." + i); }), ariaLabel: t("nb.graph.aria"), onSelect: drawInfo, onOpen: open,
            });
            drawInfo(st.selected);

            view.el.classList.add("nb-gv");
            return ui.page({ eyebrow: t("mode.notebook"), title: t("nb.nav.graph"), lead: t("nb.graph.lead"), wide: true },
                ui.split({ sidePosition: "right", sideBox: false, sideWidth: "320px", main: ui.panel({ flush: true, title: t("nb.nav.graph"), icon: "graph", footer: t("nb.graph.gesture") }, view.el),
                    side: [ui.panel({ title: t("nb.graph.selection"), icon: "wiki" }, info)] }));
        },
    });
})();
