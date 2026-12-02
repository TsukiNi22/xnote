/* xnote POC - Notebook > Tables: Notion-like databases. Typed columns (text, number, select, multiselect, date, checkbox,
   url, rating), filters, sorts, and 3 view types (table, cards, kanban with drag and drop). Edits stay in memory.
   Route: #/notebook/tables[/<table id>]. View id: notebook.tables */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;
    const pick = XN.i18n.pick;
    const TYPES = ["text", "number", "select", "multiselect", "date", "checkbox", "url", "rating"];
    const TYPE_ICON = { text: "text", number: "hash", select: "select", multiselect: "tag", date: "calendar", checkbox: "checkbox", url: "link", rating: "star" };
    const OPS = {
        text: ["contains", "eq", "empty", "notempty"], url: ["contains", "empty", "notempty"], number: ["eq", "gt", "gte", "lt", "lte"], rating: ["eq", "gt", "gte", "lt", "lte"],
        select: ["is", "neq"], multiselect: ["has", "hasnot"], date: ["is", "before", "after", "empty"], checkbox: ["is"],
    };

    /* ---------- Data logic ---------- */
    function empty(v) { return v === "" || v === null || v === undefined || (Array.isArray(v) && !v.length); }
    function matches(row, f, col) {
        const v = row.cells[f.col];
        const val = f.value;
        const fold = XN.search.core.fold;
        switch (f.op) {
            case "contains": return fold(String(v === undefined ? "" : v)).indexOf(fold(val)) >= 0;
            case "eq": return col.type === "text" ? fold(String(v)) === fold(val) : Number(v) === Number(val);
            case "neq": return String(v) !== String(val);
            case "gt": return Number(v) > Number(val);
            case "gte": return Number(v) >= Number(val);
            case "lt": return Number(v) < Number(val);
            case "lte": return Number(v) <= Number(val);
            case "empty": return empty(v);
            case "notempty": return !empty(v);
            case "is": return col.type === "checkbox" ? String(!!v) === String(val) : (col.type === "date" ? v === val : v === val);
            case "before": return !!v && v < val;
            case "after": return !!v && v > val;
            case "has": return Array.isArray(v) && v.indexOf(val) >= 0;
            case "hasnot": return !Array.isArray(v) || v.indexOf(val) < 0;
            default: return true;
        }
    }
    function compare(a, b, col) {
        const x = a.cells[col.id];
        const y = b.cells[col.id];
        if (empty(x) && empty(y)) { return 0; }
        if (empty(x)) { return 1; }
        if (empty(y)) { return -1; }
        if (col.type === "number" || col.type === "rating") { return Number(x) - Number(y); }
        if (col.type === "checkbox") { return (x ? 1 : 0) - (y ? 1 : 0); }
        if (col.type === "multiselect") { return x.join(",").localeCompare(y.join(",")); }
        return String(x).localeCompare(String(y));
    }
    function visibleRows(table, view) {
        const colById = {};
        table.columns.forEach(function (c) { colById[c.id] = c; });
        let rows = table.rows.filter(function (r) { return view.filters.every(function (f) { return !colById[f.col] || matches(r, f, colById[f.col]); }); });
        view.sorts.slice().reverse().forEach(function (s) {
            const col = colById[s.col];
            if (col) { rows = rows.slice().sort(function (a, b) { return (s.dir === "desc" ? -1 : 1) * compare(a, b, col); }); }
        });
        return rows;
    }

    /* ---------- Cell editors ---------- */
    function editor(table, col, row, ctx) {
        const v = row.cells[col.id];
        function set(val) { row.cells[col.id] = val; nb.touch(); }
        const label = pick(col.name);
        switch (col.type) {
            case "number": return h("input.cell", { type: "number", value: v === undefined ? "" : v, "aria-label": label, onchange: function (ev) { set(ev.target.value === "" ? "" : Number(ev.target.value)); ctx.refresh(); } });
            case "date": return h("input.cell", { type: "date", value: v || "", "aria-label": label, onchange: function (ev) { set(ev.target.value); ctx.refresh(); } });
            case "checkbox": return h("input", { type: "checkbox", checked: !!v, "aria-label": label, onchange: function (ev) { set(ev.target.checked); ctx.refresh(); } });
            case "select": return h("select.cell", { "aria-label": label, onchange: function (ev) { set(ev.target.value); ctx.refresh(); } }, h("option", { value: "" }, "-"), col.options.map(function (o) { return h("option", { value: o, selected: v === o }, o); }));
            case "rating": {
                const box = h("span.rating", { role: "group", "aria-label": label });
                for (let n = 1; n <= 5; n += 1) { box.appendChild(h("button.star" + (n <= (v || 0) ? ".on" : ""), { type: "button", "aria-label": n + " / 5", onclick: function () { set(v === n ? 0 : n); ctx.refresh(); } }, XN.icon("star"))); }
                return box;
            }
            case "multiselect": {
                const cur = Array.isArray(v) ? v : [];
                const box = h("span.cluster", { style: { gap: "4px" } }, cur.map(function (o) { return h("button.chip.on", { type: "button", title: XN.t("nb.table.remove_value"), onclick: function () { set(cur.filter(function (x) { return x !== o; })); ctx.refresh(); } }, o, XN.icon("close")); }));
                const left = col.options.filter(function (o) { return cur.indexOf(o) < 0; });
                if (left.length) { box.appendChild(h("button.chip", { type: "button", "aria-label": XN.t("ui.add"), onclick: function (ev) { XN.ui.menu(ev.currentTarget, left.map(function (o) { return { label: o, onClick: function () { set(cur.concat([o])); ctx.refresh(); } }; })); } }, XN.icon("plus"))); }
                return box;
            }
            case "url": return h("span.cluster", { style: { gap: "4px", flexWrap: "nowrap" } }, h("input.cell", { type: "text", value: v || "", "aria-label": label, onchange: function (ev) { set(ev.target.value); ctx.refresh(); } }),
                v ? h("a.icon-btn", { href: v, "data-ext": "1", style: { width: "26px", height: "26px" }, "aria-label": XN.t("nb.table.open_link"), onclick: function (ev) { ev.preventDefault(); XN.ui.toast(XN.t("ui.external_blocked", { url: v })); } }, XN.icon("external")) : null);
            default: return h("input.cell", { type: "text", value: v === undefined ? "" : v, "aria-label": label, onchange: function (ev) { set(ev.target.value); ctx.refresh(); } });
        }
    }

    /* ---------- Views ---------- */
    function tableView(table, view, ctx) {
        const rows = visibleRows(table, view);
        const head = h("tr", table.columns.map(function (c) {
            const sorted = view.sorts.filter(function (s) { return s.col === c.id; })[0];
            return h("th", { scope: "col" }, h("button.btn.ghost.sm", { type: "button", style: { padding: "0 4px", textTransform: "inherit", letterSpacing: "inherit", fontWeight: "inherit" }, onclick: function (ev) {
                XN.ui.menu(ev.currentTarget, [
                    { label: XN.t("nb.table.sort_asc"), icon: "up", onClick: function () { view.sorts = [{ col: c.id, dir: "asc" }]; ctx.refresh(); } },
                    { label: XN.t("nb.table.sort_desc"), icon: "down", onClick: function () { view.sorts = [{ col: c.id, dir: "desc" }]; ctx.refresh(); } },
                    { label: XN.t("nb.table.filter_by"), icon: "filter", onClick: function () { view.filters.push(defaultFilter(c)); ctx.local.panel = "filter"; ctx.refresh(); } }, "-",
                    { label: XN.t("nb.table.delete_col"), icon: "trash", onClick: function () { XN.ui.confirmDanger(XN.t("nb.table.delete_col_title", { name: pick(c.name) }), XN.t("nb.table.delete_col_text"), function () { table.columns.splice(table.columns.indexOf(c), 1); nb.touch(); ctx.refresh(); }); } },
                ]);
            } }, XN.icon(TYPE_ICON[c.type]), pick(c.name), sorted ? XN.icon(sorted.dir === "asc" ? "up" : "down") : null));
        }).concat([h("th", { scope: "col" }, h("span.sr-only", XN.t("ui.delete")))]));
        const body = rows.map(function (r) {
            return h("tr", table.columns.map(function (c) { return h("td", editor(table, c, r, ctx)); }).concat([h("td", h("button.icon-btn", { type: "button", "aria-label": XN.t("ui.delete"), style: { width: "26px", height: "26px" }, onclick: function () { XN.ui.confirmDanger(XN.t("nb.table.delete_row_title"), XN.t("nb.table.delete_row_text"), function () { table.rows.splice(table.rows.indexOf(r), 1); nb.touch(); ctx.refresh(); }); } }, XN.icon("trash")))]));
        });
        const sums = table.columns.map(function (c) {
            if (c.type !== "number") { return h("td"); }
            return h("td.num", XN.t("nb.table.sum") + " " + rows.reduce(function (a, r) { return a + (Number(r.cells[c.id]) || 0); }, 0));
        });
        return h("div.table-wrap", { tabindex: "0", role: "region", "aria-label": pick(table.name) }, h("table.tbl", h("thead", head), h("tbody", body), h("tfoot", h("tr", sums.concat([h("td")])))));
    }

    function cardFields(table, row, ctx, skip) {
        return h("div.stack", table.columns.filter(function (c) { return c.id !== table.columns[0].id && c.id !== skip; }).map(function (c) {
            return h("div.card-field", h("span.xs.muted", pick(c.name)), editor(table, c, row, ctx));
        }));
    }
    function cardsView(table, view, ctx) {
        const rows = visibleRows(table, view);
        return h("div.grid", { style: { "--min": "250px" } }, rows.map(function (r) {
            return h("div.tile", { style: { cursor: "default" } }, h("div.title", String(r.cells[table.columns[0].id] || "-")), cardFields(table, r, ctx));
        }));
    }
    function kanbanView(table, view, ctx) {
        const groupCols = table.columns.filter(function (c) { return c.type === "select"; });
        const gcol = XN.util.byId(table.columns, view.groupBy) || groupCols[0];
        if (!gcol) { return XN.ui.empty(XN.t("nb.table.need_select"), "kanban"); }
        const rows = visibleRows(table, view);
        const lanes = gcol.options.concat([""]);
        const picker = h("div.toolbar", h("span.muted.small", XN.t("nb.table.group_by")), h("select", { "aria-label": XN.t("nb.table.group_by"), onchange: function (ev) { view.groupBy = ev.target.value; ctx.refresh(); } },
            groupCols.map(function (c) { return h("option", { value: c.id, selected: c.id === gcol.id }, pick(c.name)); })));
        const board = h("div.kanban", lanes.map(function (lane) {
            const inLane = rows.filter(function (r) { return (r.cells[gcol.id] || "") === lane; });
            const col = h("div.kan-col", { "data-lane": lane },
                h("div.kan-head", h("span.title", lane || XN.t("nb.table.no_value")), XN.ui.badge(String(inLane.length))),
                inLane.map(function (r) {
                    const card = h("div.kan-card", { draggable: "true", "data-id": r.id }, h("div.title", String(r.cells[table.columns[0].id] || "-")), cardFields(table, r, ctx, gcol.id));
                    card.addEventListener("dragstart", function (ev) { ev.dataTransfer.setData("text/plain", r.id); ev.dataTransfer.effectAllowed = "move"; card.classList.add("drag"); });
                    card.addEventListener("dragend", function () { card.classList.remove("drag"); });
                    return card;
                }),
                h("button.btn.ghost.sm", { type: "button", onclick: function () { const row = { id: XN.util.uid("r"), cells: {} }; row.cells[table.columns[0].id] = XN.t("nb.table.new_item"); row.cells[gcol.id] = lane; table.rows.push(row); nb.touch(); ctx.refresh(); } }, XN.icon("plus"), XN.t("nb.table.add_card")));
            col.addEventListener("dragover", function (ev) { ev.preventDefault(); col.classList.add("over"); });
            col.addEventListener("dragleave", function () { col.classList.remove("over"); });
            col.addEventListener("drop", function (ev) {
                ev.preventDefault();
                const row = XN.util.byId(table.rows, ev.dataTransfer.getData("text/plain"));
                if (row) { row.cells[gcol.id] = lane; nb.touch(); ctx.refresh(); }
            });
            return col;
        }));
        return h("div", picker, board);
    }

    /* ---------- Filter / sort panels ---------- */
    function defaultFilter(col) { return { col: col.id, op: OPS[col.type][0], value: col.type === "checkbox" ? "true" : (col.type === "select" || col.type === "multiselect" ? col.options[0] : "") }; }
    function valueInput(col, f, onChange) {
        if (f.op === "empty" || f.op === "notempty") { return h("span.muted.xs"); }
        if (col.type === "select" || col.type === "multiselect") { return h("select", { "aria-label": XN.t("nb.table.value"), onchange: function (ev) { f.value = ev.target.value; onChange(); } }, col.options.map(function (o) { return h("option", { value: o, selected: f.value === o }, o); })); }
        if (col.type === "checkbox") { return h("select", { "aria-label": XN.t("nb.table.value"), onchange: function (ev) { f.value = ev.target.value; onChange(); } }, ["true", "false"].map(function (o) { return h("option", { value: o, selected: f.value === o }, XN.t("nb.table.bool." + o)); })); }
        return h("input", { type: col.type === "date" ? "date" : (col.type === "number" || col.type === "rating" ? "number" : "text"), value: f.value, "aria-label": XN.t("nb.table.value"), onchange: function (ev) { f.value = ev.target.value; onChange(); } });
    }
    function filterPanel(table, view, ctx) {
        const rows = view.filters.map(function (f, i) {
            const col = XN.util.byId(table.columns, f.col) || table.columns[0];
            return h("div.toolbar", { style: { marginBottom: "6px" } },
                h("select", { "aria-label": XN.t("nb.table.column"), onchange: function (ev) { view.filters[i] = defaultFilter(XN.util.byId(table.columns, ev.target.value)); ctx.refresh(); } }, table.columns.map(function (c) { return h("option", { value: c.id, selected: c.id === col.id }, pick(c.name)); })),
                h("select", { "aria-label": XN.t("nb.table.operator"), onchange: function (ev) { f.op = ev.target.value; ctx.refresh(); } }, OPS[col.type].map(function (o) { return h("option", { value: o, selected: o === f.op }, XN.t("nb.table.op." + o)); })),
                valueInput(col, f, function () { ctx.refresh(); }),
                h("button.icon-btn", { type: "button", "aria-label": XN.t("ui.delete"), style: { width: "28px", height: "28px" }, onclick: function () { view.filters.splice(i, 1); ctx.refresh(); } }, XN.icon("close")));
        });
        return XN.ui.panel({ title: XN.t("nb.table.filter"), icon: "filter" }, rows, h("button.btn.sm", { type: "button", onclick: function () { view.filters.push(defaultFilter(table.columns[0])); ctx.refresh(); } }, XN.icon("plus"), XN.t("nb.table.add_filter")));
    }
    function sortPanel(table, view, ctx) {
        const rows = view.sorts.map(function (s, i) {
            return h("div.toolbar", { style: { marginBottom: "6px" } },
                h("select", { "aria-label": XN.t("nb.table.column"), onchange: function (ev) { s.col = ev.target.value; ctx.refresh(); } }, table.columns.map(function (c) { return h("option", { value: c.id, selected: c.id === s.col }, pick(c.name)); })),
                h("select", { "aria-label": XN.t("nb.table.direction"), onchange: function (ev) { s.dir = ev.target.value; ctx.refresh(); } }, ["asc", "desc"].map(function (d) { return h("option", { value: d, selected: d === s.dir }, XN.t("nb.table.dir." + d)); })),
                h("button.icon-btn", { type: "button", "aria-label": XN.t("ui.delete"), style: { width: "28px", height: "28px" }, onclick: function () { view.sorts.splice(i, 1); ctx.refresh(); } }, XN.icon("close")));
        });
        return XN.ui.panel({ title: XN.t("nb.table.sort"), icon: "sort" }, rows, h("button.btn.sm", { type: "button", onclick: function () { view.sorts.push({ col: table.columns[0].id, dir: "asc" }); ctx.refresh(); } }, XN.icon("plus"), XN.t("nb.table.add_sort")));
    }

    function newColumn(table, ctx) {
        const name = h("input", { type: "text", style: { width: "100%" } });
        const type = h("select", TYPES.map(function (ty) { return h("option", { value: ty }, XN.t("nb.table.type." + ty)); }));
        const opts = h("input", { type: "text", placeholder: XN.t("nb.table.options_hint"), style: { width: "100%" } });
        XN.ui.modal({ title: XN.t("nb.table.new_column"), width: 460, body: h("div.stack", XN.ui.field(XN.t("nb.table.col_name"), name), XN.ui.field(XN.t("nb.table.col_type"), type), XN.ui.field(XN.t("nb.table.col_options"), opts)),
            actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("ui.create"), primary: true, onClick: function () {
                const col = { id: "c" + Date.now(), name: name.value.trim() || XN.t("nb.table.untitled_col"), type: type.value };
                if (col.type === "select" || col.type === "multiselect") { col.options = opts.value.split(",").map(function (x) { return x.trim(); }).filter(Boolean); if (!col.options.length) { col.options = ["A", "B"]; } }
                table.columns.push(col); table.rows.forEach(function (r) { r.cells[col.id] = col.type === "multiselect" ? [] : (col.type === "checkbox" ? false : ""); });
                nb.touch(); ctx.refresh();
            } }] });
    }
    function newView(table, ctx) {
        const name = h("input", { type: "text", style: { width: "100%" } });
        const type = h("select", ["table", "cards", "kanban"].map(function (ty) { return h("option", { value: ty }, XN.t("nb.table.view." + ty)); }));
        XN.ui.modal({ title: XN.t("nb.table.new_view"), width: 420, body: h("div.stack", XN.ui.field(XN.t("nb.table.view_name"), name), XN.ui.field(XN.t("nb.table.view_type"), type)),
            actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("ui.create"), primary: true, onClick: function () {
                const v = { id: "v" + Date.now(), name: name.value.trim() || XN.t("nb.table.view." + type.value), type: type.value, filters: [], sorts: [] };
                const sel = table.columns.filter(function (c) { return c.type === "select"; })[0];
                if (sel) { v.groupBy = sel.id; }
                table.views.push(v); ctx.local.viewId = v.id; ctx.refresh();
            } }] });
    }

    function addRow(table, ctx) {
        const row = { id: XN.util.uid("r"), cells: {} };
        table.columns.forEach(function (c) { row.cells[c.id] = c.type === "multiselect" ? [] : (c.type === "checkbox" ? false : ""); });
        row.cells[table.columns[0].id] = XN.t("nb.table.new_item");
        table.rows.push(row); nb.touch(); ctx.refresh();
    }

    XN.views.register("notebook.tables", {
        titleKey: "nb.nav.tables", icon: "table", section: "library", order: 40, wide: true, count: function (ctx) { return ctx.data.tables.length; },
        render: function (ctx) {
            const st = ctx.local;
            const tables = ctx.data.tables;
            const table = XN.util.byId(tables, ctx.params[0]) || XN.util.byId(tables, st.table) || tables[0];
            if (st.table !== table.id) { st.table = table.id; st.viewId = null; st.panel = null; }
            const view = XN.util.byId(table.views, st.viewId) || table.views[0];
            st.viewId = view.id;
            const rowsShown = visibleRows(table, view).length;
            const content = rowsShown || view.type === "kanban" ? { table: tableView, cards: cardsView, kanban: kanbanView }[view.type](table, view, ctx)
                : XN.ui.state({ kind: "empty", icon: "table", title: XN.t("nb.table.no_rows"), text: view.filters.length ? XN.t("nb.table.no_rows_filtered") : XN.t("nb.table.no_rows_text"),
                    action: view.filters.length ? { label: XN.t("nb.table.clear_filters"), icon: "close", onClick: function () { view.filters = []; ctx.refresh(); } } : { label: XN.t("nb.table.new_row"), icon: "plus", onClick: function () { addRow(table, ctx); } } });
            const bar = XN.ui.toolbar({
                seg: XN.ui.seg(table.views.map(function (v) { return { value: v.id, label: pick(v.name), icon: { table: "table", cards: "cards", kanban: "kanban" }[v.type] }; }), view.id, function (v) { st.viewId = v; ctx.refresh(); }, XN.t("nb.table.views")),
                filters: [h("button.btn.sm.ghost", { type: "button", title: XN.t("nb.table.new_view"), "aria-label": XN.t("nb.table.new_view"), onclick: function () { newView(table, ctx); } }, XN.icon("plus"))],
                count: XN.t("nb.table.rows_shown", { shown: rowsShown, total: table.rows.length }),
                actions: [
                    { label: XN.t("nb.table.filter") + (view.filters.length ? " " + view.filters.length : ""), icon: "filter", sm: true, onClick: function () { st.panel = st.panel === "filter" ? null : "filter"; ctx.refresh(); } },
                    { label: XN.t("nb.table.sort") + (view.sorts.length ? " " + view.sorts.length : ""), icon: "sort", sm: true, onClick: function () { st.panel = st.panel === "sort" ? null : "sort"; ctx.refresh(); } },
                    { label: XN.t("nb.table.new_column"), icon: "plus", sm: true, onClick: function () { newColumn(table, ctx); } },
                ],
            });
            return XN.ui.page({ eyebrow: XN.t("mode.notebook"), title: XN.t("nb.nav.tables"), lead: XN.t("nb.table.lead"), wide: true,
                primary: { label: XN.t("nb.table.new_row"), icon: "plus", onClick: function () { addRow(table, ctx); } },
                tabs: { options: tables.map(function (tb) { return { value: tb.id, label: pick(tb.name), icon: tb.icon }; }), value: table.id, onChange: function (v) { ctx.go(XN.router.href("notebook.tables", v)); } } },
                bar, st.panel === "filter" ? filterPanel(table, view, ctx) : null, st.panel === "sort" ? sortPanel(table, view, ctx) : null,
                XN.ui.panel({ title: pick(view.name), icon: "table", flush: view.type === "table" }, content));
        },
    });
})();
