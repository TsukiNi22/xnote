/* xnote POC - Profiler > Answer: type a keyword (birth, address, phone, employer...) and the answer of the CURRENT person appears
   at once, with its source and reliability. Ready answers are chips. Uses the local data only: no network.
   Route: #/profiler/answer[/<query>]. View id: profiler.answer */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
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

    function itemCard(it) {
        const copy = h("button.icon-btn", { type: "button", "aria-label": XN.t("ui.copy"), onclick: function () { XN.util.copyText(valueText(it)); XN.ui.toast(XN.t("ui.copied")); } }, XN.icon("copy"));
        const ent = it.entityId ? pr.entity(it.entityId) : null;
        return h("div.pr-ans-item",
            h("div.pr-ans-value", h("span.pr-ans-text", valueText(it)), pr.sensMark(), copy),
            h("div.cluster.small", pr.relBadge(it.reliability), it.source ? pr.sourceChip(it.source) : null, it.date ? h("span.muted", pr.date(it.date)) : null, it.author ? h("span.muted", it.author) : null,
                noteText(it) ? h("span.muted", "· " + noteText(it)) : null, ent && ent.id !== pr.person().id && ent.name !== valueText(it) ? pr.entityLink(ent) : null));
    }

    XN.views.register("profiler.answer", {
        titleKey: "pr.nav.answer", icon: "bolt", section: "analysis", order: 50,
        render: function (ctx) {
            const d = ctx.data;
            const st = ctx.local;
            const person = pr.person();
            if (ctx.params[0] !== st.appliedParam) { st.appliedParam = ctx.params[0]; if (ctx.params[0]) { st.q = ctx.params[0]; } }
            st.q = st.q || "";
            const out = h("div.stack-l", { "aria-live": "polite" });
            const input = h("input", { type: "search", class: "pr-ans-input", "aria-label": XN.t("pr.answer.input"), placeholder: XN.t("pr.answer.placeholder"), value: st.q, autocomplete: "off", spellcheck: "false" });
            function draw() {
                XN.clear(out);
                const q = input.value.trim();
                st.q = input.value;
                if (!q) { out.appendChild(h("div.empty", XN.icon("bolt"), h("div", XN.t("pr.answer.hint", { name: person.name })))); return; }
                const res = lib.answer(d, person, q, { today: pr.today() });
                if (!res.items.length) { out.appendChild(XN.ui.empty(XN.t("pr.answer.none", { name: person.name, q: q }), "search")); return; }
                const order = res.kinds.length ? res.kinds : ["field"];
                order.forEach(function (k) {
                    const items = res.items.filter(function (it) { return it.kind === k; });
                    if (!items.length) { return; }
                    out.appendChild(XN.ui.card(k === "field" ? XN.t("pr.answer.fields") : XN.t("pr.answer.kind." + k), h("div.stack-l", items.map(itemCard))));
                });
                if (!res.kinds.length) { return; }
                const missing = res.kinds.filter(function (k) { return !res.items.some(function (it) { return it.kind === k; }); });
                missing.forEach(function (k) { out.appendChild(h("div.callout", h("b", XN.t("pr.answer.kind." + k)), " - " + XN.t("pr.answer.unknown", { name: person.name }))); });
            }
            input.addEventListener("input", draw);
            const ready = lib.readyKinds(d, person, pr.today());
            const chips = h("div.cluster", { role: "group", "aria-label": XN.t("pr.answer.ready") }, h("span.muted.xs", XN.t("pr.answer.ready")), ready.map(function (k) {
                return h("button.chip", { type: "button", onclick: function () { input.value = XN.t("pr.answer.kind." + k); draw(); input.focus(); } }, XN.t("pr.answer.kind." + k));
            }));
            draw();
            if (!st.q) { setTimeout(function () { if (input.isConnected && window.matchMedia("(pointer: fine)").matches) { input.focus(); } }, 0); }
            return h("div", pr.head({ title: XN.t("pr.nav.answer"), lead: XN.t("pr.answer.lead") }), pr.sensBanner(),
                h("div.card.pr-ans-box", h("div.cluster", XN.icon("user"), h("b", person.name), h("span.chip", XN.icon("shield"), XN.t("pr.answer.local"))), input, chips), out);
        },
    });
})();
