/* xnote POC - Profiler > Home: the dashboard of the case. KPI tiles that link to the filtered lists, the quick actions, the recently
   changed profiles (main) beside the alerts and the activity (side), then the current person and the reliability of the sources.
   View id: profiler.home. The person switch of the header keeps this view. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const pr = XN.profiler;
    const lib = pr.lib;
    const TYPES = ["person", "org", "place", "account", "email", "phone", "domain", "ip"];

    function reliabilityCounts(d) {
        const counts = { verified: 0, probable: 0, rumor: 0 };
        d.sources.forEach(function (s) { counts[s.reliability] += 1; });
        return counts;
    }

    /* the bar of the sources by reliability, with its legend */
    function reliabilityPanel(d) {
        const counts = reliabilityCounts(d);
        const bar = h("div.pr-bar", { role: "img", "aria-label": XN.t("pr.home.rel_bar") }, lib.REL_ORDER.map(function (r) {
            return counts[r] ? h("span." + r, { style: { flexGrow: counts[r] }, title: XN.t("profiler.reliability." + r) + ": " + counts[r] }, String(counts[r])) : null;
        }));
        return ui.panel({ title: XN.t("pr.home.reliability"), icon: "shield", actions: [{ label: XN.t("pr.nav.sources"), icon: "archive", ghost: true, sm: true, href: XN.router.href("profiler.sources") }] },
            h("div.stack-l", bar, h("div.cluster", lib.REL_ORDER.map(function (r) {
                return h("a.pr-legend-item", { href: XN.router.href("profiler.sources", r) }, pr.relBadge(r), h("span.mono", String(counts[r])));
            }))));
    }

    /* the current person: summary, the four facts worth knowing, the type counts as links */
    function personPanel(d, person) {
        const facts = ["job", "residence", "phone", "email"].map(function (key) {
            const f = lib.fields(d, person).filter(function (x) { return x.key === key; })[0];
            return f ? { k: pr.keyLabel(key), v: h("span", f.current.value, " ", pr.sourceChip(f.current.source)), copy: String(f.current.value) } : null;
        });
        if (person.born) { facts.unshift({ k: XN.t("pr.key.born"), v: h("span", XN.t("pr.home.born", { date: pr.date(person.born), age: lib.ageAt(person.born, pr.today()) }), " ", pr.sourceChip(person.bornSource)) }); }
        return ui.panel({ title: XN.t("pr.home.person"), icon: "user", actions: [{ label: XN.t("pr.home.open_sheet"), icon: "user", href: XN.router.href("profiler.entity", person.id), sm: true }] },
            h("div.stack-l", h("div.cluster", h("a.pr-ent.big", { href: XN.router.href("profiler.entity", person.id) }, h("span", person.name)), pr.entRel(person), pr.sensMark()),
                h("p.muted.small", { style: { margin: 0 } }, pr.pick(person.summary)), ui.props(facts)));
    }

    /* the items of the recent profiles list: entities ordered by their last change */
    function recentItems(d) {
        return lib.recentChanges(d, 8).map(function (c) {
            return { title: c.entity.name, sub: pr.keyLabel(c.row.key) + ": " + pr.pick(c.row.value), icon: pr.typeIcon(c.entity.type), href: XN.router.href("profiler.entity", c.entity.id), meta: pr.date(c.row.date), badge: pr.typeLabel(c.entity.type) };
        });
    }

    /* alerts: what needs a decision (findings to review, weak sources, a sensitive base with lookups off) */
    function alertItems(d) {
        const items = [];
        const pending = pr.lookups.pending(d);
        if (pending) { items.push({ title: pr.plural("pr.home.al.findings", pending, { n: pending }), sub: XN.t("pr.home.al.findings_sub"), icon: "inbox", href: XN.router.href("profiler.lookups", "findings"), badge: ui.tag(String(pending), "warn") }); }
        const rumor = reliabilityCounts(d).rumor;
        if (rumor) { items.push({ title: pr.plural("pr.home.al.rumor", rumor, { n: rumor }), sub: XN.t("pr.home.al.rumor_sub"), icon: "alert", href: XN.router.href("profiler.sources", "rumor"), badge: ui.tag(String(rumor), "warn") }); }
        const mixed = d.entities.filter(function (e) { return lib.entityMixed(d, e); }).length;
        if (mixed) { items.push({ title: pr.plural("pr.home.al.mixed", mixed, { n: mixed }), sub: XN.t("pr.home.al.mixed_sub"), icon: "sort", href: XN.router.href("profiler.entities") }); }
        if (pr.flags().sensitive && !XN.net.allowed().ok) { items.push({ title: XN.t("pr.home.al.lookups_off"), sub: XN.t("pr.home.al.lookups_off_sub"), icon: "fingerprint", href: XN.router.href("profiler.lookups") }); }
        return items;
    }

    /* activity: the last lookups, then the latest events of the case */
    function activityItems(d) {
        const out = [];
        XN.net.log("lookup").slice(0, 3).forEach(function (r) {
            out.push({ title: XN.t("pr.home.ac.lookup", { seed: pr.flags().sensitive ? pr.lookups.mask(r.seed) : r.seed }), sub: pr.plural("pr.home.ac.lookup_sub", r.findings, { n: r.findings, route: XN.t("pr.lk.route_short." + r.route) }), icon: "search", href: XN.router.href("profiler.lookups", "log"), meta: pr.date(r.date) });
        });
        lib.sortEvents(d.timeline).filter(function (t) { return t.date <= pr.today(); }).slice(-3).reverse().forEach(function (t) {
            out.push({ title: pr.pick(t.title), sub: XN.t("profiler.kind." + t.kind), icon: "clock", href: XN.router.href("profiler.timeline", t.id), meta: pr.date(t.date) });
        });
        return out;
    }

    XN.views.register("profiler.home", {
        titleKey: "pr.nav.home", icon: "home", section: "main", order: 0,
        render: function (ctx) {
            const d = ctx.data;
            const person = pr.person();
            const pending = pr.lookups.pending(d);
            const counts = reliabilityCounts(d);
            const kpis = [
                { label: XN.t("pr.home.entities"), value: d.entities.length, icon: "users", sub: XN.t("pr.home.entities_sub", { n: d.entities.filter(function (e) { return e.type === "person"; }).length }), href: XN.router.href("profiler.entities") },
                { label: XN.t("pr.home.relations"), value: d.relations.length, icon: "graph", href: XN.router.href("profiler.graph") },
                { label: XN.t("pr.home.events"), value: d.timeline.length, icon: "clock", href: XN.router.href("profiler.timeline") },
                { label: XN.t("pr.home.sources"), value: d.sources.length, icon: "archive", sub: XN.t("pr.home.sources_sub", { n: counts.verified }), href: XN.router.href("profiler.sources") },
                { label: XN.t("pr.home.to_review"), value: pending, icon: "inbox", tone: pending ? "warn" : "ok", sub: XN.t("pr.home.to_review_sub"), href: XN.router.href("profiler.lookups", "findings") },
            ];
            const quick = [
                { label: XN.t("pr.home.q.profile", { name: person.name }), icon: "user", href: XN.router.href("profiler.entity", person.id) },
                { label: XN.t("pr.home.q.answer"), icon: "bolt", href: XN.router.href("profiler.answer") },
                { label: XN.t("pr.home.q.export"), icon: "download", href: XN.router.href("profiler.export") },
            ];
            const kinds = TYPES.map(function (t) { return { t: t, n: d.entities.filter(function (e) { return e.type === t; }).length }; }).filter(function (x) { return x.n; });
            const recent = { title: XN.t("pr.home.recent_profiles"), items: recentItems(d), actions: [{ label: XN.t("pr.home.all_entities"), ghost: true, sm: true, href: XN.router.href("profiler.entities") }],
                empty: ui.state({ kind: "empty", title: XN.t("pr.home.no_recent") }) };
            const alerts = { title: XN.t("pr.home.alerts"), items: alertItems(d), empty: ui.state({ kind: "empty", icon: "shield", title: XN.t("pr.home.all_clear"), text: XN.t("pr.home.all_clear_text") }) };
            const activity = { title: XN.t("pr.home.activity"), items: activityItems(d), actions: [{ label: XN.t("pr.lk.tab.log"), ghost: true, sm: true, href: XN.router.href("profiler.lookups", "log") }],
                empty: ui.state({ kind: "empty", title: XN.t("pr.home.no_activity") }) };
            const kindsPanel = ui.panel({ title: XN.t("pr.home.by_kind"), icon: "list" }, h("div.cluster", kinds.map(function (x) {
                return h("a.chip", { href: XN.router.href("profiler.entities", x.t) }, XN.icon(pr.typeIcon(x.t)), pr.typeLabel(x.t) + " " + x.n);
            })));
            return pr.page({ title: d.base.name, lead: XN.t("pr.home.lead", { owner: d.base.owner, date: pr.date(d.base.created) }), primary: { label: XN.t("pr.home.new_lookup"), icon: "search", href: XN.router.href("profiler.lookups") } },
                ui.dash({ kpis: kpis, quick: quick, recent: recent, alerts: alerts, activity: activity, extra: [personPanel(d, person), reliabilityPanel(d), kindsPanel] }));
        },
    });
})();
