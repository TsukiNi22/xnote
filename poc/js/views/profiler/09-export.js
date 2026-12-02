/* xnote POC - Profiler > Export: AI compact (rtk-like text, preview + copy), Markdown (source / rendered preview, copy, download
   through a Blob) and PDF (print stylesheet + window.print()). Scope: the current person (with neighbours, events, sources) or the
   whole case. On a sensitive base a confirmation comes first: the text leaves the protected memory.
   Route: #/profiler/export[/compact|markdown|pdf]. View id: profiler.export */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const pr = XN.profiler;
    const lib = pr.lib;
    const FORMATS = ["compact", "markdown", "pdf"];

    function build(ctx, format, st) {
        const d = ctx.data;
        const scope = st.scope === "case" ? "case" : pr.person().id;
        const o = { scope: scope, lang: XN.i18n.lang, today: pr.today(), sources: st.sources !== false, t: XN.t };
        return format === "compact" ? lib.exportCompact(d, o) : lib.exportMarkdown(d, o);
    }
    function fileName(ctx, st, ext) {
        const base = XN.util.slug(ctx.data.base.name) + "-" + (st.scope === "case" ? "case" : pr.person().id);
        return base + "." + ext;
    }
    /* guard: a sensitive base asks before the text leaves RAM */
    function guarded(action) {
        if (!pr.flags().sensitive) { action(); return; }
        XN.ui.confirm(XN.t("pr.export.sens_title"), XN.t("pr.export.sens_text"), action);
    }
    function download(text, name, mime) {
        const blob = new Blob([text], { type: mime + ";charset=utf-8" });
        const url = URL.createObjectURL(blob);
        const a = document.createElement("a");
        a.href = url;
        a.download = name;
        document.body.appendChild(a);
        a.click();
        a.remove();
        setTimeout(function () { URL.revokeObjectURL(url); }, 1000);
    }
    function stats(text) {
        return XN.t("pr.export.stats", { lines: text.split("\n").length - 1, chars: text.length, tokens: Math.ceil(text.length / 4) });
    }

    XN.views.register("profiler.export", {
        titleKey: "pr.nav.export", icon: "download", section: "analysis", order: 60,
        render: function (ctx) {
            const st = ctx.local;
            if (ctx.params[0] !== st.appliedParam) { st.appliedParam = ctx.params[0]; if (FORMATS.indexOf(ctx.params[0]) >= 0) { st.format = ctx.params[0]; } }
            st.format = st.format || "compact";
            st.scope = st.scope || "person";
            const person = pr.person();
            const text = build(ctx, st.format === "pdf" ? "markdown" : st.format, st);
            const tabs = XN.ui.tabs(FORMATS.map(function (f) { return { value: f, label: XN.t("pr.export.fmt." + f), icon: f === "compact" ? "terminal" : f === "markdown" ? "text" : "pdf" }; }), st.format, function (v) { st.format = v; ctx.refresh(); });
            const scope = h("select", { "aria-label": XN.t("pr.export.scope"), onchange: function (ev) { st.scope = ev.target.value; ctx.refresh(); } },
                h("option", { value: "person", selected: st.scope !== "case" }, XN.t("pr.export.scope_person", { name: person.name })), h("option", { value: "case", selected: st.scope === "case" }, XN.t("pr.export.scope_case")));
            const sources = h("label.small.nowrap", h("input", { type: "checkbox", checked: st.sources !== false, onchange: function (ev) { st.sources = ev.target.checked; ctx.refresh(); } }), " " + XN.t("pr.export.with_sources"));

            let body;
            let actions;
            if (st.format === "compact") {
                body = h("pre.pr-pre", { tabindex: "0", "aria-label": XN.t("pr.export.preview") }, text);
                actions = [h("button.btn.primary", { type: "button", onclick: function () { guarded(function () { XN.util.copyText(text); XN.ui.toast(XN.t("ui.copied")); }); } }, XN.icon("copy"), XN.t("pr.export.copy")),
                    h("button.btn", { type: "button", onclick: function () { guarded(function () { download(text, fileName(ctx, st, "txt"), "text/plain"); }); } }, XN.icon("download"), XN.t("pr.export.download_txt"))];
            } else if (st.format === "markdown") {
                const rendered = h("div.md.pr-md");
                rendered.innerHTML = XN.md.render(text);
                st.view = st.view || "preview";
                body = h("div.stack-l", XN.ui.seg([{ value: "preview", label: XN.t("pr.export.view_rendered") }, { value: "source", label: XN.t("pr.export.view_source") }], st.view, function (v) { st.view = v; ctx.refresh(); }, XN.t("pr.export.preview")),
                    st.view === "source" ? h("pre.pr-pre", { tabindex: "0" }, text) : h("div.card.pr-mdbox", rendered));
                actions = [h("button.btn.primary", { type: "button", onclick: function () { guarded(function () { download(text, fileName(ctx, st, "md"), "text/markdown"); }); } }, XN.icon("download"), XN.t("pr.export.download_md")),
                    h("button.btn", { type: "button", onclick: function () { guarded(function () { XN.util.copyText(text); XN.ui.toast(XN.t("ui.copied")); }); } }, XN.icon("copy"), XN.t("pr.export.copy"))];
            } else {
                const paper = h("article.pr-paper", h("div.md.pr-md"));
                paper.firstChild.innerHTML = XN.md.render(text);
                paper.appendChild(h("footer.pr-paper-foot", ctx.data.base.name + " · " + pr.date(pr.today()) + (pr.flags().sensitive ? " · " + XN.t("pr.export.pdf_sens") : "")));
                body = h("div.stack-l", h("div.callout", XN.t("pr.export.pdf_note")), paper);
                actions = [h("button.btn.primary", { type: "button", onclick: function () { guarded(function () { window.print(); }); } }, XN.icon("pdf"), XN.t("pr.export.print"))];
            }
            return h("div.pr-export", pr.head({ title: XN.t("pr.nav.export"), lead: XN.t("pr.export.lead") }), pr.sensBanner(), tabs,
                h("div.toolbar.no-print", scope, sources, h("span.grow"), h("span.muted.small", stats(text)), actions), body);
        },
    });
})();
