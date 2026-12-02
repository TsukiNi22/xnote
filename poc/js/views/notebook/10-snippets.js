/* xnote POC - Notebook > Code snippets with a small syntax highlighter and a copy button.
   Route: #/notebook/snippets[/<id>]. View id: notebook.snippets */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;

    function newSnippet(ctx) {
        const title = h("input", { type: "text", style: { width: "100%" } });
        const lang = h("select", XN.hl.languages().map(function (l) { return h("option", { value: l }, l); }));
        const code = h("textarea", { rows: 8, style: { fontFamily: "var(--mono)" } });
        XN.ui.modal({ title: XN.t("nb.snip.new"), width: 560, body: h("div.stack", XN.ui.field(XN.t("nb.snip.title"), title), XN.ui.field(XN.t("nb.snip.lang"), lang), XN.ui.field(XN.t("nb.snip.code"), code)),
            actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("ui.save"), primary: true, onClick: function () {
                const sn = { id: XN.util.uid("s"), title: title.value.trim() || XN.t("nb.snip.untitled"), lang: lang.value, tags: [], desc: "", code: code.value };
                ctx.data.snippets.unshift(sn); nb.touch(); XN.router.go(XN.router.href("notebook.snippets", sn.id));
            } }] });
    }

    XN.views.register("notebook.snippets", {
        titleKey: "nb.nav.snippets", icon: "code", section: "library", order: 30, wide: true, count: function (ctx) { return ctx.data.snippets.length; },
        render: function (ctx) {
            const st = ctx.local;
            const all = ctx.data.snippets;
            const sel = XN.util.byId(all, ctx.params[0] || st.sel) || all[0];
            st.sel = sel.id;
            const langs = Array.from(new Set(all.map(function (s) { return s.lang; }))).sort();
            const key = XN.search.core.fold(st.q || "");
            const shown = all.filter(function (s) { return (!st.lang || s.lang === st.lang) && (!key || XN.search.core.fold(s.title + " " + s.tags.join(" ") + " " + s.desc).indexOf(key) >= 0); });
            const side = h("div.split-side",
                h("input", { type: "search", placeholder: XN.t("nb.snip.search"), "aria-label": XN.t("nb.snip.search"), value: st.q || "", style: { width: "calc(100% - 16px)", margin: "8px" }, onchange: function (ev) { st.q = ev.target.value; ctx.refresh(); } }),
                h("div.cluster", { style: { padding: "0 8px 6px" } }, langs.map(function (l) { return h("button.chip" + (st.lang === l ? ".on" : ""), { type: "button", onclick: function () { st.lang = st.lang === l ? null : l; ctx.refresh(); } }, l); })),
                h("ul.list", shown.map(function (s) { return h("li", h("a.row" + (s.id === sel.id ? ".on" : ""), { href: XN.router.href("notebook.snippets", s.id) }, XN.icon("code"), h("span.text", h("div.title", s.title), h("div.sub", s.lang + (s.desc ? " - " + s.desc : ""))))); })));
            const pre = h("pre", h("code"));
            pre.firstChild.innerHTML = XN.hl.highlight(sel.code, sel.lang);
            pre.setAttribute("tabindex", "0");
            const lines = sel.code.split("\n").length;
            const main = h("div.split-main", h("section.card", h("div.card-head", h("h2", sel.title),
                h("button.btn", { type: "button", onclick: function () { XN.util.copyText(sel.code); XN.ui.toast(XN.t("ui.copied")); } }, XN.icon("copy"), XN.t("ui.copy"))),
                h("div.cluster.small.muted", XN.ui.badge(sel.lang, "accent"), h("span", XN.t("nb.snip.lines", { n: lines })), sel.tags.map(function (t) { return XN.ui.chip("#" + t); })), sel.desc ? h("p", sel.desc) : null, pre));
            return h("div", XN.ui.pageHeader({ eyebrow: XN.t("mode.notebook"), title: XN.t("nb.nav.snippets"), lead: XN.t("nb.snip.lead"),
                actions: h("button.btn.primary", { type: "button", onclick: function () { newSnippet(ctx); } }, XN.icon("plus"), XN.t("nb.snip.new")) }), h("div.split", side, main));
        },
    });
})();
