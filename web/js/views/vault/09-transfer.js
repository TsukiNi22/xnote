/* xnote POC - Vault > Import / export. Import: a wizard (format, file, preview with the duplicates and the CSV column mapping,
   confirm) for KeePass .kdbx, Bitwarden JSON and CSV. Export: KeePass, Bitwarden (encrypted or clear), 1PUX, Proton Pass, CSV and
   the xnote format, each as a plain file or in an archive (shared dialog), with a danger warning and a double confirmation for the
   clear-text ones. Nothing is parsed; only the text formats and the .zip can be written, never with a secret value.
   Route: #/vault/transfer. View id: vault.transfer */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const vault = XN.vault;
    const L = vault.logic;
    const ui = XN.ui;
    const t = XN.t;

    const IMPORT_FORMATS = [
        { id: "kdbx", ext: ".kdbx", icon: "database" }, { id: "bitwarden", ext: ".json", icon: "code" }, { id: "csv", ext: ".csv", icon: "table" },
    ];
    const CSV_HEADERS = ["Name", "URL", "Username", "Password", "Notes", "Folder", "Weird column"];
    /* what a fake file would contain: [title, url, login, password strength sample, folder] ; some rows match the vault on purpose */
    const SAMPLE = [
        ["Mailbox (main)", "https://mail.example.org", "alex.demo@example.org", "Demo-Only-9f3K!x2Qm7", "Accounts"],
        ["Online shop", "https://shop.example.com", "alex.demo@example.org", "shop-pass-1", "Accounts"],
        ["Photo printing", "https://print.example.net", "alex.demo@example.org", "Print-Demo_8d2Lq!Vm4", "Accounts"],
        ["Train tickets", "https://rail.example.org", "alexdemo", "rail1234", "Travel"],
        ["Library", "https://library.example.com", "alex.demo", "Read-Demo-Books-2201", "Home"],
        ["Pizza delivery", "https://pizza.example.net", "alex.demo@example.org", "pizza", "Shopping"],
        ["Weather station", "https://weather.example.org", "tinkerer_demo", "Wx-Demo-7q!Z9mLr2", "Hobby"],
        ["Router admin", "", "admin", "admin", "Home"],
        ["Online bank", "https://bank.example.com", "client-4471-demo", "Fake-Bank-Pass-7731#Zq", "Finance"],
        ["Podcast host", "https://pod.example.org", "alexdemo", "Pod-Demo-Cast-4410", "Hobby"],
    ];

    function sampleItems(format) {
        const n = format === "kdbx" ? 10 : format === "bitwarden" ? 8 : 10;
        return SAMPLE.slice(0, n).map(function (r, i) {
            const st = L.strength(r[3]);
            return { title: r[0], url: r[1], login: r[2], folder: r[4], score: st.score, bits: st.bits, row: i + 1 };
        });
    }

    /* ---------- Import: a wizard in one panel, the step buttons in its footer ---------- */
    function importPane(ctx) {
        const st = ctx.local;
        st.imp = st.imp || { step: 1, format: "csv", file: null, pass: false, mapping: L.csvGuess(CSV_HEADERS), dup: "skip", done: null };
        const w = st.imp;
        const steps = ["format", "file", "preview", "confirm"];
        const stepper = ui.stepper(steps.map(function (s) { return { label: t("vault.imp.step_" + s) }; }), w.step - 1);
        function go(n) { w.step = n; ctx.refresh(); }
        function reset() { st.imp = null; ctx.refresh(); }
        const back = function (n) { return { label: t("vault.imp.back"), icon: "left", onClick: function () { go(n); } }; };
        const next = function (n, disabled) { return { label: t("vault.imp.next"), icon: "right", primary: true, disabled: disabled, onClick: function () { go(n); } }; };
        let body;
        let foot;

        if (w.done) {
            body = h("div.stack-l", h("div.callout.ok", XN.icon("check"), " ", h("b", t("vault.imp.done_title")), " ", t("vault.imp.done_text", { n: w.done.n, skipped: w.done.skipped })), h("p.small.muted", t("vault.imp.sim_note")));
            foot = [{ label: t("vault.imp.again"), icon: "refresh", onClick: reset }];
        } else if (w.step === 1) {
            body = h("div.grid", { style: { "--min": "200px" } }, IMPORT_FORMATS.map(function (f) {
                return h("button.tile.vault-format" + (w.format === f.id ? ".on" : ""), { type: "button", "aria-pressed": w.format === f.id ? "true" : "false", onclick: function () { w.format = f.id; w.mapping = L.csvGuess(CSV_HEADERS); ctx.refresh(); } },
                    h("div.cluster", XN.icon(f.icon), h("b", t("vault.fmt." + f.id))), h("span.small.muted", t("vault.fmt." + f.id + "_desc")), ui.tag(f.ext));
            }));
            foot = [next(2)];
        } else if (w.step === 2) {
            const fmt = IMPORT_FORMATS.filter(function (f) { return f.id === w.format; })[0];
            const input = h("input", { type: "file", accept: fmt.ext, "aria-label": t("vault.imp.pick"), onchange: function (ev) {
                const f = ev.target.files && ev.target.files[0];
                if (f) { w.file = { name: f.name, size: f.size, sample: false }; ctx.refresh(); }
            } });
            body = h("div.stack-l", h("p", t("vault.imp.pick_text", { ext: fmt.ext })), h("div.vault-drop", XN.icon("download"), input,
                ui.action({ label: t("vault.imp.use_sample"), icon: "wand", onClick: function () { w.file = { name: "export-demo" + fmt.ext, size: w.format === "kdbx" ? 18432 : 6144, sample: true }; ctx.refresh(); } })),
                w.file ? h("div.callout", XN.icon("check"), " ", t("vault.imp.picked", { name: w.file.name, size: XN.util.fmtSize(w.file.size) }), " ", w.file.sample ? "" : t("vault.imp.not_read")) : null,
                w.format === "kdbx" ? ui.field(t("vault.imp.kdbx_pass"), h("input", { type: "password", autocomplete: "off", placeholder: t("vault.imp.kdbx_pass"), oninput: function (ev) { w.pass = !!ev.target.value; } })) : null);
            foot = [back(1), next(3, !w.file)];
        } else if (w.step === 3) {
            const items = sampleItems(w.format);
            const dups = L.findDuplicates(items.map(function (i) { return { title: i.title, login: i.login, url: i.url }; }), ctx.data.entries.map(function (e) { return { id: e.id, title: e.title, user: e.user, url: e.url }; }));
            const dupCount = dups.filter(function (d) { return d.dupOf; }).length;
            w.counts = { total: items.length, dup: dupCount };
            const parts = [h("div.callout", XN.icon("info"), " ", t("vault.imp.preview_note", { n: items.length, dup: dupCount }))];
            if (w.format === "csv") {
                const rows = SAMPLE.slice(0, 3);
                parts.push(ui.section(t("vault.imp.mapping"), null, h("p.small.muted", t("vault.imp.mapping_help")),
                    h("div.table-wrap", h("table.tbl", h("thead", h("tr", CSV_HEADERS.map(function (head, i) {
                        return h("th", { scope: "col" }, h("div.small", head), h("select", { "aria-label": t("vault.imp.map_for", { col: head }), onchange: function (ev) { w.mapping[i] = ev.target.value; ctx.refresh(); } },
                            L.CSV_TARGETS.map(function (k) { return h("option", { value: k, selected: w.mapping[i] === k }, t("vault.map." + k)); })));
                    }))), h("tbody", rows.map(function (r) {
                        const cells = [r[0], r[1], r[2], "••••••••", "", r[4], "?"];
                        return h("tr", cells.map(function (c, i) { return h("td" + (w.mapping[i] === "ignore" ? ".dim" : ""), c); }));
                    }))))));
                if (w.mapping.indexOf("title") < 0 || w.mapping.indexOf("password") < 0) { parts.push(h("div.callout.warn", t("vault.imp.mapping_missing"))); }
            }
            parts.push(ui.table({ rows: items, rowId: function (it) { return it.row; }, caption: t("vault.imp.step_preview"), cols: [
                { key: "row", label: t("vault.imp.col_#"), align: "num" },
                { key: "title", label: t("vault.imp.col_title"), render: function (it) { return h("b", it.title); } },
                { key: "site", label: t("vault.imp.col_site"), mono: true, render: function (it) { return L.hostOf(it.url) || "-"; } },
                { key: "login", label: t("vault.imp.col_login"), mono: true },
                { key: "folder", label: t("vault.imp.col_folder") },
                { key: "strength", label: t("vault.imp.col_strength"), render: function (it) { return ui.tag(t("vault.strength." + ["very_weak", "weak", "fair", "strong", "excellent"][it.score]), it.score <= 1 ? "warn" : (it.score >= 3 ? "ok" : "")); } },
                { key: "status", label: t("vault.imp.col_status"), render: function (it, i) { const d = dups[i]; return d.dupOf ? ui.tag(t("vault.imp.dup_" + d.reason, { title: vault.entry(d.dupOf).title }), "warn") : ui.tag(t("vault.imp.new"), "ok"); } },
            ] }));
            if (dupCount) {
                parts.push(h("div.vault-dup-choice", h("b", t("vault.imp.dup_found", { n: dupCount })),
                    ui.seg(["skip", "overwrite", "keep"].map(function (k) { return { value: k, label: t("vault.imp.dup_" + k) }; }), w.dup, function (v) { w.dup = v; ctx.refresh(); }, t("vault.imp.dup_policy"))));
            }
            body = h("div.stack-l", parts);
            foot = [back(2), next(4)];
        } else {
            const c = w.counts || { total: 0, dup: 0 };
            const imported = w.dup === "skip" ? c.total - c.dup : c.total;
            body = h("div.stack-l", ui.props([{ k: t("vault.imp.col_format"), v: t("vault.fmt." + w.format) }, { k: t("vault.imp.col_file"), v: w.file ? w.file.name : "-", mono: true },
                { k: t("vault.imp.will_import"), v: String(imported) }, { k: t("vault.imp.dup_policy"), v: t("vault.imp.dup_" + w.dup) }]), h("div.callout", XN.icon("shield"), " ", t("vault.imp.encrypted_note")));
            foot = [back(3), { label: t("vault.imp.run"), icon: "download", primary: true, onClick: function () { w.done = { n: imported, skipped: c.total - imported }; ctx.refresh(); } }];
        }
        return ui.panel({ title: t("vault.transfer.import"), icon: "download", footer: h("div.cluster", foot.map(function (a) { return ui.action(a); })) }, h("div.stack-l", w.done ? null : stepper, body));
    }

    /* ---------- Export: the data format and scope in a panel, then the shared archive dialog (data format, plain file or archive);
       readable formats get a danger panel and, without password, the double confirmation ---------- */
    function formatById(id) { return L.EXPORT_FORMATS.filter(function (f) { return f.id === id; })[0]; }
    /* what the dialog shows for each data format (also the application's Import / export) */
    vault.dataFormats = function () {
        return L.EXPORT_FORMATS.map(function (f) {
            return { id: f.id, ext: f.ext, label: t("vault.fmt." + f.id), real: f.real, encrypted: !f.clear,
                detail: t("vault.exp.desc_" + f.id) + (f.real ? " " + t("vault.exp.no_secret") : ""), warn: f.clear ? t("vault.exp.warn_clear") : null };
        });
    };
    /* the readable fields of the entries: no secret, no hidden note */
    vault.exportRows = function (entries, folders) {
        return entries.map(function (e) {
            const folder = folders.filter(function (f) { return f.id === e.folder; })[0];
            return { title: e.title, type: e.type, folder: folder ? XN.i18n.pick(folder.name) : "", url: e.url || "", user: e.user || "",
                note: e.noteHidden ? "" : vault.noteText(e), favorite: !!e.favorite };
        });
    };
    /* the two steps before a readable file leaves without password: a warning, then a typed word */
    vault.confirmTwice = function (count, formatId, proceed) {
        function second() {
            const word = t("vault.exp.type_word");
            const input = h("input", { type: "text", autocomplete: "off", "aria-label": t("vault.exp.type_label", { word: word }), placeholder: word });
            const err = h("p.small.warn-text", { hidden: true, role: "alert" }, t("vault.exp.type_error", { word: word }));
            ui.modal({ title: t("vault.exp.confirm2_title"), width: 520, body: h("div.stack-l", h("p", t("vault.exp.confirm2_text", { word: word })), input, err),
                actions: [{ label: t("ui.cancel") }, { label: t("vault.exp.export_clear"), danger: true, close: false, onClick: function (m) {
                    if (input.value.trim().toUpperCase() !== word.toUpperCase()) { err.hidden = false; input.focus(); return; }
                    m.close();
                    proceed();
                } }] });
        }
        ui.modal({ title: t("vault.exp.confirm1_title"), width: 520, body: h("div.stack-l", h("div.callout.warn", XN.icon("alert"), " ", t("vault.exp.confirm1_text", { n: count, format: t("vault.fmt." + formatId) }))),
            actions: [{ label: t("ui.cancel") }, { label: t("vault.exp.continue"), danger: true, close: true, onClick: function () { setTimeout(second, 0); } }] });
    };
    /* the include list for one data format. Extras start unchecked, so that a plain file works at once. The files hold no secret value */
    function archiveItems(entries, folders, fmt) {
        const files = entries.reduce(function (all, e) { return all.concat((e.attachments || []).map(function (f) { return { entry: e.title, name: f.name, size: f.size }; })); }, []);
        const changes = entries.reduce(function (all, e) { return all.concat((e.history || []).map(function (r) { return [r.date, e.title, t("vault.hist." + r.what), r.author]; })); }, []);
        const audit = vault.audit();
        const main = { id: "data", label: t("vault.exp.item_data", { format: t("vault.fmt." + fmt.id) }), detail: t("vault.exp.item_entries", { n: entries.length }),
            required: true, clear: fmt.clear, path: "vault." + fmt.ext,
            data: function () { return L.exportText(fmt.id, vault.exportRows(entries, folders)) || "xnote POC demo export: " + entries.length + " entries, no secret value inside.\n"; } };
        if (!fmt.real) { main.size = 640 + entries.length * 910; }
        const items = [main];
        if (files.length) {
            items.push({ id: "attachments", label: t("vault.att.title"), detail: t("vault.exp.item_files", { n: files.length }), size: files.reduce(function (n, f) { return n + f.size; }, 0),
                checked: false, clear: true, path: "attachments/index.txt", data: files.map(function (f) { return f.entry + ": " + f.name + "\n"; }).join("") });
        }
        items.push({ id: "audit", label: t("vault.exp.item_audit"), detail: t("vault.exp.item_audit_detail"), checked: false, clear: true, path: "audit-report.txt",
            data: entries.map(function (e) { return e.title + ": " + (vault.flagsOf(e, audit).map(function (f) { return f.kind; }).join(", ") || "ok") + "\n"; }).join("") });
        items.push({ id: "history", label: t("vault.hist.title"), detail: t("vault.exp.item_changes", { n: changes.length }), checked: false, clear: true, path: "history.csv",
            data: L.csvLine(["date", "entry", "change", "author"]) + changes.map(L.csvLine).join("") });
        items.push({ id: "manifest", label: t("vault.exp.item_manifest"), detail: t("vault.exp.item_manifest_detail"), checked: false, path: "MANIFEST.txt",
            data: "Personal Vault, " + XN.util.today() + ", " + entries.length + " entries, format " + fmt.id + ".\n" });
        return items;
    }
    function exportPanes(ctx) {
        const st = ctx.local;
        st.exp = st.exp || { format: "kdbx", scope: "all", done: null };
        const x = st.exp;
        const flags = XN.state.flags();
        const policy = L.exportPolicy(x.format, flags);
        const entries = ctx.data.entries.filter(function (e) { return x.scope === "all" || e.folder === x.scope; });
        const count = entries.length;
        function run() {
            if (!count) { return; }
            let done = null;
            ui.archiveExport({
                title: t("vault.exp.archive_title"), lead: t("vault.exp.count", { n: count }), fileName: "personal-vault-" + XN.util.today(),
                formats: vault.dataFormats(), dataFormat: x.format, sensitive: flags.sensitive,
                items: function (id) { return archiveItems(entries, ctx.data.folders, formatById(id)); },
                confirm: function (r, proceed) { if (formatById(r.dataFormat).clear && !r.encrypted) { vault.confirmTwice(count, r.dataFormat, proceed); } else { proceed(); } },
                onDone: function (r) { done = { name: r.name, n: count, sha: r.sha256, clear: r.readable, format: r.dataFormat }; },
                onClose: function () {
                    if (!done) { return; }
                    x.done = done;
                    x.format = done.format;
                    ctx.refresh();
                    const again = document.getElementById("vaultExportGo");
                    if (again && again.focus) { again.focus(); }
                },
            });
        }
        function go(spec) {
            const button = ui.action(Object.assign({ icon: "archive", onClick: run }, spec));
            button.id = "vaultExportGo";
            return button;
        }
        const formats = L.EXPORT_FORMATS.map(function (f) {
            return h("label.vault-radio" + (x.format === f.id ? ".on" : ""),
                h("input", { type: "radio", name: "vexp", value: f.id, checked: x.format === f.id, onchange: function () { x.format = f.id; ctx.refresh(); } }),
                h("span", h("b", t("vault.fmt." + f.id)), " ", ui.tag(f.clear ? t("vault.exp.clear") : t("vault.exp.encrypted"), f.clear ? "warn" : "ok"),
                    f.real ? null : ui.tag(t("arc.simulated")), h("span.small.muted", t("vault.exp.desc_" + f.id))));
        });
        const folders = [{ value: "all", label: t("vault.exp.all") }].concat(ctx.data.folders.map(function (f) { return { value: f.id, label: XN.i18n.pick(f.name) }; }));
        const done = x.done ? h("div.callout.ok", XN.icon("check"), " ", h("b", t("vault.exp.done_title")), " ", t("vault.exp.done_text", { name: x.done.name, n: x.done.n }),
            h("div.small.mono.vault-sha", "sha256:" + x.done.sha), h("div.small", t(x.done.clear ? "vault.exp.done_clear" : "vault.exp.done_enc"))) : null;
        /* readable and writable to disk as such: the danger panel holds the button */
        const danger = policy.clear && !policy.password;
        const main = ui.panel({ title: t("vault.transfer.export"), icon: "external",
            footer: danger ? null : h("div.cluster", go({ label: t("vault.exp.export"), primary: true, disabled: !count }), h("span.small.muted", t("vault.exp.count", { n: count }))) },
            h("div.stack-l", h("div.vault-radios", formats), ui.field(t("vault.exp.scope"), h("select", { onchange: function (ev) { x.scope = ev.target.value; ctx.refresh(); } },
                folders.map(function (f) { return h("option", { value: f.value, selected: x.scope === f.value }, f.label); }))),
                policy.clear ? null : h("div.callout", XN.icon("shield"), " ", t("vault.exp.safe_text")),
                policy.password ? h("div.callout.warn", XN.icon("lock"), " ", h("b", t("vault.exp.sealed_title")), " ", t("vault.exp.sealed_text")) : null, done));
        if (!danger) { return [main]; }
        return [main, ui.panel({ title: t("vault.exp.danger_zone"), icon: "alert", tone: "danger",
            footer: h("div.cluster", go({ label: t("vault.exp.export_clear"), danger: true, disabled: !count })) },
            h("div.stack", h("p", h("b", t("vault.exp.danger_title")), " ", t("vault.exp.danger_text")), h("p.small.muted", t("vault.exp.count", { n: count }))))];
    }

    XN.views.register("vault.transfer", {
        titleKey: "vault.nav.transfer", icon: "download", section: "tools", order: 35,
        render: function (ctx) {
            const st = ctx.local;
            st.tab = st.tab || "import";
            return vault.page({ title: t("vault.nav.transfer"), lead: t("vault.transfer.lead"),
                tabs: { options: [{ value: "import", label: t("vault.transfer.import"), icon: "download" }, { value: "export", label: t("vault.transfer.export"), icon: "external" }], value: st.tab, onChange: function (v) { st.tab = v; ctx.refresh(); } } },
                h("div.stack-l", st.tab === "import" ? importPane(ctx) : exportPanes(ctx)), h("div.callout.small", t("vault.transfer.note")));
        },
    });
})();
