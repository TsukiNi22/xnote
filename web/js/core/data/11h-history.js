/* xnote - XN.history: the revisions of a record, the trash, the revert and the purge (docs/dev/api/M4-4D.md sections 2 to 4). DOM-free; the panels are 11i-history-ui.js.
     XN.history.list(base, kind, id, {cursor, limit}) -> Promise<{items: [{rev, date, author, ai, op}], next}>       newest first
     XN.history.get(base, kind, id, rev) -> Promise<{rev, date, author, ai, op, data, current}>                      data: the snapshot (null for a delete), current: the revision now
     XN.history.revert(base, kind, id, current, rev?) -> Promise<record>     a new revision with the data of rev; without rev: the restore of a deleted record
     XN.history.trash(base, kind?) -> Promise<[{kind, id, rev, date, author, ai, label}]>
     XN.history.plan(base, spec) -> Promise<{revisions, records, size, backup}>   spec {before | keep, kinds?, trash?, backup?}: nothing is written
     XN.history.purge(base, spec) -> Promise<job>, XN.history.last(base) -> Promise<job | null>, XN.history.watch(base, job, onJob) -> stop()
     XN.history.text(kind, data) -> the lines a snapshot is shown and compared as;  XN.history.diff(a, b) -> [{op: "same"|"add"|"del", text}] (line diff) */
(function () {
    "use strict";

    const XN = window.XN;
    const hist = (XN.history = { MAX_LINES: 3000 });

    function root(base, kind, id) { return "/b/" + encodeURIComponent(base) + "/" + encodeURIComponent(kind) + "/" + encodeURIComponent(id); }
    function author() { return XN.author ? XN.author.get() : undefined; }

    hist.list = function (base, kind, id, opts) {
        opts = opts || {};
        return XN.api.get(root(base, kind, id) + "/history", { limit: opts.limit || 100, cursor: opts.cursor }).then(function (res) { return { items: res.data, next: res.next || null }; });
    };
    hist.get = function (base, kind, id, rev) {
        return XN.api.get(root(base, kind, id) + "/history/" + encodeURIComponent(rev)).then(function (res) { return Object.assign({}, res.data, { current: res.rev }); });
    };
    hist.revert = function (base, kind, id, current, rev) {
        const body = { author: author() };
        if (rev !== undefined && rev !== null) { body.rev = rev; }
        return XN.api.request("POST", root(base, kind, id) + "/revert", { body: body, rev: current }).then(function (res) { return res.data; });
    };
    hist.trash = function (base, kind) {
        return XN.api.get("/b/" + encodeURIComponent(base) + "/trash", { kind: kind, limit: 200 }).then(function (res) { return res.data; });
    };
    hist.plan = function (base, spec) {
        return XN.api.post("/b/" + encodeURIComponent(base) + "/purge/plan", Object.assign({ author: author() }, spec)).then(function (res) { return res.data; });
    };
    hist.purge = function (base, spec) {
        return XN.api.post("/b/" + encodeURIComponent(base) + "/purge", Object.assign({ author: author() }, spec)).then(function (res) { return res.data; });
    };
    hist.last = function (base) { return XN.api.get("/b/" + encodeURIComponent(base) + "/purge").then(function (res) { return res.data; }); };
    /* the job events of the stream, until the job is done or failed (a page reloaded during a purge finds the job with last()) */
    hist.watch = function (base, job, onJob) {
        const stop = XN.api.events(function (ev) {
            if (ev.type === "job" && ev.data && ev.data.id === job.id) {
                onJob(ev.data);
                if (ev.data.state !== "running") { stop(); }
            }
        });
        return stop;
    };

    /* ---------- Text and diff ---------- */
    function plainLines(value) { return String(value === undefined || value === null ? "" : value).split("\n"); }
    hist.text = function (kind, data) {
        if (data === null || data === undefined) { return []; }
        const out = [];
        Object.keys(data).sort(function (a, b) { return (a === "title" || a === "name" ? -1 : 0) - (b === "title" || b === "name" ? -1 : 0) || (a === "body" ? 1 : 0) - (b === "body" ? 1 : 0); }).forEach(function (k) {
            const v = data[k];
            if (k === "body" || k === "code" || k === "note" || k === "notes" || k === "desc") {
                out.push("## " + k);
                plainLines(typeof v === "object" ? XN.i18n.pick(v) : v).forEach(function (l) { out.push(l); });
            } else if (v !== undefined) { out.push(k + ": " + (typeof v === "string" ? v : JSON.stringify(v))); }
        });
        return out;
    };
    /* a line diff (longest common subsequence); too long a text is shown as a whole replacement */
    hist.diff = function (a, b) {
        const x = [].concat(a);
        const y = [].concat(b);
        if (x.length > hist.MAX_LINES || y.length > hist.MAX_LINES) { return x.map(function (l) { return { op: "del", text: l }; }).concat(y.map(function (l) { return { op: "add", text: l }; })); }
        let top = 0;
        while (top < x.length && top < y.length && x[top] === y[top]) { top += 1; }
        let bottom = 0;
        while (bottom < x.length - top && bottom < y.length - top && x[x.length - 1 - bottom] === y[y.length - 1 - bottom]) { bottom += 1; }
        const m = x.slice(top, x.length - bottom);
        const n = y.slice(top, y.length - bottom);
        const table = [];
        for (let i = 0; i <= m.length; i += 1) { table.push(new Array(n.length + 1).fill(0)); }
        for (let i = m.length - 1; i >= 0; i -= 1) {
            for (let j = n.length - 1; j >= 0; j -= 1) { table[i][j] = m[i] === n[j] ? table[i + 1][j + 1] + 1 : Math.max(table[i + 1][j], table[i][j + 1]); }
        }
        const out = x.slice(0, top).map(function (l) { return { op: "same", text: l }; });
        let i = 0;
        let j = 0;
        while (i < m.length && j < n.length) {
            if (m[i] === n[j]) { out.push({ op: "same", text: m[i] }); i += 1; j += 1; }
            else if (table[i + 1][j] >= table[i][j + 1]) { out.push({ op: "del", text: m[i] }); i += 1; }
            else { out.push({ op: "add", text: n[j] }); j += 1; }
        }
        while (i < m.length) { out.push({ op: "del", text: m[i] }); i += 1; }
        while (j < n.length) { out.push({ op: "add", text: n[j] }); j += 1; }
        return out.concat(x.slice(x.length - bottom).map(function (l) { return { op: "same", text: l }; }));
    };
})();
