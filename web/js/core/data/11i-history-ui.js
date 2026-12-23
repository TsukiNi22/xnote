/* xnote - the panels of the history: XN.ui.historyDrawer (the versions of a record, their changes, the revert), XN.ui.trashPanel (the deleted records, the restore)
   and XN.ui.purgePanel (delete old revisions: plan, confirm, progress). They call XN.history; nothing is cached after the drawer closes.
     XN.ui.historyDrawer({base, kind, id, title, onChanged(record)})      XN.ui.historyButton({base, kind, id, title, onChanged}) -> the button that opens it
     XN.ui.trashPanel({base, onRestored(item)}) -> panel      XN.ui.purgePanel({base, readOnly}) -> panel */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const t = XN.t;
    const ui = XN.ui;
    const hist = XN.history;
    const OPS = ["create", "update", "delete", "revert"];

    function when(iso) { return XN.i18n.date(String(iso).slice(0, 10)) + " " + String(iso).slice(11, 16); }
    function failure(err) { ui.toast(t("hist.err", { message: err && err.message ? err.message : String(err) })); }
    function adopt(kind, record) { if (XN.store && XN.store.KINDS.notebook.indexOf(kind) >= 0 && record) { XN.store.adopt(kind, record); } }

    /* ---------- The versions of a record ---------- */
    ui.historyDrawer = function (o) {
        const list = h("div.hist-list", { role: "list" });
        const view = h("div.hist-view", h("p.muted", t("hist.pick")));
        let drawer = null;
        let items = [];
        let selected = null;
        function show(item) {
            selected = item.rev;
            XN.clear(view);
            view.appendChild(h("p.muted", { role: "status" }, t("hist.loading")));
            hist.get(o.base, o.kind, o.id, item.rev).then(function (rev) {
                const live = items.length ? items[0] : null;
                const isCurrent = !!live && live.op !== "delete" && live.rev === rev.current && rev.rev === rev.current;
                const body = h("pre.hist-text", { tabindex: "0", "aria-label": t("hist.version") }, hist.text(o.kind, rev.data).join("\n") || t("hist.deleted_snapshot"));
                const changes = h("div.hist-diff", { hidden: true, role: "group", "aria-label": t("hist.changes") });
                const setDiff = function (snapshot) {
                    XN.clear(changes);
                    hist.diff(hist.text(o.kind, snapshot), hist.text(o.kind, rev.data)).forEach(function (line) {
                        changes.appendChild(h("div.hist-line." + line.op, h("span.hist-mark", line.op === "add" ? "+" : line.op === "del" ? "-" : " "), h("span", line.text || " ")));
                    });
                };
                const tabs = ui.seg([{ value: "version", label: t("hist.version") }, { value: "changes", label: t("hist.changes") }], "version", function (v) { body.hidden = v !== "version"; changes.hidden = v !== "changes"; }, t("hist.view"));
                const parts = [h("div.cluster", ui.badge(t("hist.op." + rev.op)), rev.ai ? ui.badge(t("hist.ai")) : null, h("span.muted.small", "#" + rev.rev + " - " + when(rev.date) + " - " + (rev.author || t("hist.unknown_author")))), tabs, body, changes];
                if (rev.op === "delete") { parts.push(h("p.muted.small", t("hist.delete_note"))); }
                else if (!isCurrent) {
                    parts.push(h("button.btn.primary", { type: "button", onclick: function () { revert(rev); } }, XN.icon("refresh"), t("hist.restore", { rev: rev.rev })));
                }
                XN.clear(view);
                parts.forEach(function (p) { view.appendChild(p); });
                /* the changes are shown against the version in force now */
                if (live && live.op !== "delete" && live.rev !== rev.rev) { hist.get(o.base, o.kind, o.id, live.rev).then(function (now) { setDiff(now.data); }, function () { setDiff(null); }); } else { setDiff(rev.data); }
            }, function (err) { XN.clear(view); view.appendChild(ui.state({ kind: "error", title: t("hist.err_title"), text: err.message })); });
        }
        function revert(rev) {
            ui.confirm(t("hist.confirm_title", { rev: rev.rev }), t("hist.confirm_text"), function () {
                hist.revert(o.base, o.kind, o.id, rev.current, rev.rev).then(function (record) {
                    adopt(o.kind, record);
                    ui.toast(t("hist.restored"));
                    if (o.onChanged) { o.onChanged(record); }
                    load();
                }, failure);
            });
        }
        function draw() {
            XN.clear(list);
            items.forEach(function (item) {
                list.appendChild(h("button.hist-row" + (item.rev === selected ? ".on" : ""), { type: "button", role: "listitem", "aria-pressed": item.rev === selected ? "true" : "false", onclick: function () { show(item); draw(); } },
                    h("span.title", "#" + item.rev + " " + t("hist.op." + (OPS.indexOf(item.op) >= 0 ? item.op : "update")) + (item.ai ? " (" + t("hist.ai") + ")" : "")), h("span.sub", when(item.date) + " - " + (item.author || t("hist.unknown_author")))));
            });
        }
        function load(cursor) {
            hist.list(o.base, o.kind, o.id, { cursor: cursor }).then(function (res) {
                items = cursor ? items.concat(res.items) : res.items;
                draw();
                if (res.next) { list.appendChild(h("button.btn.sm", { type: "button", onclick: function () { load(res.next); } }, t("hist.more"))); }
                if (!selected && items.length) { show(items[0]); draw(); }
            }, function (err) { XN.clear(list); list.appendChild(ui.state({ kind: "error", title: t("hist.err_title"), text: err.message })); });
        }
        drawer = ui.drawer({ title: t("hist.title", { name: o.title || o.id }), width: 720, body: h("div.hist", list, view), actions: [{ label: t("ui.close") }] });
        load();
        return drawer;
    };
    ui.historyButton = function (o) {
        return h("button.btn.sm.ghost", { type: "button", "data-fk": "history", onclick: function () { ui.historyDrawer(o); } }, XN.icon("clock"), h("span", t("hist.button")));
    };

    /* ---------- The trash ---------- */
    ui.trashPanel = function (o) {
        const box = h("div");
        function load() {
            XN.clear(box);
            box.appendChild(h("p.muted", { role: "status" }, t("hist.loading")));
            hist.trash(o.base).then(function (rows) {
                XN.clear(box);
                if (!rows.length) { box.appendChild(h("p.muted.small", t("hist.trash_empty"))); return; }
                box.appendChild(ui.list(rows.map(function (d) {
                    return { icon: "trash", title: XN.i18n.pick(d.label) || d.id, sub: d.kind + " - " + when(d.date) + " - " + (d.author || t("hist.unknown_author")),
                        actions: [{ label: t("hist.restore_record"), icon: "refresh", onClick: function () {
                            hist.revert(o.base, d.kind, d.id, d.rev).then(function (record) { adopt(d.kind, record); ui.toast(t("hist.restored")); if (o.onRestored) { o.onRestored(d); } load(); }, failure);
                        } }] };
                }), { dense: true }));
            }, function (err) { XN.clear(box); box.appendChild(ui.state({ kind: "error", title: t("hist.err_title"), text: err.message })); });
        }
        load();
        return ui.panel({ title: t("hist.trash"), icon: "trash" }, h("p.muted.small", t("hist.trash_note")), box);
    };

    /* ---------- The purge ---------- */
    ui.purgePanel = function (o) {
        const mode = h("select", { "aria-label": t("hist.purge_by") }, h("option", { value: "keep" }, t("hist.purge_keep")), h("option", { value: "before" }, t("hist.purge_before")));
        const keep = h("input", { type: "number", min: "1", max: "100000", value: "10", "aria-label": t("hist.purge_keep") });
        const before = h("input", { type: "date", "aria-label": t("hist.purge_before"), value: XN.util.addDays(XN.util.today(), -90) });
        const trash = h("input", { type: "checkbox", "aria-label": t("hist.purge_trash") });
        const backup = h("input", { type: "checkbox", "aria-label": t("hist.purge_backup") });
        const state = h("p.muted.small", { "aria-live": "polite" });
        const progress = h("progress", { max: 100, value: 0, hidden: true, "aria-label": t("hist.purge_progress") });
        const go = h("button.btn.danger", { type: "button", disabled: !!o.readOnly }, XN.icon("trash"), t("hist.purge_go"));
        const sync = function () { keep.hidden = mode.value !== "keep"; before.hidden = mode.value !== "before"; };
        mode.addEventListener("change", sync);
        sync();
        function spec() {
            const s = mode.value === "keep" ? { keep: Math.max(1, Number(keep.value) || 1) } : { before: (before.value || XN.util.today()) + "T00:00:00.000Z" };
            if (trash.checked) { s.trash = true; }
            if (backup.checked) { s.backup = true; }
            return s;
        }
        function paint(job) {
            progress.hidden = job.state !== "running";
            progress.value = job.progress || 0;
            if (job.state === "running") { state.textContent = t("hist.purge_stage." + (job.stage || "revisions")); }
            else if (job.state === "done") { const r = job.result || {}; state.textContent = t("hist.purge_done", { revisions: r.revisions, records: r.records, before: XN.util.fmtSize(r.size ? r.size.before : 0), after: XN.util.fmtSize(r.size ? r.size.after : 0) }) + (r.backup ? " " + t("hist.purge_backup_left") : ""); go.disabled = !!o.readOnly; }
            else { state.textContent = t("hist.purge_failed", { message: job.error && job.error.message ? job.error.message : "" }); go.disabled = !!o.readOnly; }
        }
        go.addEventListener("click", function () {
            go.disabled = true;
            hist.plan(o.base, spec()).then(function (plan) {
                if (!plan.revisions && !plan.records) { state.textContent = t("hist.purge_nothing"); go.disabled = !!o.readOnly; return; }
                ui.confirmDanger(t("hist.purge_confirm_title"), t("hist.purge_confirm_text", { revisions: plan.revisions, records: plan.records, size: XN.util.fmtSize(plan.size) }), function () {
                    hist.purge(o.base, spec()).then(function (job) { paint(job); hist.watch(o.base, job, paint); }, function (err) { failure(err); go.disabled = !!o.readOnly; });
                });
                go.disabled = !!o.readOnly;
            }, function (err) { failure(err); go.disabled = !!o.readOnly; });
        });
        /* a page reloaded during a purge finds its job */
        hist.last(o.base).then(function (job) { if (job && job.state === "running") { paint(job); hist.watch(o.base, job, paint); } }, function () { /* no purge known */ });
        return ui.panel({ title: t("hist.purge"), icon: "trash" }, h("p.muted.small", t("hist.purge_note")),
            h("div.stack", ui.field(t("hist.purge_by"), h("div.cluster", mode, keep, before)), h("label.nb-check", trash, h("span", t("hist.purge_trash"))), h("label.nb-check", backup, h("span", t("hist.purge_backup"))), h("div.cluster", go, progress), state));
    };
})();
