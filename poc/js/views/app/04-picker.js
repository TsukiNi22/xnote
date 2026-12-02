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

    function settingsHref(base) { return XN.router.href("app.settings", "general", "-", base.id); }

    /* one row per base of the install: Open bases by name; locked ones only by alias, with the failed attempts */
    function basesTable(inst, labels, q) {
        const rows = inst.bases.filter(function (b) {
            return !session.destroyed[b.id] && (!q || XN.search.core.fold(labels[b.id]).indexOf(XN.search.core.fold(q)) >= 0);
        });
        return XN.ui.table({
            caption: XN.t("app.picker.title"), rows: rows, rowId: function (b) { return b.id; },
            empty: XN.ui.state({ kind: "empty", icon: "search", title: q ? XN.t("ui.no_results") : XN.t("app.picker.none"), text: q ? XN.t("ui.no_results_text") : XN.t("app.picker.none_text"),
                action: q ? null : { label: XN.t("app.picker.new"), icon: "plus", href: XN.router.href("app.install") } }),
            cols: [
                { key: "name", label: XN.t("app.picker.col.base"), render: function (b) {
                    const enc = app.isEncrypted(b);
                    const used = session.failures[b.id] !== undefined ? session.failures[b.id] : b.failures || 0;
                    return h("span.stack", h("span.cluster", XN.icon(enc ? "lock" : app.modeIcon(b.mode)), h("b.app-base-name", enc ? labels[b.id] : b.name), enc ? app.clearMark(b) : null,
                        enc && b.alias && b.display ? XN.ui.tag(XN.t("app.picker.alias", { alias: b.alias })) : null),
                        enc ? h("span.muted.xs.app-hidden", XN.t("app.picker.hidden")) : null,
                        enc && used > 0 ? h("span.xs.app-fails", XN.icon("alert"), XN.t("app.picker.fails", { used: used, max: app.settingsOf(b).prot.maxFailures })) : null);
                } },
                { key: "mode", label: XN.t("app.picker.col.mode"), render: function (b) { return app.isEncrypted(b) ? XN.ui.dot("warn", XN.t("app.picker.locked")) : XN.ui.dot("ok", app.modeName(b.mode)); } },
                { key: "level", label: XN.t("app.picker.col.level"), render: function (b) { return XN.ui.levelBadge(b.level); } },
                { key: "size", label: XN.t("app.picker.col.size"), align: "num", render: function (b) { return b.size; } },
                { key: "opened", label: XN.t("app.picker.col.opened"), render: function (b) { return XN.i18n.date(b.opened, "short"); } },
            ],
            actions: function (b) {
                return [{ label: app.isEncrypted(b) ? XN.t("app.pass.unlock") : XN.t("ui.open"), icon: app.isEncrypted(b) ? "unlock" : "right", ghost: false, primary: true, onClick: function () { app.requestOpen(b); } },
                    { title: XN.t("app.nav.settings"), icon: "settings", href: settingsHref(b) }];
            },
        });
    }

    XN.views.register("app.picker", {
        titleKey: "app.nav.bases", icon: "database", section: "app", order: 20, nav: true, layout: "full",
        render: function (ctx) {
            const inst = app.install();
            const labels = app.baseLabels(inst.bases);
            const gone = inst.bases.filter(function (b) { return session.destroyed[b.id]; });
            const shown = inst.bases.length - gone.length;
            const holder = h("div.app-bases");
            function draw() { XN.clear(holder); holder.appendChild(basesTable(inst, labels, ctx.local.q || "")); }
            draw();
            const select = h("select", { "aria-label": XN.t("app.picker.install"), onchange: function (ev) { session.installId = ev.target.value; ctx.refresh(); } },
                app.installs().map(function (i) { return h("option", { value: i.id, selected: i.id === inst.id }, i.name + " - " + i.path); }));
            return XN.ui.page({ eyebrow: XN.t("app.picker.eyebrow"), title: XN.t("app.picker.title"), lead: XN.t("app.picker.lead"),
                primary: { label: XN.t("app.picker.new"), icon: "plus", href: XN.router.href("app.install") },
                secondary: [{ label: XN.t("app.nav.settings"), icon: "settings", href: XN.router.href("app.settings") }] },
                /* a destroyed base is gone from the picker until the demo is restored */
                gone.length ? h("div.callout.warn.app-gone", XN.icon("alert"), " ", h("span", app.tn("app.picker.gone", gone.length)), " ",
                    h("button.btn.sm", { type: "button", onclick: function () { app.restoreDemo(); XN.router.go(XN.router.href("app.picker")); } }, XN.icon("refresh"), XN.t("app.picker.restore"))) : null,
                XN.ui.panel({ title: XN.t("app.picker.bases"), icon: "database", flush: true },
                    h("div.app-pad", XN.ui.toolbar({ search: { value: ctx.local.q || "", placeholder: XN.t("app.picker.search"), onInput: function (v) { ctx.local.q = v; draw(); } },
                        filters: [h("span.cluster.xs", XN.icon(app.kindIcon(inst.kind)), h("code", inst.path), XN.ui.copyButton(inst.path, XN.t("app.picker.path")), XN.ui.tag(app.osLabel(inst.os))), app.installs().length > 1 ? select : null],
                        count: app.tn("app.launch.bases", shown) })),
                    holder),
                h("p.muted.xs", XN.icon("lock"), " ", XN.t("app.picker.legend_locked"), " ", app.clearMark(), " ", XN.t("app.picker.legend_clear")));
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
