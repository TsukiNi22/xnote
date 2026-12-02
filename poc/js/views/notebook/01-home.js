/* xnote POC - Notebook > Home: today (agenda, tasks, a line for the journal), KPI tiles, quick actions, the pages to continue,
   the sections of the wiki, the next 7 days and what needs attention. View id: notebook.home */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;
    const ui = XN.ui;
    const t = XN.t;

    const ITEM_ICON = { event: "calendar", task: "tasks", journal: "journal" };

    function itemRow(it) {
        const href = it.type === "task" ? XN.router.href("notebook.tasks", it.id) : XN.router.href("notebook.calendar", it.date);
        return h("li", h("a.nb-line.k-" + it.kind, { href: href },
            h("span.nb-line-time", it.time || (it.type === "task" ? t("nb.nav.tasks") : t("nb.cal.all_day"))),
            XN.icon(ITEM_ICON[it.type]),
            h("span.nb-line-title" + (it.done ? ".done" : ""), it.title)));
    }

    function todayPanel(ctx) {
        const d = ctx.data;
        const today = XN.util.today();
        const items = nb.cal.itemsOf(d, today, { journal: false });
        const entry = nb.jr.byDate(d.journal)[today];
        const input = h("input", { type: "text", placeholder: t("nb.home.jot"), "aria-label": t("nb.home.jot"), "data-fk": "jot" });
        function jot() {
            if (!nb.jr.quickAdd(d.journal, today, input.value)) { input.focus(); return; }
            nb.touch(); ui.toast(t("nb.home.jotted")); nb.kit.redraw(ctx.refresh, "jot");
        }
        input.addEventListener("keydown", function (ev) { if (ev.key === "Enter") { ev.preventDefault(); jot(); } });
        const day = XN.util.parseISO(today);
        return h("section.nb-today", { "aria-label": t("nb.home.today") },
            h("div.nb-today-date", h("span.nb-today-num", String(day.getDate())), h("span.nb-today-text", h("b", t("nb.home.today")), h("span", XN.i18n.date(today, "long")))),
            h("div.nb-today-agenda", items.length ? h("ul.nb-lines", items.map(itemRow)) : h("p.muted.small", t("nb.home.today_free"))),
            h("div.nb-today-journal",
                entry ? h("p.nb-today-excerpt", XN.md.strip(entry.body).slice(0, 180)) : null,
                h("div.nb-jot", input, ui.action({ label: t("nb.home.jot_go"), icon: "plus", onClick: jot })),
                h("a.small", { href: XN.router.href("notebook.journal", today) }, entry ? t("nb.home.open_journal") : t("nb.home.write_journal"))));
    }

    function recentCards(pages) {
        return h("div.nb-cards", pages.map(function (p) {
            return h("a.nb-card", { href: XN.router.href("notebook.wiki", p.id) },
                h("span.nb-card-section", p.pinned ? XN.icon("star") : null, p.folder),
                h("span.nb-card-title", p.title),
                h("span.nb-card-text", XN.md.strip(p.body.replace(/^# .*\n/, "")).slice(0, 120)),
                h("span.nb-card-foot", h("span", (p.authors || [])[0] || ""), h("span", XN.i18n.date(p.updated, "day"))));
        }));
    }

    XN.views.register("notebook.home", {
        titleKey: "nb.home.title", icon: "home", section: "main", order: 0, wide: true,
        render: function (ctx) {
            const d = ctx.data;
            const today = XN.util.today();
            const open = d.tasks.filter(function (x) { return !x.done; });
            const late = open.filter(function (x) { return nb.taskState(x) === "overdue"; });
            const dueToday = open.filter(function (x) { return nb.taskState(x) === "today"; });
            const recent = d.pages.slice().sort(function (a, b) { return a.updated < b.updated ? 1 : (a.updated > b.updated ? -1 : 0); }).slice(0, 6);
            const tree = nb.wikiLib.tree(d.pages, d.sections);
            const missing = nb.graph().nodes.filter(function (n) { return n.missing; });
            const orphans = nb.orphans();
            const unarchived = d.bookmarks.filter(function (b) { return !b.archived; });
            const other = XN.i18n.lang === "fr" ? "fr" : "en";
            const untranslated = d.pages.filter(function (p) { return !nb.wikiLib.translated(p, other); });
            const coming = nb.cal.agenda(d, XN.util.addDays(today, 1), 7, { journal: false });

            const alerts = [];
            if (late.length) { alerts.push({ icon: "alert", title: t("nb.home.alert.overdue", { n: late.length }), sub: late[0].title, href: XN.router.href("notebook.tasks"), badge: ui.tag(t("nb.task.state.overdue"), "danger") }); }
            if (dueToday.length) { alerts.push({ icon: "tasks", title: t("nb.home.alert.today", { n: dueToday.length }), sub: dueToday[0].title, href: XN.router.href("notebook.tasks") }); }
            if (!nb.jr.byDate(d.journal)[today]) { alerts.push({ icon: "journal", title: t("nb.home.alert.journal"), sub: XN.i18n.date(today, "long"), href: XN.router.href("notebook.journal", today) }); }
            if (missing.length) { alerts.push({ icon: "link", title: t("nb.home.alert.missing", { n: missing.length }), sub: missing.slice(0, 2).map(function (n) { return n.title; }).join(", "), href: XN.router.href("notebook.graph") }); }
            if (orphans.length) { alerts.push({ icon: "wiki", title: t("nb.home.alert.orphans", { n: orphans.length }), sub: orphans[0].title, href: XN.router.href("notebook.wiki", orphans[0].id) }); }
            if (untranslated.length) { alerts.push({ icon: "globe", title: t("nb.home.alert.untranslated", { n: untranslated.length, lang: nb.langName(other) }), sub: untranslated[0].title, href: XN.router.href("notebook.wiki") }); }
            if (unarchived.length) { alerts.push({ icon: "archive", title: t("nb.home.alert.unarchived", { n: unarchived.length }), sub: unarchived[0].title, href: XN.router.href("notebook.bookmarks", unarchived[0].id) }); }

            const sections = h("div.nb-sections", tree.map(function (s) {
                return h("button.nb-section", { type: "button", onclick: function () { XN.state.set({ nbWikiSection: s.folder }); ctx.go(XN.router.href("notebook.wiki")); } },
                    XN.icon("folder"), h("span.nb-section-name", s.folder), h("span.nb-section-n", String(s.count)));
            }));
            const upcoming = coming.length ? h("div.nb-upcoming", coming.map(function (day) {
                return h("div.nb-up-day", h("h3", XN.i18n.date(day.date, "weekday") + " " + XN.i18n.date(day.date, "day")), h("ul.nb-lines", day.items.map(itemRow)));
            })) : ui.state({ kind: "empty", icon: "calendar", title: t("nb.home.nothing_coming") });

            return ui.page({ eyebrow: t("mode.notebook"), title: d.base.name, lead: t("nb.home.lead"), wide: true, primary: { label: t("nb.wiki.new"), icon: "plus", href: XN.router.href("notebook.templates") },
                secondary: [{ label: t("nb.home.q_search"), icon: "search", onClick: function () { XN.palette.open(); } }, { label: t("nb.nav.web_short"), icon: "globe", href: XN.router.href("notebook.web") }] },
                h("div.nb-home",
                    todayPanel(ctx),
                    h("div.dash-kpis", [
                        { label: t("nb.home.pages"), value: d.pages.length, icon: "wiki", sub: t("nb.home.k_folders", { n: tree.length }), href: XN.router.href("notebook.wiki") },
                        { label: t("nb.home.open_tasks"), value: open.length, icon: "tasks", tone: late.length ? "warn" : "", sub: late.length ? t("nb.home.k_overdue", { n: late.length }) : t("nb.home.k_ontime"), href: XN.router.href("notebook.tasks") },
                        { label: t("nb.home.streak"), value: t("nb.home.streak_days", { n: nb.jr.streak(d.journal, today) }), icon: "journal", sub: t("nb.home.k_streak", { n: d.journal.length }), href: XN.router.href("notebook.journal") },
                        { label: t("nb.home.media"), value: d.media.length, icon: "media", href: XN.router.href("notebook.media") },
                        { label: t("nb.home.bookmarks"), value: d.bookmarks.length, icon: "bookmark", sub: t("nb.home.k_archived", { n: d.bookmarks.length - unarchived.length }), href: XN.router.href("notebook.bookmarks") },
                    ].map(ui.kpi)),
                    h("div.dash-cols",
                        h("div.dash-main",
                            ui.panel({ title: t("nb.home.recent"), icon: "clock", actions: [{ label: t("nb.home.all_pages"), ghost: true, sm: true, href: XN.router.href("notebook.wiki") }] }, recentCards(recent)),
                            ui.panel({ title: t("nb.home.sections"), icon: "folder" }, sections)),
                        h("div.dash-side",
                            ui.panel({ title: t("nb.home.upcoming"), icon: "calendar", actions: [{ label: t("nb.home.q_calendar"), ghost: true, sm: true, href: XN.router.href("notebook.calendar") }] }, upcoming),
                            ui.panel({ title: t("nb.home.attention"), icon: "alert", count: alerts.length, flush: true }, ui.list(alerts, { dense: true, empty: ui.state({ kind: "empty", icon: "check", title: t("nb.home.alerts_none") }) }))))));
        },
    });
})();
