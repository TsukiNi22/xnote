/* xnote POC - Notebook > Code snippets with a small syntax highlighter and a copy button.
   Search + language filter + list on the left, the code of the selected snippet on the right.
   Route: #/notebook/snippets[/<id>]. View id: notebook.snippets */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const nb = XN.notebook;
    const t = XN.t;

    function newSnippet(ctx) {
        const title = h("input", { type: "text" });
        const lang = h("select", XN.hl.languages().map(function (l) { return h("option", { value: l }, l); }));
        const code = h("textarea", { rows: 8, class: "mono" });
        ui.modal({ title: t("nb.snip.new"), width: 560, body: h("div.stack", ui.field(t("nb.snip.title"), title, { required: true }), ui.field(t("nb.snip.lang"), lang), ui.field(t("nb.snip.code"), code)),
            actions: [{ label: t("ui.cancel") }, { label: t("ui.save"), primary: true, onClick: function () {
                const sn = { id: XN.util.uid("s"), title: title.value.trim() || t("nb.snip.untitled"), syntax: lang.value, tags: [], desc: "", code: code.value };
                ctx.data.snippets.unshift(sn); nb.touch(); XN.router.go(XN.router.href("notebook.snippets", sn.id));
            } }] });
    }

    function askDelete(ctx, sn) {
        ui.confirmDanger(t("nb.snip.delete_title", { title: sn.title }), t("nb.snip.delete_text"), function () {
            ctx.data.snippets.splice(ctx.data.snippets.indexOf(sn), 1);
            nb.touch(); ui.toast(t("nb.snip.deleted")); ctx.go(XN.router.href("notebook.snippets"));
        });
    }

    XN.views.register("notebook.snippets", {
        titleKey: "nb.nav.snippets", icon: "code", section: "library", order: 30, wide: true, count: function (ctx) { return ctx.data.snippets.length; },
        render: function (ctx) {
            const st = ctx.local;
            const all = ctx.data.snippets;
            const addBtn = { label: t("nb.snip.new"), icon: "plus", onClick: function () { newSnippet(ctx); } };
            if (!all.length) {
                return ui.page({ eyebrow: t("mode.notebook"), title: t("nb.nav.snippets"), lead: t("nb.snip.lead"), wide: true, primary: addBtn },
                    ui.state({ kind: "empty", icon: "code", title: t("nb.snip.none"), text: t("nb.snip.none_text"), action: addBtn }));
            }
            const sel = XN.util.byId(all, ctx.params[0] || st.sel) || all[0];
            st.sel = sel.id;
            const langs = Array.from(new Set(all.map(function (s) { return s.syntax; }))).sort();
            const listBox = h("div");
            const count = h("span.muted.xs");
            function fillList() {
                const key = XN.search.core.fold(st.q || "");
                const q = String(st.q || "").trim();
                const inLang = all.filter(function (s) { return !st.lang || s.syntax === st.lang; });
                const shown = XN.searchApi.rank({ id: "nb.snippets", kinds: "snippets", q: q, list: inLang, idOf: function (s) { return s.id; },
                    local: function () { return inLang.filter(function (s) { return !key || XN.search.core.fold(s.title + " " + s.tags.join(" ") + " " + s.desc).indexOf(key) >= 0; }); },
                    redraw: function () { if (String(st.q || "").trim() === q && listBox.isConnected !== false) { fillList(); } } });
                count.textContent = t("nb.snip.count", { n: shown.length });
                XN.clear(listBox);
                listBox.appendChild(ui.list(shown.map(function (s) { return { icon: "code", title: s.title, sub: s.desc || s.tags.map(function (x) { return "#" + x; }).join(" "), badge: ui.tag(s.syntax, "accent"), selected: s.id === sel.id, href: XN.router.href("notebook.snippets", s.id) }; }),
                    { dense: true, query: st.q || st.lang || "", onClear: function () { st.q = ""; st.lang = null; ctx.refresh(); } }));
            }
            fillList();
            const chips = h("div.cluster.nb-chips", langs.map(function (l) { return h("button.chip" + (st.lang === l ? ".on" : ""), { type: "button", "aria-pressed": st.lang === l ? "true" : "false", onclick: function () { st.lang = st.lang === l ? null : l; ctx.refresh(); } }, l); }));
            const side = h("div.nb-side-pad", h("div.nb-side-bar", ui.searchField({ server: { field: "word", kinds: "snippets", mode: "notebook" }, value: st.q || "", placeholder: t("nb.snip.search"), onInput: function (v) { st.q = v; fillList(); } }), count), chips, listBox);

            const pre = h("pre.nb-code", { tabindex: "0" }, h("code"));
            pre.firstChild.innerHTML = XN.hl.highlight(sel.code, sel.syntax);
            const lines = sel.code.split("\n").length;
            const main = ui.panel({ title: sel.title, icon: "code", actions: [{ label: t("ui.copy"), icon: "copy", primary: true, onClick: function () { XN.util.copyText(sel.code); ui.toast(t("ui.copied")); } }],
                footer: [h("span.grow", t("nb.snip.delete_hint")), ui.action({ label: t("hist.button"), icon: "clock", ghost: true, sm: true, onClick: function () { nb.openHistory("snippets", sel.id, sel.title, ctx); } }), ui.action({ label: t("ui.delete"), icon: "trash", danger: true, sm: true, onClick: function () { askDelete(ctx, sel); } })] },
                ui.props([{ k: t("nb.snip.lang"), v: ui.tag(sel.syntax, "accent") }, { k: t("nb.snip.lines_k"), v: t("nb.snip.lines", { n: lines }) }, { k: t("nb.wiki.tags"), v: sel.tags.length ? sel.tags.map(function (x) { return "#" + x; }).join(" ") : "-" }, { k: t("nb.wiki.id"), v: sel.id, mono: true, copy: true }]),
                sel.desc ? h("p", sel.desc) : null, pre);
            return ui.page({ eyebrow: t("mode.notebook"), title: t("nb.nav.snippets"), lead: t("nb.snip.lead"), wide: true, primary: addBtn }, ui.split({ sideWidth: "320px", side: side, main: main }));
        },
    });
})();
