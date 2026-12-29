/* xnote POC - Notebook > Tables: databases with typed columns. This file: the page (tables, views, toolbar, filter / sort /
   column panels, column menu, new column and view, row drawer). Values are 11a-table-cells.js, layouts 11b-table-views.js,
   logic 00c-table-lib.js. The rows are the server's (00f-table-rows.js): listed, filtered, sorted, grouped and summed by GET /tables/{t}/rows,
   a cell edit is one PATCH of the row, a column change is a bulk route with a dry run first.
   Route: #/notebook/tables[/<table id>[/<row id>]]. View id: notebook.tables */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;
    const ui = XN.ui;
    const t = XN.t;
    const tbl = nb.tbl;
    const tcell = nb.tcell;
    const pick = XN.i18n.pick;
    const VIEW_ICON = { table: "table", kanban: "kanban", cards: "cards", calendar: "calendar" };

    function needsOptions(type) { return type === "select" || type === "multiselect"; }

    function option(value, label, selected) { return h("option", { value: value, selected: selected }, label); }

    function defaultFilter(col) {
        const op = tbl.OPS[col.type][0];
        const first = tcell.choices(col)[0];
        let value = "";
        if (col.type === "checkbox") { value = "true"; }
        else if (["select", "person", "multiselect", "relation"].indexOf(col.type) >= 0 && first) { value = first.value; }
        return { col: col.id, op: op, value: value };
    }

    function valueInput(col, filter, key, onChange) {
        if (filter.op === "empty" || filter.op === "notempty") { return h("span"); }
        const attrs = { "aria-label": t("nb.table.value"), "data-fk": key };
        let el;
        if (["select", "person", "multiselect", "relation"].indexOf(col.type) >= 0) { el = h("select", attrs, tcell.choices(col).map(function (c) { return option(c.value, c.label, filter.value === c.value); })); }
        else if (col.type === "checkbox") { el = h("select", attrs, ["true", "false"].map(function (o) { return option(o, t("nb.table.bool." + o), filter.value === o); })); }
        else {
            attrs.type = col.type === "date" ? "date" : (col.type === "number" || col.type === "rating" ? "number" : "text");
            attrs.value = filter.value;
            el = h("input", attrs);
        }
        el.addEventListener("change", function () { filter.value = el.value; onChange(key); });
        return el;
    }

    /* ---------- Panels under the toolbar ---------- */
    function remover(label, key, onClick) { return h("button.icon-btn.sq", { type: "button", title: label, "aria-label": label, "data-fk": key, onclick: onClick }, XN.icon("close")); }

    function filterPanel(api) {
        const table = api.table;
        const view = api.view;
        return h("div.nb-tpanel", { role: "group", "aria-label": t("nb.table.filter") },
            view.filters.length ? view.filters.map(function (f, i) {
                const col = tbl.column(table, f.col) || table.columns[0];
                const column = h("select", { "aria-label": t("nb.table.column"), "data-fk": "f:col:" + i }, table.columns.map(function (c) { return option(c.id, pick(c.name), c.id === col.id); }));
                column.addEventListener("change", function () { view.filters[i] = defaultFilter(tbl.column(table, column.value)); api.redraw("f:col:" + i); });
                const op = h("select", { "aria-label": t("nb.table.operator"), "data-fk": "f:op:" + i }, tbl.OPS[col.type].map(function (o) { return option(o, t("nb.table.op." + o), o === f.op); }));
                op.addEventListener("change", function () { f.op = op.value; api.redraw("f:op:" + i); });
                return h("div.nb-rule", column, op, valueInput(col, f, "f:val:" + i, api.redraw), remover(t("nb.table.remove"), "f:del:" + i, function () { view.filters.splice(i, 1); api.redraw("f:add"); }));
            }) : h("p.muted.small", t("nb.table.no_filters")),
            h("button.btn.sm", { type: "button", "data-fk": "f:add", onclick: function () { view.filters.push(defaultFilter(table.columns[0])); api.redraw("f:col:" + (view.filters.length - 1)); } }, XN.icon("plus"), h("span", t("nb.table.add_filter"))));
    }

    function sortPanel(api) {
        const table = api.table;
        const view = api.view;
        return h("div.nb-tpanel", { role: "group", "aria-label": t("nb.table.sort") },
            view.sorts.length ? view.sorts.map(function (s, i) {
                const column = h("select", { "aria-label": t("nb.table.column"), "data-fk": "s:col:" + i }, table.columns.map(function (c) { return option(c.id, pick(c.name), c.id === s.col); }));
                column.addEventListener("change", function () { s.col = column.value; api.redraw("s:col:" + i); });
                const dir = h("select", { "aria-label": t("nb.table.direction"), "data-fk": "s:dir:" + i }, ["asc", "desc"].map(function (d) { return option(d, t("nb.table.dir." + d), d === s.dir); }));
                dir.addEventListener("change", function () { s.dir = dir.value; api.redraw("s:dir:" + i); });
                return h("div.nb-rule", column, dir, remover(t("nb.table.remove"), "s:del:" + i, function () { view.sorts.splice(i, 1); api.redraw("s:add"); }));
            }) : h("p.muted.small", t("nb.table.no_sorts")),
            h("button.btn.sm", { type: "button", "data-fk": "s:add", onclick: function () { view.sorts.push({ col: table.columns[0].id, dir: "asc" }); api.redraw("s:col:" + (view.sorts.length - 1)); } }, XN.icon("plus"), h("span", t("nb.table.add_sort"))));
    }

    function columnPanel(api) {
        const table = api.table;
        const view = api.view;
        const all = tbl.columns(table, { order: view.order, hidden: [] });
        return h("div.nb-tpanel", { role: "group", "aria-label": t("nb.table.columns") },
            h("p.muted.small", t("nb.table.title_col")),
            h("ul.nb-collist", all.map(function (c, i) {
                const shown = (view.hidden || []).indexOf(c.id) < 0;
                const box = h("input", { type: "checkbox", checked: shown, disabled: i === 0, "data-fk": "c:show:" + c.id, "aria-label": t("nb.table.show_column", { name: pick(c.name) }) });
                box.addEventListener("change", function () { tbl.toggleColumn(table, view, c.id); api.redraw("c:show:" + c.id); });
                const mover = function (icon, key, delta) {
                    return h("button.icon-btn.sq", { type: "button", title: t(key), "aria-label": t(key) + ": " + pick(c.name), disabled: i === 0 || i + delta < 1 || i + delta >= all.length, "data-fk": "c:" + icon + ":" + c.id,
                        onclick: function () { tbl.moveColumn(table, view, c.id, delta); api.redraw("c:" + icon + ":" + c.id); } }, XN.icon(icon));
                };
                return h("li", h("label.nb-check", box, XN.icon(tbl.ICONS[c.type]), h("span", pick(c.name))), mover("up", "nb.table.move_left", -1), mover("down", "nb.table.move_right", 1));
            })));
    }

    /* ---------- Columns ---------- */
    /* a type change converts every cell in one bulk write: a dry run counts what is lost, the person confirms, the table the server answers replaces ours */
    function retypeColumn(api, col, type, list, done) {
        const table = api.table;
        const options = needsOptions(type) && list.length ? list : undefined;
        nb.rowsApi.retype(table, col, type, { options: options, dryRun: true }).then(function (plan) {
            const go = function () {
                nb.rowsApi.retype(table, col, type, { options: options }).then(function (res) {
                    XN.store.adopt("tables", res.table);
                    table.views.forEach(function (v) { v.filters = v.filters.filter(function (f) { return f.col !== col.id; }); });
                    ui.toast(t("nb.table.retyped", { n: res.rows }));
                    done();
                }, failed);
            };
            if (!plan.cleared) { go(); return; }
            ui.confirmDanger(t("nb.table.retype_title", { name: pick(col.name) }), t("nb.table.retype_text", { n: plan.cleared, rows: plan.rows, sample: (plan.samples || []).map(function (s) { return JSON.stringify(s.from); }).join(", ") }), go);
        }, failed);
    }
    function failed(err) { ui.toast(t("nb.table.err", { message: err && err.message ? err.message : String(err) })); }

    function columnForm(api, col) {
        const table = api.table;
        const name = h("input", { type: "text", value: col ? pick(col.name) : "" });
        const type = h("select", tbl.TYPES.map(function (ty) { return option(ty, t("nb.table.type." + ty), col ? col.type === ty : ty === "text"); }));
        if (col && col === table.columns[0]) { type.disabled = true; }
        const options = h("input", { type: "text", value: col && col.options ? col.options.join(", ") : "", placeholder: t("nb.table.options_hint") });
        const optionsField = ui.field(t("nb.table.col_options"), options);
        const sync = function () { optionsField.hidden = !needsOptions(type.value); };
        type.addEventListener("change", sync);
        sync();
        ui.modal({ title: col ? t("nb.table.rename") : t("nb.table.new_column"), width: 460, body: h("div.stack", ui.field(t("nb.table.col_name"), name), ui.field(t("nb.table.col_type"), type), optionsField),
            actions: [{ label: t("ui.cancel") }, { label: t(col ? "ui.save" : "ui.create"), primary: true, onClick: function () {
                const label = name.value.trim() || t("nb.table.untitled_col");
                const list = options.value.split(",").map(function (x) { return x.trim(); }).filter(Boolean);
                const target = col || { id: XN.util.uid("c"), name: {}, type: type.value };
                const finish = function () {
                    const now = col ? tbl.column(table, col.id) || col : target; // the table the server answered replaces the columns: look the column up again
                    if (!col || label !== pick(now.name)) { now.name = { en: label, fr: label }; }
                    if (needsOptions(now.type) && list.length) { now.options = list; }
                    else if (needsOptions(now.type) && !now.options) { now.options = []; }
                    nb.touch();
                    api.redraw("head:" + now.id);
                };
                if (!col) { table.columns.push(target); finish(); }
                else if (col.type !== type.value) { retypeColumn(api, col, type.value, list, finish); }
                else { finish(); }
            } }] });
    }

    function columnMenu(api, anchor, col) {
        const table = api.table;
        const view = api.view;
        const first = col === table.columns[0];
        const at = tbl.columns(table, view).indexOf(col);
        const done = function () { api.redraw("head:" + col.id); };
        const items = [
            { label: t("nb.table.sort_asc"), icon: "up", onClick: function () { view.sorts = [{ col: col.id, dir: "asc" }]; done(); } },
            { label: t("nb.table.sort_desc"), icon: "down", onClick: function () { view.sorts = [{ col: col.id, dir: "desc" }]; done(); } },
            { label: t("nb.table.filter_by"), icon: "filter", onClick: function () { view.filters.push(defaultFilter(col)); api.st.panel = "filter"; api.redraw("f:val:" + (view.filters.length - 1)); } },
        ];
        if (tbl.groupable(table).indexOf(col) >= 0) { items.push({ label: t("nb.table.group_col"), icon: "kanban", onClick: function () { view.groupBy = col.id; done(); } }); }
        items.push("-",
            { label: t("nb.table.wider"), icon: "zoomin", onClick: function () { tbl.resize(view, col, at, 40); done(); } },
            { label: t("nb.table.narrower"), icon: "zoomout", onClick: function () { tbl.resize(view, col, at, -40); done(); } });
        if (!first) {
            items.push({ label: t("nb.table.move_left"), icon: "left", onClick: function () { tbl.moveColumn(table, view, col.id, -1); done(); } },
                { label: t("nb.table.move_right"), icon: "right", onClick: function () { tbl.moveColumn(table, view, col.id, 1); done(); } },
                { label: t("nb.table.hide"), icon: "eyeoff", onClick: function () { tbl.toggleColumn(table, view, col.id); api.redraw("head:" + table.columns[0].id); } });
        }
        items.push("-", { label: t("nb.table.rename"), icon: "edit", onClick: function () { columnForm(api, col); } });
        if (!first) {
            items.push({ label: t("nb.table.delete_col"), icon: "trash", onClick: function () {
                ui.confirmDanger(t("nb.table.delete_col_title", { name: pick(col.name) }), t("nb.table.delete_col_text"), function () {
                    nb.rowsApi.dropColumn(table, col).then(function (res) {
                        XN.store.adopt("tables", res.table);
                        api.redraw("head:" + table.columns[0].id);
                    }, failed);
                });
            } });
        }
        nb.kit.menu(anchor, items);
    }

    function newView(api) {
        const name = h("input", { type: "text" });
        const type = h("select", tbl.VIEWS.map(function (ty) { return option(ty, t("nb.table.view." + ty), false); }));
        ui.modal({ title: t("nb.table.new_view"), width: 420, body: h("div.stack", ui.field(t("nb.table.view_name"), name), ui.field(t("nb.table.view_type"), type)),
            actions: [{ label: t("ui.cancel") }, { label: t("ui.create"), primary: true, onClick: function () {
                const label = name.value.trim() || t("nb.table.view." + type.value);
                const v = { id: XN.util.uid("v"), name: { en: label, fr: label }, type: type.value, filters: [], sorts: [] };
                const group = tbl.groupable(api.table)[0];
                const date = api.table.columns.filter(function (c) { return c.type === "date"; })[0];
                if (type.value === "kanban" && group) { v.groupBy = group.id; }
                if (type.value === "calendar" && date) { v.dateCol = date.id; }
                api.table.views.push(v);
                api.st.viewId = v.id;
                nb.touch();
                api.redraw("viewadd");
            } }] });
    }

    /* a table starts with its title column and a grid view */
    function newTable(ctx) {
        const name = h("input", { type: "text" });
        ui.modal({ title: t("nb.table.new_table"), width: 420, body: h("div.stack", ui.field(t("nb.table.table_name"), name)),
            actions: [{ label: t("ui.cancel") }, { label: t("ui.create"), primary: true, onClick: function () {
                const label = name.value.trim() || t("nb.table.new_item");
                const made = { id: XN.util.uid("t"), name: { en: label, fr: label }, icon: "table",
                    columns: [{ id: XN.util.uid("c"), name: { en: "Name", fr: "Nom" }, type: "text" }],
                    views: [{ id: XN.util.uid("v"), name: { en: "Grid", fr: "Grille" }, type: "table", filters: [], sorts: [] }] };
                ctx.data.tables.push(made);
                nb.commit(t("nb.table.table_added"));
                ctx.go(XN.router.href("notebook.tables", made.id));
            } }] });
    }

    function noTable(ctx) {
        return ui.page({ eyebrow: t("mode.notebook"), title: t("nb.nav.tables"), lead: t("nb.table.lead"), wide: true },
            ui.state({ kind: "empty", icon: "table", title: t("nb.table.none_title"), text: t("nb.table.none_text"),
                action: { label: t("nb.table.new_table"), icon: "plus", onClick: function () { newTable(ctx); } } }));
    }

    /* ---------- Row drawer ---------- */
    function openRow(api, row) {
        const table = api.table;
        const back = api.st.cur;
        let drawer = null;
        let removed = false;
        const title = h("h3.nb-row-title", tcell.title(table, row));
        const changed = function () { title.textContent = tcell.title(table, row); api.save(row, undefined, true); };
        const fields = table.columns.map(function (c) {
            const control = tcell.control(c, row, changed);
            return h("div.nb-prop", h("span.nb-prop-key", XN.icon(tbl.ICONS[c.type]), pick(c.name)), h("div.nb-prop-val", control, c.type === "url" && row.cells[c.id] ? nb.kit.link(row.cells[c.id]) : null));
        });
        const links = [];
        table.columns.filter(function (c) { return c.type === "relation"; }).forEach(function (c) {
            (row.cells[c.id] || []).forEach(function (id) {
                links.push(h("a.nb-ref", { href: XN.router.href("notebook.wiki", id), onclick: function () { drawer.close(); } }, XN.icon("wiki"), nb.valueLabel(c, id)));
            });
        });
        drawer = ui.drawer({ title: pick(table.name), width: 480, body: h("div.nb-rowdrawer", title, fields, links.length ? h("div.cluster", links) : null),
            actions: [
                { label: t("nb.table.delete_row"), icon: "trash", close: false, onClick: function () {
                    ui.confirmDanger(t("nb.table.delete_row_title"), t("nb.table.delete_row_text"), function () {
                        nb.rowsApi.remove(row).then(function () {
                            delete caches[table.id];
                            removed = true;
                            ui.toast(t("nb.table.row_deleted"));
                            drawer.close();
                        }, failed);
                    });
                } },
                { label: t("nb.table.duplicate_row"), icon: "copy", onClick: function () {
                    nb.rowsApi.create(table, JSON.parse(JSON.stringify(row.cells))).then(function (copy) {
                        delete caches[table.id];
                        ui.toast(t("nb.table.row_added"));
                    }, failed);
                } },
                { label: t("nb.table.done"), icon: "check", primary: true },
            ],
            onClose: function () { api.redraw(removed ? "addrow" : back); } });
        return drawer;
    }

    function addRow(api, preset, edit) {
        const table = api.table;
        const cells = Object.assign({}, preset);
        cells[table.columns[0].id] = t("nb.table.new_item");
        /* a new row must be visible: the search and the filters it does not match are dropped */
        api.view.search = "";
        nb.rowsApi.create(table, cells).then(function (row) {
            delete caches[table.id];
            api.view.filters = api.view.filters.filter(function (f) { const col = tbl.column(table, f.col); return col && tbl.matches(row, f, col); });
            if (api.view.type === "table") {
                if (edit) { api.st.edit = row.id; }
                api.redraw("data");
            } else {
                api.redraw("data");
                openRow(api, row);
            }
        }, failed);
    }

    /* ---------- The rows of the page: asked to the server, kept while nothing changes the question ---------- */
    const caches = {}; // table id -> {key, rows, total, tableRows, tableRev, groups, summaries, next}
    XN.bus.on("data", function (ev) { if (ev && ev.remote) { Object.keys(caches).forEach(function (k) { delete caches[k]; }); } }); // another window, the MCP, a bulk write
    const PAGE = { table: 100, cards: 200, kanban: 500, calendar: 500 };

    function sumKinds(table, view, cols) {
        const out = {};
        view.sum = view.sum || {};
        cols.forEach(function (c, i) { const kind = view.sum[c.id] || (i === 0 ? "count" : tbl.defaultSummary(c)); if (kind !== "none") { out[c.id] = kind; } });
        return out;
    }

    XN.views.register("notebook.tables", {
        titleKey: "nb.nav.tables", icon: "table", section: "library", order: 40, wide: true, count: function (ctx) { return ctx.data.tables.length; },
        render: function (ctx) {
            const tables = ctx.data.tables;
            if (!tables.length) { return noTable(ctx); }
            const table = XN.util.byId(tables, ctx.params[0]) || XN.util.byId(tables, ctx.local.table) || tables[0];
            ctx.local.table = table.id;
            ctx.local.per = ctx.local.per || {};
            const st = (ctx.local.per[table.id] = ctx.local.per[table.id] || {});
            const view = XN.util.byId(table.views, st.viewId) || table.views[0];
            st.viewId = view.id;
            const api = { ctx: ctx, st: st, table: table, view: view, rows: [] };
            api.redraw = function (key) { nb.kit.redraw(ctx.refresh, key); };
            api.openRow = function (row) { return openRow(api, row); };
            /* one PATCH of the row; a sort, a filter or a group on the edited column asks the server for the order again */
            api.save = function (row, colId, quiet) {
                return nb.rowsApi.save(table, row).then(function () {
                    const used = function (id) { return view.sorts.some(function (s) { return s.col === id; }) || view.filters.some(function (f) { return f.col === id; }) || view.groupBy === id; };
                    if (quiet) { delete caches[table.id]; } // the drawer redraws when it closes
                    else if (colId === undefined || used(colId)) { delete caches[table.id]; api.redraw("data"); }
                }, function (err) { delete caches[table.id]; failed(err); api.redraw("data"); });
            };
            api.load = function (more) { return loadRows(more); };
            api.addRow = function (preset, edit) { return addRow(api, preset, edit); };
            api.columnMenu = function (anchor, col) { columnMenu(api, anchor, col); };

            const out = h("div.nb-tbody");
            const count = h("span.muted.small", { "aria-live": "polite" });
            const cols = tbl.columns(table, view);
            function questions(extra) {
                return Object.assign({ search: view.search || "", limit: PAGE[view.type] || 100, group: view.type === "kanban" ? (tbl.column(table, view.groupBy) || tbl.groupable(table)[0] || {}).id : (view.groupBy || undefined),
                    sum: view.type === "table" ? sumKinds(table, view, cols) : undefined }, extra || {});
            }
            function loadRows(more) {
                const asked = nb.rowsApi.params(table, view, questions(more && st.rows ? { cursor: st.rows.next } : null));
                const key = JSON.stringify(Object.assign({}, asked, { cursor: "" }));
                return nb.rowsApi.query(table, view, questions(more && st.rows ? { cursor: st.rows.next } : null)).then(function (res) {
                    if (more && caches[table.id]) { res.rows = caches[table.id].rows.concat(res.rows); }
                    res.key = key;
                    caches[table.id] = res;
                    return res;
                });
            }
            function show(res) {
                st.rows = res;
                api.rows = res.rows;
                api.summaries = res.summaries || {};
                api.groupCounts = {};
                (res.groups || []).forEach(function (g) { api.groupCounts[g.key] = g.count; });
                count.textContent = t("nb.table.rows_shown", { shown: api.rows.length, total: res.total === res.tableRows ? res.tableRows : res.total + " / " + res.tableRows });
                XN.clear(out);
                const filtered = view.filters.length || view.search;
                if (!api.rows.length && (filtered || view.type === "table" || view.type === "cards")) {
                    out.appendChild(ui.state({ kind: filtered ? "noresults" : "empty", icon: "table", title: t("nb.table.no_rows"), text: t(filtered ? "nb.table.no_rows_filtered" : "nb.table.no_rows_text"), query: view.search || "",
                        action: filtered ? { label: t("nb.table.clear_filters"), icon: "close", onClick: function () { view.filters = []; view.search = ""; api.redraw("search"); } } : { label: t("nb.table.new_row"), icon: "plus", onClick: function () { addRow(api, {}, true); } } }));
                    return;
                }
                out.appendChild(nb.tview[view.type](api));
                if (res.next) { out.appendChild(h("button.btn.sm", { type: "button", "data-fk": "more", onclick: function () { loadRows(true).then(show, failed); } }, t("nb.table.load_more", { n: res.total - api.rows.length }))); }
            }
            function draw() {
                const key = JSON.stringify(Object.assign({}, nb.rowsApi.params(table, view, questions()), { cursor: "" }));
                const hit = caches[table.id];
                if (hit && hit.key === key) { show(hit); return; }
                api.rows = [];
                count.textContent = t("nb.table.loading");
                XN.clear(out);
                out.appendChild(h("p.muted", { role: "status" }, t("nb.table.loading")));
                loadRows(false).then(function (res) {
                    show(res);
                    if (st.cur) { nb.kit.focusKey(st.cur); }
                }, function (err) {
                    XN.clear(out);
                    out.appendChild(ui.state({ kind: "empty", icon: "table", title: t("nb.table.err_title"), text: err && err.message ? err.message : String(err) }));
                });
            }

            const search = ui.searchField({ server: { field: "word", kinds: "rows", mode: "notebook" }, value: view.search || "", placeholder: t("nb.table.search"), onInput: function (v) { view.search = v; draw(); } });
            const input = search.querySelector ? search.querySelector("input") : null;
            if (input) { input.setAttribute("data-fk", "search"); }
            const panelButton = function (id, icon, label, n) {
                return h("button.btn.sm" + (st.panel === id ? ".on" : ""), { type: "button", "aria-expanded": String(st.panel === id), "data-fk": "panel:" + id,
                    onclick: function () { st.panel = st.panel === id ? null : id; api.redraw("panel:" + id); } }, XN.icon(icon), h("span", label), n ? h("span.tag", String(n)) : null);
            };
            const picker = function (label, cols, value, none, onChange, key) {
                const select = h("select", { "aria-label": label, "data-fk": key }, none ? option("", none, !value) : null, cols.map(function (c) { return option(c.id, pick(c.name), c.id === value); }));
                select.addEventListener("change", function () { onChange(select.value); api.redraw(key); });
                return h("label.nb-inline", h("span.muted.small", label), select);
            };
            const bar = h("div.nb-tbar",
                search,
                panelButton("filter", "filter", t("nb.table.filter"), view.filters.length),
                panelButton("sort", "sort", t("nb.table.sort"), view.sorts.length),
                view.type === "calendar" ? null : panelButton("columns", "eye", t("nb.table.columns"), (view.hidden || []).length),
                view.type === "table" ? picker(t("nb.table.group_by"), tbl.groupable(table), view.groupBy, t("nb.table.no_group"), function (v) { view.groupBy = v || null; view.closed = {}; }, "groupby") : null,
                view.type === "kanban" ? picker(t("nb.table.group_by"), tbl.groupable(table), view.groupBy, null, function (v) { view.groupBy = v; }, "groupby") : null,
                view.type === "calendar" ? picker(t("nb.table.date_col"), table.columns.filter(function (c) { return c.type === "date"; }), view.dateCol, null, function (v) { view.dateCol = v; st.day = null; }, "datecol") : null,
                count,
                h("button.btn.sm.ghost", { type: "button", "data-fk": "newcol", onclick: function () { columnForm(api, null); } }, XN.icon("plus"), h("span", t("nb.table.new_column"))));
            const views = h("div.nb-viewbar",
                ui.seg(table.views.map(function (v) { return { value: v.id, label: pick(v.name), icon: VIEW_ICON[v.type] }; }), view.id, function (v) { st.viewId = v; st.cur = null; api.redraw(); }, t("nb.table.views")),
                h("button.icon-btn.sq", { type: "button", title: t("nb.table.new_view"), "aria-label": t("nb.table.new_view"), "data-fk": "viewadd", onclick: function () { newView(api); } }, XN.icon("plus")));
            const panel = st.panel === "filter" ? filterPanel(api) : st.panel === "sort" ? sortPanel(api) : st.panel === "columns" && view.type !== "calendar" ? columnPanel(api) : null;
            draw();

            /* a link to a row (#/notebook/tables/<table>/<row>) opens its drawer once */
            const wanted = ctx.params[1];
            if (wanted && st.opened !== wanted) {
                st.opened = wanted;
                nb.rowsApi.one(table, wanted).then(function (row) { openRow(api, row); }, function () { /* a row that is gone: the table opens */ });
            } else if (!wanted) { st.opened = null; }

            return ui.page({ eyebrow: t("mode.notebook"), title: t("nb.nav.tables"), lead: t("nb.table.lead"), wide: true,
                primary: { label: t("nb.table.new_row"), icon: "plus", onClick: function () { addRow(api, {}, true); } },
                secondary: [{ label: t("nb.table.new_table"), icon: "table", onClick: function () { newTable(ctx); } }],
                tabs: { options: tables.map(function (tb) { return { value: tb.id, label: pick(tb.name), icon: tb.icon }; }), value: table.id, onChange: function (v) { ctx.go(XN.router.href("notebook.tables", v)); } } },
                h("div.nb-database", views, bar, panel, out, h("p.nb-keys", t("nb.table.keys." + view.type))));
        },
    });
})();
