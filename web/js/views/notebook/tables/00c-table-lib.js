/* xnote POC - Notebook tables logic, DOM-free (tested by tests/notebook/notebook.test.js): column types, values, search, filters,
   sort, groups, summaries, column order / visibility / width, spreadsheet keyboard moves.
   Namespace: XN.notebook.tbl. */
(function () {
    "use strict";

    const XN = window.XN;
    const nb = (XN.notebook = XN.notebook || {});
    const tbl = (nb.tbl = {});

    tbl.TYPES = ["text", "number", "select", "multiselect", "date", "checkbox", "rating", "url", "person", "relation", "file"];
    tbl.ICONS = { text: "text", number: "hash", select: "select", multiselect: "tag", date: "calendar", checkbox: "checkbox", rating: "star", url: "link", person: "user", relation: "wiki", file: "archive" };
    tbl.VIEWS = ["table", "kanban", "cards", "calendar"];
    tbl.OPS = {
        text: ["contains", "eq", "neq", "empty", "notempty"], url: ["contains", "empty", "notempty"], number: ["eq", "gt", "gte", "lt", "lte", "empty"], rating: ["eq", "gt", "gte", "lt", "lte"],
        select: ["is", "neq", "empty"], person: ["is", "neq", "empty"], multiselect: ["has", "hasnot", "empty"], relation: ["has", "hasnot", "empty"], file: ["notempty", "empty"],
        date: ["is", "before", "after", "empty"], checkbox: ["is"],
    };
    const LISTS = { multiselect: true, relation: true, file: true };
    tbl.isList = function (col) { return !!LISTS[col.type]; };
    tbl.emptyValue = function (col) { return LISTS[col.type] ? [] : (col.type === "checkbox" ? false : ""); };
    tbl.isEmpty = function (v) { return v === "" || v === null || v === undefined || (Array.isArray(v) && !v.length); };
    function fold(text) { return String(text).normalize("NFD").replace(/[̀-ͯ]/g, "").toLowerCase(); }

    /* the displayed text of a value; labelOf(col, id) names the ids of relations and files */
    tbl.display = function (col, value, labelOf) {
        if (tbl.isEmpty(value)) { return ""; }
        if (Array.isArray(value)) { return value.map(function (v) { return labelOf ? labelOf(col, v) : v; }).join(", "); }
        if (col.type === "checkbox") { return value ? "✓" : ""; }
        return String(value);
    };
    /* typed text -> stored value; undefined when the text is not valid for the type */
    tbl.parse = function (col, text) {
        const s = String(text).trim();
        if (col.type === "number") { if (!s) { return ""; } const n = Number(s.replace(",", ".")); return isFinite(n) ? n : undefined; }
        if (col.type === "rating") { const n = Number(s || 0); return n >= 0 && n <= 5 && Math.round(n) === n ? n : undefined; }
        if (col.type === "date") { return !s || /^\d{4}-\d{2}-\d{2}$/.test(s) ? s : undefined; }
        if (col.type === "url") { return !s || /^https?:\/\/[^\s]+$/.test(s) ? s : undefined; }
        return s;
    };

    tbl.matches = function (row, filter, col) {
        const v = row.cells[col.id];
        const val = filter.value;
        switch (filter.op) {
            case "contains": return fold(tbl.isEmpty(v) ? "" : v).indexOf(fold(val)) >= 0;
            case "eq": return col.type === "text" ? fold(v || "") === fold(val) : !tbl.isEmpty(v) && Number(v) === Number(val);
            case "neq": return String(v === undefined ? "" : v) !== String(val);
            case "gt": return !tbl.isEmpty(v) && Number(v) > Number(val);
            case "gte": return !tbl.isEmpty(v) && Number(v) >= Number(val);
            case "lt": return !tbl.isEmpty(v) && Number(v) < Number(val);
            case "lte": return !tbl.isEmpty(v) && Number(v) <= Number(val);
            case "empty": return tbl.isEmpty(v);
            case "notempty": return !tbl.isEmpty(v);
            case "is": return col.type === "checkbox" ? String(!!v) === String(val) : v === val;
            case "before": return !!v && v < val;
            case "after": return !!v && v > val;
            case "has": return Array.isArray(v) && v.indexOf(val) >= 0;
            case "hasnot": return !Array.isArray(v) || v.indexOf(val) < 0;
            default: return true;
        }
    };
    tbl.compare = function (a, b, col) {
        const x = a.cells[col.id];
        const y = b.cells[col.id];
        if (col.type === "checkbox") { return (x ? 1 : 0) - (y ? 1 : 0); }
        if (col.type === "number" || col.type === "rating") { return Number(x) - Number(y); }
        if (col.type === "select" && col.options) { return col.options.indexOf(x) - col.options.indexOf(y); }
        return String(Array.isArray(x) ? x.join(",") : x).localeCompare(String(Array.isArray(y) ? y.join(",") : y), undefined, { numeric: true });
    };
    tbl.column = function (table, id) { for (let i = 0; i < table.columns.length; i += 1) { if (table.columns[i].id === id) { return table.columns[i]; } } return null; };
    /* rows of a view: filters, search, then the sorts (empty values always last) */
    tbl.rows = function (table, view, labelOf) {
        const q = String(view.search || "").trim();
        let rows = table.rows.filter(function (r) {
            return view.filters.every(function (f) { const col = tbl.column(table, f.col); return !col || tbl.matches(r, f, col); });
        });
        if (q) {
            rows = XN.search.filter(rows, q, { keepOrder: true, fields: table.columns.map(function (c) {
                return { key: c.id, get: function (r) { return tbl.display(c, r.cells[c.id], labelOf); } };
            }) });
        }
        const sorts = view.sorts.filter(function (s) { return tbl.column(table, s.col); });
        if (sorts.length) {
            rows = rows.slice().sort(function (a, b) {
                for (let i = 0; i < sorts.length; i += 1) {
                    const col = tbl.column(table, sorts[i].col);
                    const ea = tbl.isEmpty(a.cells[col.id]);
                    const eb = tbl.isEmpty(b.cells[col.id]);
                    if (ea !== eb && col.type !== "checkbox") { return ea ? 1 : -1; }
                    const c = ea && eb ? 0 : tbl.compare(a, b, col);
                    if (c) { return sorts[i].dir === "desc" ? -c : c; }
                }
                return 0;
            });
        }
        return rows;
    };
    /* columns that can group: one value per row, or a list (a row then shows in each of its groups) */
    tbl.groupable = function (table) { return table.columns.filter(function (c) { return ["select", "person", "checkbox", "rating", "multiselect"].indexOf(c.type) >= 0; }); };
    /* [{key, rows}] in the order of the options, the empty group last */
    tbl.groups = function (rows, col) {
        let keys = col.type === "checkbox" ? [true, false] : col.type === "rating" ? [5, 4, 3, 2, 1] : (col.options || []).slice();
        rows.forEach(function (r) {
            [].concat(r.cells[col.id]).forEach(function (v) { if (!tbl.isEmpty(v) && v !== 0 && keys.indexOf(v) < 0 && col.type !== "checkbox") { keys.push(v); } });
        });
        const out = keys.map(function (key) {
            return { key: key, rows: rows.filter(function (r) {
                const v = r.cells[col.id];
                if (col.type === "checkbox") { return !!v === key; }
                return Array.isArray(v) ? v.indexOf(key) >= 0 : v === key;
            }) };
        });
        if (col.type !== "checkbox") {
            out.push({ key: "", rows: rows.filter(function (r) { const v = r.cells[col.id]; return tbl.isEmpty(v) || (col.type === "rating" && v === 0); }) });
        }
        return out;
    };
    /* write the group value into a row (drag on the board) */
    tbl.setGroup = function (row, col, from, to) {
        if (col.type === "multiselect") {
            const cur = (row.cells[col.id] || []).filter(function (v) { return v !== from; });
            if (to !== "" && cur.indexOf(to) < 0) { cur.push(to); }
            row.cells[col.id] = cur;
            return;
        }
        row.cells[col.id] = col.type === "checkbox" ? !!to : to;
    };

    /* ---------- Summary footer ---------- */
    tbl.SUMMARIES = { number: ["sum", "average", "min", "max", "count", "none"], rating: ["average", "count", "none"], checkbox: ["checked", "none"], date: ["earliest", "latest", "count", "none"], other: ["count", "unique", "empty", "none"] };
    tbl.summaryKinds = function (col) { return tbl.SUMMARIES[col.type] || tbl.SUMMARIES.other; };
    tbl.defaultSummary = function (col) { return tbl.summaryKinds(col)[0]; };
    tbl.summary = function (rows, col, kind) {
        const values = rows.map(function (r) { return r.cells[col.id]; });
        const filled = values.filter(function (v) { return !tbl.isEmpty(v) && !(col.type === "rating" && v === 0) && !(col.type === "checkbox" && !v); });
        const numbers = filled.map(Number);
        const round = function (n) { return Math.round(n * 100) / 100; };
        switch (kind) {
            case "count": return filled.length;
            case "empty": return values.length - filled.length;
            case "unique": return Object.keys(filled.reduce(function (o, v) { [].concat(v).forEach(function (x) { o[x] = true; }); return o; }, {})).length;
            case "checked": return filled.length + " / " + values.length;
            case "sum": return round(numbers.reduce(function (a, b) { return a + b; }, 0));
            case "average": return numbers.length ? round(numbers.reduce(function (a, b) { return a + b; }, 0) / numbers.length) : "-";
            case "min": return numbers.length ? Math.min.apply(null, numbers) : "-";
            case "max": return numbers.length ? Math.max.apply(null, numbers) : "-";
            case "earliest": return filled.length ? filled.slice().sort()[0] : "-";
            case "latest": return filled.length ? filled.slice().sort()[filled.length - 1] : "-";
            default: return "";
        }
    };

    /* ---------- Columns of a view: order, hidden, widths. The first column of the table is the name: always first and shown ---------- */
    tbl.columns = function (table, view) {
        const first = table.columns[0];
        const order = view.order || [];
        const rank = function (c) { const i = order.indexOf(c.id); return i < 0 ? 1000 + table.columns.indexOf(c) : i; };
        return [first].concat(table.columns.slice(1).sort(function (a, b) { return rank(a) - rank(b); }))
            .filter(function (c) { return c === first || (view.hidden || []).indexOf(c.id) < 0; });
    };
    tbl.moveColumn = function (table, view, id, delta) {
        const ids = tbl.columns(table, { order: view.order, hidden: [] }).map(function (c) { return c.id; });
        const at = ids.indexOf(id);
        const to = at + delta;
        if (at < 1 || to < 1 || to >= ids.length) { return false; }
        ids.splice(to, 0, ids.splice(at, 1)[0]);
        view.order = ids;
        return true;
    };
    tbl.toggleColumn = function (table, view, id) {
        if (id === table.columns[0].id) { return false; }
        view.hidden = view.hidden || [];
        const at = view.hidden.indexOf(id);
        if (at < 0) { view.hidden.push(id); } else { view.hidden.splice(at, 1); }
        return true;
    };
    tbl.MIN_W = 80;
    tbl.MAX_W = 560;
    tbl.defaultWidth = function (col, index) {
        if (index === 0) { return 240; }
        return { checkbox: 90, number: 110, rating: 130, date: 140, person: 150, select: 140, multiselect: 190, relation: 200, url: 200, file: 190 }[col.type] || 180;
    };
    tbl.width = function (view, col, index) { return (view.widths && view.widths[col.id]) || tbl.defaultWidth(col, index); };
    tbl.resize = function (view, col, index, delta) {
        view.widths = view.widths || {};
        view.widths[col.id] = Math.max(tbl.MIN_W, Math.min(tbl.MAX_W, tbl.width(view, col, index) + delta));
        return view.widths[col.id];
    };

    /* ---------- Spreadsheet moves: pos {r, c} in a grid of nr x nc; null when the key is not a move ---------- */
    tbl.move = function (pos, key, nr, nc, mods) {
        const m = mods || {};
        let r = pos.r;
        let c = pos.c;
        switch (key) {
            case "ArrowUp": r = m.ctrl ? 0 : r - 1; break;
            case "ArrowDown": r = m.ctrl ? nr - 1 : r + 1; break;
            case "ArrowLeft": c = m.ctrl ? 0 : c - 1; break;
            case "ArrowRight": c = m.ctrl ? nc - 1 : c + 1; break;
            case "Home": c = 0; if (m.ctrl) { r = 0; } break;
            case "End": c = nc - 1; if (m.ctrl) { r = nr - 1; } break;
            case "PageUp": r -= 10; break;
            case "PageDown": r += 10; break;
            case "Tab": {
                const flat = r * nc + c + (m.shift ? -1 : 1);
                if (flat < 0 || flat >= nr * nc) { return null; } // leaves the grid
                return { r: Math.floor(flat / nc), c: flat % nc };
            }
            default: return null;
        }
        return { r: Math.max(0, Math.min(nr - 1, r)), c: Math.max(0, Math.min(nc - 1, c)) };
    };
    tbl.newRow = function (table, preset) {
        const row = { id: XN.util.uid("r"), cells: {} };
        table.columns.forEach(function (c) { row.cells[c.id] = tbl.emptyValue(c); });
        Object.keys(preset || {}).forEach(function (k) { row.cells[k] = preset[k]; });
        return row;
    };
    /* change the type of a column, keeping what can be kept */
    tbl.retype = function (table, col, type) {
        table.rows.forEach(function (r) {
            const v = r.cells[col.id];
            const text = Array.isArray(v) ? v.join(", ") : (v === true ? "true" : (v === false ? "" : String(v === undefined ? "" : v)));
            if (type === "multiselect") { r.cells[col.id] = text ? text.split(", ") : []; }
            else if (type === "relation" || type === "file") { r.cells[col.id] = []; }
            else if (type === "checkbox") { r.cells[col.id] = !!text; }
            else { const parsed = tbl.parse({ type: type }, type === "multiselect" ? "" : text); r.cells[col.id] = parsed === undefined ? "" : parsed; }
        });
        col.type = type;
        if (type === "select" || type === "multiselect" || type === "person") {
            const seen = col.options ? col.options.slice() : [];
            table.rows.forEach(function (r) { [].concat(r.cells[col.id]).forEach(function (v) { if (v && seen.indexOf(v) < 0) { seen.push(v); } }); });
            col.options = seen;
        }
    };
})();
