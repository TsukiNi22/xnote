/* xnote POC - styles page: the "Components" tab. One section per shared component of the POC, with the same layout as the GUI styles
   (heading, text, API, one frame per theme). Each frame is components.html: the POC stylesheets would clash with the ones of this page. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const t = function (k, p) { return XN.t(k, p); };
    const C = (XN.components = {});

    /* id -> frame height (px) and the API shown under the heading */
    C.LIST = [
        { id: "search", height: 600, api: "XN.ui.searchField · XN.ui.completion · XN.search.markNodes" },
        { id: "palette", height: 620, api: "XN.palette.open · addSource · addAction" },
        { id: "link", height: 640, api: "XN.ui.link · XN.links.fixture" },
        { id: "content", height: 600, api: "XN.ui.content · XN.ui.langTag · XN.ui.langEditor" },
        { id: "author", height: 460, api: "XN.ui.authorField · XN.ui.editedBy" },
        { id: "archive", height: 880, api: "XN.ui.archiveExport" },
        { id: "rating", height: 250, api: ".rating .star.on · --star" },
        { id: "graph", height: 780, api: "XN.graphview.create · XN.graphview.turntable · .gv-*" },
    ];
    C.IDS = C.LIST.map(function (c) { return c.id; });

    C.src = function (id, theme, lang) {
        return "styles/components.html?c=" + id + "&theme=" + theme + "&lang=" + lang + "&mode=notebook&level=open";
    };

    C.section = function (id) {
        const def = C.LIST.filter(function (c) { return c.id === id; })[0];
        return h("section.gui-sec", { id: "cmp-" + id },
            h("header.sec-head", h("h2", t("cmp." + id + ".name")), h("p.lead", t("cmp." + id + ".desc")), h("p.src.mono", def.api)),
            h("div.gui-frames", XN.gui.THEMES.map(function (th) {
                return h("figure.frame", h("figcaption", t("pg.theme." + th)),
                    h("iframe.cmp-frame", { src: C.src(id, th, XN.i18n.lang), title: t("cmp." + id + ".name") + " - " + t("pg.theme." + th), loading: "lazy", style: { height: def.height + "px" } }));
            })));
    };
})();
