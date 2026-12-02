/* xnote POC - Profiler > Entities: list by kind (people, organisations, places, accounts, e-mails, phones, domains, IPs)
   with filters (text, reliability, tag, with media) and a sort. Route: #/profiler/entities[/<kind>]. View id: profiler.entities */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const pr = XN.profiler;
    const lib = pr.lib;
    const TYPES = ["person", "org", "place", "account", "email", "phone", "domain", "ip"];

    function matches(d, e, st) {
        if (st.type && e.type !== st.type) { return false; }
        if (st.rel && lib.entityReliability(d, e) !== st.rel) { return false; }
        if (st.tag && e.tags.indexOf(st.tag) < 0) { return false; }
        if (st.media && !lib.mediaOf(d, e.id).length) { return false; }
        if (st.q) {
            const hay = lib.fold(e.name + " " + e.aliases.join(" ") + " " + e.tags.join(" ") + " " + pr.pick(e.summary) + " " + e.attrs.map(function (a) { return a.value; }).join(" "));
            return lib.fold(st.q).split(/\s+/).every(function (w) { return hay.indexOf(w) >= 0; });
        }
        return true;
    }
    function sorted(d, list, sort) {
        const out = list.slice();
        if (sort === "recent") {
            out.sort(function (a, b) { const la = lib.lastChange(a); const lb = lib.lastChange(b); return (lb ? lb.date : "") < (la ? la.date : "") ? -1 : 1; });
        } else if (sort === "reliability") {
            out.sort(function (a, b) { return lib.REL_ORDER.indexOf(lib.entityReliability(d, a)) - lib.REL_ORDER.indexOf(lib.entityReliability(d, b)) || (a.name < b.name ? -1 : 1); });
        } else { out.sort(function (a, b) { return lib.fold(a.name) < lib.fold(b.name) ? -1 : 1; }); }
        return out;
    }

    function row(d, e, showType) {
        const last = lib.lastChange(e);
        const media = lib.mediaOf(d, e.id).length;
        return h("li", h("a.row", { href: XN.router.href("profiler.entity", e.id) }, XN.icon(pr.typeIcon(e.type)),
            h("span.text", h("div.title", e.name, pr.sensMark()), h("div.sub", (e.aliases.length ? e.aliases.slice(0, 2).join(", ") + " · " : "") + (last ? XN.t("pr.ent.last", { date: pr.date(last.date), author: last.author }) : pr.pick(e.summary)))),
            showType ? h("span.chip", pr.typeLabel(e.type)) : null,
            media ? h("span.meta", { title: XN.t("pr.ent.media", { n: media }) }, XN.icon("media"), " " + media) : null,
            pr.relBadge(lib.entityReliability(d, e))));
    }

    XN.views.register("profiler.entities", {
        titleKey: "pr.nav.entities", icon: "users", section: "main", order: 10, count: function (ctx) { return ctx.data.entities.length; },
        render: function (ctx) {
            const d = ctx.data;
            const st = ctx.local;
            st.sort = st.sort || "name";
            if (ctx.params[0] !== st.appliedType) { st.type = TYPES.indexOf(ctx.params[0]) >= 0 ? ctx.params[0] : ""; st.appliedType = ctx.params[0]; }
            const counts = {};
            d.entities.forEach(function (e) { counts[e.type] = (counts[e.type] || 0) + 1; });
            const tags = {};
            d.entities.forEach(function (e) { e.tags.forEach(function (t) { tags[t] = (tags[t] || 0) + 1; }); });

            const list = h("div");
            const summary = h("div.muted.small", { style: { margin: "0 0 8px" } });
            function drawList() {
                XN.clear(list);
                const found = sorted(d, d.entities.filter(function (e) { return matches(d, e, st); }), st.sort);
                XN.clear(summary);
                summary.appendChild(document.createTextNode(pr.plural("pr.ent.count", found.length)));
                if (!found.length) { list.appendChild(XN.ui.empty(XN.t("pr.ent.none"), "search")); return; }
                if (st.type) { list.appendChild(h("div.card.pr-listcard", h("ul.list", found.map(function (e) { return row(d, e, false); })))); return; }
                TYPES.forEach(function (t) {
                    const group = found.filter(function (e) { return e.type === t; });
                    if (!group.length) { return; }
                    list.appendChild(h("div.card.pr-listcard", h("div.card-head", h("h2", XN.icon(pr.typeIcon(t)), " " + pr.typeLabel(t)), h("span.badge", String(group.length))), h("ul.list", group.map(function (e) { return row(d, e, false); }))));
                });
            }

            const tabs = XN.ui.tabs([{ value: "", label: XN.t("ui.all") + " " + d.entities.length }].concat(TYPES.filter(function (t) { return counts[t]; }).map(function (t) {
                return { value: t, label: pr.typeLabel(t) + " " + counts[t], icon: pr.typeIcon(t) };
            })), st.type || "", function (v) { XN.router.go(v ? XN.router.href("profiler.entities", v) : XN.router.href("profiler.entities")); });

            const search = h("input", { type: "search", class: "grow", "aria-label": XN.t("pr.ent.search"), placeholder: XN.t("pr.ent.search"), value: st.q || "", oninput: function (ev) { st.q = ev.target.value; drawList(); } });
            const relSel = h("select", { "aria-label": XN.t("pr.ent.filter_rel"), onchange: function (ev) { st.rel = ev.target.value; drawList(); } },
                h("option", { value: "", selected: !st.rel }, XN.t("pr.ent.any_rel")), lib.REL_ORDER.map(function (r) { return h("option", { value: r, selected: st.rel === r }, XN.t("profiler.reliability." + r)); }));
            const tagSel = h("select", { "aria-label": XN.t("pr.ent.filter_tag"), onchange: function (ev) { st.tag = ev.target.value; drawList(); } },
                h("option", { value: "", selected: !st.tag }, XN.t("pr.ent.any_tag")), Object.keys(tags).sort().map(function (t) { return h("option", { value: t, selected: st.tag === t }, "#" + t); }));
            const sortSel = h("select", { "aria-label": XN.t("pr.ent.sort"), onchange: function (ev) { st.sort = ev.target.value; drawList(); } },
                ["name", "recent", "reliability"].map(function (s) { return h("option", { value: s, selected: st.sort === s }, XN.t("pr.ent.sort." + s)); }));
            const media = h("label.small.nowrap", h("input", { type: "checkbox", checked: !!st.media, onchange: function (ev) { st.media = ev.target.checked; drawList(); } }), " " + XN.t("pr.ent.with_media"));
            drawList();

            return h("div", pr.head({ title: XN.t("pr.nav.entities"), lead: XN.t("pr.ent.lead") }), tabs,
                h("div.toolbar", search, relSel, tagSel, sortSel, media), summary, list);
        },
    });
})();
