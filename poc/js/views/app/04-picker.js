/* xnote POC - application screens: base picker. Lists the bases of ONE install: Open bases by name; encrypted ones
   LOCKED under their alias ("Otter", "Otter (2)") or custom display name, with a clear-text mark. Opening a locked
   base asks the passphrase. Also the switch-base menu of the shell (XN.shell.baseMenu) and the palette actions of the
   application. View: app.picker. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;
    const session = app.session;

    function lockedTile(base, label) {
        const destroyed = session.destroyed[base.id];
        const used = session.failures[base.id] !== undefined ? session.failures[base.id] : base.failures || 0;
        const max = app.settingsOf(base).prot.maxFailures;
        return h("div.tile.app-base" + (destroyed ? ".destroyed" : ""), { style: { cursor: "default" } },
            h("div.app-base-head", XN.icon(destroyed ? "alert" : "lock"), h("span.title.app-base-name", label, " ", app.clearMark(base))),
            h("div.cluster", XN.ui.levelBadge(base.level), base.alias && base.display ? XN.ui.badge(XN.t("app.picker.alias", { alias: base.alias })) : null),
            h("p.muted.small.app-hidden", { style: { margin: 0 } }, destroyed ? XN.t("app.picker.destroyed") : XN.t("app.picker.hidden")),
            used > 0 && !destroyed ? h("p.small.app-fails", XN.icon("alert"), XN.t("app.picker.fails", { used: used, max: max })) : null,
            h("div.cluster",
                destroyed
                    ? h("button.btn.sm", { type: "button", onclick: function () { app.restoreDemo(); XN.router.go(XN.router.href("app.picker")); } }, XN.icon("refresh"), XN.t("app.picker.restore"))
                    : h("button.btn.primary.sm", { type: "button", onclick: function () { app.requestOpen(base); } }, XN.icon("unlock"), XN.t("app.pass.unlock")),
                h("button.btn.sm", { type: "button", onclick: function () { XN.router.go(XN.router.href("app.settings", "general", "-", base.id)); } }, XN.icon("settings"), XN.t("app.nav.settings"))));
    }
    function openTile(base) {
        return h("div.tile.app-base", { style: { cursor: "default" } },
            h("div.app-base-head", XN.icon(app.modeIcon(base.mode)), h("span.title.app-base-name", base.name)),
            h("div.cluster", XN.ui.levelBadge(base.level), XN.ui.badge(app.modeName(base.mode))),
            h("p.muted.small", { style: { margin: 0 } }, base.size + " · " + XN.t("app.picker.opened", { date: XN.i18n.date(base.opened, "short") })),
            h("div.cluster",
                h("button.btn.primary.sm", { type: "button", onclick: function () { app.requestOpen(base); } }, XN.icon("unlock"), XN.t("ui.open")),
                h("button.btn.sm", { type: "button", onclick: function () { XN.router.go(XN.router.href("app.settings", "general", "-", base.id)); } }, XN.icon("settings"), XN.t("app.nav.settings"))));
    }

    XN.views.register("app.picker", {
        titleKey: "app.nav.bases", icon: "database", section: "app", order: 20, nav: true, layout: "full",
        render: function (ctx) {
            const inst = app.install();
            const labels = app.baseLabels(inst.bases);
            const gone = inst.bases.filter(function (b) { return session.destroyed[b.id]; });
            const select = h("select", { "aria-label": XN.t("app.picker.install"), onchange: function (ev) { session.installId = ev.target.value; ctx.refresh(); } },
                app.installs().map(function (i) { return h("option", { value: i.id, selected: i.id === inst.id }, i.name + " - " + i.path); }));
            return h("div.app-screen",
                XN.ui.pageHeader({ eyebrow: XN.t("app.picker.eyebrow"), title: XN.t("app.picker.title"), lead: XN.t("app.picker.lead"),
                    actions: [h("a.btn.primary", { href: XN.router.href("app.install") }, XN.icon("plus"), XN.t("app.picker.new"))] }),
                h("div.card", h("div.toolbar", { style: { marginBottom: 0 } }, XN.icon(app.kindIcon(inst.kind)), h("code", inst.path), XN.ui.badge(app.osLabel(inst.os)),
                    h("span.grow"), XN.ui.field(XN.t("app.picker.install"), select))),
                inst.bases.length === 1 ? h("div.callout", XN.t("app.picker.single")) : null,
                /* a destroyed base is gone from the picker until the demo is restored */
                gone.length ? h("div.callout.warn.app-gone", XN.icon("alert"), " ", h("span", app.tn("app.picker.gone", gone.length)), " ",
                    h("button.btn.sm", { type: "button", onclick: function () { app.restoreDemo(); XN.router.go(XN.router.href("app.picker")); } }, XN.icon("refresh"), XN.t("app.picker.restore"))) : null,
                h("div.grid.app-bases", { style: { "--min": "250px" } }, inst.bases.filter(function (b) { return !session.destroyed[b.id]; }).map(function (b) { return app.isEncrypted(b) ? lockedTile(b, labels[b.id]) : openTile(b); })),
                h("div.callout", h("b", XN.t("app.picker.legend_title")), h("p", XN.icon("lock"), " ", XN.t("app.picker.legend_locked")), h("p", app.clearMark(), " ", XN.t("app.picker.legend_clear"))));
        },
    });

    /* ---------- Switch base from inside the app: menu of the shell (minimal hook XN.shell.baseMenu) ---------- */
    XN.shell.baseMenu = function (anchor) {
        const inst = app.install();
        const labels = app.baseLabels(inst.bases);
        const current = app.currentBase();
        const items = inst.bases.map(function (b) {
            return { label: labels[b.id] + (b.id === current.id ? "  ✓" : ""), icon: app.isEncrypted(b) ? "lock" : app.modeIcon(b.mode), onClick: function () { if (b.id !== current.id) { app.requestOpen(b); } } };
        });
        items.push("-");
        items.push({ label: XN.t("app.switch.all"), icon: "database", onClick: function () { XN.router.go(XN.router.href("app.picker")); } });
        items.push({ label: XN.t("app.nav.settings"), icon: "settings", onClick: function () { XN.router.go(XN.router.href("app.settings")); } });
        items.push({ label: XN.t("app.palette.lock"), icon: "lock", onClick: app.lockCurrent });
        XN.ui.menu(anchor, items);
    };

    /* ---------- Palette actions of the application (provider "app": shown in every mode) ---------- */
    XN.palette.addAction("app", function (query) {
        const q = XN.search.core.fold(query);
        const list = [
            { keys: ["settings", "reglage", "parametre", "preferences", "config", "option"], title: XN.t("app.palette.settings"), icon: "settings", meta: XN.t("app.palette.settings_meta"), run: function () { XN.router.go(XN.router.href("app.settings")); } },
            { keys: ["switch", "base", "change", "picker", "bases", "changer", "ouvrir"], title: XN.t("app.palette.switch"), icon: "database", meta: XN.t("app.palette.switch_meta"), run: function () { XN.router.go(XN.router.href("app.picker")); } },
            { keys: ["lock", "verrou", "bloquer", "lock now"], title: XN.t("app.palette.lock"), icon: "lock", meta: XN.t("app.palette.lock_meta"), run: app.lockCurrent },
            { keys: ["migration", "migrer", "convert", "convertir"], title: XN.t("app.palette.migration"), icon: "refresh", meta: XN.t("app.palette.migration_meta"), run: function () { XN.router.go(XN.router.href("app.migration")); } },
            { keys: ["install", "installer", "wizard", "assistant", "new base", "nouvelle"], title: XN.t("app.palette.install"), icon: "plus", meta: XN.t("app.palette.install_meta"), run: function () { XN.router.go(XN.router.href("app.install")); } },
            { keys: ["launch", "lancement", "main app", "scan", "trouver"], title: XN.t("app.palette.launch"), icon: "home", meta: XN.t("app.palette.launch_meta"), run: function () { XN.router.go(XN.router.href("app.launch")); } },
        ];
        return list.filter(function (it) {
            return q.length >= 2 && it.keys.some(function (k) { return k.indexOf(q) === 0 || q.indexOf(k) === 0 || (q.length >= 4 && k.indexOf(q) >= 0); });
        });
    });
})();
