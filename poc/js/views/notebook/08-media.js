/* xnote POC - Notebook > Media library: image / GIF / video / audio / PDF / 3D placeholders with their viewer frames.
   Route: #/notebook/media[/<media id>] (id opens the viewer). View id: notebook.media */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;

    XN.views.register("notebook.media", {
        titleKey: "nb.nav.media", icon: "media", section: "library", order: 10, wide: true, count: function (ctx) { return ctx.data.media.length; },
        render: function (ctx) {
            const st = ctx.local;
            st.type = st.type || "all";
            const grid = h("div.grid", { style: { "--min": "190px" } });
            function fill() {
                const key = XN.search.core.fold(st.q || "");
                XN.clear(grid);
                const list = ctx.data.media.filter(function (m) {
                    return (st.type === "all" || m.type === st.type) && (!key || XN.search.core.fold(m.title + " " + (m.tags || []).join(" ")).indexOf(key) >= 0);
                });
                if (!list.length) { grid.appendChild(XN.ui.empty(XN.t("nb.media.none"), "media")); return; }
                list.forEach(function (m) {
                    grid.appendChild(h("button.tile", { type: "button", onclick: function () { XN.viewers.open(m); } }, XN.viewers.thumb(m),
                        h("div.title", { style: { overflow: "hidden", textOverflow: "ellipsis", whiteSpace: "nowrap" } }, m.title),
                        h("div.xs.muted", XN.t("media.type." + m.type) + " · " + XN.util.fmtSize(m.size) + (m.duration ? " · " + XN.util.fmtTime(m.duration) : "") + (m.pages ? " · " + m.pages + " p." : ""))));
                });
            }
            fill();
            const counts = XN.util.groupBy(ctx.data.media, function (m) { return m.type; });
            const types = [{ value: "all", label: XN.t("ui.all") + " " + ctx.data.media.length }].concat(XN.viewers.types.map(function (t) { return { value: t, icon: XN.viewers.icon(t), label: XN.t("media.type." + t) + " " + (counts[t] ? counts[t].length : 0) }; }));
            if (ctx.params[0] && !st.opened) {
                const m = nb.media(ctx.params[0]);
                st.opened = true;
                if (m) { setTimeout(function () { XN.viewers.open(m); }, 0); }
            } else if (!ctx.params[0]) { st.opened = false; }
            return h("div", XN.ui.pageHeader({ eyebrow: XN.t("mode.notebook"), title: XN.t("nb.nav.media"), lead: XN.t("nb.media.lead"),
                    actions: h("button.btn.primary", { type: "button", onclick: function () { XN.ui.toast(XN.t("ui.simulated")); } }, XN.icon("plus"), XN.t("nb.media.import")) }),
                h("div.toolbar", XN.ui.seg(types, st.type, function (v) { st.type = v; ctx.refresh(); }, XN.t("nb.media.filter")),
                    h("input", { type: "search", class: "grow", placeholder: XN.t("nb.media.search"), "aria-label": XN.t("nb.media.search"), value: st.q || "", oninput: XN.util.debounce(function (ev) { st.q = ev.target.value; fill(); }, 150) })),
                grid, h("div.callout", XN.t("nb.media.note")));
        },
    });
})();
