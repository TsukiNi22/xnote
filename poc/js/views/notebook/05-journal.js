/* xnote POC - Notebook > Journal: one Markdown entry per day, mood, mini calendar, linked tasks of the day.
   Route: #/notebook/journal[/<YYYY-MM-DD>]. View id: notebook.journal. Also defines XN.notebook.monthGrid (used by calendar). */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;

    /* weeks (Monday first) of a month: [[iso | null x7] x n] */
    nb.monthGrid = function (year, month0) {
        const first = new Date(year, month0, 1);
        const lead = (first.getDay() + 6) % 7;
        const days = new Date(year, month0 + 1, 0).getDate();
        const cells = [];
        for (let i = 0; i < lead; i += 1) { cells.push(null); }
        for (let d = 1; d <= days; d += 1) { cells.push(year + "-" + XN.util.pad2(month0 + 1) + "-" + XN.util.pad2(d)); }
        while (cells.length % 7) { cells.push(null); }
        const weeks = [];
        for (let i = 0; i < cells.length; i += 7) { weeks.push(cells.slice(i, i + 7)); }
        return weeks;
    };
    nb.weekdayNames = function () {
        const base = new Date(2024, 0, 1); // a Monday
        const out = [];
        for (let i = 0; i < 7; i += 1) { out.push(new Intl.DateTimeFormat(XN.i18n.locale(), { weekday: "short" }).format(new Date(base.getFullYear(), 0, 1 + i))); }
        return out;
    };

    function miniCalendar(ctx, selected, entries) {
        const st = ctx.local;
        const cur = st.month || selected.slice(0, 7);
        const y = Number(cur.slice(0, 4));
        const m0 = Number(cur.slice(5, 7)) - 1;
        const title = new Intl.DateTimeFormat(XN.i18n.locale(), { month: "long", year: "numeric" }).format(new Date(y, m0, 1));
        function move(delta) { const d = new Date(y, m0 + delta, 1); st.month = d.getFullYear() + "-" + XN.util.pad2(d.getMonth() + 1); ctx.refresh(); }
        const grid = h("div.mini-cal", nb.weekdayNames().map(function (n) { return h("span.wd", n.slice(0, 2)); }));
        nb.monthGrid(y, m0).forEach(function (week) {
            week.forEach(function (iso) {
                if (!iso) { grid.appendChild(h("span")); return; }
                const has = entries[iso];
                grid.appendChild(h("a.day" + (iso === selected ? ".sel" : "") + (iso === XN.util.today() ? ".today" : "") + (has ? ".has" : ""), { href: XN.router.href("notebook.journal", iso), "aria-label": XN.i18n.date(iso, "long") }, String(Number(iso.slice(8)))));
            });
        });
        return h("div.card", { style: { padding: "var(--pad)" } },
            h("div.card-head", h("button.icon-btn", { type: "button", "aria-label": XN.t("nb.cal.prev"), onclick: function () { move(-1); } }, XN.icon("left")), h("h3", { style: { textAlign: "center", fontSize: "var(--fs)" } }, title),
                h("button.icon-btn", { type: "button", "aria-label": XN.t("nb.cal.next"), onclick: function () { move(1); } }, XN.icon("right"))), grid,
            h("a.btn", { style: { marginTop: "10px", width: "100%" }, href: XN.router.href("notebook.journal", XN.util.today()) }, XN.t("ui.today")));
    }

    function entryCard(ctx, date, entries) {
        const st = ctx.local;
        const entry = entries[date];
        const editing = st.editing === date;
        const mood = entry ? entry.mood : 0;
        const head = h("div.card-head", h("h2", XN.i18n.date(date, "long")),
            entry && !editing ? h("button.btn", { type: "button", onclick: function () { st.editing = date; ctx.refresh(); } }, XN.icon("edit"), XN.t("ui.edit")) : null);
        if (editing || !entry) {
            const area = h("textarea", { rows: 10, placeholder: XN.t("nb.journal.placeholder"), "aria-label": XN.t("nb.journal.entry") });
            area.value = entry ? entry.body : "";
            let picked = mood || 3;
            const moodSeg = h("div.seg", { role: "group", "aria-label": XN.t("nb.journal.mood") }, [1, 2, 3, 4, 5].map(function (n) {
                return h("button", { type: "button", class: n === picked ? "on" : "", onclick: function (ev) { picked = n; moodSeg.querySelectorAll("button").forEach(function (b) { b.classList.toggle("on", b === ev.currentTarget); }); } }, String(n));
            }));
            return h("section.card", head, h("div.stack", h("div.cluster", h("span.muted.small", XN.t("nb.journal.mood")), moodSeg), area,
                h("div.cluster", h("button.btn.primary", { type: "button", onclick: function () {
                    const body = area.value.trim();
                    if (!body) { XN.ui.toast(XN.t("nb.journal.empty")); return; }
                    if (entry) { entry.body = body; entry.mood = picked; } else { ctx.data.journal.unshift({ date: date, mood: picked, body: body }); }
                    st.editing = null; nb.touch(); XN.ui.toast(XN.t("nb.journal.saved")); ctx.refresh();
                } }, XN.icon("check"), XN.t("ui.save")), entry ? h("button.btn", { type: "button", onclick: function () { st.editing = null; ctx.refresh(); } }, XN.t("ui.cancel")) : null)));
        }
        const body = h("div");
        XN.md.mount(body, entry.body, { resolveLink: nb.resolve });
        const tasksDue = ctx.data.tasks.filter(function (t) { return t.due === date; });
        return h("section.card", head, h("div.cluster.small.muted", { style: { marginBottom: "10px" } }, XN.t("nb.journal.mood"), ": " + entry.mood + " / 5"), body,
            tasksDue.length ? h("div", h("h3", XN.t("nb.journal.tasks_day")), h("ul.list", tasksDue.map(function (t) { return h("li", h("a.row", { href: XN.router.href("notebook.tasks", t.id) }, XN.icon(t.done ? "check" : "tasks"), h("span.text", h("div.title", t.title)))); }))) : null);
    }

    XN.views.register("notebook.journal", {
        titleKey: "nb.nav.journal", icon: "journal", section: "main", order: 40, wide: true, count: function (ctx) { return ctx.data.journal.length; },
        render: function (ctx) {
            const date = ctx.params[0] || XN.util.today();
            const entries = {};
            ctx.data.journal.forEach(function (j) { entries[j.date] = j; });
            const timeline = ctx.data.journal.slice().sort(function (a, b) { return a.date < b.date ? 1 : -1; });
            return h("div", XN.ui.pageHeader({ eyebrow: XN.t("mode.notebook"), title: XN.t("nb.nav.journal"), lead: XN.t("nb.journal.lead") }),
                h("div.split", h("div.stack-l", miniCalendar(ctx, date, entries),
                    h("div.card", { style: { padding: "var(--pad)" } }, h("h3", { style: { marginTop: 0 } }, XN.t("nb.journal.timeline")),
                        h("ul.list", timeline.slice(0, 8).map(function (j) { return h("li", h("a.row" + (j.date === date ? ".on" : ""), { href: XN.router.href("notebook.journal", j.date) }, h("span.text", h("div.title", XN.i18n.date(j.date, "day")), h("div.sub", XN.md.strip(j.body).slice(0, 50))), h("span.meta", j.mood + "/5"))); })))),
                    h("div.split-main", entryCard(ctx, date, entries))));
        },
    });
})();
