/* xnote POC - Notebook > Home: a dashboard (ui.dash): KPI tiles, quick actions, recent pages, what to look at, what is coming.
   View id: notebook.home */
(function () {
    "use strict";

    const XN = window.XN;
    const nb = XN.notebook;
    const t = XN.t;

    XN.views.register("notebook.home", {
        titleKey: "nb.home.title", icon: "home", section: "main", order: 0,
        render: function (ctx) {
            const d = ctx.data;
            const today = XN.util.today();
            const open = d.tasks.filter(function (x) { return !x.done; });
            const late = open.filter(function (x) { return nb.taskState(x) === "overdue"; });
            const dueToday = open.filter(function (x) { return nb.taskState(x) === "today"; });
            const hasEntry = d.journal.some(function (j) { return j.date === today; });
            const recent = d.pages.slice().sort(function (a, b) { return a.updated < b.updated ? 1 : (a.updated > b.updated ? -1 : 0); }).slice(0, 7);
            const nextEvents = d.events.filter(function (e) { return e.date >= today; }).sort(function (a, b) { return a.date < b.date ? -1 : 1; }).slice(0, 5);
            const missing = nb.graph().nodes.filter(function (n) { return n.missing; });
            const orphans = nb.orphans();
            const unarchived = d.bookmarks.filter(function (b) { return !b.archived; });
            const last = recent[0];

            const alerts = [];
            if (late.length) { alerts.push({ icon: "alert", title: t("nb.home.alert.overdue", { n: late.length }), sub: late[0].title, href: XN.router.href("notebook.tasks"), badge: XN.ui.tag(t("nb.task.state.overdue"), "danger") }); }
            if (dueToday.length) { alerts.push({ icon: "tasks", title: t("nb.home.alert.today", { n: dueToday.length }), sub: dueToday[0].title, href: XN.router.href("notebook.tasks") }); }
            if (!hasEntry) { alerts.push({ icon: "journal", title: t("nb.home.alert.journal"), sub: XN.i18n.date(today, "long"), href: XN.router.href("notebook.journal", today) }); }
            if (missing.length) { alerts.push({ icon: "link", title: t("nb.home.alert.missing", { n: missing.length }), sub: missing.slice(0, 2).map(function (n) { return n.title; }).join(", "), href: XN.router.href("notebook.graph") }); }
            if (orphans.length) { alerts.push({ icon: "wiki", title: t("nb.home.alert.orphans", { n: orphans.length }), sub: orphans[0].title, href: XN.router.href("notebook.wiki", orphans[0].id) }); }
            if (unarchived.length) { alerts.push({ icon: "archive", title: t("nb.home.alert.unarchived", { n: unarchived.length }), sub: unarchived[0].title, href: XN.router.href("notebook.bookmarks", unarchived[0].id) }); }

            return XN.ui.page({ eyebrow: t("mode.notebook"), title: d.base.name, lead: t("nb.home.lead"), primary: { label: t("nb.wiki.new"), icon: "plus", href: XN.router.href("notebook.templates") } },
                XN.ui.dash({
                    kpis: [
                        { label: t("nb.home.pages"), value: d.pages.length, icon: "wiki", sub: t("nb.home.k_folders", { n: Object.keys(XN.util.groupBy(d.pages, function (p) { return p.folder; })).length }), href: XN.router.href("notebook.wiki") },
                        { label: t("nb.home.open_tasks"), value: open.length, icon: "tasks", tone: late.length ? "warn" : "", sub: late.length ? t("nb.home.k_overdue", { n: late.length }) : t("nb.home.k_ontime"), href: XN.router.href("notebook.tasks") },
                        { label: t("nb.home.media"), value: d.media.length, icon: "media", href: XN.router.href("notebook.media") },
                        { label: t("nb.home.bookmarks"), value: d.bookmarks.length, icon: "bookmark", sub: t("nb.home.k_archived", { n: d.bookmarks.length - unarchived.length }), href: XN.router.href("notebook.bookmarks") },
                        { label: t("nb.home.snippets") + " / " + t("nb.home.tables"), value: d.snippets.length + " / " + d.tables.length, icon: "code", href: XN.router.href("notebook.snippets") },
                    ],
                    quick: [
                        { label: hasEntry ? t("nb.home.open_journal") : t("nb.home.write_journal"), icon: "journal", href: XN.router.href("notebook.journal", today) },
                        { label: t("nb.home.q_search"), icon: "search", onClick: function () { XN.palette.open(); } },
                        { label: t("nb.nav.web_short"), icon: "globe", href: XN.router.href("notebook.web") },
                        { label: t("nb.home.q_task"), icon: "tasks", href: XN.router.href("notebook.tasks") },
                        last ? { label: t("nb.home.q_last", { title: last.title }), icon: "wiki", href: XN.router.href("notebook.wiki", last.id) } : null,
                    ].filter(Boolean),
                    recent: { title: t("nb.home.recent"), actions: [{ label: t("nb.home.all_pages"), ghost: true, sm: true, href: XN.router.href("notebook.wiki") }],
                        items: recent.map(function (p) { return { icon: p.pinned ? "star" : "wiki", title: p.title, sub: p.folder + (p.tags.length ? " - " + p.tags.slice(0, 3).map(function (x) { return "#" + x; }).join(" ") : ""), meta: XN.i18n.date(p.updated), href: XN.router.href("notebook.wiki", p.id) }; }) },
                    alerts: { title: t("ui.alerts"), items: alerts, empty: XN.ui.state({ kind: "empty", icon: "check", title: t("nb.home.alerts_none") }) },
                    activity: { title: t("nb.home.upcoming"), items: nextEvents.map(function (e) { return { icon: "calendar", title: e.title, sub: XN.i18n.date(e.date, "short") + (e.time ? " - " + e.time : ""), badge: t("nb.event.kind." + e.kind), href: XN.router.href("notebook.calendar", e.date) }; }),
                        empty: XN.ui.state({ kind: "empty", icon: "calendar", title: t("nb.home.nothing_coming"), action: { label: t("nb.nav.calendar"), href: XN.router.href("notebook.calendar") } }) },
                }));
        },
    });
})();
