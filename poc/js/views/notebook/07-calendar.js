/* xnote POC - Notebook > Calendar: month grid with events, task due dates and journal days; day panel; quick add of an event.
   Route: #/notebook/calendar[/<YYYY-MM-DD>]. View id: notebook.calendar */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;
    const ui = XN.ui;
    const t = XN.t;
    const AGENDA_DAYS = 14; // look-ahead of the agenda
    const MAX_CHIPS = 3; // items drawn in a day cell before "+n"

    function itemsOf(ctx, iso, journalDays) {
        const out = [];
        ctx.data.events.forEach(function (e) { if (e.date === iso) { out.push({ kind: "event:" + e.kind, label: (e.time ? e.time + " " : "") + e.title, ev: e }); } });
        ctx.data.tasks.forEach(function (tk) { if (tk.due === iso) { out.push({ kind: tk.done ? "task done" : "task", label: tk.title, task: tk }); } });
        if (journalDays[iso]) { out.push({ kind: "journal", label: t("nb.nav.journal") }); }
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
            const titleIn = h("input", { type: "text", placeholder: t("nb.cal.new_event"), "aria-label": t("nb.cal.new_event") });
            const timeIn = h("input", { type: "time", "aria-label": t("nb.cal.time") });
            function add() {
                if (!titleIn.value.trim()) { titleIn.focus(); return; }
                ctx.data.events.push({ id: XN.util.uid("ev"), date: sel, time: timeIn.value, title: titleIn.value.trim(), kind: "meeting" });
                nb.touch(); ui.toast(t("nb.cal.added")); ctx.refresh();
            }
            function askDelete(ev) {
                ui.confirmDanger(t("nb.cal.delete_title", { title: ev.title }), t("nb.cal.delete_text"), function () { ctx.data.events.splice(ctx.data.events.indexOf(ev), 1); nb.touch(); ctx.refresh(); });
            }
            const dayList = ui.list(dayItems.map(function (it) {
                if (it.ev) { return { icon: "calendar", title: it.ev.title, sub: (it.ev.time || t("nb.cal.all_day")) + " - " + t("nb.event.kind." + it.ev.kind), onClick: function () { askDelete(it.ev); } }; }
                if (it.task) { return { icon: "tasks", title: it.task.title, sub: t("nb.task.priority." + it.task.priority), href: XN.router.href("notebook.tasks", it.task.id) }; }
                return { icon: "journal", title: t("nb.cal.journal_entry"), href: XN.router.href("notebook.journal", sel) };
            }), { dense: true, empty: ui.state({ kind: "empty", icon: "calendar", title: t("nb.cal.nothing") }) });
            const today = XN.util.today();
            const agendaItems = ctx.data.events.concat(ctx.data.tasks.filter(function (tk) { return tk.due && !tk.done; }).map(function (tk) { return { id: tk.id, date: tk.due, time: "", title: tk.title, kind: "task" }; }))
                .filter(function (e) { return e.date >= today && e.date <= XN.util.addDays(today, AGENDA_DAYS); }).sort(function (a, b) { return (a.date + a.time).localeCompare(b.date + b.time); });
            const side = h("div.nb-side",
                ui.panel({ title: XN.i18n.date(sel, "long"), icon: "calendar", flush: true, footer: h("div.toolbar.nb-quickadd", titleIn, timeIn, h("button.btn.primary.sm", { type: "button", onclick: add }, XN.icon("plus"), t("ui.add"))) }, dayList),
                ui.panel({ title: t("nb.cal.agenda"), icon: "clock", flush: true }, ui.list(agendaItems.map(function (e) {
                    return { title: e.title, sub: XN.i18n.date(e.date, "day") + (e.time ? " - " + e.time : ""), badge: e.kind === "task" ? t("nb.nav.tasks") : t("nb.event.kind." + e.kind), href: XN.router.href("notebook.calendar", e.date) };
                }), { dense: true, empty: ui.state({ kind: "empty", icon: "calendar", title: t("nb.cal.agenda_empty") }) })));
            const title = new Intl.DateTimeFormat(XN.i18n.locale(), { month: "long", year: "numeric" }).format(new Date(y, m0, 1));
            const legend = h("div.cluster.xs.muted", h("span.cal-chip.event-meeting", t("nb.event.kind.meeting")), h("span.cal-chip.event-deadline", t("nb.event.kind.deadline")), h("span.cal-chip.event-personal", t("nb.event.kind.personal")), h("span.cal-chip.event-travel", t("nb.event.kind.travel")), h("span.cal-chip.task", t("nb.nav.tasks")), h("span.cal-chip.journal", t("nb.nav.journal")));
            return ui.page({ eyebrow: t("mode.notebook"), title: t("nb.nav.calendar"), lead: t("nb.cal.lead"), wide: true, primary: { label: t("ui.today"), icon: "calendar", onClick: function () { st.month = today.slice(0, 7); st.sel = today; ctx.refresh(); } } },
                ui.split({ sideWidth: "340px", sideBox: false, side: side, main: ui.panel({ title: title, icon: "calendar", footer: legend, actions: [
                    { icon: "left", title: t("nb.cal.prev"), ghost: true, sm: true, onClick: function () { move(-1); } },
                    { icon: "right", title: t("nb.cal.next"), ghost: true, sm: true, onClick: function () { move(1); } }] }, grid) }));
        },
    });
})();
