/* xnote POC - Profiler > Entity: the profile page. The identity summary first (kind, aliases, tags, reliability, last change), then
   one tab per aspect: fields, network (identifiers and accounts, then people / places / organisations), timeline, media, sources, history.
   Every field shows the source of its value, a reliability tag, the date and the author. Print keeps every tab (one-page sheet).
   Route: #/profiler/entity/<id>. A person opened here becomes the current person. View id: profiler.entity (not in the sidebar). */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const pr = XN.profiler;
    const lib = pr.lib;
    const SENSITIVE_KEYS = ["residence", "address", "phone", "email", "badge", "coordinates", "identity", "alleged-role", "alleged-asset", "sighting"];
    const IDENTIFIER_TYPES = ["account", "email", "phone", "domain", "ip"];
    const EVENT_LIMIT = 8;

    /* ---------- fields: one row per field (the current value), the older values on demand ---------- */
    function fieldRows(d, e, st) {
        const rows = [];
        if (e.born) {
            rows.push({ k: XN.t("pr.key.born"), text: pr.date(e.born), node: h("span", pr.date(e.born), " ", h("span.muted", "(" + pr.ageText(e.born, pr.today()) + ")"), pr.sensMark()),
                rel: lib.reliabilityOfSource(d, e.bornSource || ""), source: e.bornSource, date: e.born, author: "" });
        }
        lib.fields(d, e).forEach(function (f) {
            const open = !!(st.open && st.open[f.key]);
            const older = f.rows.length - 1;
            const toggle = older ? h("button.btn.sm.ghost", { type: "button", "aria-expanded": open ? "true" : "false", onclick: function () { st.open = st.open || {}; st.open[f.key] = !open; st.refresh(); } },
                XN.icon(open ? "up" : "down"), pr.plural("pr.sheet.earlier", older)) : null;
            const text = String(pr.pick(f.current.value));
            rows.push({ k: pr.keyLabel(f.key), text: text, node: h("span", pr.text(f.current.value), SENSITIVE_KEYS.indexOf(f.key) >= 0 ? pr.sensMark() : null, toggle ? h("div", toggle) : null), rel: f.reliability, source: f.current.source, date: f.current.date, author: f.current.author });
            if (open) {
                f.rows.slice(1).forEach(function (r) {
                    rows.push({ k: XN.t("pr.sheet.before"), old: true, node: h("s.muted", pr.text(r.value)), rel: lib.reliabilityOfSource(d, r.source), source: r.source, date: r.date, author: r.author });
                });
            }
        });
        return rows;
    }
    function fieldsTable(d, e, st) {
        const rows = fieldRows(d, e, st);
        return ui.panel({ flush: true }, ui.table({
            caption: XN.t("pr.sheet.fields"), rows: rows,
            cols: [
                { key: "k", label: XN.t("pr.sheet.field"), render: function (r) { return r.old ? h("span.muted.xs", r.k) : h("b", r.k); } },
                { key: "v", label: XN.t("pr.sheet.value"), render: function (r) { return h("div.pr-valcell", r.node, r.text ? ui.copyButton(r.text, r.k) : null); } },
                { key: "rel", label: XN.t("pr.sheet.reliability"), render: function (r) { return pr.relBadge(r.rel, !r.old); } },
                { key: "source", label: XN.t("pr.sheet.source"), render: function (r) { return pr.sourceChip(r.source); } },
                { key: "date", label: XN.t("pr.sheet.date"), render: function (r) { return h("div", h("div.nowrap", pr.date(r.date)), h("div.muted.xs", r.author)); } },
            ],
            empty: ui.state({ kind: "empty", icon: "list", title: XN.t("pr.sheet.no_fields"), action: pr.lookups.seedOf(e) ? { label: XN.t("pr.lk.entity_btn"), icon: "search", href: XN.router.href("profiler.lookups", "entity", e.id) } : null }),
        }));
    }

    /* ---------- network: the relations of the entity, identifiers and accounts first ---------- */
    function relationTable(d, e, list) {
        return ui.table({
            caption: XN.t("pr.sheet.relations"), rows: list,
            cols: [
                { key: "dir", label: "", width: "28px", render: function (x) { return h("span.pr-dir", { title: XN.t(x.dir === "out" ? "pr.sheet.dir_out" : "pr.sheet.dir_in") }, XN.icon(x.dir === "out" ? "right" : "left")); } },
                { key: "type", label: XN.t("pr.sheet.relation"), render: function (x) { return h("b", pr.relLabel(x.rel.type)); } },
                { key: "other", label: XN.t("pr.sheet.entity"), render: function (x) { return h("span", pr.entityLink(x.other), h("span.muted.xs.pr-by", " " + pr.typeLabel(x.other.type))); } },
                { key: "since", label: XN.t("pr.sheet.since"), render: function (x) { return h("div", h("span.nowrap", pr.date(x.rel.since) + (x.rel.until ? " → " + pr.date(x.rel.until) : "")), x.rel.note ? h("div.muted.xs", pr.text(x.rel.note)) : null); } },
                { key: "rel", label: XN.t("pr.sheet.reliability"), render: function (x) { return pr.relBadge(lib.reliabilityOfSource(d, x.rel.source), false); } },
                { key: "src", label: XN.t("pr.sheet.source"), render: function (x) { return pr.sourceChip(x.rel.source); } },
            ],
        });
    }
    function networkPane(d, e) {
        const rels = lib.relationsOf(d, e.id);
        if (!rels.length) { return ui.state({ kind: "empty", icon: "graph", title: XN.t("pr.sheet.no_relations"), action: { label: XN.t("pr.nav.graph"), icon: "graph", href: XN.router.href("profiler.graph", e.id) } }); }
        const ids = rels.filter(function (x) { return IDENTIFIER_TYPES.indexOf(x.other.type) >= 0; });
        const rest = rels.filter(function (x) { return IDENTIFIER_TYPES.indexOf(x.other.type) < 0; });
        const graph = [{ label: XN.t("pr.nav.graph"), icon: "graph", ghost: true, sm: true, href: XN.router.href("profiler.graph", e.id) }];
        return h("div", ids.length ? ui.panel({ title: XN.t("pr.sheet.identifiers") + " " + ids.length, icon: "key", flush: true, actions: graph }, relationTable(d, e, ids)) : null,
            rest.length ? ui.panel({ title: XN.t("pr.sheet.connections") + " " + rest.length, icon: "users", flush: true, actions: ids.length ? [] : graph }, relationTable(d, e, rest)) : null);
    }

    /* ---------- timeline, media, sources, history ---------- */
    function timelinePane(d, e, st) {
        const events = pr.profile.eventsOf(d, e.id);
        if (!events.length) { return ui.state({ kind: "empty", icon: "clock", title: XN.t("pr.sheet.no_events") }); }
        const shown = st.allEvents ? events : events.slice(-EVENT_LIMIT);
        const more = events.length > EVENT_LIMIT ? h("button.btn.sm", { type: "button", onclick: function () { st.allEvents = !st.allEvents; st.refresh(); } }, st.allEvents ? XN.t("pr.sheet.fewer") : XN.t("pr.sheet.all_events", { n: events.length })) : null;
        return ui.panel({ flush: true, title: XN.t("pr.sheet.events") + " " + events.length, icon: "clock", actions: [{ label: XN.t("pr.nav.timeline"), icon: "clock", ghost: true, sm: true, href: XN.router.href("profiler.timeline") }], footer: more },
            ui.table({ caption: XN.t("pr.sheet.events"), rows: shown, rowId: function (t) { return t.id; }, onRow: function (t) { st.go(XN.router.href("profiler.timeline", t.id)); },
                cols: [
                    { key: "date", label: XN.t("pr.sheet.date"), render: function (t) { return h("span.nowrap", pr.date(t.date) + (t.time ? " " + t.time : "")); } },
                    { key: "title", label: XN.t("pr.tl.col.event"), render: function (t) { return h("div", h("span.pr-kindtag", ui.tag(t.sub ? XN.t("pr.pf.life." + t.sub) : XN.t("profiler.kind." + t.kind))), " ", pr.text(t.title)); } },
                    { key: "age", label: XN.t("pr.tl.col.age"), render: function (t) { return e.born ? pr.ageText(e.born, t.date) : ""; } },
                    { key: "rel", label: XN.t("pr.sheet.reliability"), render: function (t) { return t.source ? pr.relBadge(lib.reliabilityOfSource(d, t.source), false) : "-"; } },
                    { key: "src", label: XN.t("pr.sheet.source"), render: function (t) { return pr.sourceChip(t.source); } },
                ] }));
    }
    function mediaPane(d, e) {
        const media = lib.mediaOf(d, e.id);
        return ui.panel({ title: XN.t("pr.sheet.media") + " " + media.length, icon: "media" }, h("div.grid", { style: { "--min": "150px" } }, media.map(function (m) {
            return h("div.pr-media", h("button.pr-media-btn", { type: "button", "aria-label": XN.t("pr.sheet.open_media", { title: m.title }), onclick: function () { XN.viewers.open(m); } }, XN.viewers.thumb(m)),
                h("div.small.pr-media-title", m.title), h("div.cluster", pr.sourceChip(m.source), h("span.muted.xs", XN.t("media.type." + m.type))));
        })));
    }
    function sourcesPane(d, e) {
        const ids = lib.sourcesOfEntity(d, e);
        if (!ids.length) { return ui.state({ kind: "empty", icon: "archive", title: XN.t("pr.sheet.no_sources") }); }
        const rows = ids.map(function (id) { return pr.source(id); }).filter(Boolean);
        return ui.panel({ flush: true, title: XN.t("pr.sheet.sources") + " " + rows.length, icon: "archive" }, ui.table({ caption: XN.t("pr.sheet.sources"), rows: rows, rowId: function (s) { return s.id; },
            cols: [
                { key: "id", label: "ID", render: function (s) { return pr.sourceChip(s.id); } },
                { key: "title", label: XN.t("pr.src.title"), render: function (s) { return h("span", pr.text(s.title)); } },
                { key: "kind", label: XN.t("pr.src.kind"), render: function (s) { return XN.t("profiler.source.kind." + s.kind); } },
                { key: "date", label: XN.t("pr.sheet.date"), render: function (s) { return h("span.nowrap", pr.date(s.date)); } },
                { key: "rel", label: XN.t("pr.sheet.reliability"), render: function (s) { return pr.relBadge(s.reliability, false); } },
            ] }));
    }
    function historyPane(d, e) {
        const rows = e.attrs.map(function (r, i) { return { row: r, i: i }; }).sort(function (a, b) { return a.row.date < b.row.date ? 1 : a.row.date > b.row.date ? -1 : b.i - a.i; });
        if (!rows.length) { return ui.state({ kind: "empty", icon: "clock", title: XN.t("pr.sheet.no_history") }); }
        return ui.panel({ flush: true, title: XN.t("pr.sheet.log"), icon: "clock" }, ui.table({ caption: XN.t("pr.sheet.log"), rows: rows.slice(0, 12),
            cols: [
                { key: "date", label: XN.t("pr.sheet.date"), render: function (x) { return h("span.nowrap", pr.date(x.row.date)); } },
                { key: "key", label: XN.t("pr.sheet.field"), render: function (x) { return h("b", pr.keyLabel(x.row.key)); } },
                { key: "val", label: XN.t("pr.sheet.value"), render: function (x) { return h("span", pr.text(x.row.value)); } },
                { key: "author", label: XN.t("pr.sheet.author"), render: function (x) { return x.row.author; } },
                { key: "src", label: XN.t("pr.sheet.source"), render: function (x) { return pr.sourceChip(x.row.source); } },
            ] }));
    }

    /* ---------- the identity summary ---------- */
    function identityPanel(d, e, isCurrent) {
        const counts = lib.reliabilityCounts(d, e);
        const last = lib.lastChange(e);
        const rows = [
            { k: XN.t("pr.sheet.kind"), v: h("span.cluster", XN.icon(pr.typeIcon(e.type)), pr.typeLabel(e.type), pr.sensMark()) },
            e.aliases.length ? { k: XN.t("pr.sheet.aliases"), v: e.aliases.join(", "), copy: e.aliases.join(", ") } : null,
            e.tags.length ? { k: XN.t("pr.sheet.tags"), v: h("span.cluster", e.tags.map(function (t) { return ui.tag("#" + t); })) } : null,
            { k: XN.t("pr.sheet.reliability"), v: h("span.cluster", pr.entRel(e), h("span.muted.xs", lib.REL_ORDER.filter(function (r) { return counts[r]; }).map(function (r) { return counts[r] + " " + XN.t("profiler.reliability." + r).toLowerCase(); }).join(" · "))) },
            last ? { k: XN.t("pr.sheet.last_change"), v: h("span", pr.date(last.date), " " + XN.t("pr.sheet.by") + " ", h("b", last.author), h("span.muted", " - " + pr.keyLabel(last.key)), " ", pr.sourceChip(last.source)) } : null,
            e.type === "person" ? { k: XN.t("pr.sheet.current"), v: isCurrent ? ui.dot("ok", XN.t("pr.sheet.is_current")) : h("button.btn.sm", { type: "button", onclick: function () { pr.switchTo(e.id); } }, XN.icon("user"), XN.t("pr.sheet.set_current")) } : null,
        ];
        const props = ui.props(rows);
        return ui.panel({ title: XN.t("pr.sheet.identity"), icon: pr.typeIcon(e.type) }, e.type === "person" ? h("div.pr-identity", pr.avatar(e, 88), props) : props);
    }

    XN.views.register("profiler.entity", {
        titleKey: "pr.nav.entity", icon: "user", section: "main", order: 5, nav: false,
        render: function (ctx) {
            const d = ctx.data;
            const e = pr.entity(ctx.params[0] || pr.person().id);
            if (!e) {
                return pr.page({ title: XN.t("pr.sheet.missing"), primary: { label: XN.t("pr.nav.entities"), icon: "users", href: XN.router.href("profiler.entities") } },
                    ui.state({ kind: "error", title: XN.t("pr.sheet.missing"), text: XN.t("pr.sheet.missing_text", { id: ctx.params[0] || "" }) }));
            }
            if (e.type === "person") { pr.setPerson(e.id); }
            const st = ctx.local;
            st.refresh = ctx.refresh;
            st.go = ctx.go;
            if (st.for !== e.id) { st.for = e.id; st.tab = "fields"; st.open = {}; st.allEvents = false; st.appliedTab = ""; }
            /* #/profiler/entity/<id>/<tab> opens a tab */
            if (ctx.params[1] && st.appliedTab !== ctx.params[1]) { st.appliedTab = ctx.params[1]; st.tab = ctx.params[1]; }
            const isCurrent = e.type === "person" && pr.person().id === e.id;
            const rels = lib.relationsOf(d, e.id);
            const events = pr.profile.eventsOf(d, e.id);
            const media = lib.mediaOf(d, e.id);
            const fieldCount = lib.fields(d, e).length + (e.born ? 1 : 0);
            const sources = lib.sourcesOfEntity(d, e).length;

            const panes = [
                { value: "fields", label: XN.t("pr.sheet.fields") + " " + fieldCount, icon: "list", node: function () { return fieldsTable(d, e, st); } },
                e.type === "person" ? { value: "profile", label: XN.t("pr.pf.tab"), icon: "user", node: function () { return pr.profilePane(e, ctx.refresh); } } : null,
                { value: "network", label: XN.t("pr.sheet.network") + " " + rels.length, icon: "graph", node: function () { return networkPane(d, e); } },
                { value: "timeline", label: XN.t("pr.sheet.events") + " " + events.length, icon: "clock", node: function () { return timelinePane(d, e, st); } },
            ].filter(Boolean).concat(media.length ? [{ value: "media", label: XN.t("pr.sheet.media") + " " + media.length, icon: "media", node: function () { return mediaPane(d, e); } }] : []).concat([
                { value: "sources", label: XN.t("pr.sheet.sources") + " " + sources, icon: "archive", node: function () { return sourcesPane(d, e); } },
                { value: "history", label: XN.t("pr.sheet.log"), icon: "refresh", node: function () { return historyPane(d, e); } },
            ]);
            if (!panes.some(function (p) { return p.value === st.tab; })) { st.tab = "fields"; }
            const tabs = ui.tabs(panes.map(function (p) { return { value: p.value, label: p.label, icon: p.icon }; }), st.tab, function (v) { st.tab = v; ctx.refresh(); });
            const body = panes.map(function (p) { return h("div.pr-pane", { hidden: p.value !== st.tab }, p.node()); });

            const seedable = pr.lookups.seedOf(e);
            return h("div.pr-sheet", pr.page({ eyebrow: pr.typeLabel(e.type), title: e.name, lead: e.summary ? h("span", pr.text(e.summary)) : "",
                primary: seedable ? { label: XN.t("pr.lk.entity_btn"), icon: "search", href: XN.router.href("profiler.lookups", "entity", e.id) } : { label: XN.t("pr.nav.graph"), icon: "graph", href: XN.router.href("profiler.graph", e.id) },
                secondary: [].concat(seedable ? [{ label: XN.t("pr.nav.graph"), icon: "graph", href: XN.router.href("profiler.graph", e.id) }] : [], [{ label: XN.t("pr.sheet.export"), icon: "download", href: XN.router.href("profiler.export", "markdown") }]) },
            identityPanel(d, e, isCurrent), tabs, body));
        },
    });
})();
