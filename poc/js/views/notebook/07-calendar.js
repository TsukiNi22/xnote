/* xnote POC - Notebook > Calendar: month grid with events, task due dates and journal days; day panel; quick add of an event.
   Route: #/notebook/calendar[/<YYYY-MM-DD>]. View id: notebook.calendar */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;
    const MAX_CHIPS = 3; // items drawn in a day cell before "+n"

    function itemsOf(ctx, iso, journalDays) {
        const out = [];
        ctx.data.events.forEach(function (e) { if (e.date === iso) { out.push({ kind: "event:" + e.kind, label: (e.time ? e.time + " " : "") + e.title, ev: e }); } });
        ctx.data.tasks.forEach(function (t) { if (t.due === iso) { out.push({ kind: t.done ? "task done" : "task", label: t.title, task: t }); } });
        if (journalDays[iso]) { out.push({ kind: "journal", label: XN.t("nb.nav.journal") }); }
        return out;
    }

    XN.views.register("notebook.calendar", {
        titleKey: "nb.nav.calendar", icon: "calendar", section: "main", order: 60, wide: true,
        render: function (ctx) {
            const st = ctx.local;
            const sel = ctx.params[0] || st.sel || XN.util.today();
            st.sel = sel;
            const month = st.month || sel.slice(0, 7);
            const y = Number(month.slice(0, 4));
            const m0 = Number(month.slice(5, 7)) - 1;
            const journalDays = {};
            ctx.data.journal.forEach(function (j) { journalDays[j.date] = true; });
            function move(d) { const nd = new Date(y, m0 + d, 1); st.month = nd.getFullYear() + "-" + XN.util.pad2(nd.getMonth() + 1); ctx.refresh(); }
            const grid = h("div.cal-grid", nb.weekdayNames().map(function (n) { return h("div.cal-wd", n); }));
            nb.monthGrid(y, m0).forEach(function (week) {
                week.forEach(function (iso) {
                    if (!iso) { grid.appendChild(h("div.cal-cell.empty")); return; }
                    const items = itemsOf(ctx, iso, journalDays);
                    grid.appendChild(h("button.cal-cell" + (iso === sel ? ".sel" : "") + (iso === XN.util.today() ? ".today" : ""), { type: "button", "aria-label": XN.i18n.date(iso, "long"), onclick: function () { st.sel = iso; ctx.refresh(); } },
                        h("span.n", String(Number(iso.slice(8)))),
                        items.slice(0, MAX_CHIPS).map(function (it) { return h("span.cal-chip." + it.kind.split(" ")[0].replace(":", "-") + (it.kind.indexOf("done") >= 0 ? ".done" : ""), it.label); }),
                        items.length > MAX_CHIPS ? h("span.cal-more", "+" + (items.length - MAX_CHIPS)) : null));
                });
            });
            const dayItems = itemsOf(ctx, sel, journalDays);
            const titleIn = h("input", { type: "text", placeholder: XN.t("nb.cal.new_event"), "aria-label": XN.t("nb.cal.new_event") });
            const timeIn = h("input", { type: "time", "aria-label": XN.t("nb.cal.time") });
            function add() {
                if (!titleIn.value.trim()) { titleIn.focus(); return; }
                ctx.data.events.push({ id: XN.util.uid("ev"), date: sel, time: timeIn.value, title: titleIn.value.trim(), kind: "meeting" });
                nb.touch(); XN.ui.toast(XN.t("nb.cal.added")); ctx.refresh();
            }
            const side = h("div.stack-l",
                h("section.card", h("div.card-head", h("h2", XN.i18n.date(sel, "long"))),
                    dayItems.length ? h("ul.list", dayItems.map(function (it) {
                        if (it.ev) { return h("li", h("div.row", { style: { cursor: "default" } }, XN.icon("calendar"), h("span.text", h("div.title", it.ev.title), h("div.sub", (it.ev.time || XN.t("nb.cal.all_day")) + " - " + XN.t("nb.event.kind." + it.ev.kind))),
                            h("button.icon-btn", { type: "button", "aria-label": XN.t("ui.delete"), style: { width: "28px", height: "28px" }, onclick: function () { ctx.data.events.splice(ctx.data.events.indexOf(it.ev), 1); nb.touch(); ctx.refresh(); } }, XN.icon("trash")))); }
                        if (it.task) { return h("li", h("a.row", { href: XN.router.href("notebook.tasks", it.task.id) }, XN.icon("tasks"), h("span.text", h("div.title", it.task.title), h("div.sub", XN.t("nb.task.priority." + it.task.priority))))); }
                        return h("li", h("a.row", { href: XN.router.href("notebook.journal", sel) }, XN.icon("journal"), h("span.text", h("div.title", XN.t("nb.cal.journal_entry")))));
                    })) : h("p.muted", XN.t("nb.cal.nothing")),
                    h("div.toolbar", { style: { marginTop: "12px", marginBottom: 0 } }, titleIn, timeIn, h("button.btn.primary", { type: "button", onclick: add }, XN.icon("plus"), XN.t("ui.add")))),
                h("section.card", h("div.card-head", h("h2", XN.t("nb.cal.agenda"))),
                    h("ul.list", ctx.data.events.concat(ctx.data.tasks.filter(function (t) { return t.due && !t.done; }).map(function (t) { return { id: t.id, date: t.due, time: "", title: t.title, kind: "task" }; }))
                        .filter(function (e) { return e.date >= XN.util.today() && e.date <= XN.util.addDays(XN.util.today(), 14); }).sort(function (a, b) { return (a.date + a.time).localeCompare(b.date + b.time); })
                        .map(function (e) { return h("li", h("a.row", { href: XN.router.href("notebook.calendar", e.date) }, h("span.meta.num", XN.i18n.date(e.date, "day")), h("span.text", h("div.title", e.title)), XN.ui.badge(e.kind === "task" ? XN.t("nb.nav.tasks") : XN.t("nb.event.kind." + e.kind)))); }))));
            const title = new Intl.DateTimeFormat(XN.i18n.locale(), { month: "long", year: "numeric" }).format(new Date(y, m0, 1));
            return h("div", XN.ui.pageHeader({ eyebrow: XN.t("mode.notebook"), title: XN.t("nb.nav.calendar"), lead: XN.t("nb.cal.lead") }),
                h("div.split", { style: { gridTemplateColumns: "minmax(0, 1fr) minmax(260px, 340px)" } },
                    h("section.card", { style: { marginBottom: 0 } }, h("div.card-head", h("h2", title),
                        h("button.icon-btn", { type: "button", "aria-label": XN.t("nb.cal.prev"), onclick: function () { move(-1); } }, XN.icon("left")),
                        h("button.btn", { type: "button", onclick: function () { st.month = XN.util.today().slice(0, 7); st.sel = XN.util.today(); ctx.refresh(); } }, XN.t("ui.today")),
                        h("button.icon-btn", { type: "button", "aria-label": XN.t("nb.cal.next"), onclick: function () { move(1); } }, XN.icon("right"))), grid,
                        h("div.cluster.xs.muted", { style: { marginTop: "10px" } }, h("span.cal-chip.event-meeting", XN.t("nb.event.kind.meeting")), h("span.cal-chip.event-deadline", XN.t("nb.event.kind.deadline")), h("span.cal-chip.event-personal", XN.t("nb.event.kind.personal")), h("span.cal-chip.event-travel", XN.t("nb.event.kind.travel")), h("span.cal-chip.task", XN.t("nb.nav.tasks")), h("span.cal-chip.journal", XN.t("nb.nav.journal")))),
                    side));
        },
    });
})();
