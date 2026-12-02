/* xnote POC - Vault > Audit: the score and the issues grouped by severity (critical, to fix, to watch), each one with its fix action.
   Sources: weak / reused / old passwords, expired and expiring keys, rotation reminders, and the leaked / common / near-match results of the password audit.
   Route: #/vault/audit. View id: vault.audit */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const vault = XN.vault;
    const ui = XN.ui;
    const t = XN.t;

    const SEVERITIES = ["critical", "warning", "info"];

    XN.views.register("vault.audit", {
        titleKey: "vault.nav.audit", icon: "shield", section: "secrets", order: 25, wide: true,
        count: function () { const a = vault.audit(); return a.weak.length + a.reused.length + a.expired.length; },
        render: function (ctx) {
            const st = ctx.local;
            st.snoozed = st.snoozed || {};
            st.sev = st.sev || "all";
            const a = vault.audit();
            const lk = vault.leaks;
            lk.ensure();

            /* ---- the fix actions of a row ---- */
            function open(e) { return { label: t("ui.open"), icon: "external", ghost: true, sm: true, href: vault.href(e.id) }; }
            function change(e) { return { label: t("vault.audit.change"), icon: "edit", sm: true, href: XN.router.href("vault.form", e.id) }; }
            function rotate(e) { return { label: t("vault.key.rotate_now"), icon: "refresh", sm: true, onClick: function () { vault.rotateKey(e); ctx.refresh(); } }; }
            function snooze(kind, e) {
                return { label: t("vault.audit.snooze"), icon: "clock", ghost: true, sm: true, onClick: function () { st.snoozed[kind + ":" + e.id] = true; ui.toast(t("vault.audit.snoozed", { title: e.title })); ctx.refresh(); } };
            }

            /* ---- every issue: {kind, sev, id, label, tone, detail, fix: [button specs]} ---- */
            const issues = [];
            function add(kind, sev, tone, label, it, detail, fix) {
                if (st.snoozed[kind + ":" + it.id]) { return; }
                issues.push({ kind: kind, sev: sev, tone: tone, label: label, e: vault.entry(it.id), detail: detail, fix: fix });
            }
            a.expired.forEach(function (it) { const e = vault.entry(it.id); add("expired", "critical", "danger", t("vault.audit.expired"), it, t("vault.audit.expired_row", { n: Math.abs(it.days) }), [e.type === "apikey" ? rotate(e) : change(e), open(e)]); });
            lk.entriesFor("leaked").concat(lk.entriesFor("common")).forEach(function (e) {
                const r = lk.result(e.id);
                add("leaked", "critical", "danger", t("vault.flag.leaked", { n: "" }), e, r && r.leaked ? t("vault.lk.leaked_n", { n: lk.fmtInt(r.leakCount) }) : t("vault.v2.alert_common"), [change(e), open(e)]);
            });
            a.reused.forEach(function (it) { const e = vault.entry(it.id); add("reused", "warning", "warn", t("vault.audit.reused"), it, t("vault.audit.reused_row", { names: vault.reusedWith(e).map(function (id) { return vault.entry(id).title; }).join(", ") }), [change(e), open(e)]); });
            a.weak.forEach(function (it) { const e = vault.entry(it.id); add("weak", "warning", "warn", t("vault.audit.weak"), it, t("vault.audit.weak_row", { bits: vault.num(it.bits) }) + " · " + e._pw.issues.map(function (i) { return t("vault.issue." + i); }).join(", "), [change(e), open(e)]); });
            lk.entriesFor("near").forEach(function (e) { add("near", "warning", "warn", t("vault.flag.near", { n: "" }), e, t("vault.v2.alert_near"), [change(e), open(e)]); });
            a.rotation.forEach(function (it) { const e = vault.entry(it.id); add("rotation", "warning", "warn", t("vault.audit.rotation"), it, t("vault.audit.rotation_row", { n: Math.abs(it.days), every: e.rotateEvery }), [rotate(e), open(e)]); });
            a.soon.forEach(function (it) { const e = vault.entry(it.id); add("soon", "info", "accent", t("vault.audit.soon"), it, t("vault.audit.soon_row", { n: it.days }), [open(e), snooze("soon", e)]); });
            a.old.forEach(function (it) { const e = vault.entry(it.id); add("old", "info", "", t("vault.audit.old"), it, t("vault.audit.old_row", { n: it.days }), [change(e), open(e), snooze("old", e)]); });

            const by = {};
            SEVERITIES.forEach(function (s) { by[s] = issues.filter(function (x) { return x.sev === s; }); });
            const scoreTone = a.score >= 80 ? "ok" : (a.score >= 55 ? "warn" : "danger");

            const kpis = h("div.dash-kpis",
                ui.kpi({ label: t("vault.audit.score"), value: a.score, sub: t("vault.v2.kpi_health_sub", { n: a.atRisk, m: a.checked }), tone: scoreTone, icon: "shield" }),
                SEVERITIES.map(function (s) {
                    return ui.kpi({ label: t("vault.audit.sev." + s), value: by[s].length, sub: t("vault.audit.sev." + s + "_sub"), tone: by[s].length ? (s === "critical" ? "danger" : (s === "warning" ? "warn" : null)) : "ok",
                        icon: { critical: "alert", warning: "flag", info: "info" }[s], onClick: function () { st.sev = s; ctx.refresh(); } });
                }));

            const seg = ui.seg([{ value: "all", label: t("ui.all") + " " + issues.length }].concat(SEVERITIES.map(function (s) { return { value: s, label: t("vault.audit.sev." + s) + " " + by[s].length }; })), st.sev,
                function (v) { st.sev = v; ctx.refresh(); }, t("vault.audit.severity"));
            const toolbar = ui.toolbar({ seg: seg, count: t("vault.audit.count", { n: issues.length }) });

            function group(s) {
                const rows = by[s];
                const cols = [
                    { key: "entry", label: t("vault.audit.col.entry"), render: function (r) { return h("a.vault-entry-link", { href: vault.href(r.e.id) }, XN.icon(vault.typeIcon(r.e.type)), h("span", r.e.title)); } },
                    { key: "issue", label: t("vault.audit.col.issue"), render: function (r) { return ui.tag(r.label, r.tone); } },
                    { key: "detail", label: t("vault.audit.col.detail"), render: function (r) { return h("span.small", r.detail); } },
                    { key: "fix", label: t("vault.audit.col.fix"), align: "end", render: function (r) { return h("span.vault-actions", r.fix.map(function (f) { return ui.action(f); })); } },
                ];
                return ui.panel({ title: t("vault.audit.sev." + s) + " · " + rows.length, icon: { critical: "alert", warning: "flag", info: "info" }[s], flush: true, tone: s === "critical" && rows.length ? "danger" : null, id: "audit-" + s },
                    ui.table({ cols: cols, rows: rows, caption: t("vault.audit.sev." + s), rowId: function (r, i) { return r.kind + ":" + r.e.id + ":" + i; },
                        empty: ui.state({ kind: "empty", icon: "check", title: t("vault.audit.none"), text: t("vault.audit.sev." + s + "_none") }) }));
            }

            const shown = SEVERITIES.filter(function (s) { return st.sev === "all" ? by[s].length || s === "critical" : st.sev === s; });
            return vault.page({ title: t("vault.nav.audit"), lead: t("vault.audit.lead"), wide: true,
                primary: { label: t("vault.lk.run"), icon: "refresh", onClick: function () { const s = lk.run("manual"); ui.toast(t("vault.lk.ran", { n: s.checked, bad: s.bad })); ctx.refresh(); } },
                secondary: [{ label: t("vault.lk.link"), icon: "fingerprint", ghost: true, href: XN.router.href("vault.leaks"), title: t("vault.lk.link_help") }] },
                h("div.stack-l", kpis, toolbar, issues.length ? shown.map(group) : ui.state({ kind: "empty", icon: "check", title: t("vault.audit.all_clear"), text: t("vault.audit.all_clear_text") })));
        },
    });
})();
