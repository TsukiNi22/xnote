/* xnote POC - Profiler > Answer: type a keyword (birth, address, phone, employer...) and the answer of the CURRENT person appears
   at once, with its source and reliability. Ready answers are chips. Uses the local data only: no network.
   Route: #/profiler/answer[/<query>]. View id: profiler.answer */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const pr = XN.profiler;
    const lib = pr.lib;

    function valueText(it) {
        if (it.kind === "birth") { return pr.date(it.value); }
        if (it.kind === "age") { return XN.t("pr.age", { n: it.value }); }
        if (it.kind === "last" && it.eventId) { const t = lib.byId(pr.data().timeline, it.eventId); return t ? pr.pick(t.title) : it.value; }
        return it.value;
    }
    function noteText(it) {
        if (!it.note) { return ""; }
        if (it.kind === "contacts" || it.kind === "employer" || it.kind === "web") { return pr.relLabel(it.note); }
        if (it.kind === "job") { return XN.t("pr.answer.was", { value: it.note }); }
        if (it.kind === "age") { return ""; }
        return it.note;
    }

    /* one kind of answer = one table: the value (copyable), its reliability, its source, its date and the note */
    function kindTable(items) {
        const person = pr.person();
        return ui.panel({ flush: true }, ui.table({
            caption: XN.t("pr.nav.answer"), rows: items, rowId: function (it) { return items.indexOf(it); },
            cols: [
                { key: "value", label: XN.t("pr.sheet.value"), render: function (it) {
                    const ent = it.entityId ? pr.entity(it.entityId) : null;
                    return h("div.pr-valcell", h("span.pr-ans-text", valueText(it)), pr.sensMark(), ui.copyButton(String(valueText(it)), XN.t("pr.sheet.value")),
                        ent && ent.id !== person.id && ent.name !== valueText(it) ? pr.entityLink(ent) : null);
                } },
                { key: "rel", label: XN.t("pr.sheet.reliability"), render: function (it) { return pr.relBadge(it.reliability); } },
                { key: "src", label: XN.t("pr.sheet.source"), render: function (it) { return it.source ? pr.sourceChip(it.source) : "-"; } },
                { key: "date", label: XN.t("pr.sheet.date"), render: function (it) { return it.date ? h("span.nowrap", pr.date(it.date)) : "-"; } },
                { key: "note", label: XN.t("pr.answer.note"), render: function (it) { return h("span.muted.small", [noteText(it), it.author].filter(Boolean).join(" · ") || "-"); } },
            ],
        }));
    }

    XN.views.register("profiler.answer", {
        titleKey: "pr.nav.answer", icon: "bolt", section: "analysis", order: 50,
        render: function (ctx) {
            const d = ctx.data;
            const st = ctx.local;
            const person = pr.person();
            if (ctx.params[0] !== st.appliedParam) { st.appliedParam = ctx.params[0]; if (ctx.params[0]) { st.q = ctx.params[0]; } }
            st.q = st.q || "";
            const out = h("div", { "aria-live": "polite" });
            const input = h("input", { type: "search", class: "pr-ans-input", "aria-label": XN.t("pr.answer.input"), placeholder: XN.t("pr.answer.placeholder"), value: st.q, autocomplete: "off", spellcheck: "false" });
            function draw() {
                XN.clear(out);
                const q = input.value.trim();
                st.q = input.value;
                if (!q) { out.appendChild(ui.state({ kind: "empty", icon: "bolt", title: XN.t("pr.answer.hint_title"), text: XN.t("pr.answer.hint", { name: person.name }) })); return; }
                const res = lib.answer(d, person, q, { today: pr.today() });
                if (!res.items.length) { out.appendChild(ui.state({ kind: "empty", icon: "search", title: XN.t("pr.answer.none_title"), text: XN.t("pr.answer.none", { name: person.name, q: q }) })); return; }
                const order = res.kinds.length ? res.kinds : ["field"];
                order.forEach(function (k) {
                    const items = res.items.filter(function (it) { return it.kind === k; });
                    if (!items.length) { return; }
                    out.appendChild(h("div.sec", h("div.sec-head", h("h3", k === "field" ? XN.t("pr.answer.fields") : XN.t("pr.answer.kind." + k)), ui.tag(String(items.length))), kindTable(items)));
                });
                if (!res.kinds.length) { return; }
                const missing = res.kinds.filter(function (k) { return !res.items.some(function (it) { return it.kind === k; }); });
                missing.forEach(function (k) { out.appendChild(h("div.callout", h("b", XN.t("pr.answer.kind." + k)), " - " + XN.t("pr.answer.unknown", { name: person.name }))); });
            }
            input.addEventListener("input", draw);
            const ready = lib.readyKinds(d, person, pr.today());
            const chips = h("div.pr-chips", { role: "group", "aria-label": XN.t("pr.answer.ready") }, h("span.muted.xs", XN.t("pr.answer.ready")), ready.map(function (k) {
                return h("button.chip", { type: "button", onclick: function () { input.value = XN.t("pr.answer.kind." + k); draw(); input.focus(); } }, XN.t("pr.answer.kind." + k));
            }));
            draw();
            if (!st.q) { setTimeout(function () { if (input.parentNode && window.matchMedia("(pointer: fine)").matches) { input.focus(); } }, 0); }
            const query = ui.panel({ title: person.name, icon: "user", actions: [h("span.chip", XN.icon("shield"), XN.t("pr.answer.local"))] }, h("div.stack-l", input, chips));
            return pr.page({ title: XN.t("pr.nav.answer"), lead: XN.t("pr.answer.lead"), primary: { label: XN.t("pr.home.q.export"), icon: "download", href: XN.router.href("profiler.export") } }, query, out);
        },
    });
})();
