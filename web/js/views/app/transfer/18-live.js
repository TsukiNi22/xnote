/* xnote - Import / export / migration on a real server (XN.store.isLive): the same screen as the demo one
   (17-transfer.js), with the routes of the server behind it. The file bytes and the passwords go straight to the
   request: no password is kept, the inputs are emptied as soon as they are read.
   View: app.liveTransfer(ctx, tab) with tab "export" | "import" | "migrate". */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;
    const FORMATS = {
        notebook: ["xnote", "json", "xnbak", "markdown", "html", "pdf", "obsidian"],
        vault: ["xnote", "json", "xnbak", "kdbx", "bitwarden", "bitwarden-enc", "1pux", "proton", "csv"],
        profiler: ["xnote", "json", "xnbak", "csv", "pdf", "graphml", "gexf", "markdown", "compact"],
    };
    const CONTAINERS = ["plain", "zip", "7z", "tar.gz", "tar.zst"];
    const CHOICES = ["keep", "replace", "rename"];

    function b64(text) {
        const bytes = new TextEncoder().encode(text);
        const out = window.btoa(Array.from(bytes, function (b) { return String.fromCharCode(b); }).join(""));
        bytes.fill(0);
        return out;
    }
    /* the value of a password field, which is emptied */
    function take(input) {
        const value = input.value ? b64(input.value) : "";
        input.value = "";
        return value;
    }
    function fail(err) { return (err && err.message) || XN.t("app.tx.live.failed"); }
    /* a route that answers a file or takes one: the JSON client cannot carry it */
    function send(path, type, body) {
        return fetch(XN.api.url(path), { method: "POST", headers: { "Content-Type": type }, body: body, credentials: "same-origin", cache: "no-store" }).then(function (res) {
            if (res.ok) { return res; }
            return res.json().catch(function () { return {}; }).then(function (answer) {
                throw new Error((answer.error && answer.error.message) || "HTTP " + res.status);
            });
        });
    }
    function save(blob, name) {
        const url = URL.createObjectURL(blob);
        const link = h("a", { href: url, download: name });
        document.body.appendChild(link);
        link.click();
        link.remove();
        setTimeout(function () { URL.revokeObjectURL(url); }, 1000);
    }
    function label(base) { return (base.displayName || base.name || base.alias || base.id) + " · " + base.mode; }
    function select(values, value, text, onchange) {
        return h("select", { onchange: function (ev) { onchange(ev.target.value); } },
            values.map(function (v) { return h("option", { value: v, selected: v === value }, text ? text(v) : v); }));
    }
    function baseSelect(st, key, bases, ctx) {
        return select(bases.map(function (b) { return b.id; }), st[key], function (id) { return label(XN.util.byId(bases, id)); },
            function (v) { st[key] = v; st.plan = null; st.preview = null; ctx.refresh(); });
    }
    function note(st) {
        if (st.error) { return h("div.callout.warn", { role: "alert" }, XN.icon("alert"), " ", st.error); }
        return st.done ? h("div.callout.ok", { role: "status" }, XN.icon("check"), " ", st.done) : null;
    }
    /* one request at a time; its failure is shown in the panel */
    function run(st, ctx, work) {
        if (st.busy) { return; }
        st.busy = true;
        st.error = null;
        st.done = null;
        work().catch(function (err) { st.error = fail(err); }).then(function () { st.busy = false; ctx.refresh(); });
    }

    /* ---------- Export ---------- */
    function exportPanel(ctx, st, bases) {
        const t = XN.t;
        const base = XN.util.byId(bases, st.base);
        const formats = FORMATS[base.mode] || [];
        if (formats.indexOf(st.format) < 0) { st.format = formats[0]; }
        const password = h("input", { type: "password", autocomplete: "off", spellcheck: "false" });
        const again = h("input", { type: "password", autocomplete: "off", spellcheck: "false" });
        const clear = h("input", { type: "checkbox" });
        const clearAgain = h("input", { type: "checkbox" });
        const go = XN.ui.action({ label: t("app.tx.exp.go"), icon: "archive", primary: true, onClick: function () {
            if (password.value !== again.value) { st.error = t("app.tx.live.mismatch"); ctx.refresh(); return; }
            again.value = "";
            const body = { format: st.format, container: st.container, passphrase: take(password), confirmClear: clear.checked, confirmClearAgain: clearAgain.checked };
            run(st, ctx, function () {
                return send("/b/" + encodeURIComponent(st.base) + "/export", "application/json", JSON.stringify(body)).then(function (res) {
                    const found = /filename\*=UTF-8''([^;]+)/.exec(res.headers.get("Content-Disposition") || "");
                    const name = found ? decodeURIComponent(found[1]) : "xnote-export";
                    return res.blob().then(function (blob) { save(blob, name); st.done = t("app.tx.exp.done", { name: name, n: 1 }); });
                });
            });
        } });
        return XN.ui.panel({ title: t("app.tx.exp.title"), icon: "archive", footer: [go] }, h("div.stack-l",
            XN.ui.field(t("app.tx.exp.from_base"), baseSelect(st, "base", bases, ctx)),
            XN.ui.field(t("app.tx.exp.formats"), select(formats, st.format, null, function (v) { st.format = v; })),
            XN.ui.field(t("app.tx.exp.containers"), select(CONTAINERS, st.container, null, function (v) { st.container = v; })),
            XN.ui.field(t("app.tx.imp.password"), password, { help: t("app.tx.live.password_help") }),
            XN.ui.field(t("app.tx.live.again"), again),
            base.mode === "vault" ? h("div.stack", h("label", clear, " ", t("app.tx.live.clear")), h("label", clearAgain, " ", t("app.tx.live.clear_again"))) : null,
            note(st)));
    }

    /* ---------- Import ---------- */
    function importBody(st, extra, password) {
        const head = Object.assign({ name: st.file.name, base: st.base, passphrase: password }, extra);
        return new Blob([JSON.stringify(head) + "\n", st.file]);
    }
    function importPanel(ctx, st, bases) {
        const t = XN.t;
        const file = h("input", { type: "file", onchange: function (ev) { st.file = ev.target.files && ev.target.files[0]; st.preview = null; ctx.refresh(); } });
        const password = h("input", { type: "password", autocomplete: "off", spellcheck: "false" });
        const inspect = XN.ui.action({ label: t("app.tx.imp.next"), icon: "right", primary: !st.preview, disabled: !st.file, onClick: function () {
            const body = importBody(st, {}, password.value ? b64(password.value) : "");
            run(st, ctx, function () {
                return send("/import/inspect", "application/octet-stream", body).then(function (res) { return res.json(); }).then(function (res) { st.preview = res.data; });
            });
        } });
        const apply = XN.ui.action({ label: t("app.tx.imp.run"), icon: "download", primary: true, disabled: !st.preview, onClick: function () {
            const body = importBody(st, { format: st.preview.format, conflict: st.conflict }, take(password));
            run(st, ctx, function () {
                return send("/import/run", "application/octet-stream", body).then(function (res) { return res.json(); }).then(function (res) {
                    const r = res.data;
                    st.done = t("app.tx.imp.done") + " " + t("app.tx.count", { add: r.created, replace: r.replaced, rename: 0, keep: r.skipped, skip: r.refused });
                    st.preview = null;
                });
            });
        } });
        const found = st.preview ? h("div.stack",
            XN.ui.props([
                { k: t("app.tx.imp.data_format"), v: st.preview.format },
                { k: t("app.tx.live.records"), v: Object.keys(st.preview.counts).map(function (k) { return k + " " + st.preview.counts[k]; }).join(", ") },
                { k: t("app.tx.item.attachments"), v: String(st.preview.attachments) },
                { k: t("app.tx.imp.exists"), v: String(st.preview.conflicts) },
                { k: t("app.tx.live.warnings"), v: st.preview.warnings.join(", ") || "-" },
            ]),
            st.preview.conflicts ? XN.ui.field(t("app.tx.imp.conflicts"), select(CHOICES, st.conflict, function (c) { return t("app.tx.choice." + c); }, function (v) { st.conflict = v; })) : null) : null;
        /* the password field is redrawn empty: it is read again at the second step */
        return XN.ui.panel({ title: t("app.tx.imp.title"), icon: "download", footer: [inspect, apply] }, h("div.stack-l",
            XN.ui.field(t("app.tx.exp.which_base"), baseSelect(st, "base", bases, ctx)),
            XN.ui.field(t("app.tx.imp.pick"), file, { help: st.file ? st.file.name : t("app.tx.imp.pick_help") }),
            XN.ui.field(t("app.tx.imp.password"), password, { help: t("app.tx.imp.password_optional") }),
            found, note(st)));
    }

    /* ---------- Migration ---------- */
    function migratePanel(ctx, st, bases) {
        const t = XN.t;
        if (!XN.util.byId(bases, st.to) || st.to === st.base) { st.to = (bases.filter(function (b) { return b.id !== st.base; })[0] || bases[0]).id; }
        const password = h("input", { type: "password", autocomplete: "off", spellcheck: "false" });
        const confirm = h("input", { type: "checkbox" });
        const confirmAgain = h("input", { type: "checkbox" });
        const plan = st.plan;
        const check = XN.ui.action({ label: t("app.tx.live.check"), icon: "right", primary: !plan, disabled: st.to === st.base, onClick: function () {
            run(st, ctx, function () {
                return XN.api.post("/migration/plan", { from: st.base, to: st.to }).then(function (res) { st.plan = res.data; });
            });
        } });
        const go = XN.ui.action({ label: t("app.mig.title"), icon: "refresh", primary: true, disabled: !plan || plan.change !== "possible" || plan.blocked, onClick: function () {
            const body = { from: st.base, to: st.to, passphrase: take(password), confirm: confirm.checked, confirmAgain: confirmAgain.checked };
            run(st, ctx, function () {
                return send("/migration/run", "application/json", JSON.stringify(body)).then(function () {
                    st.done = t("app.mig.done.text", { from: label(XN.util.byId(bases, st.base)), to: label(XN.util.byId(bases, st.to)) });
                    st.plan = null;
                });
            });
        } });
        let found = null;
        if (plan && plan.change !== "possible") {
            found = h("div.callout.warn", { role: "alert" }, XN.icon("alert"), " ", t(plan.change === "same" ? "app.tx.live.same" : "app.mig.no." + plan.reason));
        } else if (plan) {
            found = h("div.stack",
                h("ul", plan.warnings.map(function (w) { return h("li", t("app.mig.w." + w)); })),
                h("p", Object.keys(plan.counts).map(function (k) { return k + " " + plan.counts[k]; }).join(", ")),
                plan.blocked ? h("div.callout.warn", { role: "alert" }, t("app.tx.live.blocked")) : null,
                plan.decrypt ? XN.ui.field(t("app.tx.imp.password"), password, { help: t("app.tx.live.password_help") }) : null,
                plan.confirmations > 0 ? h("label", confirm, " ", t("app.tx.live.confirm")) : null,
                plan.confirmations > 1 ? h("label", confirmAgain, " ", t("app.tx.live.confirm_again")) : null);
        }
        return XN.ui.panel({ title: t("app.mig.title"), icon: "refresh", footer: [check, go] }, h("div.stack-l",
            XN.ui.field(t("app.tx.exp.from_base"), baseSelect(st, "base", bases, ctx)),
            XN.ui.field(t("app.tx.live.into"), baseSelect(st, "to", bases, ctx)),
            found, note(st)));
    }

    /* ---------- View ---------- */
    const PANELS = { export: exportPanel, import: importPanel, migrate: migratePanel };

    app.liveTransfer = function (ctx) {
        const t = XN.t;
        const tab = PANELS[ctx.params[0]] ? ctx.params[0] : "export";
        const st = ctx.local.live || (ctx.local.live = { bases: null, container: "zip", conflict: "keep" });
        if (!st.bases && !st.busy) {
            run(st, ctx, function () {
                return XN.api.get("/bases").then(function (res) { st.bases = (res.data || []).filter(function (b) { return !b.locked && FORMATS[b.mode]; }); });
            });
        }
        const bases = st.bases || [];
        if (bases.length && !XN.util.byId(bases, st.base)) { st.base = bases[0].id; }
        return XN.ui.page({ eyebrow: t("app.tx.eyebrow"), title: t("app.nav.transfer"), lead: t("app.tx.lead"),
            tabs: { options: [{ value: "export", label: t("app.tx.tab.export"), icon: "archive" }, { value: "import", label: t("app.tx.tab.import"), icon: "download" },
                { value: "migrate", label: t("app.mig.title"), icon: "refresh" }], value: tab,
                onChange: function (v) { st.error = null; st.done = null; XN.router.go(XN.router.href("app.transfer", v)); } } },
            bases.length ? PANELS[tab](ctx, st, bases) : note(st) || h("p.muted", t("app.tx.live.none")));
    };
})();
