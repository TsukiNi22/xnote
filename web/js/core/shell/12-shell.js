/* xnote POC - app shell (Graphite, the look of xdesk / xmouse): sidebar (per mode, built from the view registry: collapsible sections,
   counts, icon-only rail), top bar (breadcrumb, global search, level badges), content area, status bar (the QStatusBar of the Qt apps),
   POC toolbar (demo switches). Views are rendered into .content-inner with a context object
   (see ARCHITECTURE.md): {route, params, mode, data, el, local, refresh(), go(href)}. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const viewLocal = {}; // per-view scratch state kept in memory between renders (filters, selections...)
    let root = null;
    let refs = {};
    let lastViewId = "";

    const shell = (XN.shell = {});

    /* ---------- Top-bar slot: ONE control of the current view in the top bar (ex: the person selector) ----------
       XN.shell.setTopbarSlot(node | null), called by the view in its render(); the shell empties it when the view changes. */
    let slotNode = null;
    function fillSlot() {
        if (!refs.slot) { return; }
        XN.clear(refs.slot);
        if (slotNode) { refs.slot.appendChild(slotNode); }
        refs.slot.hidden = !slotNode;
    }
    shell.setTopbarSlot = function (node) {
        const had = !!(refs.slot && document.activeElement && refs.slot.contains(document.activeElement));
        slotNode = node || null;
        fillSlot();
        if (had && slotNode) { // the control was rebuilt under the keyboard: keep the focus on it
            const first = slotNode.matches && slotNode.matches("select, input, button, a[href]") ? slotNode : slotNode.querySelector("select, input, button, a[href]");
            if (first && first.focus) { first.focus(); }
        }
    };
    shell.topbarSlot = function () { return slotNode; };

    shell.baseName = function (mode) {
        const data = XN.data.get(mode);
        return data && data.base && data.base.name ? data.base.name : XN.t("mode." + mode);
    };

    /* ---------- <html> attributes from the prefs ---------- */
    shell.applyPrefs = function () {
        const el = document.documentElement;
        el.setAttribute("data-theme", XN.state.get("theme"));
        el.setAttribute("lang", XN.state.get("lang"));
        XN.i18n.set(XN.state.get("lang"));
    };

    /* ---------- Top bar ---------- */
    const LOGO = "<svg viewBox='0 0 32 32' fill='none' aria-hidden='true'><rect x='4' y='4' width='18' height='22' rx='3' fill='currentColor' opacity='.35'/><rect x='9' y='7' width='18' height='22' rx='3' fill='currentColor'/><path d='M13 14h10M13 18h10M13 22h6' stroke='var(--surface)' stroke-width='2' stroke-linecap='round'/></svg>";
    function brand() {
        const a = h("a.brand", { href: "#/" + XN.state.get("mode"), "aria-label": "xnote" }, h("span"), "xnote");
        a.firstChild.outerHTML = LOGO;
        return a;
    }
    /* the base name; a button opening the "switch base" menu when the application screens set shell.baseMenu(anchor) */
    shell.baseSwitch = function (name, cls) {
        if (!shell.baseMenu) { return h("span." + cls, { title: name }, name); }
        const btn = h("button." + cls + ".base-switch", { type: "button", title: XN.t("app.switch.title"), "aria-haspopup": "menu", onclick: function () { shell.baseMenu(btn); } }, h("span", name), XN.icon("down"));
        return btn;
    };
    function baseBlock() {
        const mode = XN.state.get("mode");
        return h("div.base-block", shell.baseSwitch(shell.baseName(mode), "base-name"), XN.ui.levelBadge(XN.state.get("level")),
            h("span.sens-badge", XN.icon("fingerprint"), XN.t("level.sensitive_badge")));
    }
    /* the screens of the main app (launch, install, picker, settings, migration) are not "inside" the base the toolbar points to */
    function onAppScreen() { const r = XN.router.current; return !!r && r.mode === "app"; }

    /* ---------- Read-only base (XN.app.session.readOnly, set by "open read-only"): a mark in the top bar; the buttons that add,
       edit or delete (known by their icon) are dimmed and refused. ---------- */
    const EDIT_ICONS = "svg[data-icon=plus], svg[data-icon=edit], svg[data-icon=trash]";
    shell.readOnly = function () {
        const s = XN.app && XN.app.session;
        return !!(s && s.readOnly && s.readOnly === s.baseId) && !onAppScreen();
    };
    function editButton(el) {
        const button = el && el.closest ? el.closest("button, a.btn") : null;
        if (!button || !button.querySelector(EDIT_ICONS) || !button.closest(".content-inner, .modal, .drawer")) { return null; }
        return /zoom/i.test((button.getAttribute("aria-label") || "") + (button.getAttribute("title") || "")) ? null : button;
    }
    function paintReadOnly() {
        const on = shell.readOnly();
        if (refs.readOnly) { refs.readOnly.hidden = !on; }
        if (!refs.inner) { return; }
        Array.prototype.forEach.call(refs.inner.querySelectorAll("button, a.btn"), function (b) {
            if (on && editButton(b)) { b.setAttribute("aria-disabled", "true"); b.classList.add("ro-off"); }
            else if (b.classList.contains("ro-off")) { b.removeAttribute("aria-disabled"); b.classList.remove("ro-off"); }
        });
    }
    function refuseEdit(ev) {
        if (!shell.readOnly() || !editButton(ev.target)) { return; }
        ev.preventDefault();
        ev.stopImmediatePropagation();
        XN.ui.toast(XN.t("ui.readonly_blocked"), "warn");
    }
    function watchReadOnly() {
        const s = XN.app && XN.app.session;
        if (!s) { return; }
        let value = s.readOnly;
        Object.defineProperty(s, "readOnly", { configurable: true, enumerable: true, get: function () { return value; }, set: function (v) { value = v; paintReadOnly(); } });
    }
    /* the breadcrumb: mode > section > view (the title of the current page is the h1 of the page itself) */
    shell.crumbs = function (route) {
        const modeDef = XN.modes.get(route.mode);
        const view = XN.views.get(route.viewId);
        const out = [];
        if (modeDef) { out.push(XN.t(modeDef.titleKey)); }
        if (view && view.section && view.section !== "main" && XN.i18n.has("section." + view.section) && XN.t("section." + view.section) !== out[0]) { out.push(XN.t("section." + view.section)); }
        if (view && view.titleKey) { out.push(XN.t(view.titleKey)); }
        return out;
    };
    function buildTopbar() {
        const mode = XN.state.get("mode");
        const route = XN.router.current || { mode: mode, viewId: "" };
        const crumbs = shell.crumbs(route);
        /* a short label never gets cut; the base searched is named in the tooltip (never on the screens of the main app) */
        const search = h("button.search-entry", { type: "button", "aria-label": XN.t("search.open"), title: onAppScreen() ? null : XN.t("search.placeholder", { base: shell.baseName(mode) }), onclick: function () { XN.palette.open(); } },
            XN.icon("search"), h("span", XN.t("search.short")), h("kbd", "Ctrl K"));
        refs.slot = h("div.topbar-slot", { hidden: true });
        refs.readOnly = h("span.tag.warn.ro-badge", { role: "status", title: XN.t("ui.readonly_title"), hidden: true }, XN.icon("eye"), XN.t("ui.readonly"));
        return h("header.topbar",
            h("button.icon-btn.menu-btn", { type: "button", "aria-label": XN.t("ui.menu"), "aria-expanded": "false", onclick: function () { refs.sidebar.classList.toggle("open"); } }, XN.icon("menu")),
            brand(), baseBlock(),
            h("nav.crumbs", { "aria-label": XN.t("ui.breadcrumb") }, crumbs.map(function (c, i) {
                return [i ? h("span.crumb-sep", { "aria-hidden": "true" }, XN.icon("right")) : null, h("span.crumb" + (i === crumbs.length - 1 ? ".cur" : ""), i === crumbs.length - 1 ? { "aria-current": "page" } : null, c)];
            })),
            h("span.spacer"), refs.readOnly, refs.slot, search);
    }

    /* ---------- Sidebar ---------- */
    function navItem(v, route, ctx) {
        const active = route.viewId === v.id;
        let count = null;
        if (v.count) { try { count = v.count(ctx); } catch (e) { count = null; } } // no base open: no data set to count (the picker is the screen)
        const a = h("a.nav-item" + (active ? ".active" : ""), { href: XN.router.href(v.id), title: XN.t(v.titleKey), "aria-current": active ? "page" : null, onclick: function () { refs.sidebar.classList.remove("open"); } },
            XN.icon(v.icon || "text"), h("span.grow", XN.t(v.titleKey)), count !== null && count !== undefined ? h("span.count", count) : null);
        return a;
    }
    function navGroup(g, title, route, ctx) {
        const collapsed = (XN.state.get("navCollapsed") || []).indexOf(g.section) >= 0;
        const open = !collapsed || g.views.some(function (v) { return v.id === route.viewId; });
        const head = h("button.nav-title", { type: "button", "aria-expanded": open ? "true" : "false", title: title,
            onclick: function () {
                const set = (XN.state.get("navCollapsed") || []).filter(function (x) { return x !== g.section; });
                if (open) { set.push(g.section); }
                XN.state.set({ navCollapsed: set });
            } }, h("span", title), XN.icon("down"));
        return h("div.nav-group" + (open ? "" : ".closed"), head, h("div.nav-items", g.views.map(function (v) { return navItem(v, route, ctx); })));
    }
    function buildSidebar() {
        const mode = XN.state.get("mode");
        const route = XN.router.current || { viewId: "" };
        const ctx = { mode: mode, data: XN.data.get(mode) };
        const rail = !!XN.state.get("sideRail");
        const side = h("aside.sidebar", { id: "sidebar", "aria-label": XN.t("ui.navigation") });
        const head = h("div.sidebar-head", brand(), h("div.base-row", shell.baseSwitch(shell.baseName(mode), "base-link"), XN.ui.levelBadge(XN.state.get("level"))));
        side.appendChild(head);
        const scroll = h("div.sidebar-scroll");
        const groups = XN.views.sections(mode);
        if (!groups.length) { scroll.appendChild(h("p.muted.small", { style: { padding: "0 16px" } }, XN.t("coming.sidebar"))); }
        groups.forEach(function (g) { scroll.appendChild(navGroup(g, XN.i18n.has("section." + g.section) ? XN.t("section." + g.section) : g.section, route, ctx)); });
        XN.views.sections("app").forEach(function (g) { scroll.appendChild(navGroup({ section: "app:" + g.section, views: g.views }, XN.t("section.app"), route, ctx)); });
        side.appendChild(scroll);
        side.appendChild(h("button.nav-rail-toggle", { type: "button", title: XN.t(rail ? "ui.side_expand" : "ui.side_collapse"), "aria-label": XN.t(rail ? "ui.side_expand" : "ui.side_collapse"), "aria-pressed": rail ? "true" : "false",
            onclick: function () { XN.state.set({ sideRail: !rail }); } }, XN.icon(rail ? "right" : "left"), h("span", XN.t("ui.side_collapse"))));
        return side;
    }

    /* ---------- Status bar (the QStatusBar of the Qt apps: surface, muted text, a hairline above) ---------- */
    function buildStatus() {
        const mode = XN.state.get("mode");
        const flags = XN.state.flags();
        const dot = function (on, text) { return h("span.st-item", h("i.dot" + (on ? ".ok" : ".warn")), text); };
        if (onAppScreen()) {
            return h("footer.statusbar", h("span.st-item", h("b", XN.t("app.status.main"))), h("span.st-item.mono", (XN.router.current || {}).hash || ""), h("span.grow"),
                XN.store.isLive ? null : h("span.st-item", XN.t("status.demo_date", { date: XN.util.today() })));
        }
        const eng = XN.search.engine(mode);
        return h("footer.statusbar", h("span.st-item", h("b", XN.t("mode." + mode))), h("span.st-item.mono", (XN.router.current || {}).hash || ""),
            h("span.st-item", XN.t("status.index", { docs: eng.size, terms: eng.vocabSize })), h("span.grow"),
            dot(flags.encrypted, flags.encrypted ? XN.t("status.encrypted") : XN.t("status.clear")), dot(flags.sensitive, flags.sensitive ? XN.t("status.ram_only") : XN.t("status.disk")),
            XN.store.isLive ? null : h("span.st-item", XN.t("status.demo_date", { date: XN.util.today() })));
    }

    /* ---------- POC toolbar ---------- */
    function pocGroup(label, control) { return h("div.poc-group", h("span.poc-label", label), control); }
    function buildPocbar() {
        const prefs = XN.state.all();
        const mode = prefs.mode;
        const modeDef = XN.modes.get(mode);
        const allowed = modeDef ? modeDef.levels : ["open", "restricted", "custom"];
        const bar = h("div.pocbar" + (prefs.pocCollapsed ? ".collapsed" : ""), { role: "toolbar", "aria-label": XN.t("poc.title") });
        bar.appendChild(h("button.poc-tag", { type: "button", title: XN.t("poc.toggle"), "aria-expanded": prefs.pocCollapsed ? "false" : "true", onclick: function () { XN.state.set({ pocCollapsed: !prefs.pocCollapsed }); } }, "POC"));
        bar.appendChild(h("a.btn.sm.poc-styles", { href: "styles.html", title: XN.t("poc.styles_title") }, XN.icon("wand"), h("span.poc-btn-label", XN.t("poc.styles"))));
        const theme = h("button.theme-switch", { type: "button", role: "switch", "aria-checked": prefs.theme === "dark" ? "true" : "false", "aria-label": XN.t("poc.theme"), title: XN.t("poc.theme"),
            onclick: function () { XN.state.set({ theme: XN.state.get("theme") === "dark" ? "light" : "dark" }); } });
        theme.innerHTML = "<span class='stars' aria-hidden='true'><i></i><i></i><i></i></span><span class='knob' aria-hidden='true'><svg class='sun' viewBox='0 0 24 24' fill='#ffffff'><circle cx='12' cy='12' r='5.2'/><g stroke='#ffffff' stroke-width='2.2' stroke-linecap='round'><path d='M12 1.8v2.6M12 19.6v2.6M1.8 12h2.6M19.6 12h2.6M4.8 4.8l1.8 1.8M17.4 17.4l1.8 1.8M4.8 19.2l1.8-1.8M17.4 6.6l1.8-1.8'/></g></svg><svg class='moon' viewBox='0 0 24 24'><path d='M15.6 4.2a8 8 0 1 0 4.2 11.6A7 7 0 0 1 15.6 4.2z' fill='#f6c343'/></svg></span>";
        bar.appendChild(pocGroup(XN.t("poc.theme"), theme));
        const lang = h("div.lang-switch", { role: "group", "aria-label": XN.t("poc.lang") },
            ["en", "fr"].map(function (l) { return h("button" + (prefs.lang === l ? ".on" : ""), { type: "button", "aria-pressed": prefs.lang === l ? "true" : "false", onclick: function () { XN.state.set({ lang: l }); } }, l.toUpperCase()); }));
        bar.appendChild(pocGroup(XN.t("poc.lang"), lang));
        bar.appendChild(pocGroup(XN.t("poc.mode"), XN.ui.seg(XN.modes.list().map(function (m) { return { value: m.id, label: XN.t(m.titleKey), icon: m.icon }; }), prefs.mode, function (v) { XN.router.goMode(v); }, XN.t("poc.mode"))));
        const levelGroup = pocGroup(XN.t("poc.level"), XN.ui.seg(["open", "restricted", "custom"].map(function (l) {
            return { value: l, label: XN.t("level." + l), disabled: allowed.indexOf(l) < 0, title: allowed.indexOf(l) < 0 ? XN.t("level.not_allowed", { mode: XN.t("mode." + mode) }) : XN.t("level.desc." + l) };
        }), prefs.level, function (v) { XN.state.set({ level: v }); }, XN.t("poc.level")));
        bar.appendChild(levelGroup);
        if (prefs.level === "custom") {
            const forced = mode === "vault";
            bar.appendChild(h("span.poc-sub",
                h("label", h("input", { type: "checkbox", checked: forced || prefs.custom.encrypted, disabled: forced, onchange: function (ev) { XN.state.set({ custom: Object.assign({}, XN.state.get("custom"), { encrypted: ev.target.checked }) }); } }), XN.t("level.encrypted")),
                h("label", h("input", { type: "checkbox", checked: prefs.custom.sensitive, onchange: function (ev) { XN.state.set({ custom: Object.assign({}, XN.state.get("custom"), { sensitive: ev.target.checked }) }); } }), XN.t("level.sensitive"))));
        }
        const extras = XN.pocbar.items();
        if (extras.length) {
                bar.appendChild(h("div.poc-extra", extras.map(function (it) { return it.build(); })));
        }
        return bar;
    }

    /* ---------- View rendering ---------- */
    function viewContext(view, route) {
        const mode = route.mode;
        viewLocal[view.id] = viewLocal[view.id] || {};
        return {
            route: route, params: route.params, mode: mode, data: XN.data.get(mode), el: refs.inner, local: viewLocal[view.id],
            refresh: function () { shell.renderView(); },
            go: function (hash) { XN.router.go(hash); },
        };
    }
    shell.renderView = function () {
        if (!XN.router.current || !refs.inner) { return; }
        const viewId = XN.router.current.viewId;
        const same = viewId === lastViewId;
        XN.scroll.around(viewId, function () { if (same) { XN.ui.keepFocus(drawView); } else { drawView(); } });
        paintReadOnly();
    };
    function drawView() {
        const route = XN.router.current;
        const view = XN.views.get(route.viewId);
        const inner = refs.inner;
        if (lastViewId !== route.viewId) { shell.setTopbarSlot(null); }
        XN.clear(inner);
        root.setAttribute("data-layout", view && view.layout === "full" ? "full" : "normal");
        inner.classList.toggle("wide", !!(view && view.wide));
        document.title = XN.windowTitle ? XN.windowTitle(route) : shell.baseName(route.mode) + " - xnote POC";
        if (!view) { inner.appendChild(XN.ui.coming(route)); return; }
        try {
            const out = view.render(viewContext(view, route));
            if (typeof out === "string") { inner.innerHTML = out; } else if (out) { inner.appendChild(out); }
        } catch (e) {
            console.error(e);
            inner.appendChild(h("div.callout.warn", h("b", XN.t("ui.view_error", { view: view.id })), h("pre", String(e && e.stack ? e.stack : e))));
        }
        lastViewId = route.viewId;
    }

    /* the router waits for the records of the mode (XN.store.load) before a render; a failure shows a retry button */
    shell.whenLoaded = function (mode, then) {
        if (!XN.store || XN.store.ready(mode)) { then(); return; }
        if (refs.inner) {
            XN.clear(refs.inner);
            refs.inner.appendChild(h("p.muted", { role: "status" }, XN.t("store.loading")));
        }
        (mode === "app" ? XN.store.loadAll() : XN.store.load(mode)).then(function () {
            if (XN.router.current && XN.router.current.mode === mode) { then(); }
        }, function (err) {
            if (!refs.inner || !XN.router.current || XN.router.current.mode !== mode) { return; }
            XN.clear(refs.inner);
            refs.inner.appendChild(h("div.callout.warn", { role: "alert" }, h("p", XN.t("store.load_error", { message: err && err.message ? err.message : String(err) })),
                h("button.btn", { type: "button", onclick: function () { shell.whenLoaded(mode, then); } }, XN.t("store.retry"))));
        });
    };

    /* ---------- Chrome (everything but the view) ---------- */
    shell.renderChrome = function () {
        if (!root) { return; }
        XN.scroll.keep(".sidebar-scroll", function () { XN.ui.keepFocus(drawChrome); });
    };
    function drawChrome() {
        const flags = XN.state.flags();
        root.setAttribute("data-sensitive", flags.sensitive ? "1" : "0");
        root.setAttribute("data-encrypted", flags.encrypted ? "1" : "0");
        root.setAttribute("data-rail", XN.state.get("sideRail") ? "1" : "0");
        const top = buildTopbar();
        const side = buildSidebar();
        const status = buildStatus();
        refs.topbar.replaceWith(top);
        refs.sidebar.replaceWith(side);
        refs.status.replaceWith(status);
        refs.topbar = top;
        fillSlot();
        refs.sidebar = side;
        refs.status = status;
        if (refs.skip) { refs.skip.textContent = XN.t("ui.skip"); }
        paintReadOnly();
        shell.renderPocbar();
    }
    shell.renderPocbar = function () {
        const bar = buildPocbar();
        if (refs.pocbar) { refs.pocbar.replaceWith(bar); } else { document.body.appendChild(bar); }
        refs.pocbar = bar;
        if (shell.pocObserver) { shell.pocObserver.disconnect(); shell.pocObserver.observe(bar); }
        shell.fitPocbar();
    };
    /* the content keeps a free band as high as the (fixed) toolbar, whatever its height */
    shell.fitPocbar = function () {
        if (refs.pocbar) { document.documentElement.style.setProperty("--poc-h", refs.pocbar.offsetHeight + "px"); }
    };

    shell.mount = function (el) {
        root = el;
        shell.applyPrefs();
        XN.clear(root);
        root.className = "app";
        refs.topbar = h("header");
        refs.sidebar = h("aside");
        refs.status = h("footer");
        refs.inner = h("div.content-inner");
        refs.content = h("main.content#main", { tabindex: "-1" }, refs.inner);
        root.appendChild(refs.topbar);
        root.appendChild(refs.sidebar);
        root.appendChild(refs.content);
        root.appendChild(refs.status);
        /* the first Tab stop: jump over the sidebar and the top bar (a real link would change the route) */
        refs.skip = h("a.skip-link", { href: "#main", onclick: function (ev) { ev.preventDefault(); refs.content.focus(); } });
        document.body.insertBefore(refs.skip, document.body.firstChild);
        watchReadOnly();
        document.addEventListener("click", refuseEdit, true);
        shell.renderChrome();

        XN.bus.on("route", function (ev) { shell.whenLoaded(ev.route.mode, function () { shell.renderChrome(); shell.renderView(); }); });
        XN.bus.on("pref", function (ev) {
            const c = ev.changed;
            shell.applyPrefs();
            if (c.indexOf("lang") >= 0) { XN.search.invalidate(); shell.renderChrome(); shell.renderView(); }
            else if (c.indexOf("sideRail") >= 0 || c.indexOf("navCollapsed") >= 0) { shell.renderChrome(); }
            else if (c.indexOf("mode") >= 0 || c.indexOf("level") >= 0 || c.indexOf("custom") >= 0) { shell.renderChrome(); XN.bus.emit("levelchange"); }
            else { shell.renderPocbar(); }
        });
        XN.bus.on("pocbar", shell.renderPocbar);
        window.addEventListener("resize", shell.fitPocbar);
        if (typeof ResizeObserver !== "undefined") { shell.pocObserver = new ResizeObserver(shell.fitPocbar); }
        document.addEventListener("click", function (ev) { if (refs.sidebar.classList.contains("open") && !refs.sidebar.contains(ev.target) && !ev.target.closest(".menu-btn")) { refs.sidebar.classList.remove("open"); } });
    };
})();
