/* xnote POC - Vault > Import / export: KeePass .kdbx, Bitwarden JSON, CSV. A wizard (format, file, preview with the duplicates and the
   CSV column mapping, confirm) and an export with a danger warning and a double confirmation for the clear-text formats.
   Nothing is parsed or written: the preview is simulated. Route: #/vault/transfer. View id: vault.transfer */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const vault = XN.vault;
    const L = vault.logic;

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

    /* ---------- Import ---------- */
    function importPane(ctx) {
        const st = ctx.local;
        st.imp = st.imp || { step: 1, format: "csv", file: null, pass: false, mapping: L.csvGuess(CSV_HEADERS), dup: "skip", done: null };
        const w = st.imp;
        const steps = ["format", "file", "preview", "confirm"];
        const stepper = h("ol.vault-steps", steps.map(function (s, i) { return h("li" + (w.step === i + 1 ? ".on" : (w.step > i + 1 ? ".done" : "")), h("span.n", String(i + 1)), h("span", XN.t("vault.imp.step_" + s))); }));
        function go(n) { w.step = n; ctx.refresh(); }
        function reset() { st.imp = null; ctx.refresh(); }
        let body;

        if (w.done) {
            body = h("div.stack-l", h("div.callout.ok", XN.icon("check"), " ", h("b", XN.t("vault.imp.done_title")), " ", XN.t("vault.imp.done_text", { n: w.done.n, skipped: w.done.skipped })),
                h("p.small.muted", XN.t("vault.imp.sim_note")), h("button.btn", { type: "button", onclick: reset }, XN.icon("refresh"), XN.t("vault.imp.again")));
        } else if (w.step === 1) {
            body = h("div.stack-l", h("div.grid", { style: { "--min": "200px" } }, IMPORT_FORMATS.map(function (f) {
                return h("button.tile.vault-format" + (w.format === f.id ? ".on" : ""), { type: "button", "aria-pressed": w.format === f.id ? "true" : "false", onclick: function () { w.format = f.id; w.mapping = L.csvGuess(CSV_HEADERS); ctx.refresh(); } },
                    h("div.cluster", XN.icon(f.icon), h("b", XN.t("vault.fmt." + f.id))), h("span.small.muted", XN.t("vault.fmt." + f.id + "_desc")), h("code", f.ext));
            })), h("div.cluster", h("button.btn.primary", { type: "button", onclick: function () { go(2); } }, XN.t("vault.imp.next"), XN.icon("right"))));
        } else if (w.step === 2) {
            const fmt = IMPORT_FORMATS.filter(function (f) { return f.id === w.format; })[0];
            const input = h("input", { type: "file", accept: fmt.ext, "aria-label": XN.t("vault.imp.pick"), onchange: function (ev) {
                const f = ev.target.files && ev.target.files[0];
                if (f) { w.file = { name: f.name, size: f.size, sample: false }; ctx.refresh(); }
            } });
            body = h("div.stack-l", h("p", XN.t("vault.imp.pick_text", { ext: fmt.ext })), h("div.vault-drop", XN.icon("download"), input,
                h("button.btn", { type: "button", onclick: function () { w.file = { name: "export-demo" + fmt.ext, size: w.format === "kdbx" ? 18432 : 6144, sample: true }; ctx.refresh(); } }, XN.icon("wand"), XN.t("vault.imp.use_sample"))),
                w.file ? h("div.callout", XN.icon("check"), " ", XN.t("vault.imp.picked", { name: w.file.name, size: XN.util.fmtSize(w.file.size) }), " ", w.file.sample ? "" : XN.t("vault.imp.not_read")) : null,
                w.format === "kdbx" ? XN.ui.field(XN.t("vault.imp.kdbx_pass"), h("input", { type: "password", autocomplete: "off", placeholder: XN.t("vault.imp.kdbx_pass"), oninput: function (ev) { w.pass = !!ev.target.value; } })) : null,
                h("div.cluster", h("button.btn", { type: "button", onclick: function () { go(1); } }, XN.icon("left"), XN.t("vault.imp.back")),
                    h("button.btn.primary", { type: "button", disabled: !w.file, onclick: function () { go(3); } }, XN.t("vault.imp.next"), XN.icon("right"))));
        } else if (w.step === 3) {
            const items = sampleItems(w.format);
            const dups = L.findDuplicates(items.map(function (i) { return { title: i.title, login: i.login, url: i.url }; }), ctx.data.entries.map(function (e) { return { id: e.id, title: e.title, user: e.user, url: e.url }; }));
            const dupCount = dups.filter(function (d) { return d.dupOf; }).length;
            w.counts = { total: items.length, dup: dupCount };
            const parts = [];
            parts.push(h("div.callout", XN.icon("info"), " ", XN.t("vault.imp.preview_note", { n: items.length, dup: dupCount })));
            if (w.format === "csv") {
                const rows = SAMPLE.slice(0, 3);
                parts.push(h("section.vault-map", h("h3", XN.t("vault.imp.mapping")), h("p.small.muted", XN.t("vault.imp.mapping_help")),
                    h("div.table-wrap", h("table.tbl", h("thead", h("tr", CSV_HEADERS.map(function (head, i) {
                        return h("th", h("div.small", head), h("select", { "aria-label": XN.t("vault.imp.map_for", { col: head }), onchange: function (ev) { w.mapping[i] = ev.target.value; ctx.refresh(); } },
                            L.CSV_TARGETS.map(function (t) { return h("option", { value: t, selected: w.mapping[i] === t }, XN.t("vault.map." + t)); })));
                    }))), h("tbody", rows.map(function (r) {
                        const cells = [r[0], r[1], r[2], "••••••••", "", r[4], "?"];
                        return h("tr", cells.map(function (c, i) { return h("td" + (w.mapping[i] === "ignore" ? ".dim" : ""), c); }));
                    }))))));
                if (w.mapping.indexOf("title") < 0 || w.mapping.indexOf("password") < 0) { parts.push(h("div.callout.warn", XN.t("vault.imp.mapping_missing"))); }
            }
            parts.push(h("div.table-wrap", h("table.tbl", h("thead", h("tr", ["#", "title", "site", "login", "folder", "strength", "status"].map(function (k) { return h("th", XN.t("vault.imp.col_" + k)); }))),
                h("tbody", items.map(function (it, i) {
                    const d = dups[i];
                    return h("tr" + (d.dupOf ? ".vault-dup" : ""), h("td.num", String(it.row)), h("td", h("b", it.title)), h("td.mono", L.hostOf(it.url) || "-"), h("td.mono", it.login), h("td", it.folder),
                        h("td", XN.ui.badge(XN.t("vault.strength." + ["very_weak", "weak", "fair", "strong", "excellent"][it.score]), it.score <= 1 ? "warn" : (it.score >= 3 ? "ok" : ""))),
                        h("td", d.dupOf ? XN.ui.badge(XN.t("vault.imp.dup_" + d.reason, { title: vault.entry(d.dupOf).title }), "warn") : XN.ui.badge(XN.t("vault.imp.new"), "ok")));
                })))));
            if (dupCount) {
                parts.push(h("div.vault-dup-choice", h("b", XN.t("vault.imp.dup_found", { n: dupCount })),
                    XN.ui.seg(["skip", "overwrite", "keep"].map(function (k) { return { value: k, label: XN.t("vault.imp.dup_" + k) }; }), w.dup, function (v) { w.dup = v; ctx.refresh(); }, XN.t("vault.imp.dup_policy"))));
            }
            parts.push(h("div.cluster", h("button.btn", { type: "button", onclick: function () { go(2); } }, XN.icon("left"), XN.t("vault.imp.back")),
                h("button.btn.primary", { type: "button", onclick: function () { go(4); } }, XN.t("vault.imp.next"), XN.icon("right"))));
            body = h("div.stack-l", parts);
        } else {
            const c = w.counts || { total: 0, dup: 0 };
            const imported = w.dup === "skip" ? c.total - c.dup : c.total;
            body = h("div.stack-l", h("dl.kv.vault-kv", h("dt", XN.t("vault.imp.col_format")), h("dd", XN.t("vault.fmt." + w.format)), h("dt", XN.t("vault.imp.col_file")), h("dd", w.file ? w.file.name : "-"),
                    h("dt", XN.t("vault.imp.will_import")), h("dd", String(imported)), h("dt", XN.t("vault.imp.dup_policy")), h("dd", XN.t("vault.imp.dup_" + w.dup))),
                h("div.callout", XN.icon("shield"), " ", XN.t("vault.imp.encrypted_note")),
                h("div.cluster", h("button.btn", { type: "button", onclick: function () { go(3); } }, XN.icon("left"), XN.t("vault.imp.back")),
                    h("button.btn.primary", { type: "button", onclick: function () { w.done = { n: imported, skipped: c.total - imported }; ctx.refresh(); } }, XN.icon("download"), XN.t("vault.imp.run"))));
        }
        return h("div.stack-l", w.done ? null : stepper, body);
    }

    /* ---------- Export ---------- */
    function exportPane(ctx) {
        const st = ctx.local;
        st.exp = st.exp || { format: "kdbx", scope: "all", done: null };
        const x = st.exp;
        const flags = XN.state.flags();
        const policy = L.exportPolicy(x.format, flags);
        const count = x.scope === "all" ? ctx.data.entries.length : ctx.data.entries.filter(function (e) { return e.folder === x.scope; }).length;
        const fmt = L.EXPORT_FORMATS.filter(function (f) { return f.id === x.format; })[0];
        function finish() {
            const rnd = XN.util.rng("export" + x.format + count);
            let sha = "";
            for (let i = 0; i < 64; i += 1) { sha += Math.floor(rnd() * 16).toString(16); }
            x.done = { name: "personal-vault-2026-12-02." + fmt.ext, n: count, sha: sha, clear: policy.clear };
            ctx.refresh();
        }
        function confirmTwice() {
            XN.ui.modal({ title: XN.t("vault.exp.confirm1_title"), width: 520, body: h("div.stack-l", h("div.callout.warn", XN.icon("alert"), " ", XN.t("vault.exp.confirm1_text", { n: count, format: XN.t("vault.fmt." + x.format) }))),
                actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("vault.exp.continue"), primary: true, close: true, onClick: function () { setTimeout(second, 0); } }] });
        }
        function second() {
            const word = XN.t("vault.exp.type_word");
            const input = h("input", { type: "text", autocomplete: "off", "aria-label": XN.t("vault.exp.type_label", { word: word }), placeholder: word });
            const err = h("p.small.warn-text", { hidden: true }, XN.t("vault.exp.type_error", { word: word }));
            const api = XN.ui.modal({ title: XN.t("vault.exp.confirm2_title"), width: 520, body: h("div.stack-l", h("p", XN.t("vault.exp.confirm2_text", { word: word })), input, err),
                actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("vault.exp.export_clear"), primary: true, close: false, onClick: function (m) {
                    if (input.value.trim().toUpperCase() !== word.toUpperCase()) { err.hidden = false; input.focus(); return; }
                    m.close();
                    finish();
                } }] });
            return api;
        }
        const formats = L.EXPORT_FORMATS.map(function (f) {
            const p = L.exportPolicy(f.id, flags);
            return h("label.vault-radio" + (x.format === f.id ? ".on" : "") + (p.allowed ? "" : ".off"),
                h("input", { type: "radio", name: "vexp", checked: x.format === f.id, onchange: function () { x.format = f.id; ctx.refresh(); } }),
                h("span", h("b", XN.t("vault.fmt." + f.id)), " ", XN.ui.badge(f.clear ? XN.t("vault.exp.clear") : XN.t("vault.exp.encrypted"), f.clear ? "warn" : "ok"),
                    h("span.small.muted", XN.t("vault.fmt." + f.id + "_desc"))));
        });
        const folders = [{ value: "all", label: XN.t("vault.exp.all") }].concat(ctx.data.folders.map(function (f) { return { value: f.id, label: XN.i18n.pick(f.name) }; }));
        const warn = policy.clear
            ? (policy.allowed
                ? h("div.callout.warn.vault-danger", XN.icon("alert"), " ", h("b", XN.t("vault.exp.danger_title")), " ", XN.t("vault.exp.danger_text"))
                : h("div.callout.warn.vault-danger", XN.icon("lock"), " ", h("b", XN.t("vault.exp.refused_title")), " ", XN.t("vault.exp.refused_text")))
            : h("div.callout", XN.icon("shield"), " ", XN.t("vault.exp.safe_text"));
        const done = x.done ? h("div.callout.ok", XN.icon("check"), " ", h("b", XN.t("vault.exp.done_title")), " ",
            XN.t("vault.exp.done_text", { name: x.done.name, n: x.done.n }), h("div.small.mono", { style: { marginTop: "6px" } }, "sha256:" + x.done.sha),
            h("div.small", XN.t(x.done.clear ? "vault.exp.done_clear" : "vault.exp.done_enc"))) : null;
        return h("div.stack-l", h("div.vault-radios", formats), XN.ui.field(XN.t("vault.exp.scope"), h("select", { onchange: function (ev) { x.scope = ev.target.value; ctx.refresh(); } },
                folders.map(function (f) { return h("option", { value: f.value, selected: x.scope === f.value }, f.label); }))),
            h("p.muted.small", XN.t("vault.exp.count", { n: count })), warn,
            h("div.cluster", h("button.btn" + (policy.clear ? ".vault-danger-btn" : ".primary"), { type: "button", disabled: !policy.allowed, onclick: function () { if (policy.confirmations === 2) { confirmTwice(); } else { finish(); } } },
                XN.icon("download"), XN.t(policy.clear ? "vault.exp.export_clear" : "vault.exp.export"))), done);
    }

    XN.views.register("vault.transfer", {
        titleKey: "vault.nav.transfer", icon: "download", section: "tools", order: 35,
        render: function (ctx) {
            const st = ctx.local;
            st.tab = st.tab || "import";
            return h("div", vault.header(XN.t("vault.nav.transfer"), XN.t("vault.transfer.lead")),
                XN.ui.tabs([{ value: "import", label: XN.t("vault.transfer.import"), icon: "download" }, { value: "export", label: XN.t("vault.transfer.export"), icon: "external" }], st.tab, function (v) { st.tab = v; ctx.refresh(); }),
                XN.ui.card(null, st.tab === "import" ? importPane(ctx) : exportPane(ctx)), h("div.callout", XN.t("vault.transfer.note")));
        },
    });
})();
