/* xnote POC - styles page: the content of one component frame (components.html?c=<id>). Every widget is the real shared component of the
   POC (js/core), with fake data; the overlays (palette, link card, completion, archive dialog) are opened at load without taking the focus
   of the styles page, and a button opens them again once closed. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const t = function (k, p) { return XN.t(k, p); };
    const D = (XN.cmpDemo = {});

    D.IDS = ["search", "palette", "link", "content", "author", "archive", "rating", "graph"];
    const after = []; // run once the demo is in the page: popups need their anchor in the document

    function block(title) {
        const kids = Array.prototype.slice.call(arguments, 1);
        return h("section.cmp-block", h("h2", title), kids);
    }
    function type(input, text) {
        input.value = text;
        input.dispatchEvent(new Event("input", { bubbles: true }));
    }
    /* opening a widget must not move the focus nor the scroll of the page that holds the frames (scrollIntoView in a frame scrolls it too) */
    D.quietly = function (fn) {
        const calls = [[window.HTMLElement, "focus"], [window.Element, "scrollIntoView"]].filter(function (c) { return !!c[0]; }).map(function (c) {
            const proto = c[0].prototype;
            const own = Object.getOwnPropertyDescriptor(proto, c[1]);
            proto[c[1]] = function () {};
            return function () { if (own) { Object.defineProperty(proto, c[1], own); } else { delete proto[c[1]]; } };
        });
        try { fn(); } finally { calls.forEach(function (restore) { restore(); }); }
    };
    function opener(label, open) {
        return ui.action({ label: label, onClick: open });
    }

    /* ---------- search field, completion, highlighted matches ---------- */
    function search() {
        const items = [
            { label: t("cmp.item.tide"), sub: t("cmp.item.tide_sub"), icon: "wiki", source: t("cmp.src.wiki") },
            { label: t("cmp.item.tidal"), sub: t("cmp.item.tidal_sub"), icon: "journal", source: t("cmp.src.journal") },
            { label: t("cmp.item.sensor"), sub: t("cmp.item.sensor_sub"), icon: "tasks", source: t("cmp.src.tasks") },
            { label: "tides.example.org", sub: "https://tides.example.org/log", icon: "globe", source: t("cmp.src.web") },
        ];
        const field = ui.searchField({ label: t("cmp.search.label"), placeholder: t("cmp.search.label"), items: items,
            onPick: function (item) { ui.toast(t("cmp.picked", { name: item.label })); } });
        const query = t("cmp.search.query");
        after.push(function () { type(field.querySelector("input"), query); });
        const room = block(t("cmp.search.popup"), field);
        room.classList.add("cmp-room");
        return [room, block(t("cmp.search.marks", { query: query }),
            ui.list(items.map(function (it) { return { title: it.label, sub: it.sub, icon: it.icon, meta: it.source }; }), { query: query }))];
    }

    /* ---------- command palette ---------- */
    function doc(id, section, title, meta, icon, body, tags) {
        return { id: id, section: section, title: title, meta: meta, icon: icon, tags: tags || [], fields: { title: title, body: body || "" }, run: function () { ui.toast(t("cmp.picked", { name: title })); } };
    }
    function palette() {
        XN.modes.register({ id: "notebook", titleKey: "mode.notebook", icon: "wiki", defaultView: "home", levels: ["open"], defaultLevel: "open" });
        XN.data.register("notebook", {});
        XN.search.register("notebook", function () {
            return [
                doc("p1", "pages", t("cmp.item.tide"), t("cmp.src.wiki"), "wiki", t("cmp.pal.body"), ["tide", "sensor"]),
                doc("p2", "pages", t("cmp.item.tidal"), t("cmp.src.journal"), "journal", t("cmp.item.tidal_sub"), ["tide"]),
                doc("p3", "pages", t("cmp.item.sensor"), t("cmp.src.tasks"), "tasks", t("cmp.item.sensor_sub")),
            ];
        });
        XN.palette.addSource(function () { return [doc("s1", "settings", t("cmp.pal.setting"), t("cmp.src.settings"), "settings", "", [])]; });
        const open = function () { XN.palette.open(t("cmp.search.query")); };
        after.push(open);
        return [block(t("cmp.pal.state"), opener(t("cmp.reopen"), open))];
    }

    /* ---------- links: one per status, and the preview card ---------- */
    const LINKS = [
        ["ok", "https://docs.example.org/tide-gauge", { state: "ok", snapshot: "20260614083000" }],
        ["redirect", "https://pages.example.com/calibration", { state: "redirect", snapshot: null }],
        ["slow", "https://archive.example.org/measures", { state: "slow", snapshot: null, ms: 8400 }],
        ["gone", "https://forum.example.com/topic/sensor-drift", { state: "gone", snapshot: null }],
        ["dead", "https://station.example/live", { state: "dead", snapshot: null }],
        ["archived", "https://blog.example.com/2024/tide-notes", { state: "gone", snapshot: "20260302101500" }],
    ];
    function link() {
        let shown = null;
        const rows = LINKS.map(function (row) {
            XN.links.fixture(row[1], row[2]);
            const node = ui.link(row[1], row[0] === "archived" ? { onReplace: function (url) { ui.toast(url); } } : {});
            if (row[0] === "archived") { shown = node; }
            return [h("dt", t("cmp.link." + row[0])), h("dd", node)];
        });
        const card = block(t("cmp.link.statuses"), h("dl.cmp-links", rows));
        card.classList.add("cmp-room");
        /* the card of the last link (the one with a snapshot), opened as a focus would open it */
        after.push(function () { shown.querySelector(".xl-a").dispatchEvent(new Event("focus")); });
        return [block(t("cmp.link.options"),
            h("div.cmp-row", ui.link(LINKS[0][1], { label: t("cmp.link.quiet"), quietOk: true }), ui.link(LINKS[3][1], { label: t("cmp.link.no_tag"), tag: false }))), card];
    }

    /* ---------- multi-language content ---------- */
    function content() {
        const only = { en: t("cmp.content.only_en") };
        const both = { en: "Tide gauge maintenance", fr: "Entretien du marégraphe" };
        return [
            block(t("cmp.content.read"),
                h("div", ui.content(both, { lang: "fr" })),
                h("div", ui.content(only, { lang: "fr" })),
                h("div.cmp-row", h("span.muted.small", t("cmp.content.tag")), ui.langTag(XN.content.pick(only, "fr")))),
            block(t("cmp.content.editor"), ui.langEditor({ label: t("cmp.content.title"), value: { en: "Tide gauge maintenance" } })),
            block(t("cmp.content.multiline"), ui.langEditor({ label: t("cmp.content.body"), value: { en: t("cmp.pal.body"), fr: "" }, multiline: true, rows: 3 })),
            block(t("cmp.content.universal"), ui.langEditor({ label: t("cmp.content.media"), value: { universal: "tide-gauge.glb" } })),
        ];
    }

    /* ---------- author ---------- */
    function author() {
        const field = ui.authorField({ value: "S", names: ["Sam Sample", "Robin Sample"] });
        after.push(function () { type(field.input || field.querySelector("input"), "S"); });
        const room = block(t("cmp.author.field"), field);
        room.classList.add("cmp-room");
        return [block(t("cmp.author.edited"),
            h("div", ui.editedBy({ author: "Alex Example", date: XN.util.addDays(XN.util.today(), -4) })),
            h("div", ui.editedBy({ date: XN.util.addDays(XN.util.today(), -30) }))), room];
    }

    /* ---------- archive export dialog ---------- */
    function archiveItems() {
        return [
            { id: "index", label: t("cmp.arc.index"), detail: t("cmp.arc.index_detail"), size: 18400, required: true },
            { id: "notes", label: t("cmp.arc.notes"), detail: t("cmp.arc.notes_detail"), size: 246000, clear: true },
            { id: "files", label: t("cmp.arc.files"), detail: t("cmp.arc.files_detail"), size: 4850000 },
            { id: "history", label: t("cmp.arc.history"), size: 92000, checked: false },
        ];
    }
    function archive() {
        const open = function (sensitive) {
            ui.archiveExport({ title: t("cmp.arc.title"), lead: t("cmp.arc.lead"), fileName: "demo-export", items: archiveItems(), sensitive: sensitive });
        };
        after.push(function () { open(true); });
        return [block(t("cmp.arc.state"), h("div.cmp-row", opener(t("cmp.arc.sensitive"), function () { open(true); }), opener(t("cmp.arc.plain"), function () { open(false); })))];
    }

    /* ---------- rating stars ---------- */
    function stars(value, onSet) {
        const label = t("cmp.rating.label");
        const box = h("span.rating", { role: onSet ? "group" : "img", "aria-label": label + ": " + value + " / 5" });
        for (let i = 1; i <= 5; i += 1) {
            const cls = i <= value ? ".star.on" : ".star";
            box.appendChild(onSet
                ? h("button" + cls, { type: "button", "aria-label": i + " / 5", "aria-pressed": i <= value ? "true" : "false", onclick: onSet.bind(null, i) }, XN.icon("star"))
                : h("span" + cls, XN.icon("star")));
        }
        return box;
    }
    function rating() {
        const live = h("span");
        function set(value) {
            const at = Array.prototype.indexOf.call(live.querySelectorAll("button"), document.activeElement);
            XN.clear(live);
            live.appendChild(stars(value, set));
            if (at >= 0) { live.querySelectorAll("button")[at].focus(); }
        }
        set(3);
        const fav = h("button.btn", { type: "button", "aria-pressed": "true", onclick: function () { fav.setAttribute("aria-pressed", fav.getAttribute("aria-pressed") === "true" ? "false" : "true"); } },
            XN.icon("star"), t("cmp.rating.favourite"));
        return [
            block(t("cmp.rating.editable"), live),
            block(t("cmp.rating.read"), h("div.cmp-row", stars(5), stars(2), stars(0))),
            block(t("cmp.rating.favourites"), h("div.cmp-row", fav, h("span.is-gold", XN.icon("star"), " ", t("cmp.rating.gold")))),
        ];
    }

    /* ---------- layered graph (Profiler, reused by the Notebook) and the simulated 3D model ---------- */
    function graphData() {
        const node = function (id, label, layer, kind, shape, icon, badge) { return { id: id, label: label, layer: layer, kind: kind, shape: shape, icon: icon, badge: badge || "", title: label }; };
        const edge = function (from, to, label, weak) { return { from: from, to: to, label: label, weak: !!weak }; };
        return {
            nodes: [
                node("alex", "Alex Example", 0, "person", "circle", "user"), node("works", "Sample Works", 0, "org", "square", "building"),
                node("sam", "Sam Sample", 1, "person", "circle", "user"), node("depot", t("cmp.graph.depot"), 1, "place", "diamond", "pin", "3D"),
                node("mail", "alex@example.org", 1, "digital", "hex", "mail"), node("photo", "photo-042.jpg", 2, "media", "square", "image"),
                node("dir", "directory.example", 2, "source", "square", "globe"),
            ],
            edges: [
                edge("alex", "works", t("cmp.graph.works_at")), edge("alex", "sam", t("cmp.graph.knows")), edge("alex", "mail", t("cmp.graph.uses")), edge("works", "depot", t("cmp.graph.rents")),
                edge("sam", "depot", t("cmp.graph.seen_at"), true), edge("depot", "photo", ""), edge("mail", "dir", ""), edge("works", "dir", "", true),
            ],
        };
    }
    function graphOf(mode, selected) {
        const data = graphData();
        return XN.graphview.create({
            nodes: data.nodes, edges: data.edges, selected: selected, width: 560, height: 420, ariaLabel: t("cmp.graph." + mode),
            layerNames: [t("cmp.graph.layer_main"), t("cmp.graph.layer_related"), t("cmp.graph.layer_evidence")],
            camera: { mode: mode, yaw: mode === "flat" ? 0 : -18, tilt: 52, zoom: 1, panX: 0, panY: 0, fitted: false },
        }).el;
    }
    function graph() {
        const model = XN.graphview.turntable("warehouse", 240);
        return [
            h("div.cmp-graphs", block(t("cmp.graph.flat"), graphOf("flat", "alex")), block(t("cmp.graph.layers"), graphOf("layers", ""))),
            block(t("cmp.graph.model"), model.el, h("div.cmp-row", ui.tag("3D", "accent"), h("span.muted.small", t("cmp.graph.model_note")),
                ui.action({ label: t("cmp.graph.spin"), icon: "refresh", sm: true, onClick: function () { model.toggle(); } }))),
        ];
    }

    const BUILD = { search: search, palette: palette, link: link, content: content, author: author, archive: archive, rating: rating, graph: graph };

    D.build = function (id, host) {
        after.length = 0;
        const name = D.IDS.indexOf(id) >= 0 ? id : D.IDS[0];
        BUILD[name]().forEach(function (node) { host.appendChild(node); });
        D.quietly(function () { after.forEach(function (fn) { fn(); }); });
    };

    D.boot = function () {
        const host = document.getElementById("demo");
        if (!host) { return; }
        let id = "";
        try { id = new URLSearchParams(window.location.search).get("c") || ""; } catch (e) { /* the first component */ }
        document.documentElement.setAttribute("data-theme", XN.state.get("theme"));
        XN.i18n.set(XN.state.get("lang"));
        XN.clear(host);
        D.build(id, host);
    };
    if (window.location && window.location.search) { D.boot(); }
})();
