/* xnote POC - application screens: launch (the "main app" role: no base next to the program, ex: installed by dnf).
   Finds bases on the system or in a chosen folder (FAKE scan results). Only Open bases can be opened; encrypted and
   sensitive ones are refused with a warning. Buttons: install, migration. Views: app.home (redirect), app.launch. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;

    /* "#/app" alone: the screen of the role on a real server (home of the main app, picker), the simulated picker in the demo */
    XN.views.register("app.home", {
        titleKey: "app.nav.bases", icon: "home", nav: false, layout: "full",
        render: function () {
            if (!XN.install || !XN.install.real()) { setTimeout(function () { XN.router.replace(XN.router.href("app.picker")); }, 0); return null; }
            /* the role decides: the main app starts on its home (wizard and discovery), the others on the picker */
            XN.install.loadSession().then(function () { XN.router.replace(XN.router.href(XN.install.homeView())); });
            return XN.ui.page({ title: "xnote" }, XN.ui.state({ kind: "loading", title: XN.t("inst.loading") }));
        },
    });

    function scanInstalls(local) {
        if (local.scan.kind === "system") { return app.installs(); }
        const hit = app.data().scanFolders.filter(function (f) { return f.path === local.scan.folder; })[0];
        const inst = hit && hit.install ? XN.util.byId(app.installs(), hit.install) : null;
        return inst ? [inst] : [];
    }

    function openOrRefuse(base) { if (app.baseFlags(base).encrypted) { app.sensitiveFound(base); } else { app.openBase(base); } }

    /* what can be done with the selected row: an encrypted base only explains why it is refused */
    function actionsFor(item) {
        if (!item) { return [h("span.muted.small", XN.t("app.picker.details_none"))]; }
        const head = [h("span.bl-sel", item.label), h("span.grow")];
        if (item.encrypted) { return head.concat([XN.ui.action({ label: XN.t("app.launch.why"), icon: "alert", sm: true, onClick: function () { app.sensitiveFound(item.base); } })]); }
        return head.concat([
            XN.ui.action({ label: XN.t("app.bl.copy_path"), icon: "copy", sm: true, ghost: true, onClick: function () { app.copyPath(item.path); } }),
            XN.ui.action({ label: XN.t("app.bl.readonly"), icon: "eye", sm: true, onClick: function () { app.openReadOnly(item.base); } }),
            XN.ui.action({ label: XN.t("ui.open"), icon: "unlock", sm: true, primary: true, onClick: function () { app.openBase(item.base); } })]);
    }

    /* a base list with the action bar of its selection under it */
    function listBlock(ctx, key, label, groups, compact) {
        const items = {};
        const order = [];
        groups.forEach(function (g) { g.items.forEach(function (it) { items[it.id] = it; order.push(it); }); });
        const first = (order.filter(function (it) { return !it.encrypted; })[0] || order[0] || {}).id;
        const selected = items[ctx.local[key]] ? ctx.local[key] : first;
        const bar = h("div.bl-bar", { role: "group", "aria-label": XN.t("app.launch.selection") });
        function draw(item) { XN.clear(bar); actionsFor(item).forEach(function (n) { bar.appendChild(n); }); }
        draw(items[selected]);
        return h("div", app.baseList({ label: label, groups: groups, selected: selected, compact: compact,
            onSelect: function (it) { ctx.local[key] = it.id; draw(it); },
            onOpen: function (it) { openOrRefuse(it.base); } }), bar);
    }

    function itemsOf(inst) {
        const labels = app.baseLabels(inst.bases);
        return app.listedBases(inst).map(function (b) {
            const item = app.baseItem(b, labels[b.id], inst);
            if (item.encrypted) {
                const why = app.baseFlags(b).sensitive ? "sensitive" : "encrypted";
                item.appName = XN.ui.dot("warn", XN.t("app.launch.refused." + why + "_short"));
            }
            return item;
        });
    }

    function chooseFolder(ctx) {
        const input = h("input", { type: "text", placeholder: "/home/demo/xnote", "aria-label": XN.t("app.launch.folder_path"), style: { width: "100%" }, value: ctx.local.folder || "" });
        function pick(path) { api.close(); startScan(ctx, "folder", path); }
        const api = XN.ui.modal({
            title: XN.t("app.launch.choose"), width: 520,
            body: h("div.stack-l",
                h("p.muted.small", XN.t("app.launch.choose_note")),
                h("div.stack", app.data().scanFolders.map(function (f) {
                    return h("button.row", { type: "button", onclick: function () { pick(f.path); } }, XN.icon("folder"), h("span.text", h("span.title.mono", f.path)));
                })),
                XN.ui.field(XN.t("app.launch.folder_path"), input)),
            actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("app.launch.scan_folder"), primary: true, close: false, onClick: function () { pick(input.value.trim() || "/home/demo/xnote"); } }],
        });
    }

    function startScan(ctx, kind, folder) {
        ctx.local.folder = folder || ctx.local.folder;
        ctx.local.scan = { kind: kind, folder: folder || null, state: "running", pct: 0, step: 0 };
        ctx.refresh();
        const steps = [20, 45, 70, 100].map(function (pct, i) {
            return [kind === "system" ? 450 : 250, function () { ctx.local.scan.pct = pct; ctx.local.scan.step = i; if (pct === 100) { ctx.local.scan.state = "done"; } ctx.refresh(); }];
        });
        app.runSteps("app.launch", steps);
    }

    function results(ctx) {
        const scan = ctx.local.scan;
        if (!scan) { return XN.ui.state({ kind: "empty", icon: "search", title: XN.t("app.launch.idle"), text: XN.t("app.launch.idle_text") }); }
        if (scan.state === "running") {
            return h("div.stack-l", XN.ui.state({ kind: "loading", title: scan.kind === "system" ? XN.t("app.launch.scanning_system", { dir: ["/home", "/media", "/mnt", "/srv"][scan.step] || "/srv" }) : XN.t("app.launch.scanning_folder", { dir: scan.folder }) }),
                app.progress(scan.pct, XN.t("app.launch.scanning")));
        }
        const installs = scanInstalls(ctx.local);
        if (!installs.length) { return XN.ui.state({ kind: "empty", icon: "folder", title: XN.t("app.launch.none", { dir: scan.folder }), action: { label: XN.t("app.launch.install"), icon: "plus", href: XN.router.href("app.install") } }); }
        const total = installs.reduce(function (n, i) { return n + i.bases.length; }, 0);
        const locked = installs.reduce(function (n, i) { return n + i.bases.filter(function (b) { return app.isEncrypted(b); }).length; }, 0);
        return h("div", h("div.app-pad.stack-l",
            XN.ui.toolbar({ count: app.tn("app.launch.found", total, { installs: installs.length }) }),
            locked ? h("div.callout.warn", h("b", XN.t("app.launch.warn_title")), h("p", app.tn("app.launch.warn_text", locked))) : null),
            listBlock(ctx, "found", XN.t("app.launch.results"), installs.map(function (i) { return { id: i.id, title: i.name + " · " + i.path, items: itemsOf(i) }; })));
    }

    /* the 3 modes as large cards: what each one is for, then "new base" */
    function modeCards() {
        return h("div.app-modes", ["notebook", "profiler", "vault"].map(function (m) {
            return h("a.app-mode", { href: XN.router.href("app.install"), "data-mode": m },
                h("span.app-mode-icon", XN.icon(app.modeIcon(m))),
                h("span.app-mode-name", app.modeName(m)),
                h("span.app-mode-desc", XN.t("mode.desc." + m)),
                h("span.app-mode-for", XN.t("app.launch.mode." + m)),
                h("span.app-mode-go", XN.t("app.launch.mode_new"), XN.icon("right")));
        }));
    }

    /* the bases opened last, across every install */
    function recentList(ctx) {
        const all = [];
        app.installs().forEach(function (inst) { itemsOf(inst).forEach(function (it) { all.push(it); }); });
        all.sort(function (a, b) { return String(b.base.opened).localeCompare(String(a.base.opened)); });
        if (!all.length) { return XN.ui.state({ kind: "empty", title: XN.t("app.launch.recent_empty") }); }
        return listBlock(ctx, "recent", XN.t("app.launch.recent"), [{ id: "recent", items: all.slice(0, 4) }], true);
    }

    XN.views.register("app.launch", {
        titleKey: "app.nav.launch", icon: "home", nav: false, layout: "full",
        render: function (ctx) {
            if (app.live()) { setTimeout(function () { XN.router.replace(XN.router.href("app.home")); }, 0); return null; }
            const busy = ctx.local.scan && ctx.local.scan.state === "running";
            return XN.ui.page({ eyebrow: XN.t("app.launch.eyebrow"), title: XN.t("app.launch.title"), lead: XN.t("app.launch.lead"),
                primary: { label: XN.t("app.launch.install"), icon: "plus", href: XN.router.href("app.install") },
                secondary: [{ label: XN.t("app.launch.migration"), icon: "refresh", href: XN.router.href("app.migration") }] },
                XN.ui.section(XN.t("app.launch.modes"), null, modeCards()),
                h("div.app-two",
                    XN.ui.panel({ title: XN.t("app.launch.recent"), icon: "clock", flush: true }, recentList(ctx)),
                    XN.ui.panel({ title: XN.t("app.launch.find_title"), icon: "search",
                        actions: [{ label: XN.t("app.launch.scan_system"), icon: "search", disabled: busy, onClick: function () { startScan(ctx, "system"); } },
                            { label: XN.t("app.launch.choose"), icon: "folder", disabled: busy, onClick: function () { chooseFolder(ctx); } }] },
                        h("p.muted.small", XN.t("app.launch.find_text")))),
                XN.ui.panel({ title: XN.t("app.launch.results"), icon: "database", flush: !!(ctx.local.scan && ctx.local.scan.state === "done") }, results(ctx)),
                h("p.muted.xs", XN.t("app.launch.simulated")));
        },
    });
})();
