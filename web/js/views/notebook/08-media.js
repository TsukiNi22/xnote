/* xnote POC - Notebook > Media library: image / GIF / video / audio / PDF / 3D placeholders with their viewer frames.
   Route: #/notebook/media[/<media id>] (id opens the viewer). View id: notebook.media */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;
    const ui = XN.ui;
    const t = XN.t;

    XN.views.register("notebook.media", {
        titleKey: "nb.nav.media", icon: "media", section: "library", order: 10, wide: true, count: function (ctx) { return ctx.data.media.length; },
        render: function (ctx) {
            const st = ctx.local;
            st.type = st.type || "all";
            const grid = h("div");
            const count = h("span");
            function meta(m) { return t("media.type." + m.type) + " - " + XN.util.fmtSize(m.size) + (m.duration ? " - " + XN.util.fmtTime(m.duration) : "") + (m.pages ? " - " + m.pages + " p." : ""); }
            function fill() {
                const q = String(st.q || "").trim();
                XN.clear(grid);
                let list = ctx.data.media.filter(function (m) { return st.type === "all" || m.type === st.type; });
                if (q) { list = XN.search.filter(list, q, { fields: [{ key: "title" }, { key: "tags", weight: 0.8, get: function (m) { return (m.tags || []).join(" "); } }] }); }
                count.textContent = t("nb.media.count", { n: list.length });
                if (!list.length && st.q) { grid.appendChild(ui.state({ kind: "noresults", query: st.q, onClear: function () { st.q = ""; ctx.refresh(); } })); return; }
                if (!list.length) { grid.appendChild(ui.state({ kind: "empty", icon: "media", title: t("nb.media.none"), text: t("nb.media.none_text"), action: { label: t("nb.media.import"), icon: "plus", onClick: function () { ui.toast(t("ui.simulated")); } } })); return; }
                grid.appendChild(h("div.grid.nb-media-grid", { style: { "--min": "190px" } }, list.map(function (m) {
                    return h("button.tile.nb-media", { type: "button", title: m.title, onclick: function () { XN.viewers.open(m); } }, XN.viewers.thumb(m),
                        h("div.title.nb-ellipsis", nb.kit.mark(m.title, q)), h("div.xs.muted", meta(m)));
                })));
            }
            fill();
            const counts = XN.util.groupBy(ctx.data.media, function (m) { return m.type; });
            const types = [{ value: "all", label: t("ui.all") + " " + ctx.data.media.length }].concat(XN.viewers.types.map(function (ty) { return { value: ty, icon: XN.viewers.icon(ty), label: t("media.type." + ty) + " " + (counts[ty] ? counts[ty].length : 0) }; }));
            if (ctx.params[0] && !st.opened) {
                const m = nb.media(ctx.params[0]);
                st.opened = true;
                if (m) { setTimeout(function () { XN.viewers.open(m); }, 0); }
            } else if (!ctx.params[0]) { st.opened = false; }
            const bar = ui.toolbar({ search: { value: st.q || "", placeholder: t("nb.media.search"), onInput: function (v) { st.q = v; fill(); }, items: function () { return ctx.data.media.map(function (m) { return { label: m.title, keywords: (m.tags || []).join(" "), icon: XN.viewers.icon(m.type) }; }); } }, seg: ui.seg(types, st.type, function (v) { st.type = v; ctx.refresh(); }, t("nb.media.filter")), count: count });
            return ui.page({ eyebrow: t("mode.notebook"), title: t("nb.nav.media"), lead: t("nb.media.lead"), wide: true, primary: { label: t("nb.media.import"), icon: "plus", onClick: function () { ui.toast(t("ui.simulated")); } } },
                bar, grid, h("p.muted.xs", t("nb.media.note")));
        },
    });
})();
