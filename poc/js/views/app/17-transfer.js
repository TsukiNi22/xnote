/* xnote POC - application screens: Import / export. Export = the shared dialog XN.ui.archiveExport (06c-archive.js) with the
   data formats of one kind of content (16a-formats.js): whole base, Vault, Notebook, Profiler or settings, as a plain file or in
   an archive, encrypted or not. A locked base is unlocked first; a readable vault format keeps the vault's double confirmation.
   Import = a simulated wizard: file (archive found from its first bytes or its name, or a plain data file), password, contents,
   conflicts (keep, replace, rename), summary. Nothing of the file is read beyond that.
   Route: #/app/transfer/<export | import>[/<preview | conflicts>]. View: app.transfer. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;
    const CHOICES = ["keep", "replace", "rename"];
    const SAMPLES = [{ name: "harbour-export.zip", head: [0x50, 0x4b, 0x03, 0x04, 20, 0, 0, 0] }, { name: "team-backup.7z", encrypted: true }, { name: "field-notes.tar.zst" },
        { name: "bitwarden-export.json" }, { name: "passwords.csv" }, { name: "team-keepass.kdbx" }, { name: "journal-notes.html" }, { name: "case-graph.graphml" }];
    /* made-up records of an imported file, per kind: [name, already there] */
    const RECORDS = {
        vault: [["Harbour radio account", true], ["Tide gauge portal", true], ["Weather station key", false]],
        notebook: [["Tide log", true], ["Field checklist", false], ["Pier tasks", false]],
        profiler: [["Tidewater Chandlery", true], ["Pier 4 warehouse", false], ["Relations of the pier", false]],
    };

    /* ---------- Export ---------- */
    function formatOf(kind, id) {
        const list = app.dataFormats(kind);
        return XN.util.byId(list, id) || list[0];
    }
    /* the vault's two steps before a readable file leaves without password: a warning, then a typed word */
    function confirmTwice(count, format, proceed) {
        const t = XN.t;
        function second() {
            const word = t("vault.exp.type_word");
            const input = h("input", { type: "text", autocomplete: "off", "aria-label": t("vault.exp.type_label", { word: word }), placeholder: word });
            const err = h("p.small.warn-text", { hidden: true, role: "alert" }, t("vault.exp.type_error", { word: word }));
            XN.ui.modal({ title: t("vault.exp.confirm2_title"), width: 520, body: h("div.stack-l", h("p", t("vault.exp.confirm2_text", { word: word })), input, err),
                actions: [{ label: t("ui.cancel") }, { label: t("vault.exp.export_clear"), danger: true, close: false, onClick: function (m) {
                    if (input.value.trim().toUpperCase() !== word.toUpperCase()) { err.hidden = false; input.focus(); return; }
                    m.close();
                    proceed();
                } }] });
        }
        XN.ui.modal({ title: t("vault.exp.confirm1_title"), width: 520, body: h("div.callout.warn", XN.icon("alert"), " ", t("vault.exp.confirm1_text", { n: count, format: format })),
            actions: [{ label: t("ui.cancel") }, { label: t("vault.exp.continue"), danger: true, onClick: function () { setTimeout(second, 0); } }] });
    }
    /* o: {kind: content kind ("base"), format: data format preselected, only: base id of a whole-base export, base: base id of
       another kind, onDone(result), onClose()}. A locked base is unlocked first: nothing is returned then, the dialog follows */
    app.exportArchive = function (inst, o) {
        o = o || {};
        const t = XN.t;
        const kind = app.contentKind(o.kind).id;
        const mode = app.contentKind(kind).mode;
        const bases = app.contentBases(inst, kind);
        const base = mode ? XN.util.byId(bases, o.base) || bases[0] : null;
        if (mode && !base) { return null; }
        const name = base ? app.baseLabels(inst.bases)[base.id] : "";
        /* sensitive: readable data of such a base never leaves without a password */
        const sensitive = base ? app.baseFlags(base).sensitive : app.listedBases(inst).some(function (b) { return !app.isEncrypted(b) && app.baseFlags(b).sensitive; });
        function open() {
            return XN.ui.archiveExport({
                title: kind === "base" ? t("app.tx.exp.dialog") : t("app.tx.exp.dialog_of", { what: t("app.tx.kind." + kind) }),
                lead: base ? t("app.tx.exp.from", { name: name, path: inst.path }) : t("app.tx.exp.install", { path: inst.path }),
                fileName: "xnote-" + (kind === "base" ? "export" : kind) + "-" + XN.util.today(),
                formats: app.dataFormats(kind), dataFormat: o.format, format: "zip", sensitive: kind === "settings" ? false : sensitive,
                items: function (id) { return kind === "base" ? app.exportItems(inst, o.only, id) : app.contentItems(kind, base, id, name); },
                confirm: function (r, proceed) {
                    const policy = kind === "vault" ? XN.vaultLogic.exportPolicy(r.dataFormat, app.baseFlags(base)) : null;
                    if (policy && policy.clear && policy.confirmations && !r.encrypted) { confirmTwice(XN.data.get("vault").entries.length, formatOf(kind, r.dataFormat).label, proceed); } else { proceed(); }
                },
                onDone: o.onDone, onClose: o.onClose,
            });
        }
        if (base && app.isEncrypted(base)) { app.askPassphrase(base, { onOpen: open }); return null; }
        return open();
    };

    function exportPanel(ctx, inst) {
        const t = XN.t;
        const st = ctx.local.exp || (ctx.local.exp = { kind: "base", base: {} });
        const kind = app.contentKind(st.kind).id;
        const mode = app.contentKind(kind).mode;
        const bases = app.contentBases(inst, kind);
        const labels = app.baseLabels(inst.bases);
        const chosen = XN.util.byId(bases, st.base[kind]) || (mode ? bases[0] : null);
        const last = st.done;
        function open(format, opener) {
            let done = null;
            app.exportArchive(inst, { kind: kind, format: format, only: kind === "base" && chosen ? chosen.id : undefined, base: chosen ? chosen.id : undefined,
                onDone: function (r) { done = r; }, onClose: function () {
                    if (done) { st.done = { name: done.name, n: done.count }; ctx.refresh(); }
                    const again = document.getElementById(opener);
                    if (again && again.focus) { again.focus(); }
                } });
        }
        const select = kind === "settings" ? null : h("select", { "data-focus-key": "tx:base", onchange: function (ev) { st.base[kind] = ev.target.value; ctx.refresh(); } },
            (mode ? [] : [h("option", { value: "", selected: !chosen }, t("app.tx.exp.all_bases"))]).concat(bases.map(function (b) {
                return h("option", { value: b.id, selected: !!chosen && b.id === chosen.id }, labels[b.id] + (app.isEncrypted(b) ? " · " + t("app.tx.imp.state.yes") : ""));
            })));
        const list = h("ul.app-tx-list.app-tx-formats", app.dataFormats(kind).map(function (f) {
            const id = "appExport-" + f.id;
            const button = XN.ui.action({ label: t("app.tx.exp.as"), icon: "archive", sm: true, disabled: !!mode && !chosen, onClick: function () { open(f.id, id); } });
            button.id = id;
            button.setAttribute("aria-label", t("app.tx.exp.as_label", { format: f.label }));
            return h("li", { "data-format": f.id }, h("span.app-tx-text", h("b", f.label), h("span.muted.xs", f.detail)),
                h("span.app-tx-tags", f.encrypted ? XN.ui.tag(t("arc.encrypted_tag"), "ok") : XN.ui.tag(t("arc.clear_item"), "warn"), f.real ? null : XN.ui.tag(t("arc.simulated")), button));
        }));
        const kinds = XN.ui.seg(app.CONTENT_KINDS.map(function (k) { return { value: k.id, label: t("app.tx.kind." + k.id), icon: k.icon }; }), kind,
            function (v) { st.kind = v; ctx.refresh(); }, t("app.tx.exp.what"));
        kinds.classList.add("app-tx-kinds");
        const go = XN.ui.action({ label: t("app.tx.exp.go"), icon: "archive", primary: true, disabled: !!mode && !chosen, onClick: function () { open(undefined, "appExportGo"); } });
        go.id = "appExportGo";
        return XN.ui.panel({ title: t("app.tx.exp.title"), icon: "archive", footer: [go] },
            h("div.stack-l", h("p.muted", t("app.tx.exp.text")),
                h("div.stack", h("span.muted.small", t("app.tx.exp.what")), kinds),
                select ? XN.ui.field(t(mode ? "app.tx.exp.from_base" : "app.tx.exp.which_base"), select, { help: chosen && app.isEncrypted(chosen) ? t(mode ? "app.tx.exp.unlock_help" : "app.tx.item.sealed") : null }) : null,
                h("div.stack", h("span.muted.small", t("app.tx.exp.formats")), list),
                XN.ui.props([
                    { k: t("app.picker.install"), v: inst.path, mono: true, copy: true },
                    { k: t("app.tx.exp.containers"), v: XN.archive.FORMATS.map(function (f) { return "." + f.ext; }).join("  ") + "  " + t("arc.plain_file") },
                    { k: t("app.tx.exp.encryption"), v: t("app.tx.exp.encryption_v") },
                    { k: t("app.tx.exp.download"), v: t("app.tx.exp.download_v") },
                ]),
                last ? h("div.callout.ok", { role: "status" }, XN.icon("check"), " ", t("app.tx.exp.done", last)) : null));
    }

    /* ---------- Import (simulated) ---------- */
    /* what the fake file holds, per kind. A whole base: bases of the install (conflicts), a new one, files and settings (a plain
       file holds one base only); the other kinds: made-up records */
    app.importEntries = function (inst, kind, plain) {
        if (kind === "settings") { return [{ id: "settings", kind: "settings", name: XN.t("app.tx.item.settings"), size: "2 KB", exists: true, renameable: false }]; }
        if (RECORDS[kind]) {
            return RECORDS[kind].map(function (r, i) { return { id: kind + ":" + i, kind: "record", name: r[0], size: XN.t("app.tx.kind." + kind), exists: r[1], renameable: true }; });
        }
        const labels = app.baseLabels(inst.bases);
        const bases = app.listedBases(inst);
        const open = bases.filter(function (b) { return !app.isEncrypted(b); })[0];
        const sealed = bases.filter(function (b) { return app.isEncrypted(b); })[0];
        const entries = (plain ? [open] : [open, sealed]).filter(Boolean).map(function (b) {
            return { id: "base:" + b.id, kind: "base", source: b, name: labels[b.id], size: b.size, exists: true, renameable: true };
        });
        if (plain) { return entries; }
        entries.push({ id: "base:new", kind: "base", source: null, name: "Tide tables", size: "0.3 MB", exists: false, renameable: true });
        entries.push({ id: "attachments", kind: "files", name: XN.t("app.tx.item.attachments"), size: "1.4 MB", exists: false, renameable: true });
        entries.push({ id: "settings", kind: "settings", name: XN.t("app.tx.item.settings"), size: "2 KB", exists: true, renameable: false });
        return entries;
    };

    function fresh() { return { step: "file", file: null, picked: {}, choice: {}, rows: null }; }
    function entriesOf(w, inst) {
        return w.file && w.file.data ? app.importEntries(inst, w.file.data.split("/")[0], !w.file.format) : app.importEntries(inst);
    }
    function pickAll(w, inst) {
        w.picked = {};
        w.choice = {};
        entriesOf(w, inst).forEach(function (e) { w.picked[e.id] = true; });
    }
    /* {name, format: archive format or null for a plain file, data: "kind/format" or null when unknown, encrypted}.
       known: what a demo archive says of itself, when its first bytes are not enough (a 7z) */
    function load(w, inst, name, head, known) {
        const data = app.detectData(name);
        const archive = data ? { format: null, encrypted: false } : app.detectArchive(name, head);
        w.file = Object.assign({ name: name }, archive, { data: data || (archive.format ? app.archiveHolds(name) : null) });
        if (known !== undefined) { w.file.encrypted = known; }
        pickAll(w, inst);
    }
    function formatEntry(w) { return app.importFormats().filter(function (f) { return f.value === w.file.data; })[0]; }
    /* the data format encrypts by itself (kdbx, encrypted backup...) */
    function sealedData(w) { return !!(w.file && w.file.data && formatEntry(w).encrypted); }
    function conflictsOf(w, entries) { return entries.filter(function (e) { return e.exists && w.picked[e.id]; }); }
    function stepsOf(w, entries) {
        const steps = ["file"];
        if (w.file && (w.file.encrypted !== false || sealedData(w))) { steps.push("password"); }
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
        const entries = w.entries || entriesOf(w, inst);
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
            const input = h("input", { type: "file", accept: ".zip,.7z,.tar,.gz,.tgz,.zst,.tzst,.xz,.bz2,.enc,.kdbx,.1pux,.json,.csv,.md,.html,.pdf,.graphml,.gexf,.xnote,.xnbak,.txt", onchange: function (ev) {
                const f = ev.target.files && ev.target.files[0];
                if (!f) { return; }
                const use = function (head) { load(w, inst, f.name, head); ctx.refresh(); };
                if (f.slice && window.Uint8Array) { f.slice(0, 512).arrayBuffer().then(function (buf) { use(new Uint8Array(buf)); }, function () { use(null); }); } else { use(null); }
            } });
            const file = w.file;
            const state = file ? t("app.tx.imp.state." + (file.encrypted === null ? "unknown" : file.encrypted ? "yes" : "no")) : "";
            let found = null;
            if (file && file.data) {
                found = h("div.callout.ok", { role: "status" }, XN.icon("check"), " ", file.format ? t("app.tx.imp.detected", { name: file.name, format: "." + file.format, state: state })
                    : t("app.tx.imp.plain", { name: file.name, what: formatEntry(w).label }));
            } else if (file) {
                found = h("div.callout.warn", { role: "alert" }, XN.icon("alert"), " ", t("app.tx.imp.unknown", { name: file.name }));
            }
            /* the detected data format can be corrected: several formats share an extension */
            const select = !file || !file.data ? null : h("select", { "data-focus-key": "tx:data", onchange: function (ev) { file.data = ev.target.value; pickAll(w, inst); ctx.refresh(); } },
                app.importFormats().map(function (f) { return h("option", { value: f.value, selected: f.value === file.data }, f.label); }));
            body = [XN.ui.field(t("app.tx.imp.pick"), input, { help: t("app.tx.imp.pick_help") }),
                h("div.stack", h("span.muted.small", t("app.tx.imp.samples")), h("div.app-tx-samples", SAMPLES.map(function (s) {
                    return XN.ui.action({ label: s.name, icon: app.detectData(s.name) ? "text" : "archive", sm: true, pressed: !!file && file.name === s.name, onClick: function () { load(w, inst, s.name, s.head, s.encrypted); ctx.refresh(); } });
                }))),
                found,
                select ? XN.ui.field(t(file.format ? "app.tx.imp.holds" : "app.tx.imp.data_format"), select) : null];
            foot.appendChild(h("span.grow"));
            button({ label: t("app.tx.imp.next"), icon: "right", primary: true, disabled: !file || !file.data, onClick: forward });
        } else if (w.step === "password") {
            const required = w.file.encrypted === true || sealedData(w);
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
