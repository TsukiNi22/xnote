/* xnote POC - Vault > Home: the dashboard of the mode (KPI tiles that open the filtered list, quick actions, recent entries, alerts with
   their target, activity, by type, protection). Route: #/vault/home. View id: vault.home */
(function () {
    "use strict";

    const XN = window.XN;
    const vault = XN.vault;
    const ui = XN.ui;
    const t = XN.t;

    function entryItem(e, audit) {
        const flag = vault.flagsOf(e, audit)[0];
        return { title: e.title, sub: vault.typeLabel(e.type) + " · " + t("vault.updated", { date: vault.fmtDate(e.updated) }), icon: vault.typeIcon(e.type), href: vault.href(e.id), badge: flag ? vault.flagBadge(flag) : null };
    }
    /* what needs attention, worst first: [{title, sub, icon, badge, href}] */
    function alertItems(audit, lk) {
        const out = [];
        function add(e, tone, label, sub) { out.push({ title: e.title, sub: sub, icon: vault.typeIcon(e.type), badge: ui.tag(label, tone), href: vault.href(e.id) }); }
        audit.expired.forEach(function (it) { add(vault.entry(it.id), "danger", t("vault.flag.expired", { n: Math.abs(it.days) }), t("vault.audit.expired_row", { n: Math.abs(it.days) })); });
        lk.entriesFor("leaked").concat(lk.entriesFor("common")).forEach(function (e) { add(e, "danger", t("vault.flag.leaked"), t("vault.v2.alert_leaked")); });
        audit.reused.forEach(function (it) { const e = vault.entry(it.id); add(e, "warn", t("vault.audit.reused"), t("vault.audit.reused_row", { names: vault.reusedWith(e).map(function (id) { return vault.entry(id).title; }).join(", ") })); });
        audit.weak.forEach(function (it) { const e = vault.entry(it.id); add(e, "warn", t("vault.audit.weak"), t("vault.audit.weak_row", { bits: vault.num(it.bits) })); });
        audit.rotation.forEach(function (it) { const e = vault.entry(it.id); add(e, "warn", t("vault.audit.rotation"), t("vault.audit.rotation_row", { n: Math.abs(it.days), every: e.rotateEvery })); });
        audit.soon.forEach(function (it) { add(vault.entry(it.id), "accent", t("vault.flag.soon", { n: it.days }), t("vault.audit.soon_row", { n: it.days })); });
        const seen = {};
        return out.filter(function (x) { const k = x.title + x.badge.textContent; if (seen[k]) { return false; } seen[k] = true; return true; }).slice(0, 7);
    }

    XN.views.register("vault.home", {
        titleKey: "vault.nav.home", icon: "home", section: "main", order: 0,
        render: function (ctx) {
            const d = ctx.data;
            const audit = vault.audit();
            const lk = vault.leaks;
            lk.ensure();
            const flags = XN.state.flags();
            const counts = XN.util.groupBy(d.entries, function (e) { return e.type; });
            const types = Object.keys(d.typeIcon).filter(function (k) { return counts[k]; });
            const recent = d.entries.slice().sort(function (a, b) { return a.updated < b.updated ? 1 : -1; }).slice(0, 7);
            const twoFa = d.entries.filter(function (e) { return e.type === "account" || e.type === "totp"; });
            const covered = twoFa.filter(function (e) { return e.totp; }).length;
            const pct = twoFa.length ? Math.round(covered / twoFa.length * 100) : 0;
            const risky = XN.util.groupBy(audit.weak.concat(audit.reused), function (x) { return x.id; });
            const breached = lk.summary.leaked + lk.summary.common;
            const tone = audit.score >= 80 ? "ok" : (audit.score >= 55 ? "warn" : "danger");
            const alerts = alertItems(audit, lk);
            const idle = vault.idleLeft();

            const kpis = [
                { label: t("vault.v2.kpi_entries"), value: d.entries.length, sub: t("vault.v2.kpi_entries_sub", { n: types.length }), icon: "key", href: XN.router.href("vault.entries") },
                { label: t("vault.v2.kpi_health"), value: audit.score, sub: t("vault.v2.kpi_health_sub", { n: audit.atRisk, m: audit.checked }), tone: tone, icon: "shield", href: XN.router.href("vault.audit") },
                { label: t("vault.v2.kpi_weak"), value: Object.keys(risky).length, sub: t("vault.v2.kpi_weak_sub", { w: audit.weak.length, r: audit.reused.length }), tone: Object.keys(risky).length ? "warn" : "ok", icon: "alert", href: XN.router.href("vault.audit") },
                { label: t("vault.v2.kpi_breached"), value: breached, sub: t("vault.v2.kpi_breached_sub", { n: lk.summary.checked }), tone: breached ? "danger" : "ok", icon: "fingerprint", href: XN.router.href("vault.leaks") },
                { label: t("vault.v2.kpi_2fa"), value: pct + " %", sub: t("vault.v2.kpi_2fa_sub", { n: covered, m: twoFa.length }), tone: pct >= 60 ? "ok" : "warn", icon: "clock", href: XN.router.href("vault.totp") },
            ];
            const quick = [
                { label: t("vault.nav.generator"), icon: "wand", href: XN.router.href("vault.generator") },
                { label: t("vault.lk.run"), icon: "refresh", onClick: function () { const s = lk.run("manual"); ui.toast(t("vault.lk.ran", { n: s.checked, bad: s.bad })); ctx.refresh(); } },
                { label: t("vault.nav.transfer"), icon: "download", href: XN.router.href("vault.transfer") },
                { label: t("vault.nav.security"), icon: "settings", href: XN.router.href("vault.security") },
            ];
            const activity = [
                { title: lk.lastRun ? t("vault.lk.last_run", { when: lk.when(lk.lastRun.at), reason: t("vault.lk.reason." + lk.lastRun.reason) }) : t("vault.lk.never"), icon: "shield", href: XN.router.href("vault.leaks") },
                { title: t("vault.v2.act_copies", { n: vault.stats.copies }), sub: t("vault.home.tick_clip", { n: vault.settings.clipSeconds }), icon: "copy", href: XN.router.href("vault.security") },
                { title: t("vault.v2.act_zeroed", { n: vault.stats.zeroed }), sub: t("vault.v2.act_zeroed_sub", { n: vault.stats.alive }), icon: "lock", href: XN.router.href("vault.security") },
                { title: idle === null ? t("vault.home.tick_lock_never") : t("vault.v2.act_lock", { n: Math.round(vault.settings.lockSeconds / 60 * 10) / 10 }), icon: "clock", href: XN.router.href("vault.security") },
            ];
            const byType = ui.panel({ title: t("vault.home.by_type"), icon: "list", flush: true },
                ui.list(types.map(function (k) { return { title: vault.typeLabel(k), icon: d.typeIcon[k], meta: String(counts[k].length), href: XN.router.href("vault.entries", k) }; }), { dense: true }));
            const protection = ui.panel({ title: t("vault.home.protection"), icon: "lock", actions: [{ label: t("vault.nav.security"), icon: "settings", ghost: true, sm: true, href: XN.router.href("vault.security") }] },
                ui.props([{ k: t("poc.level"), v: t("level." + XN.state.get("level")) }, { k: t("level.encrypted"), v: flags.encrypted ? t("vault.v2.yes") : t("status.clear"), tone: flags.encrypted ? "ok" : "warn" },
                    { k: t("level.sensitive"), v: flags.sensitive ? t("vault.v2.yes") : t("vault.sec.not_sensitive") }]));

            return vault.page({ title: d.base.name, lead: t("vault.home.lead"), primary: { label: t("vault.entries.add"), icon: "plus", href: XN.router.href("vault.form", "new") } },
                ui.dash({
                    kpis: kpis, quick: quick,
                    recent: { title: t("vault.home.recent"), items: recent.map(function (e) { return entryItem(e, audit); }), actions: [{ label: t("vault.v2.all_entries"), ghost: true, sm: true, href: XN.router.href("vault.entries") }] },
                    alerts: { title: t("vault.v2.alerts"), items: alerts, empty: ui.state({ kind: "empty", icon: "check", title: t("vault.v2.alerts_none"), text: t("vault.v2.alerts_none_text") }), actions: [{ label: t("vault.nav.audit"), ghost: true, sm: true, href: XN.router.href("vault.audit") }] },
                    activity: { title: t("vault.v2.activity"), items: activity },
                    extra: [byType, protection],
                }));
        },
    });
})();
