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

    function isPinned(base) { return session.pinned[base.id] !== undefined ? session.pinned[base.id] : !!base.pinned; }

    /* the pane of the selected base: what it is, then what can be done with it */
    function details(ctx, item, inst) {
        if (!item) { return XN.ui.panel({ title: XN.t("app.picker.details"), icon: "info" }, h("p.muted.small", XN.t("app.picker.details_none"))); }
        const base = item.base;
        const enc = item.encrypted;
        const flags = app.baseFlags(base);
        const used = session.failures[base.id] !== undefined ? session.failures[base.id] : base.failures || 0;
        const pinned = isPinned(base);
        return XN.ui.panel({ title: XN.t("app.picker.details"), icon: "info", class: "app-details", footer: [h("span.grow"),
            XN.ui.action({ label: XN.t("app.picker.remove"), icon: "trash", danger: true, sm: true, onClick: function () { removeBase(ctx, item); } })] },
            h("div.stack-l",
                h("div.cluster", XN.icon(item.icon), h("b.app-base-name", item.label), item.mark ? app.clearMark(base) : null),
                enc ? h("p.muted.small", XN.t("app.picker.hidden")) : null,
                h("div.app-detail-actions",
                    XN.ui.action({ label: enc ? XN.t("app.pass.unlock") : XN.t("ui.open"), icon: enc ? "unlock" : "right", primary: true, onClick: function () { app.requestOpen(base); } }),
                    XN.ui.action({ label: XN.t("app.bl.readonly"), icon: "eye", onClick: function () { app.openReadOnly(base); } }),
                    XN.ui.action({ label: XN.t("app.bl.reveal"), icon: "folder", onClick: function () { app.revealBase(base, inst); } }),
                    XN.ui.action({ label: XN.t(pinned ? "app.picker.unpin" : "app.picker.pin"), icon: "star", pressed: pinned, onClick: function () {
                        session.pinned[base.id] = !pinned;
                        app.keepFocus(function () { ctx.refresh(); });
                    } }),
                    XN.ui.action({ label: XN.t("app.nav.settings"), icon: "settings", href: settingsHref(base) })),
                XN.ui.props([
                    { k: XN.t("app.picker.path"), v: item.path, mono: true, copy: true },
                    { k: XN.t("app.picker.col.app"), v: enc ? XN.t("app.picker.locked") : app.modeName(base.mode) },
                    { k: XN.t("app.picker.col.level"), v: XN.ui.levelBadge(base.level) },
                    { k: XN.t("app.picker.protection"), v: XN.t("app.install.level.eff", { encrypted: XN.t(flags.encrypted ? "app.yes" : "app.no"), sensitive: XN.t(flags.sensitive ? "app.yes" : "app.no") }) },
                    { k: XN.t("app.picker.col.size"), v: base.size },
                    { k: XN.t("app.picker.col.opened"), v: item.opened },
                    { k: XN.t("app.bl.synced_k"), v: XN.t(base.synced ? "app.bl.synced_yes" : "app.bl.synced_no") },
                ].concat(enc && used > 0 ? [{ k: XN.t("app.picker.attempts"), v: used + " / " + app.settingsOf(base).prot.maxFailures, tone: "warn" }] : []))));
    }

    /* off the list only: the files stay where they are, and the demo can bring it back */
    function removeBase(ctx, item) {
        XN.ui.confirmDanger(XN.t("app.picker.remove"), XN.t("app.picker.remove_text", { name: item.label, path: item.path }), function () {
            session.removed[item.id] = true;
            ctx.local.selected = null;
            ctx.refresh();
        }, XN.t("app.picker.remove"));
    }

    /* a fake archive becomes a new open base of the install */
    function importBase(ctx, inst) {
        const input = h("input", { type: "text", value: "/home/demo/Downloads/harbour-export.zip", "aria-label": XN.t("app.picker.import_path"), style: { width: "100%" } });
        function run() {
            const n = inst.bases.length + 1;
            const base = { id: "imported-" + n, folder: "imported-" + n, mode: "notebook", level: "open", custom: { encrypted: false, sensitive: false }, name: "Imported notes " + n, size: "1.2 MB", opened: XN.util.today(), failures: 0, maxFailures: 5 };
            inst.bases.push(base);
            ctx.local.selected = base.id;
            ctx.local.q = "";
            api.close();
            ctx.refresh();
            XN.ui.toast(XN.t("app.picker.imported", { name: base.name }));
        }
        input.addEventListener("keydown", function (ev) { if (ev.key === "Enter") { ev.preventDefault(); run(); } });
        const api = XN.ui.modal({ title: XN.t("app.picker.import"), width: 520,
            body: h("div.stack-l", h("p.muted.small", XN.t("app.picker.import_note")), XN.ui.field(XN.t("app.picker.import_path"), input)),
            actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("app.picker.import_go"), primary: true, close: false, onClick: run }] });
    }

    XN.views.register("app.picker", {
        titleKey: "app.nav.bases", icon: "database", section: "app", order: 20, nav: true, layout: "full", wide: true,
        render: function (ctx) {
            const inst = app.install();
            const labels = app.baseLabels(inst.bases);
            const bases = app.listedBases(inst);
            const gone = inst.bases.filter(function (b) { return session.destroyed[b.id]; });
            const removed = inst.bases.filter(function (b) { return session.removed[b.id]; });
            const items = bases.map(function (b) { return app.baseItem(b, labels[b.id], inst); });
            const byId = {};
            items.forEach(function (it) { byId[it.id] = it; });
            const holder = h("div.app-bases");
            const side = h("div.app-side");
            let list = null;
            let toolbar = null;

            function showDetails(item) { XN.clear(side); side.appendChild(details(ctx, item || null, inst)); }
            function draw() {
                const q = ctx.local.q || "";
                const found = app.matchItems(items, q, app.baseFields, XN.search);
                const current = app.currentBase();
                const wanted = [ctx.local.selected, current && current.id].filter(function (id) { return found.some(function (it) { return it.id === id; }); })[0];
                const selected = wanted || (found[0] && found[0].id) || null;
                const groups = app.groupBases(found.map(function (it) { return it.base; }), session.pinned).map(function (g) {
                    return { id: g.id, title: XN.t("app.picker.group." + g.id), items: g.items.map(function (b) { return byId[b.id]; }) };
                });
                XN.clear(holder);
                list = null;
                if (!found.length) {
                    holder.appendChild(XN.ui.state({ kind: "empty", icon: "search", title: q ? XN.t("ui.no_results") : XN.t("app.picker.none"), text: q ? XN.t("ui.no_results_text") : XN.t("app.picker.none_text"),
                        action: q ? null : { label: XN.t("app.picker.new"), icon: "plus", href: XN.router.href("app.install") } }));
                } else {
                    list = app.baseList({ label: XN.t("app.picker.title"), groups: groups, selected: selected, query: q,
                        onSelect: function (it) { ctx.local.selected = it.id; showDetails(it); },
                        onOpen: function (it) { app.requestOpen(it.base); },
                        onRemove: function (it) { removeBase(ctx, it); } });
                    holder.appendChild(list);
                }
                showDetails(selected ? byId[selected] : null);
                if (toolbar) { toolbar.setCount(app.tn("app.launch.bases", found.length)); }
            }

            const select = h("select", { "aria-label": XN.t("app.picker.install"), onchange: function (ev) { session.installId = ev.target.value; ctx.local.selected = null; app.keepFocus(function () { ctx.refresh(); }); } },
                app.installs().map(function (i) { return h("option", { value: i.id, selected: i.id === inst.id }, i.name + " - " + i.path); }));
            toolbar = XN.ui.toolbar({ search: { complete: false, value: ctx.local.q || "", placeholder: XN.t("app.picker.search"), onInput: function (v) { ctx.local.q = v; draw(); } },
                filters: [h("span.cluster.xs", XN.icon(app.kindIcon(inst.kind)), h("code", inst.path), XN.ui.copyButton(inst.path, XN.t("app.picker.path")), XN.ui.tag(app.osLabel(inst.os))), app.installs().length > 1 ? select : null],
                count: app.tn("app.launch.bases", items.length) });
            const input = toolbar.querySelector("input");
            if (input) {
                input.addEventListener("keydown", function (ev) {
                    if (ev.key === "ArrowDown" && list) { ev.preventDefault(); list.focusList(); }
                    else if (ev.key === "Enter" && list) { ev.preventDefault(); app.requestOpen(byId[list.selected()].base); }
                    else if (ev.key === "Escape" && input.value) { ev.preventDefault(); ev.stopPropagation(); input.value = ""; ctx.local.q = ""; draw(); }
                });
            }
            draw();

            return XN.ui.page({ eyebrow: XN.t("app.picker.eyebrow"), title: XN.t("app.picker.title"), lead: XN.t("app.picker.lead"), wide: true,
                secondary: [{ label: XN.t("app.nav.settings"), icon: "settings", href: XN.router.href("app.settings") },
                    { label: XN.t("app.picker.import"), icon: "download", onClick: function () { importBase(ctx, inst); } },
                    { label: XN.t("app.picker.new"), icon: "plus", href: XN.router.href("app.install") }] },
                /* a destroyed base is gone from the picker until the demo is restored */
                gone.length ? h("div.callout.warn.app-gone", XN.icon("alert"), " ", h("span", app.tn("app.picker.gone", gone.length)), " ",
                    h("button.btn.sm", { type: "button", onclick: function () { app.restoreDemo(); XN.router.go(XN.router.href("app.picker")); } }, XN.icon("refresh"), XN.t("app.picker.restore"))) : null,
                removed.length ? h("div.callout.app-gone", XN.icon("info"), " ", h("span", app.tn("app.picker.removed", removed.length)), " ",
                    h("button.btn.sm", { type: "button", onclick: function () { removed.forEach(function (b) { delete session.removed[b.id]; }); ctx.refresh(); } }, XN.icon("refresh"), XN.t("app.picker.restore_removed"))) : null,
                toolbar,
                XN.ui.split({ sidePosition: "right", sideWidth: "340px", sideBox: false,
                    main: h("div", XN.ui.panel({ title: XN.t("app.picker.bases"), icon: "database", flush: true }, holder),
                        h("p.muted.xs", XN.t("app.picker.keys")),
                        h("p.muted.xs", XN.icon("lock"), " ", XN.t("app.picker.legend_locked"), " ", app.clearMark(), " ", XN.t("app.picker.legend_clear"))),
                    side: side }));
        },
    });

    /* ---------- Switch base from inside the app: menu of the shell (minimal hook XN.shell.baseMenu) ---------- */
    XN.shell.baseMenu = function (anchor) {
        const inst = app.install();
        const labels = app.baseLabels(inst.bases);
        const current = app.currentBase();
        const items = app.listedBases(inst).map(function (b) {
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
