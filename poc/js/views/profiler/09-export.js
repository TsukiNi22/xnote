/* xnote POC - Profiler > Export: AI compact (rtk-like text, preview + copy), Markdown (source / rendered preview, copy, download
   through a Blob), PDF (print stylesheet + window.print()) and an archive (zip, 7z, tar.gz) through the shared dialog
   XN.ui.archiveExport (AES-256 when a password is typed, a plain archive when it is empty). Scope: the current person (with neighbours, events, sources) or the
   whole case. On a sensitive base a confirmation comes first: the text leaves the protected memory.
   Route: #/profiler/export[/compact|markdown|pdf]. View id: profiler.export */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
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
        ui.confirm(XN.t("pr.export.sens_title"), XN.t("pr.export.sens_text"), action);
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
    /* the files an archive of the current scope can hold (everything is readable text: a sensitive base needs a password) */
    function archiveItems(ctx, st) {
        const d = ctx.data;
        const opts = { scope: st.scope === "case" ? "case" : pr.person().id, lang: XN.i18n.lang, today: pr.today(), sources: st.sources !== false, t: XN.t };
        const base = XN.util.slug(d.base.name) + "-" + (st.scope === "case" ? "case" : pr.person().id);
        function item(id, path, data, checked) { return { id: id, label: XN.t("pr.export.item." + id), detail: path, path: path, data: data, clear: true, checked: checked }; }
        const sources = d.sources.map(function (s) { return [s.id, s.reliability, s.date, s.url || s.file || "", s.sha256 || ""].join(","); });
        return [
            item("markdown", base + ".md", lib.exportMarkdown(d, opts), true),
            item("compact", base + ".txt", lib.exportCompact(d, opts), true),
            item("sources", "sources.csv", "id,reliability,date,reference,sha256\n" + sources.join("\n") + "\n", true),
            item("data", "case.json", JSON.stringify({ entities: d.entities, relations: d.relations, timeline: d.timeline, sources: d.sources }, null, 2), false),
        ];
    }
    function openArchive(ctx, st) {
        ui.archiveExport({
            title: XN.t("pr.export.archive_title"), lead: XN.t("pr.export.archive_lead"),
            fileName: XN.util.slug(ctx.data.base.name) + "-" + (st.scope === "case" ? "case" : pr.person().id),
            formats: ["zip", "7z", "tar.gz"], items: archiveItems(ctx, st),
            confirm: function (result, proceed) { guarded(proceed); },
        });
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
            const tabs = { options: FORMATS.map(function (f) { return { value: f, label: XN.t("pr.export.fmt." + f), icon: f === "compact" ? "terminal" : f === "markdown" ? "text" : "pdf" }; }), value: st.format, onChange: function (v) { st.format = v; ctx.refresh(); } };
            const scope = h("select", { "aria-label": XN.t("pr.export.scope"), onchange: function (ev) { st.scope = ev.target.value; ctx.refresh(); } },
                h("option", { value: "person", selected: st.scope !== "case" }, XN.t("pr.export.scope_person", { name: person.name })), h("option", { value: "case", selected: st.scope === "case" }, XN.t("pr.export.scope_case")));
            const sources = h("label.small.nowrap", h("input", { type: "checkbox", checked: st.sources !== false, onchange: function (ev) { st.sources = ev.target.checked; ctx.refresh(); } }), " " + XN.t("pr.export.with_sources"));
            const copy = function (primary) { return { label: XN.t("pr.export.copy"), icon: "copy", primary: primary, onClick: function () { guarded(function () { XN.util.copyText(text); ui.toast(XN.t("ui.copied")); }); } }; };

            let body;
            let primary;
            let secondary = [];
            let title = XN.t("pr.export.preview");
            if (st.format === "compact") {
                body = h("pre.pr-pre", { tabindex: "0", "aria-label": XN.t("pr.export.preview") }, text);
                primary = copy(true);
                secondary = [{ label: XN.t("pr.export.download_txt"), icon: "download", onClick: function () { guarded(function () { download(text, fileName(ctx, st, "txt"), "text/plain"); }); } }];
            } else if (st.format === "markdown") {
                const rendered = h("div.md.pr-md");
                XN.md.mount(rendered, text, { idPrefix: "x-" });
                st.view = st.view || "preview";
                body = st.view === "source" ? h("pre.pr-pre", { tabindex: "0" }, text) : h("div.pr-mdbox", rendered);
                primary = { label: XN.t("pr.export.download_md"), icon: "download", primary: true, onClick: function () { guarded(function () { download(text, fileName(ctx, st, "md"), "text/markdown"); }); } };
                secondary = [copy(false)];
            } else {
                const paper = h("article.pr-paper", h("div.md.pr-md"));
                XN.md.mount(paper.firstChild, text, { idPrefix: "x-" });
                paper.appendChild(h("footer.pr-paper-foot", ctx.data.base.name + " · " + pr.date(pr.today()) + (pr.flags().sensitive ? " · " + XN.t("pr.export.pdf_sens") : "")));
                body = h("div.stack-l", h("div.callout", XN.t("pr.export.pdf_note")), paper);
                primary = { label: XN.t("pr.export.print"), icon: "pdf", primary: true, onClick: function () { guarded(function () { window.print(); }); } };
            }
            if (ui.archiveExport) { secondary = secondary.concat([{ label: XN.t("pr.export.archive"), icon: "archive", onClick: function () { openArchive(ctx, st); } }]); }
            const view = st.format === "markdown" ? ui.seg([{ value: "preview", label: XN.t("pr.export.view_rendered") }, { value: "source", label: XN.t("pr.export.view_source") }], st.view, function (v) { st.view = v; ctx.refresh(); }, XN.t("pr.export.preview")) : null;
            const bar = ui.toolbar({ filters: [scope, sources], seg: view, count: stats(text), actions: [] });
            return h("div.pr-export", pr.page({ title: XN.t("pr.nav.export"), lead: XN.t("pr.export.lead"), tabs: tabs, primary: primary, secondary: secondary }, bar,
                ui.panel({ title: title, icon: st.format === "pdf" ? "pdf" : "text", flush: st.format !== "pdf" }, body)));
        },
    });
})();
