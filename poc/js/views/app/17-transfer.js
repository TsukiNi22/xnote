/* xnote POC - application screens: Import / export. Export = the shared dialog XN.ui.archiveExport (06c-archive.js) over the
   bases of an install, their attachments and history, and the settings. Import = a simulated wizard: archive (format found from
   its first bytes or its name), password, contents, conflicts (keep, replace, rename), summary. Nothing of the file is unpacked.
   Route: #/app/transfer/<export | import>[/<preview | conflicts>]. View: app.transfer. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;
    const CHOICES = ["keep", "replace", "rename"];
    const SAMPLES = [{ name: "harbour-export.zip", head: [0x50, 0x4b, 0x03, 0x04, 20, 0, 0, 0] }, { name: "team-backup.7z", encrypted: true }, { name: "field-notes.tar.zst" }];
    const UNITS = { B: 1, KB: 1024, MB: 1048576, GB: 1073741824 };

    function bytesOf(size) {
        const m = /^([\d.]+)\s*([KMG]?B)$/.exec(String(size));
        return m ? Math.round(Number(m[1]) * UNITS[m[2]]) : 0;
    }

    /* ---------- Export ---------- */
    /* the include list of the dialog. The contents are placeholders: nothing of a base goes into the POC's zip, and a locked
       base is only ever named by its listing label */
    app.exportItems = function (inst, only) {
        const t = XN.t;
        const labels = app.baseLabels(inst.bases);
        const bases = app.listedBases(inst);
        const open = bases.filter(function (b) { return !app.isEncrypted(b) && (!only || b.id === only); });
        const total = open.reduce(function (n, b) { return n + bytesOf(b.size); }, 0);
        const items = bases.map(function (b) {
            const sealed = app.isEncrypted(b);
            return { id: "base:" + b.id, label: t("app.tx.item.base", { name: labels[b.id] }), detail: sealed ? t("app.tx.item.sealed") : app.modeName(b.mode) + " · " + app.basePath(b, inst),
                size: bytesOf(b.size), checked: !only || b.id === only, clear: !sealed, path: "bases/" + b.folder + (sealed ? "/data.enc" : "/data.txt"), data: "xnote POC demo export: placeholder of " + labels[b.id] + ".\n" };
        });
        if (open.length) {
            items.push({ id: "attachments", label: t("app.tx.item.attachments"), detail: t("app.tx.item.attachments_d"), size: Math.round(total * 0.4), clear: true, path: "attachments/index.txt" });
            items.push({ id: "history", label: t("app.tx.item.history"), detail: t("app.tx.item.history_d"), size: Math.round(total * 0.15), checked: false, clear: true, path: "history/index.txt" });
        }
        items.push({ id: "settings", label: t("app.tx.item.settings"), detail: t("app.tx.item.settings_d"), size: 2048, checked: !only, clear: true, path: "settings/preferences.json",
            data: function () {
                const prefs = {};
                ["author.default", "content.defaultLang", "content.langs", "content.fallback", "theme", "lang"].forEach(function (k) { prefs[k] = XN.state.get(k); });
                return JSON.stringify(prefs, null, 2) + "\n";
            } });
        return items;
    };
    /* o: {only: base id preselected, onDone(result), onClose()} */
    app.exportArchive = function (inst, o) {
        o = o || {};
        return XN.ui.archiveExport({
            title: XN.t("app.tx.exp.dialog"), lead: XN.t("app.tx.exp.install", { path: inst.path }), fileName: "xnote-export-" + XN.util.today(),
            items: app.exportItems(inst, o.only),
            /* an open base that is sensitive: its readable data never leaves without a password */
            sensitive: app.listedBases(inst).some(function (b) { return !app.isEncrypted(b) && app.baseFlags(b).sensitive; }),
            onDone: o.onDone, onClose: o.onClose,
        });
    };

    function exportPanel(ctx, inst) {
        const t = XN.t;
        const last = ctx.local.exported;
        const go = XN.ui.action({ label: t("app.tx.exp.go"), icon: "archive", primary: true, onClick: function () {
            let done = null;
            app.exportArchive(inst, { onDone: function (r) { done = r; }, onClose: function () {
                if (done) { ctx.local.exported = { name: done.name, n: done.count }; ctx.refresh(); }
                const again = document.getElementById("appExportGo");
                if (again && again.focus) { again.focus(); }
            } });
        } });
        go.id = "appExportGo";
        return XN.ui.panel({ title: t("app.tx.exp.title"), icon: "archive", footer: [go] },
            h("div.stack-l", h("p.muted", t("app.tx.exp.text")),
                XN.ui.props([
                    { k: t("app.picker.install"), v: inst.path, mono: true, copy: true },
                    { k: t("app.tx.exp.formats"), v: XN.archive.FORMATS.map(function (f) { return "." + f.ext; }).join("  "), mono: true },
                    { k: t("app.tx.exp.encryption"), v: t("app.tx.exp.encryption_v") },
                    { k: t("app.tx.exp.download"), v: t("app.tx.exp.download_v") },
                ]),
                last ? h("div.callout.ok", { role: "status" }, XN.icon("check"), " ", t("app.tx.exp.done", last)) : null));
    }

    /* ---------- Import (simulated) ---------- */
    /* what the fake archive holds: bases of the install (conflicts), a new one, files and settings */
    app.importEntries = function (inst) {
        const labels = app.baseLabels(inst.bases);
        const bases = app.listedBases(inst);
        const open = bases.filter(function (b) { return !app.isEncrypted(b); })[0];
        const sealed = bases.filter(function (b) { return app.isEncrypted(b); })[0];
        const entries = [open, sealed].filter(Boolean).map(function (b) {
            return { id: "base:" + b.id, kind: "base", source: b, name: labels[b.id], size: b.size, exists: true, renameable: true };
        });
        entries.push({ id: "base:new", kind: "base", source: null, name: "Tide tables", size: "0.3 MB", exists: false, renameable: true });
        entries.push({ id: "attachments", kind: "files", name: XN.t("app.tx.item.attachments"), size: "1.4 MB", exists: false, renameable: true });
        entries.push({ id: "settings", kind: "settings", name: XN.t("app.tx.item.settings"), size: "2 KB", exists: true, renameable: false });
        return entries;
    };

    function fresh() { return { step: "file", file: null, picked: {}, choice: {}, rows: null }; }
    /* known: what a demo archive says of itself, when its first bytes are not enough (a 7z) */
    function load(w, inst, name, head, known) {
        w.file = Object.assign({ name: name }, app.detectArchive(name, head));
        if (known !== undefined) { w.file.encrypted = known; }
        w.picked = {};
        w.choice = {};
        app.importEntries(inst).forEach(function (e) { w.picked[e.id] = true; });
    }
    function conflictsOf(w, entries) { return entries.filter(function (e) { return e.exists && w.picked[e.id]; }); }
    function stepsOf(w, entries) {
        const steps = ["file"];
        if (w.file && w.file.encrypted !== false) { steps.push("password"); }
        steps.push("preview");
        if (conflictsOf(w, entries).length) { steps.push("conflicts"); }
        return steps.concat("summary");
    }

    /* the bases of the plan join the install (this session only); a replaced one is marked as just written */
    function applyPlan(inst, entries, rows) {
        rows.forEach(function (row) {
            const e = entries.filter(function (x) { return x.id === row.id; })[0];
            if (e.kind !== "base") { return; }
            if (row.action === "replace") { e.source.opened = XN.util.today(); return; }
            if (row.action !== "add" && row.action !== "rename") { return; }
            const id = "imported-" + (inst.bases.length + 1);
            const name = row.newName || row.name;
            const from = e.source || { mode: "notebook", level: "open", custom: { encrypted: false, sensitive: false }, maxFailures: 5 };
            const base = Object.assign({}, from, { id: id, folder: id, size: e.size, opened: XN.util.today(), failures: 0, pinned: false, synced: false });
            /* an encrypted base is only renamed on its listing label: its real name stays inside */
            if (e.source && app.isEncrypted(e.source)) { base.display = name; } else { base.name = name; }
            inst.bases.push(base);
        });
    }

    function importPanel(ctx, inst) {
        const t = XN.t;
        const w = ctx.local.imp;
        const entries = w.entries || app.importEntries(inst);
        const steps = stepsOf(w, entries);
        const at = Math.max(0, steps.indexOf(w.step));
        const foot = h("div.app-tx-foot");
        function go(step) { w.step = step; ctx.local.enter = true; ctx.refresh(); }
        function back() { if (at > 0 && w.step !== "summary") { go(steps[at - 1]); } }
        function button(spec) {
            const node = XN.ui.action(spec);
            foot.appendChild(node);
            return node;
        }
        function backButton() { button({ label: t("ui.back"), icon: "left", onClick: back }); foot.appendChild(h("span.grow")); }
        function run() {
            w.rows = app.importPlan(entries, w.picked, w.choice, Object.values(app.baseLabels(inst.bases)));
            w.entries = entries;
            applyPlan(inst, entries, w.rows);
            go("summary");
        }
        function forward() {
            const next = stepsOf(w, entries);
            const to = next[next.indexOf(w.step) + 1];
            if (to === "summary") { run(); } else { go(to); }
        }
        let body;

        if (w.step === "file") {
            const input = h("input", { type: "file", accept: ".zip,.7z,.tar,.gz,.tgz,.zst,.tzst,.xz,.bz2,.enc", onchange: function (ev) {
                const f = ev.target.files && ev.target.files[0];
                if (!f) { return; }
                const use = function (head) { load(w, inst, f.name, head); ctx.refresh(); };
                if (f.slice && window.Uint8Array) { f.slice(0, 512).arrayBuffer().then(function (buf) { use(new Uint8Array(buf)); }, function () { use(null); }); } else { use(null); }
            } });
            const file = w.file;
            const state = file ? t("app.tx.imp.state." + (file.encrypted === null ? "unknown" : file.encrypted ? "yes" : "no")) : "";
            body = [XN.ui.field(t("app.tx.imp.pick"), input, { help: t("app.tx.imp.pick_help") }),
                h("div.stack", h("span.muted.small", t("app.tx.imp.samples")), h("div.app-tx-samples", SAMPLES.map(function (s) {
                    return XN.ui.action({ label: s.name, icon: "archive", sm: true, pressed: !!file && file.name === s.name, onClick: function () { load(w, inst, s.name, s.head, s.encrypted); ctx.refresh(); } });
                }))),
                !file ? null : file.format ? h("div.callout.ok", { role: "status" }, XN.icon("check"), " ", t("app.tx.imp.detected", { name: file.name, format: "." + file.format, state: state }))
                    : h("div.callout.warn", { role: "alert" }, XN.icon("alert"), " ", t("app.tx.imp.unknown", { name: file.name }))];
            foot.appendChild(h("span.grow"));
            button({ label: t("app.tx.imp.next"), icon: "right", primary: true, disabled: !file || !file.format, onClick: forward });
        } else if (w.step === "password") {
            const required = w.file.encrypted === true;
            const input = h("input", { type: "password", autocomplete: "off", spellcheck: "false" });
            const field = XN.ui.field(t("app.tx.imp.password"), input, { help: t(required ? "app.tx.imp.password_help" : "app.tx.imp.password_optional"), required: required });
            const check = function () {
                const value = input.value;
                if (required && !value) { field.setError(t("app.tx.imp.password_missing")); return; }
                if (value === "wrong") { field.setError(t("app.tx.imp.password_bad")); return; }
                input.value = "";
                forward();
            };
            input.addEventListener("keydown", function (ev) { if (ev.key === "Enter") { ev.preventDefault(); check(); } });
            body = [field.el];
            backButton();
            button({ label: t("app.tx.imp.next"), icon: "right", primary: true, onClick: check });
        } else if (w.step === "preview") {
            const count = entries.filter(function (e) { return w.picked[e.id]; }).length;
            const setAll = function (on) { entries.forEach(function (e) { w.picked[e.id] = on; }); ctx.refresh(); };
            const list = h("ul.app-tx-list", entries.map(function (e) {
                /* redrawn at each tick: the conflicts step comes and goes with what is ticked */
                const box = h("input", { type: "checkbox", "data-focus-key": "tx:" + e.id, checked: !!w.picked[e.id], onchange: function (ev) { w.picked[e.id] = ev.target.checked; ctx.refresh(); } });
                return h("li", h("label", box, h("span.app-tx-text", h("b", e.name), h("span.muted.xs", e.size))),
                    XN.ui.tag(t(e.exists ? "app.tx.imp.exists" : "app.tx.imp.new"), e.exists ? "warn" : "ok"));
            }));
            body = [h("p.muted.small", t("app.tx.imp.preview")),
                h("div.cluster", XN.ui.action({ label: t("arc.all"), sm: true, ghost: true, onClick: function () { setAll(true); } }), XN.ui.action({ label: t("arc.none"), sm: true, ghost: true, onClick: function () { setAll(false); } }),
                    h("span.small.app-hint.warn", count ? "" : t("app.tx.imp.none"))),
                list];
            backButton();
            const last = !conflictsOf(w, entries).length;
            button({ label: t(last ? "app.tx.imp.run" : "app.tx.imp.next"), icon: last ? "download" : "right", primary: true, disabled: !count, onClick: forward });
        } else if (w.step === "conflicts") {
            const conflicts = conflictsOf(w, entries);
            const setAll = function (choice) { conflicts.forEach(function (e) { w.choice[e.id] = choice === "rename" && !e.renameable ? "keep" : choice; }); ctx.refresh(); };
            body = [h("p.muted.small", t("app.tx.imp.conflicts")),
                h("div.cluster", h("span.muted.small", t("app.tx.imp.all")), CHOICES.map(function (c) { return XN.ui.action({ label: t("app.tx.choice." + c), sm: true, ghost: true, onClick: function () { setAll(c); } }); })),
                h("ul.app-tx-list", conflicts.map(function (e) {
                    const options = CHOICES.filter(function (c) { return c !== "rename" || e.renameable; }).map(function (c) { return { value: c, label: t("app.tx.choice." + c) }; });
                    return h("li", { "data-entry": e.id }, h("span.app-tx-text", h("b", e.name), h("span.muted.xs", e.size)),
                        XN.ui.seg(options, w.choice[e.id] || "keep", function (v) { w.choice[e.id] = v; ctx.refresh(); }, t("app.tx.imp.choice", { name: e.name })));
                }))];
            backButton();
            button({ label: t("app.tx.imp.run"), icon: "download", primary: true, onClick: run });
        } else {
            const counts = { add: 0, replace: 0, rename: 0, keep: 0, skip: 0 };
            w.rows.forEach(function (r) { counts[r.action] += 1; });
            body = [h("div.callout.ok", { role: "status" }, XN.icon("check"), " ", h("b", t("app.tx.imp.done")), " ", t("app.tx.count", counts)),
                h("ul.app-tx-list", w.rows.map(function (r) {
                    return h("li", { "data-action": r.action }, h("span.app-tx-text", h("b", r.name)),
                        XN.ui.tag(t("app.tx.done." + r.action, { name: r.newName }), r.action === "skip" || r.action === "keep" ? "" : "ok"));
                }))];
            button({ label: t("app.tx.imp.again"), icon: "refresh", onClick: function () { ctx.local.imp = fresh(); ctx.local.enter = true; ctx.refresh(); } });
            foot.appendChild(h("span.grow"));
            button({ label: t("app.nav.bases"), icon: "database", primary: true, href: XN.router.href("app.picker") });
        }

        const stepper = XN.ui.stepper(steps.map(function (s) { return t("app.tx.step." + s); }), at, { label: t("app.tx.imp.steps") });
        const panel = XN.ui.panel({ title: t("app.tx.imp.title"), icon: "download", count: XN.ui.tag(t("app.tx.simulated"), "warn"), footer: foot }, h("div.stack-l", body));
        /* Esc goes one step back; after a step change the focus goes to the new step */
        panel.addEventListener("keydown", function (ev) { if (ev.key === "Escape" && at > 0 && w.step !== "summary") { ev.preventDefault(); back(); } });
        if (ctx.local.enter) {
            ctx.local.enter = false;
            setTimeout(function () {
                const target = panel.querySelector(".panel-body input, .panel-body button") || foot.querySelector("button:not([disabled]), a");
                if (target && target.focus) { target.focus(); }
            }, 0);
        }
        return h("div.stack-l", stepper, panel);
    }

    XN.views.register("app.transfer", {
        titleKey: "app.nav.transfer", icon: "archive", section: "app", order: 30, nav: true,
        render: function (ctx) {
            const inst = app.install();
            const tab = ctx.params[0] === "import" ? "import" : "export";
            if (!ctx.local.imp) {
                ctx.local.imp = fresh();
                /* deep link into the wizard with the first demo archive */
                if (ctx.params[1] === "preview" || ctx.params[1] === "conflicts") {
                    load(ctx.local.imp, inst, SAMPLES[0].name, SAMPLES[0].head);
                    ctx.local.imp.step = ctx.params[1];
                }
            }
            return XN.ui.page({ eyebrow: XN.t("app.tx.eyebrow"), title: XN.t("app.nav.transfer"), lead: XN.t("app.tx.lead"),
                tabs: { options: [{ value: "export", label: XN.t("app.tx.tab.export"), icon: "archive" }, { value: "import", label: XN.t("app.tx.tab.import"), icon: "download" }], value: tab,
                    onChange: function (v) { XN.router.go(XN.router.href("app.transfer", v)); } } },
                tab === "import" ? importPanel(ctx, inst) : exportPanel(ctx, inst));
        },
    });
})();
