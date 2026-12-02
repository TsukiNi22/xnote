/* xnote POC - Notebook > Home: dashboard (today, recent pages, pinned, counters). View id: notebook.home */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;

    function counter(icon, value, label, href) {
        return h("a.tile", { href: href }, h("div.cluster", XN.icon(icon), h("span.muted.small", label)), h("div", { style: { fontSize: "var(--h2)", fontWeight: 700 } }, String(value)));
    }

    XN.views.register("notebook.home", {
        titleKey: "nb.home.title", icon: "home", section: "main", order: 0,
        render: function (ctx) {
            const d = ctx.data;
            const today = XN.util.today();
            const open = d.tasks.filter(function (t) { return !t.done; });
            const dueNow = open.filter(function (t) { const s = nb.taskState(t); return s === "overdue" || s === "today"; });
            const entry = d.journal.filter(function (j) { return j.date === today; })[0];
            const recent = d.pages.slice().sort(function (a, b) { return a.updated < b.updated ? 1 : -1; }).slice(0, 6);
            const nextEvents = d.events.filter(function (e) { return e.date >= today; }).sort(function (a, b) { return a.date < b.date ? -1 : 1; }).slice(0, 4);

            const todayCard = XN.ui.card(XN.t("nb.home.today"), h("div.stack",
                h("div.muted.small", XN.i18n.date(today, "long")),
                dueNow.length ? h("ul.list", dueNow.map(function (t) {
                    return h("li", h("a.row", { href: XN.router.href("notebook.tasks", t.id) }, XN.icon("tasks"), h("span.text", h("div.title", t.title), h("div.sub", XN.t("nb.task.state." + nb.taskState(t)))), XN.ui.badge(XN.t("nb.task.priority." + t.priority), t.priority === 1 ? "warn" : "")));
                })) : h("p.muted", XN.t("nb.home.nothing_due")),
                entry ? h("a.btn", { href: XN.router.href("notebook.journal", today) }, XN.icon("journal"), XN.t("nb.home.open_journal")) : h("a.btn.primary", { href: XN.router.href("notebook.journal", today) }, XN.icon("plus"), XN.t("nb.home.write_journal"))));

            const recentCard = XN.ui.card(XN.t("nb.home.recent"), h("ul.list", recent.map(function (p) {
                return h("li", h("a.row", { href: XN.router.href("notebook.wiki", p.id) }, XN.icon("wiki"), h("span.text", h("div.title", p.title), h("div.sub", p.folder + " - " + XN.i18n.date(p.updated))), p.pinned ? XN.icon("star") : null));
            })));

            const eventsCard = XN.ui.card(XN.t("nb.home.upcoming"), h("ul.list", nextEvents.map(function (e) {
                return h("li", h("a.row", { href: XN.router.href("notebook.calendar", e.date) }, XN.icon("calendar"), h("span.text", h("div.title", e.title), h("div.sub", XN.i18n.date(e.date, "short") + (e.time ? " - " + e.time : ""))), XN.ui.badge(XN.t("nb.event.kind." + e.kind))));
            })));

            return h("div",
                XN.ui.pageHeader({ eyebrow: XN.t("mode.notebook"), title: ctx.data.base.name, lead: XN.t("nb.home.lead") }),
                h("div.grid.stats", { style: { "--min": "170px", marginBottom: "var(--card-gap)" } },
                    counter("wiki", d.pages.length, XN.t("nb.home.pages"), XN.router.href("notebook.wiki")),
                    counter("tasks", open.length, XN.t("nb.home.open_tasks"), XN.router.href("notebook.tasks")),
                    counter("media", d.media.length, XN.t("nb.home.media"), XN.router.href("notebook.media")),
                    counter("bookmark", d.bookmarks.length, XN.t("nb.home.bookmarks"), XN.router.href("notebook.bookmarks")),
                    counter("code", d.snippets.length, XN.t("nb.home.snippets"), XN.router.href("notebook.snippets")),
                    counter("table", d.tables.length, XN.t("nb.home.tables"), XN.router.href("notebook.tables"))),
                h("div.cols-2", h("div", todayCard, eventsCard), recentCard),
                h("div.callout", XN.t("nb.home.tip")));
        },
    });
})();
