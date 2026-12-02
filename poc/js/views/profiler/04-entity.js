/* xnote POC - Profiler > Entity: the one-page sheet of an entity. Every field shows the source of its value, a reliability badge,
   the date and the author of the last change; then the relations, the events, the media (XN.viewers) and the change log.
   Route: #/profiler/entity/<id>. A person opened here becomes the current person. View id: profiler.entity (not in the sidebar). */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const pr = XN.profiler;
    const lib = pr.lib;
    const SENSITIVE_KEYS = ["residence", "address", "phone", "email", "badge", "coordinates", "identity", "alleged-role", "alleged-asset", "sighting"];
    const EVENT_LIMIT = 8;

    function fieldRows(d, e, st) {
        const rows = [];
        if (e.born) {
            rows.push(h("tr", h("th", { scope: "row" }, XN.t("pr.key.born")),
                h("td", pr.date(e.born), " ", h("span.muted", "(" + pr.ageText(e.born, pr.today()) + ")"), pr.sensMark()),
                h("td", pr.relBadge(lib.reliabilityOfSource(d, e.bornSource || ""))), h("td", pr.sourceChip(e.bornSource)), h("td", h("div.muted.nowrap", pr.date(e.born)))));
        }
        lib.fields(d, e).forEach(function (f) {
            const open = !!(st.open && st.open[f.key]);
            const older = f.rows.length - 1;
            const toggle = older ? h("button.btn.sm.ghost", { type: "button", "aria-expanded": open ? "true" : "false", onclick: function () { st.open = st.open || {}; st.open[f.key] = !open; st.refresh(); } },
                XN.icon(open ? "up" : "down"), pr.plural("pr.sheet.earlier", older)) : null;
            rows.push(h("tr", h("th", { scope: "row" }, pr.keyLabel(f.key)),
                h("td", h("span", f.current.value), SENSITIVE_KEYS.indexOf(f.key) >= 0 ? pr.sensMark() : null, toggle ? h("div", toggle) : null),
                h("td", pr.relBadge(f.reliability)), h("td", pr.sourceChip(f.current.source)), h("td", h("div.nowrap", pr.date(f.current.date)), h("div.muted.xs", f.current.author))));
            if (open) {
                f.rows.slice(1).forEach(function (r) {
                    rows.push(h("tr.pr-old", h("th", { scope: "row" }, h("span.muted", XN.t("pr.sheet.before"))), h("td", h("s", pr.pick(r.value))),
                        h("td", pr.relBadge(lib.reliabilityOfSource(d, r.source), false)), h("td", pr.sourceChip(r.source)), h("td", h("div.nowrap", pr.date(r.date)), h("div.muted.xs", r.author))));
                });
            }
        });
        return rows;
    }

    function relationsCard(d, e) {
        const rels = lib.relationsOf(d, e.id);
        const body = rels.length ? h("ul.list", rels.map(function (x) {
            const r = x.rel;
            const when = pr.date(r.since) + (r.until ? " → " + pr.date(r.until) : "");
            return h("li", h("div.pr-relrow", h("span.pr-dir", { title: XN.t(x.dir === "out" ? "pr.sheet.dir_out" : "pr.sheet.dir_in") }, XN.icon(x.dir === "out" ? "right" : "left")),
                h("div.pr-relmain", h("div", x.dir === "in" ? [pr.entityLink(x.other), " "] : null, h("span.pr-relname", pr.relLabel(r.type)), x.dir === "out" ? [" ", pr.entityLink(x.other)] : [" ", h("span.muted", e.name)]),
                    h("div.muted.xs", when + (r.note ? " - " + pr.pick(r.note) : ""))),
                h("span.pr-relside", pr.relBadge(lib.reliabilityOfSource(d, r.source), false), pr.sourceChip(r.source))));
        })) : XN.ui.empty(XN.t("pr.sheet.no_relations"), "graph");
        return XN.ui.card(XN.t("pr.sheet.relations") + " " + rels.length, body, { actions: h("a.btn.sm", { href: XN.router.href("profiler.graph", e.id) }, XN.icon("graph"), XN.t("pr.nav.graph")) });
    }

    function eventsCard(d, e, st) {
        const events = lib.eventsOf(d, e.id);
        const shown = st.allEvents ? events : events.slice(-EVENT_LIMIT);
        const body = events.length ? h("div", h("ul.list", shown.map(function (t) {
            const age = e.born ? pr.ageText(e.born, t.date) : "";
            return h("li", h("a.row", { href: XN.router.href("profiler.timeline", t.id) }, XN.icon("clock"),
                h("span.text", h("div.title.wrap", pr.pick(t.title)), h("div.sub", pr.date(t.date) + (t.time ? " " + t.time : "") + " - " + XN.t("profiler.kind." + t.kind) + (age ? " - " + age : ""))),
                pr.relBadge(lib.reliabilityOfSource(d, t.source), false), pr.sourceChip(t.source)));
        })), events.length > EVENT_LIMIT ? h("button.btn.sm", { type: "button", style: { marginTop: "8px" }, onclick: function () { st.allEvents = !st.allEvents; st.refresh(); } }, st.allEvents ? XN.t("pr.sheet.fewer") : XN.t("pr.sheet.all_events", { n: events.length })) : null)
            : XN.ui.empty(XN.t("pr.sheet.no_events"), "clock");
        return XN.ui.card(XN.t("pr.sheet.events") + " " + events.length, body, { actions: h("a.btn.sm", { href: XN.router.href("profiler.timeline") }, XN.icon("clock"), XN.t("pr.nav.timeline")) });
    }

    function mediaCard(d, e) {
        const media = lib.mediaOf(d, e.id);
        if (!media.length) { return null; }
        return XN.ui.card(XN.t("pr.sheet.media") + " " + media.length, h("div.grid", { style: { "--min": "150px" } }, media.map(function (m) {
            return h("div.pr-media", h("button.pr-media-btn", { type: "button", "aria-label": XN.t("pr.sheet.open_media", { title: m.title }), onclick: function () { XN.viewers.open(m); } }, XN.viewers.thumb(m)),
                h("div.small.pr-media-title", m.title), h("div.cluster", pr.sourceChip(m.source), h("span.muted.xs", XN.t("media.type." + m.type))));
        })));
    }

    function logCard(d, e) {
        const rows = e.attrs.map(function (r, i) { return { row: r, i: i }; }).sort(function (a, b) { return a.row.date < b.row.date ? 1 : a.row.date > b.row.date ? -1 : b.i - a.i; });
        if (!rows.length) { return null; }
        return XN.ui.card(XN.t("pr.sheet.log"), h("ul.list", rows.slice(0, 12).map(function (x) {
            return h("li.pr-log", h("span.num.muted.nowrap", pr.date(x.row.date)), h("span.grow", h("b", pr.keyLabel(x.row.key)), ": ", pr.pick(x.row.value)), h("span.muted.small", x.row.author), pr.sourceChip(x.row.source));
        })));
    }

    XN.views.register("profiler.entity", {
        titleKey: "pr.nav.entity", icon: "user", section: "main", order: 5, nav: false,
        render: function (ctx) {
            const d = ctx.data;
            const e = pr.entity(ctx.params[0] || pr.person().id);
            if (!e) { return h("div", pr.head({ title: XN.t("pr.sheet.missing") }), XN.ui.empty(XN.t("pr.sheet.missing_text", { id: ctx.params[0] || "" }), "alert"), h("a.btn", { href: XN.router.href("profiler.entities") }, XN.t("pr.nav.entities"))); }
            if (e.type === "person") { pr.setPerson(e.id); }
            const st = ctx.local;
            st.refresh = ctx.refresh;
            const counts = lib.reliabilityCounts(d, e);
            const last = lib.lastChange(e);
            const isCurrent = e.type === "person" && pr.person().id === e.id;

            const ident = XN.ui.card("", h("div.stack-l",
                h("div.cluster", pr.entRel(e), h("span.muted.small", lib.REL_ORDER.filter(function (r) { return counts[r]; }).map(function (r) { return counts[r] + " " + XN.t("profiler.reliability." + r).toLowerCase(); }).join(" · ")), pr.sensMark(),
                    h("span.chip", XN.icon(pr.typeIcon(e.type)), pr.typeLabel(e.type))),
                e.aliases.length ? h("div.small", h("span.muted", XN.t("pr.sheet.aliases") + " "), e.aliases.join(", ")) : null,
                e.tags.length ? h("div.cluster", e.tags.map(function (t) { return XN.ui.chip("#" + t); })) : null,
                last ? h("div.small", h("span.muted", XN.t("pr.sheet.last_change") + " "), h("b", pr.date(last.date)), " " + XN.t("pr.sheet.by") + " ", h("b", last.author), h("span.muted", " - " + pr.keyLabel(last.key)), " ", pr.sourceChip(last.source)) : null,
                h("div.cluster",
                    e.type === "person" ? h("button.btn" + (isCurrent ? ".on" : ""), { type: "button", disabled: isCurrent, onclick: function () { pr.switchTo(e.id); } }, XN.icon("user"), isCurrent ? XN.t("pr.sheet.is_current") : XN.t("pr.sheet.set_current")) : null,
                    h("a.btn", { href: XN.router.href("profiler.graph", e.id) }, XN.icon("graph"), XN.t("pr.nav.graph")),
                    pr.lookups.seedOf(e) ? h("a.btn", { href: XN.router.href("profiler.lookups", "entity", e.id) }, XN.icon("search"), XN.t("pr.lk.entity_btn")) : null,
                    h("a.btn", { href: XN.router.href("profiler.answer") }, XN.icon("bolt"), XN.t("pr.nav.answer")),
                    h("a.btn", { href: XN.router.href("profiler.export", "markdown") }, XN.icon("download"), XN.t("pr.sheet.export")))));

            const fields = XN.ui.card(XN.t("pr.sheet.fields"), h("div.table-wrap", h("table.tbl.pr-fields",
                h("thead", h("tr", h("th", XN.t("pr.sheet.field")), h("th", XN.t("pr.sheet.value")), h("th", XN.t("pr.sheet.reliability")), h("th", XN.t("pr.sheet.source")), h("th", XN.t("pr.sheet.date") + " / " + XN.t("pr.sheet.author")))),
                h("tbody", fieldRows(d, e, st)))));

            return h("div.pr-sheet", pr.head({ eyebrow: pr.typeLabel(e.type), title: e.name, lead: pr.pick(e.summary) }), pr.sensBanner(), ident,
                h("div.pr-sheet-grid", h("div.pr-col", fields, mediaCard(d, e), logCard(d, e)), h("div.pr-col", relationsCard(d, e), eventsCard(d, e, st),
                    XN.ui.card(XN.t("pr.sheet.sources"), h("div.cluster", lib.sourcesOfEntity(d, e).map(function (id) { return pr.sourceChip(id); }))))));
        },
    });
})();
