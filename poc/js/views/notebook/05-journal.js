/* xnote POC - Notebook > Journal: one Markdown entry per day with a mood, a mini calendar and a timeline on the left, the entry on the right.
   Route: #/notebook/journal[/<YYYY-MM-DD>]. View id: notebook.journal. Also defines XN.notebook.monthGrid (used by calendar). */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const nb = XN.notebook;
    const t = XN.t;
    const TIMELINE_MAX = 14; // entries shown in the side timeline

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
                grid.appendChild(h("a.day" + (iso === selected ? ".sel" : "") + (iso === XN.util.today() ? ".today" : "") + (entries[iso] ? ".has" : ""), { href: XN.router.href("notebook.journal", iso), "aria-label": XN.i18n.date(iso, "long") }, String(Number(iso.slice(8)))));
            });
        });
        return ui.panel({ title: title, icon: "calendar", actions: [
            { icon: "left", title: t("nb.cal.prev"), ghost: true, sm: true, onClick: function () { move(-1); } },
            { icon: "right", title: t("nb.cal.next"), ghost: true, sm: true, onClick: function () { move(1); } }],
            footer: h("a.btn.sm", { href: XN.router.href("notebook.journal", XN.util.today()) }, t("ui.today")) }, grid);
    }

    function timelinePanel(date, timeline) {
        return ui.panel({ title: t("nb.journal.timeline"), icon: "clock", flush: true, actions: [{ label: t("nb.journal.count", { n: timeline.length }), ghost: true, sm: true, disabled: true }] },
            ui.list(timeline.slice(0, TIMELINE_MAX).map(function (j) {
                return { title: XN.i18n.date(j.date, "day"), sub: XN.md.strip(j.body).slice(0, 56), meta: j.mood + "/5", selected: j.date === date, href: XN.router.href("notebook.journal", j.date) };
            }), { dense: true }));
    }

    function moodPicker(initial) {
        const state = { value: initial };
        const seg = ui.seg([1, 2, 3, 4, 5].map(function (n) { return { value: n, label: String(n) }; }), initial, function (v) { state.value = v; }, t("nb.journal.mood"));
        state.node = seg;
        return state;
    }

    function editor(ctx, date, entry) {
        const st = ctx.local;
        const area = h("textarea", { rows: 14, placeholder: t("nb.journal.placeholder"), "aria-label": t("nb.journal.entry") });
        area.value = entry ? entry.body : "";
        const mood = moodPicker(entry ? entry.mood : 3);
        function save() {
            const body = area.value.trim();
            if (!body) { ui.toast(t("nb.journal.empty")); area.focus(); return; }
            if (entry) { entry.body = body; entry.mood = mood.value; } else { ctx.data.journal.unshift({ date: date, mood: mood.value, body: body }); }
            st.editing = null; nb.touch(); ui.toast(t("nb.journal.saved")); ctx.refresh();
        }
        const acts = [entry ? { label: t("ui.cancel"), onClick: function () { st.editing = null; ctx.refresh(); } } : null, { label: t("ui.save"), icon: "check", primary: true, onClick: save }].filter(Boolean);
        return ui.panel({ title: XN.i18n.date(date, "long"), icon: "journal", actions: acts },
            h("div.stack", h("div.cluster", h("span.muted.small", t("nb.journal.mood")), mood.node), area));
    }

    function reader(ctx, date, entry) {
        const st = ctx.local;
        const body = h("div.nb-entry");
        XN.md.mount(body, entry.body, { resolveLink: nb.resolve });
        const tasksDue = ctx.data.tasks.filter(function (tk) { return tk.due === date; });
        return ui.panel({ title: XN.i18n.date(date, "long"), icon: "journal", actions: [{ label: t("ui.edit"), icon: "edit", onClick: function () { st.editing = date; ctx.refresh(); } }] },
            ui.props([{ k: t("nb.journal.mood"), v: entry.mood + " / 5" }, { k: t("nb.journal.words"), v: XN.md.strip(entry.body).split(/\s+/).filter(Boolean).length }]),
            body,
            tasksDue.length ? ui.section(t("nb.journal.tasks_day"), null, ui.list(tasksDue.map(function (tk) {
                return { icon: tk.done ? "check" : "tasks", title: tk.title, href: XN.router.href("notebook.tasks", tk.id) };
            }), { dense: true })) : null);
    }

    function entryView(ctx, date, entries) {
        const entry = entries[date];
        if (ctx.local.editing === date) { return editor(ctx, date, entry); }
        if (entry) { return reader(ctx, date, entry); }
        return ui.state({ kind: "empty", icon: "journal", title: t("nb.journal.empty_day", { date: XN.i18n.date(date, "long") }), text: t("nb.journal.empty_text"),
            action: { label: t("nb.journal.write"), icon: "edit", onClick: function () { ctx.local.editing = date; ctx.refresh(); } } });
    }

    XN.views.register("notebook.journal", {
        titleKey: "nb.nav.journal", icon: "journal", section: "main", order: 40, wide: true, count: function (ctx) { return ctx.data.journal.length; },
        render: function (ctx) {
            const date = ctx.params[0] || XN.util.today();
            const entries = {};
            ctx.data.journal.forEach(function (j) { entries[j.date] = j; });
            const timeline = ctx.data.journal.slice().sort(function (a, b) { return a.date < b.date ? 1 : -1; });
            if (ctx.local.editing && ctx.local.editing !== date) { ctx.local.editing = null; }
            const today = XN.util.today();
            return ui.page({ eyebrow: t("mode.notebook"), title: t("nb.nav.journal"), lead: t("nb.journal.lead"), wide: true,
                primary: entries[today] ? { label: t("nb.home.open_journal"), icon: "journal", href: XN.router.href("notebook.journal", today) } : { label: t("nb.home.write_journal"), icon: "edit", href: XN.router.href("notebook.journal", today) } },
                ui.split({ sideWidth: "300px", sideBox: false, side: h("div.nb-side", miniCalendar(ctx, date, entries), timelinePanel(date, timeline)), main: entryView(ctx, date, entries) }));
        },
    });
})();
