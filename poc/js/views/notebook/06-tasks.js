/* xnote POC - Notebook > Tasks: due date + priority, filters, sort, quick add, grouping by urgency.
   Route: #/notebook/tasks[/<task id>] (id highlights a task). View id: notebook.tasks */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;
    const GROUP_ORDER = ["overdue", "today", "week", "later", "someday", "done"];

    function dueLabel(task) {
        if (!task.due) { return XN.t("nb.task.no_due"); }
        const d = XN.util.diffDays(task.due, XN.util.today());
        if (d === 0) { return XN.t("nb.task.due_today"); }
        if (d === 1) { return XN.t("nb.task.due_tomorrow"); }
        if (d < 0) { return XN.t("nb.task.late_days", { n: -d }); }
        return XN.i18n.date(task.due, "day");
    }

    function row(ctx, task, focusId) {
        const state = nb.taskState(task);
        return h("li", h("div.row.task-row" + (focusId === task.id ? ".on" : ""), { style: { cursor: "default" } },
            h("input", { type: "checkbox", checked: task.done, "aria-label": task.title, onchange: function (ev) { task.done = ev.target.checked; nb.touch(); ctx.refresh(); } }),
            h("span.text", h("div.title" + (task.done ? ".done" : ""), task.title),
                h("div.sub", task.page ? h("a", { href: nb.resolve(task.page).href }, task.page) : "", task.tags.length ? " · " + task.tags.map(function (t) { return "#" + t; }).join(" ") : "")),
            XN.ui.badge(XN.t("nb.task.priority." + task.priority), task.priority === 1 ? "warn" : (task.priority === 2 ? "accent" : "")),
            h("span.meta" + (state === "overdue" ? ".late" : ""), dueLabel(task)),
            h("button.icon-btn", { type: "button", "aria-label": XN.t("ui.delete"), style: { width: "28px", height: "28px" }, onclick: function () { ctx.data.tasks.splice(ctx.data.tasks.indexOf(task), 1); nb.touch(); ctx.refresh(); } }, XN.icon("trash"))));
    }

    XN.views.register("notebook.tasks", {
        titleKey: "nb.nav.tasks", icon: "tasks", section: "main", order: 50, count: function (ctx) { return ctx.data.tasks.filter(function (t) { return !t.done; }).length; },
        render: function (ctx) {
            const st = ctx.local;
            st.filter = st.filter || "open";
            st.sort = st.sort || "due";
            const focusId = ctx.params[0];
            const all = ctx.data.tasks;
            const listBox = h("div");
            function fill() {
                const key = XN.search.core.fold(st.q || "");
                let list = all.filter(function (t) {
                    const s = nb.taskState(t);
                    const okFilter = { all: true, open: !t.done, today: s === "today", overdue: s === "overdue", week: s === "week" || s === "today" || s === "overdue", done: t.done }[st.filter];
                    return okFilter && (!key || XN.search.core.fold(t.title + " " + t.tags.join(" ")).indexOf(key) >= 0);
                });
                list.sort(function (a, b) {
                    if (st.sort === "priority") { return a.priority - b.priority || (a.due || "9").localeCompare(b.due || "9"); }
                    if (st.sort === "title") { return a.title.localeCompare(b.title); }
                    return (a.due || "9999").localeCompare(b.due || "9999") || a.priority - b.priority;
                });
                const groups = XN.util.groupBy(list, nb.taskState);
                XN.clear(listBox);
                const body = GROUP_ORDER.filter(function (g) { return groups[g]; }).map(function (g) {
                    return h("section.card", h("div.card-head", h("h2", XN.t("nb.task.state." + g)), XN.ui.badge(String(groups[g].length))), h("ul.list", groups[g].map(function (t) { return row(ctx, t, focusId); })));
                });
                listBox.appendChild(body.length ? h("div", body) : XN.ui.empty(XN.t("nb.task.empty"), "tasks"));
            }
            fill();
            const titleIn = h("input", { type: "text", placeholder: XN.t("nb.task.new_placeholder"), "aria-label": XN.t("nb.task.new_placeholder"), style: { flex: "1 1 220px" } });
            const dueIn = h("input", { type: "date", "aria-label": XN.t("nb.task.due"), value: XN.util.today() });
            const prioIn = h("select", { "aria-label": XN.t("nb.task.priority") }, [1, 2, 3].map(function (p) { return h("option", { value: p, selected: p === 2 }, XN.t("nb.task.priority." + p)); }));
            function add() {
                const title = titleIn.value.trim();
                if (!title) { titleIn.focus(); return; }
                all.unshift({ id: XN.util.uid("tk"), title: title, due: dueIn.value || null, priority: Number(prioIn.value), done: false, tags: [], page: "" });
                nb.touch(); XN.ui.toast(XN.t("nb.task.added")); ctx.refresh();
            }
            titleIn.addEventListener("keydown", function (ev) { if (ev.key === "Enter") { add(); } });
            const filters = ["open", "today", "overdue", "week", "done", "all"].map(function (f) { return { value: f, label: XN.t("nb.task.filter." + f) }; });
            return h("div", XN.ui.pageHeader({ eyebrow: XN.t("mode.notebook"), title: XN.t("nb.nav.tasks"), lead: XN.t("nb.task.lead") }),
                h("div.card", h("div.toolbar", { style: { marginBottom: 0 } }, titleIn, dueIn, prioIn, h("button.btn.primary", { type: "button", onclick: add }, XN.icon("plus"), XN.t("ui.add")))),
                h("div.toolbar", XN.ui.seg(filters, st.filter, function (v) { st.filter = v; ctx.refresh(); }, XN.t("nb.task.filter")),
                    h("input", { type: "search", class: "grow", placeholder: XN.t("nb.task.search"), "aria-label": XN.t("nb.task.search"), value: st.q || "", oninput: XN.util.debounce(function (ev) { st.q = ev.target.value; fill(); }, 150) }),
                    h("select", { "aria-label": XN.t("nb.task.sort"), onchange: function (ev) { st.sort = ev.target.value; ctx.refresh(); } }, ["due", "priority", "title"].map(function (s) { return h("option", { value: s, selected: st.sort === s }, XN.t("nb.task.sort_" + s)); }))),
                listBox);
        },
    });
})();
