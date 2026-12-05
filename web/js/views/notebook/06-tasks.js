/* xnote POC - Notebook > Tasks: a quick-add row, filters above the list, tasks grouped by urgency in dense tables, confirmed delete.
   Route: #/notebook/tasks[/<task id>] (id highlights a task). View id: notebook.tasks */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const nb = XN.notebook;
    const t = XN.t;
    const GROUP_ORDER = ["overdue", "today", "week", "later", "someday", "done"];
    const PRIO_KIND = { 1: "warn", 2: "accent", 3: "" };

    function dueLabel(task) {
        if (!task.due) { return t("nb.task.no_due"); }
        const d = XN.util.diffDays(task.due, XN.util.today());
        if (d === 0) { return t("nb.task.due_today"); }
        if (d === 1) { return t("nb.task.due_tomorrow"); }
        if (d < 0) { return t("nb.task.late_days", { n: -d }); }
        return XN.i18n.date(task.due, "day");
    }

    function askDelete(ctx, task) {
        ui.confirmDanger(t("nb.task.delete_title", { title: task.title }), t("nb.task.delete_text"), function () {
            ctx.data.tasks.splice(ctx.data.tasks.indexOf(task), 1);
            nb.touch(); ui.toast(t("nb.task.deleted")); ctx.refresh();
        });
    }

    function groupTable(ctx, group, list, focusId, query) {
        const table = ui.table({
            cols: [
                { key: "done", label: t("nb.task.col_done"), width: "40px", render: function (tk) {
                    return h("input", { type: "checkbox", checked: tk.done, "aria-label": tk.title, onchange: function (ev) { tk.done = ev.target.checked; if (tk.done) { tk.doneAt = XN.util.today(); } else { delete tk.doneAt; } nb.touch(); ctx.refresh(); } });
                } },
                { key: "title", label: t("nb.task.col_title"), render: function (tk) {
                    return h("span", h("span.title" + (tk.done ? ".done" : ""), nb.kit.mark(tk.title, query)),
                        tk.page ? h("a.tag.accent.nb-task-page", { href: nb.resolve(tk.page).href }, tk.page) : null,
                        tk.tags.length ? h("span.muted.xs.nb-task-page", tk.tags.map(function (x) { return "#" + x; }).join(" ")) : null);
                } },
                { key: "priority", label: t("nb.task.priority"), width: "96px", render: function (tk) { return ui.tag(t("nb.task.priority." + tk.priority), PRIO_KIND[tk.priority]); } },
                { key: "due", label: t("nb.task.due"), width: "130px", render: function (tk) { return h("span" + (nb.taskState(tk) === "overdue" ? ".late" : ""), dueLabel(tk)); } },
            ],
            rows: list, rowId: function (tk) { return tk.id; }, selected: focusId,
            actions: function (tk) { return [{ icon: "trash", title: t("ui.delete"), onClick: function () { askDelete(ctx, tk); } }]; },
            caption: t("nb.task.state." + group),
        });
        return ui.panel({ title: t("nb.task.state." + group) + " - " + list.length, icon: group === "overdue" ? "alert" : "tasks", flush: true, tone: group === "overdue" ? "warn" : "" }, table);
    }

    XN.views.register("notebook.tasks", {
        titleKey: "nb.nav.tasks", icon: "tasks", section: "main", order: 50, count: function (ctx) { return ctx.data.tasks.filter(function (tk) { return !tk.done; }).length; },
        render: function (ctx) {
            const st = ctx.local;
            st.filter = st.filter || "open";
            st.sort = st.sort || "due";
            const focusId = ctx.params[0];
            const all = ctx.data.tasks;
            const listBox = h("div");
            const count = h("span");
            function fill() {
                const q = String(st.q || "").trim();
                let list = all.filter(function (tk) {
                    const s = nb.taskState(tk);
                    return { all: true, open: !tk.done, today: s === "today", overdue: s === "overdue", week: s === "week" || s === "today" || s === "overdue", done: tk.done }[st.filter];
                });
                /* with a query the best match comes first; without one, the chosen sort */
                if (q) { list = XN.search.filter(list, q, { fields: [{ key: "title" }, { key: "tags", weight: 0.8, get: function (tk) { return tk.tags.join(" "); } }] }); }
                else { list.sort(function (a, b) {
                    if (st.sort === "priority") { return a.priority - b.priority || (a.due || "9").localeCompare(b.due || "9"); }
                    if (st.sort === "title") { return a.title.localeCompare(b.title); }
                    return (a.due || "9999").localeCompare(b.due || "9999") || a.priority - b.priority;
                }); }
                const groups = XN.util.groupBy(list, nb.taskState);
                XN.clear(listBox);
                count.textContent = t("nb.task.count", { n: list.length });
                const body = GROUP_ORDER.filter(function (g) { return groups[g]; }).map(function (g) { return groupTable(ctx, g, groups[g], focusId, q); });
                listBox.appendChild(body.length ? h("div", body)
                    : ui.state({ kind: "empty", icon: "tasks", title: t("nb.task.empty"), text: t("nb.task.empty_text"), action: st.q || st.filter !== "all" ? { label: t("nb.task.show_all"), icon: "list", onClick: function () { st.q = ""; st.filter = "all"; ctx.refresh(); } } : null }));
            }
            fill();

            const titleIn = h("input", { type: "text", placeholder: t("nb.task.new_placeholder"), "aria-label": t("nb.task.new_placeholder") });
            const dueIn = h("input", { type: "date", "aria-label": t("nb.task.due"), value: XN.util.today() });
            const prioIn = h("select", { "aria-label": t("nb.task.priority") }, [1, 2, 3].map(function (p) { return h("option", { value: p, selected: p === 2 }, t("nb.task.priority." + p)); }));
            function add() {
                const title = titleIn.value.trim();
                if (!title) { titleIn.focus(); return; }
                all.unshift({ id: XN.util.uid("tk"), title: title, due: dueIn.value || null, priority: Number(prioIn.value), done: false, tags: [], page: "" });
                nb.touch(); ui.toast(t("nb.task.added")); ctx.refresh();
            }
            titleIn.addEventListener("keydown", function (ev) { if (ev.key === "Enter") { add(); } });

            const filters = ["open", "today", "overdue", "week", "done", "all"].map(function (f) { return { value: f, label: t("nb.task.filter." + f) }; });
            const bar = ui.toolbar({
                search: { value: st.q || "", placeholder: t("nb.task.search"), onInput: function (v) { st.q = v; fill(); }, items: function () { return all.map(function (tk) { return { label: tk.title, sub: tk.tags.map(function (x) { return "#" + x; }).join(" "), icon: "tasks" }; }); } },
                seg: ui.seg(filters, st.filter, function (v) { st.filter = v; ctx.refresh(); }, t("nb.task.filter")),
                selects: [{ label: t("nb.task.sort"), value: st.sort, onChange: function (v) { st.sort = v; fill(); },
                    options: ["due", "priority", "title"].map(function (s) { return { value: s, label: t("nb.task.sort_" + s) }; }) }],
                count: count,
            });

            return ui.page({ eyebrow: t("mode.notebook"), title: t("nb.nav.tasks"), lead: t("nb.task.lead"), primary: { label: t("nb.task.new"), icon: "plus", onClick: function () { titleIn.focus(); } } },
                ui.panel({ title: t("nb.task.new"), icon: "plus" }, h("div.toolbar.nb-quickadd", titleIn, dueIn, prioIn, h("button.btn.primary", { type: "button", onclick: add }, XN.icon("plus"), t("ui.add")))),
                bar, listBox);
        },
    });
})();
