/* xnote POC - Profiler > Home: case summary, counts, reliability of the sources, current person, recent changes and events.
   View id: profiler.home. The person switch of the header keeps this view. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const pr = XN.profiler;
    const lib = pr.lib;
    const TYPES = ["person", "org", "place", "account", "email", "phone", "domain", "ip"];

    function tile(icon, value, label, href) {
        return h("a.tile", { href: href }, h("div.cluster", XN.icon(icon), h("span.muted.small", label)), h("div.pr-num", String(value)));
    }

    function reliabilityBar(d) {
        const counts = { verified: 0, probable: 0, rumor: 0 };
        d.sources.forEach(function (s) { counts[s.reliability] += 1; });
        const bar = h("div.pr-bar", { role: "img", "aria-label": XN.t("pr.home.rel_bar") }, lib.REL_ORDER.map(function (r) {
            return counts[r] ? h("span." + r, { style: { flexGrow: counts[r] }, title: XN.t("profiler.reliability." + r) + ": " + counts[r] }, String(counts[r])) : null;
        }));
        return h("div.stack", bar, h("div.cluster", lib.REL_ORDER.map(function (r) { return h("span.small", pr.relBadge(r), " " + counts[r]); })));
    }

    function personCard(d, person) {
        const facts = ["job", "residence", "phone", "email"].map(function (key) {
            const f = lib.fields(d, person).filter(function (x) { return x.key === key; })[0];
            return f ? [h("dt", pr.keyLabel(key)), h("dd", f.current.value, " ", pr.sourceChip(f.current.source))] : null;
        });
        return XN.ui.card(XN.t("pr.home.person"), h("div.stack-l",
            h("div.cluster", XN.icon("user"), h("a.pr-ent.big", { href: XN.router.href("profiler.entity", person.id) }, h("span", person.name)), pr.relBadge(lib.entityReliability(d, person)), pr.sensMark()),
            h("p.muted.small", { style: { margin: 0 } }, pr.pick(person.summary)),
            person.born ? h("div.small", XN.t("pr.home.born", { date: pr.date(person.born), age: lib.ageAt(person.born, pr.today()) }), " ", pr.sourceChip(person.bornSource)) : null,
            h("dl.kv", facts),
            h("div.cluster",
                h("a.btn.primary", { href: XN.router.href("profiler.entity", person.id) }, XN.icon("user"), XN.t("pr.home.open_sheet")),
                h("a.btn", { href: XN.router.href("profiler.graph", person.id) }, XN.icon("graph"), XN.t("pr.nav.graph")),
                h("a.btn", { href: XN.router.href("profiler.timeline") }, XN.icon("clock"), XN.t("pr.nav.timeline")),
                h("a.btn", { href: XN.router.href("profiler.answer") }, XN.icon("bolt"), XN.t("pr.nav.answer")))));
    }

    XN.views.register("profiler.home", {
        titleKey: "pr.nav.home", icon: "home", section: "main", order: 0,
        render: function (ctx) {
            const d = ctx.data;
            const person = pr.person();
            const types = {};
            d.entities.forEach(function (e) { types[e.type] = (types[e.type] || 0) + 1; });
            const changes = lib.recentChanges(d, 8);
            const events = lib.sortEvents(d.timeline).filter(function (t) { return t.date <= pr.today(); }).slice(-5).reverse();

            const counters = h("div.grid", { style: { "--min": "150px", marginBottom: "var(--card-gap)" } },
                tile("users", d.entities.length, XN.t("pr.home.entities"), XN.router.href("profiler.entities")),
                tile("graph", d.relations.length, XN.t("pr.home.relations"), XN.router.href("profiler.graph")),
                tile("clock", d.timeline.length, XN.t("pr.home.events"), XN.router.href("profiler.timeline")),
                tile("archive", d.sources.length, XN.t("pr.home.sources"), XN.router.href("profiler.sources")),
                tile("media", d.media.length, XN.t("pr.home.media"), XN.router.href("profiler.entities")));

            const kindsCard = XN.ui.card(XN.t("pr.home.by_kind"), h("div.cluster", TYPES.filter(function (t) { return types[t]; }).map(function (t) {
                return h("a.chip", { href: XN.router.href("profiler.entities", t) }, XN.icon(pr.typeIcon(t)), pr.typeLabel(t) + " " + types[t]);
            })));

            const changesCard = XN.ui.card(XN.t("pr.home.recent_changes"), h("ul.list", changes.map(function (c) {
                return h("li", h("a.row", { href: XN.router.href("profiler.entity", c.entity.id) }, XN.icon(pr.typeIcon(c.entity.type)),
                    h("span.text", h("div.title", c.entity.name), h("div.sub", pr.keyLabel(c.row.key) + ": " + c.row.value)),
                    h("span.meta", pr.date(c.row.date) + " · " + c.row.author)));
            })));

            const eventsCard = XN.ui.card(XN.t("pr.home.recent_events"), h("ul.list", events.map(function (t) {
                return h("li", h("a.row", { href: XN.router.href("profiler.timeline", t.id) }, XN.icon("clock"),
                    h("span.text", h("div.title", pr.pick(t.title)), h("div.sub", pr.date(t.date) + (t.time ? " " + t.time : "") + " - " + XN.t("profiler.kind." + t.kind))),
                    pr.relBadge(lib.reliabilityOfSource(d, t.source), false)));
            })));

            return h("div",
                pr.head({ title: d.base.name, lead: XN.t("pr.home.lead", { owner: d.base.owner, date: pr.date(d.base.created) }) }),
                pr.sensBanner(), counters,
                h("div.cols-2", h("div", personCard(d, person), kindsCard, XN.ui.card(XN.t("pr.home.reliability"), reliabilityBar(d))), h("div", changesCard, eventsCard)),
                h("div.callout", XN.t("pr.home.tip")));
        },
    });
})();
