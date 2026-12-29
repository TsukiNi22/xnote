/* xnote - Notebook tables on the server (docs/dev/api/M4-4C.md): the rows are their own records ("rows", id <table>.<row>), listed, filtered, sorted,
   grouped and summed by GET /b/{b}/tables/{t}/rows, written one at a time with PATCH (merge patch: a cell set to null is cleared) and converted in bulk
   by the column routes. Namespace: XN.notebook.rowsApi. DOM-free.
     rowsApi.params(table, view, opts) -> query   opts {search, group, key, sum: {col: kind}, cols, limit, cursor, lang, today}: the view's filters and sorts replace nothing (sent in full)
     rowsApi.query(table, view, opts) -> Promise<{rows, total, tableRows, tableRev, groups, summaries, next}>
     rowsApi.one(table, shortId) -> Promise<row>      create(table, cells) / save(table, row) / remove(row) -> Promise
     rowsApi.retype(table, col, type, {target, options, dryRun, rev}) / dropColumn(table, col) -> Promise<{table, rows, cleared}>
   A row of the page is {id: "<table>.<row>", rev, cells}: the empty cells are filled with the empty value of their type (what the views read), and left out when sent. */
(function () {
    "use strict";

    const XN = window.XN;
    const nb = XN.notebook;
    const tbl = nb.tbl;
    const rowsApi = (nb.rowsApi = {});

    function base() { return "/b/" + encodeURIComponent(XN.store.baseId("notebook") || "notebook"); }
    function author() { return XN.author ? XN.author.get() : undefined; }
    function lang() { return XN.i18n.lang; }
    function today() { return XN.util.today(); }

    /* ---------- Rows <-> wire ---------- */
    function isEmpty(col, v) { return v === undefined || v === null || v === "" || (Array.isArray(v) && !v.length) || (col.type === "checkbox" && v === false) || (col.type === "rating" && v === 0); }
    function toRow(table, item) {
        const cells = {};
        table.columns.forEach(function (c) { cells[c.id] = item.data.cells[c.id] === undefined ? tbl.emptyValue(c) : JSON.parse(JSON.stringify(item.data.cells[c.id])); });
        const row = { id: item.id, rev: item.rev, cells: cells };
        Object.defineProperty(row, "base", { value: JSON.stringify(sparse(table, cells)), writable: true, enumerable: false }); // what the server holds, to find what changed
        return row;
    }
    function sparse(table, cells) {
        const out = {};
        table.columns.forEach(function (c) { if (!isEmpty(c, cells[c.id])) { out[c.id] = cells[c.id]; } });
        return out;
    }
    rowsApi.toRow = toRow;
    rowsApi.shortId = function (table, row) { return String(row.id).slice(table.id.length + 1); };

    /* ---------- Query ---------- */
    rowsApi.params = function (table, view, opts) {
        opts = opts || {};
        const filters = ((view && view.filters) || []).map(function (f) { return f.col + ":" + f.op + ":" + (f.value === undefined || f.value === null ? "" : f.value); });
        const sorts = ((view && view.sorts) || []).map(function (s) { return s.col + ":" + s.dir; });
        const q = { filter: filters.length ? filters : "", sort: sorts.length ? sorts : "", q: opts.search || "", limit: opts.limit || 100, cursor: opts.cursor || "", lang: opts.lang || lang(), today: opts.today || today() };
        // the server takes "filter=" as "none" and "sort=" as creation order: an empty list must still replace the view's own
        q.emptyFilter = !filters.length; q.emptySort = !sorts.length;
        if (opts.group) { q.group = opts.group; }
        if (opts.key !== undefined && opts.key !== null) { q.key = opts.key; q.hasKey = true; }
        if (opts.cols) { q.cols = opts.cols.join(","); }
        const sums = Object.keys(opts.sum || {}).filter(function (c) { return opts.sum[c] && opts.sum[c] !== "none"; }).map(function (c) { return c + ":" + opts.sum[c]; });
        if (sums.length) { q.sum = sums; }
        return q;
    };
    function path(table, q) {
        const parts = [];
        const add = function (k, v) { parts.push(encodeURIComponent(k) + "=" + encodeURIComponent(v)); };
        [].concat(q.filter || []).forEach(function (v) { add("filter", v); });
        if (q.emptyFilter) { add("filter", ""); }
        [].concat(q.sort || []).forEach(function (v) { add("sort", v); });
        if (q.emptySort) { add("sort", ""); }
        ["q", "group", "cols", "limit", "cursor", "lang", "today"].forEach(function (k) { if (q[k] !== undefined && q[k] !== "") { add(k, q[k]); } });
        if (q.hasKey) { add("key", q.key); }
        [].concat(q.sum || []).forEach(function (v) { add("sum", v); });
        return base() + "/tables/" + encodeURIComponent(table.id) + "/rows?" + parts.join("&");
    }
    rowsApi.query = function (table, view, opts) {
        const q = rowsApi.params(table, view, opts);
        return XN.api.get(path(table, q)).then(function (res) {
            return { rows: res.data.map(function (item) { return toRow(table, item); }), total: res.total, tableRows: res.tableRows, tableRev: res.tableRev, groups: res.groups || null, summaries: res.summaries || null, next: res.next || null };
        });
    };
    rowsApi.one = function (table, shortId) {
        return XN.api.get(base() + "/rows/" + encodeURIComponent(table.id + "." + shortId)).then(function (res) { return toRow(table, res.data); });
    };

    /* ---------- Writes ---------- */
    rowsApi.create = function (table, cells) {
        const sent = {};
        Object.keys(cells || {}).forEach(function (id) { const c = tbl.column(table, id); if (c && !isEmpty(c, cells[id])) { sent[id] = cells[id]; } });
        return XN.api.post(base() + "/rows", { author: author(), data: { table: table.id, cells: sent } }).then(function (res) { return toRow(table, res.data); });
    };
    /* what changed since the server version, as a merge patch of the cells; null when nothing */
    rowsApi.diff = function (table, row) {
        const was = JSON.parse(row.base || "{}");
        const now = sparse(table, row.cells);
        const patch = {};
        let any = false;
        table.columns.forEach(function (c) {
            const a = JSON.stringify(was[c.id]);
            const b = JSON.stringify(now[c.id]);
            if (a !== b) { patch[c.id] = now[c.id] === undefined ? null : now[c.id]; any = true; }
        });
        return any ? patch : null;
    };
    rowsApi.save = function (table, row) {
        const patch = rowsApi.diff(table, row);
        if (!patch) { return Promise.resolve(row); }
        return XN.api.patch(base() + "/rows/" + encodeURIComponent(row.id), { author: author(), data: { cells: patch } }, row.rev).then(function (res) {
            const fresh = toRow(table, res.data);
            row.rev = fresh.rev;
            row.base = fresh.base;
            return row;
        }, function (err) {
            // refused, stale or unreachable: what was typed stays on screen, and the server's version is taken so the page does not show what is not stored
            XN.store.lostText(patch);
            return XN.api.get(base() + "/rows/" + encodeURIComponent(row.id)).then(function (res) {
                const fresh = toRow(table, res.data);
                row.cells = fresh.cells; row.rev = fresh.rev; row.base = fresh.base;
                throw err;
            }, function () { throw err; });
        });
    };
    rowsApi.remove = function (row) {
        return XN.api.del(base() + "/rows/" + encodeURIComponent(row.id), row.rev, { author: author() });
    };

    /* ---------- Columns: bulk writes, each one job of the base worker, one "table" event ---------- */
    function columnPath(table, col, tail) { return base() + "/tables/" + encodeURIComponent(table.id) + "/columns/" + encodeURIComponent(col.id) + (tail || ""); }
    function tableRev(table) { return XN.store.rev ? XN.store.rev("tables", table.id) : undefined; }
    rowsApi.retype = function (table, col, type, opts) {
        opts = opts || {};
        const body = { author: author(), type: type, lang: lang() };
        if (opts.target) { body.target = opts.target; }
        if (opts.options) { body.options = opts.options; }
        if (opts.dryRun) { body.dryRun = true; }
        return XN.api.request("POST", columnPath(table, col, "/type"), { body: body, rev: tableRev(table) }).then(function (res) { return res.data; });
    };
    rowsApi.dropColumn = function (table, col) {
        return XN.api.request("DELETE", columnPath(table, col), { rev: tableRev(table), query: { author: author() } }).then(function (res) { return res.data; });
    };
    rowsApi.renameOption = function (table, col, from, to) {
        return XN.api.request("POST", columnPath(table, col, "/options"), { body: { author: author(), from: from, to: to }, rev: tableRev(table) }).then(function (res) { return res.data; });
    };
})();
