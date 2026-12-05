/* xnote POC - application screens: settings frame. A locked base (encrypted, not decrypted) shows only what is allowed
   and blurs the rest behind an "unlock" button; an unlocked one has the sections General, Server, MCP, Protections,
   Appearance (each registered in XN.app.sections by its own file). Route: #/app/settings/<section>/<sub>/<baseId>.
   View: app.settings. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;
    const session = app.session;

    app.sections = app.sections || {};
    const ORDER = ["general", "server", "mcp", "protections", "sources", "author", "content", "appearance"];
    const TAB_ICON = { general: "settings", server: "globe", mcp: "bolt", protections: "shield", sources: "globe", author: "edit", content: "book", appearance: "sun" };

    /* settings of a base can only be edited once it is decrypted: open it here (no navigation), then redraw */
    function unlockHere(base, ctx) {
        app.askPassphrase(base, { onOpen: function () {
            session.baseId = base.id;
            XN.state.set({ mode: base.mode, level: base.level, custom: app.normalizeCustom(base.mode, base.custom) });
            session.unlockedId = base.id;
            ctx.refresh();
        } });
    }

    /* a section of a locked base: a blurred placeholder panel with an unlock button on top */
    function lockedCard(title, ctx, base) {
        return h("section.panel.app-locked", { "aria-label": title },
            h("div.app-locked-body", { "aria-hidden": "true" }, h("h2", title), h("div.app-skeleton", h("i"), h("i"), h("i"), h("i.short"))),
            h("div.app-locked-over", XN.icon("lock"), h("b", title), h("span.muted.small", XN.t("app.set.locked_card")),
                h("button.btn.primary.sm", { type: "button", onclick: function () { unlockHere(base, ctx); } }, XN.icon("unlock"), XN.t("app.set.unlock"))));
    }

    function aboutPanel(base) {
        const inst = app.installOf(base);
        return XN.ui.panel({ title: XN.t("app.set.about.title"), icon: "info" },
            h("p.muted.small", XN.t("app.set.about.note")),
            XN.ui.props([
                { k: XN.t("app.set.about.listed"), v: h("span.cluster", app.label(base), app.clearMark(base)) },
                { k: XN.t("app.set.about.level"), v: XN.ui.levelBadge(base.level) },
                { k: XN.t("app.set.about.install"), v: inst ? inst.path : "-", mono: true, copy: !!inst },
                { k: XN.t("app.set.about.folder"), v: base.folder, mono: true, copy: true },
                { k: XN.t("app.set.about.size"), v: base.size },
                { k: XN.t("app.set.about.opened"), v: XN.i18n.date(base.opened, "short") }]));
    }

    /* the page frame of the settings: the base on the eyebrow, "Settings" as the title, the level badges on the right */
    function frame(o) {
        const spec = { eyebrow: o.sub, title: XN.t("app.set.title"), lead: o.lead, secondary: o.actions };
        return XN.ui.page.apply(null, [spec].concat(Array.prototype.slice.call(arguments, 1)));
    }

    function lockedView(ctx, base) {
        return frame({ sub: h("span.cluster", XN.icon("lock"), app.label(base)), lead: XN.t("app.set.lead_locked"),
            actions: [{ label: XN.t("app.nav.bases"), icon: "database", href: XN.router.href("app.picker") }, { label: XN.t("app.set.unlock"), icon: "unlock", primary: true, onClick: function () { unlockHere(base, ctx); } }] },
            app.settingsFilter(ctx, base, ["content", "appearance"]),
            h("div.callout.warn", h("b", XN.t("app.set.locked_title")), h("p", XN.t("app.set.locked_text"))),
            aboutPanel(base),
            h("div.app-two",
                lockedCard(XN.t("app.set.tab.general"), ctx, base), lockedCard(XN.t("app.set.tab.server"), ctx, base),
                lockedCard(XN.t("app.set.tab.mcp"), ctx, base), lockedCard(XN.t("app.set.tab.protections"), ctx, base)),
            lockedCard(XN.t("app.set.tab.sources"), ctx, base),
            app.sections.content(ctx, base, null),
            app.sections.appearance(ctx, base, null));
    }

    /* ---------- General ---------- */
    /* the listing form: the alias is required (3 to 24 characters), the custom name is optional (at most 40): checked while typing */
    function listingPanel(ctx, base) {
        const alias = h("input", { type: "text", value: base.alias || "", maxlength: "40", autocomplete: "off" });
        const disp = h("input", { type: "text", value: base.display || "", placeholder: XN.t("app.install.name.display_ph"), maxlength: "60", autocomplete: "off" });
        const aliasField = XN.ui.field(XN.t("app.install.name.alias"), alias, { help: XN.t("app.set.help.alias"), required: true });
        const dispField = XN.ui.field(XN.t("app.install.name.display") + " (" + XN.t("app.set.optional") + ")", disp, { help: XN.t("app.set.help.display") });
        const save = h("button.btn.primary", { type: "button" }, XN.icon("check"), XN.t("ui.save"));
        function aliasError() { const v = alias.value.trim(); return v.length < 3 ? XN.t("app.set.err.alias_short") : v.length > 24 ? XN.t("app.set.err.alias_long") : ""; }
        function dispError() { return disp.value.trim().length > 40 ? XN.t("app.set.err.display_long") : ""; }
        function draw() {
            const ea = aliasError(), ed = dispError();
            aliasField.setError(ea);
            dispField.setError(ed);
            save.disabled = !!(ea || ed);
        }
        alias.addEventListener("input", draw);
        disp.addEventListener("input", draw);
        save.addEventListener("click", function () {
            if (aliasError() || dispError()) { return; }
            base.alias = alias.value.trim() || base.alias;
            base.display = disp.value.trim() || undefined;
            XN.ui.toast(XN.t("app.set.saved"));
            ctx.refresh();
        });
        draw();
        return XN.ui.panel({ title: XN.t("app.set.gen.listing"), icon: "eye", footer: [app.clearMark(base), h("span.grow"), save] },
            h("p.muted.small", XN.t("app.set.gen.listing_note")),
            h("div.callout.warn", h("b", XN.t("app.install.name.display_warn_title")), h("p", XN.t("app.install.name.display_warn"))),
            h("div.stack-l", aliasField.el, dispField.el));
    }

    app.sections.general = function (ctx, base) {
        const flags = app.baseFlags(base);
        const inst = app.installOf(base);
        const panels = [XN.ui.panel({ title: XN.t("app.set.gen.title"), icon: "settings",
            actions: [flags.encrypted ? { label: XN.t("app.palette.lock"), icon: "lock", onClick: app.lockCurrent } : null,
                { label: XN.t("app.set.gen.backup"), icon: "archive", onClick: function () { app.exportArchive(inst, { only: base.id }); } }].filter(Boolean) },
            XN.ui.props([
                { k: XN.t("app.set.gen.name"), v: base.name },
                { k: XN.t("app.set.gen.mode"), v: h("span.cluster", XN.icon(app.modeIcon(base.mode)), app.modeName(base.mode), XN.ui.tag(XN.t("app.set.gen.fixed"))) },
                { k: XN.t("app.set.gen.level"), v: h("span.cluster", XN.ui.levelBadge(base.level), XN.t("app.install.level.eff", { encrypted: XN.t(flags.encrypted ? "app.yes" : "app.no"), sensitive: XN.t(flags.sensitive ? "app.yes" : "app.no") })) },
                { k: XN.t("app.set.gen.install"), v: inst ? inst.path : "-", mono: true, copy: !!inst },
                { k: XN.t("app.set.gen.os"), v: inst ? app.osLabel(inst.os) : "-" },
                { k: XN.t("app.set.gen.size"), v: base.size },
                { k: XN.t("app.set.gen.history"), v: XN.t("app.set.gen.history_value", { n: 214 }) },
                { k: XN.t("app.set.gen.version"), v: app.data().version, mono: true }]),
            h("p.muted.small", XN.t("app.set.gen.mode_note")))];
        if (flags.encrypted) { panels.push(listingPanel(ctx, base)); }
        /* the destructive action is alone, at the end, in a red panel, and always confirmed */
        panels.push(XN.ui.panel({ title: XN.t("app.set.gen.danger"), icon: "alert", tone: "danger", footer: [h("span.grow"), XN.ui.action({ label: XN.t("app.set.gen.purge"), icon: "trash", danger: true, onClick: function () {
            XN.ui.confirmDanger(XN.t("app.set.gen.purge"), XN.t("app.set.gen.purge_text"), function () { XN.ui.toast(XN.t("app.set.gen.purged")); }, XN.t("app.set.gen.purge"));
        } })] }, h("p.muted.small", XN.t("app.set.gen.purge_lead"))));
        return h("div.stack-l", panels);
    };

    /* ---------- Appearance: the existing preferences (theme, language) ---------- */
    app.sections.appearance = function (ctx) {
        const prefs = XN.state.all();
        return XN.ui.panel({ title: XN.t("app.set.tab.appearance"), icon: "sun" },
            h("p.muted.small", XN.t("app.set.app.note")),
            h("div.app-two",
                XN.ui.field(XN.t("poc.theme"), XN.ui.seg([{ value: "light", label: XN.t("app.set.app.light"), icon: "sun" }, { value: "dark", label: XN.t("app.set.app.dark") }], prefs.theme, function (v) { XN.state.set({ theme: v }); ctx.refresh(); }, XN.t("poc.theme")), { help: XN.t("app.set.help.theme") }),
                XN.ui.field(XN.t("poc.lang"), XN.ui.seg([{ value: "en", label: "English" }, { value: "fr", label: "Français" }], prefs.lang, function (v) { XN.state.set({ lang: v }); }, XN.t("poc.lang")), { help: XN.t("app.set.help.lang") })));
    };

    /* every other screen of the main app is neutral too */
    XN.bus.on("route", function (ev) {
        const route = ev && ev.route;
        const root = document.getElementById("app");
        if (!root || !route) { return; }
        if (route.mode !== "app") { root.removeAttribute("data-xn-neutral"); } else if (route.viewId !== "app.settings") { root.setAttribute("data-xn-neutral", "1"); }
    });

    /* a jump from the filter: mark the setting once the page is drawn */
    function markHit(ctx, root) {
        const label = ctx.local.hit;
        if (!label) { return root; }
        ctx.local.hit = null;
        setTimeout(function () { app.markSetting(root.querySelector(".split2-main") || root, label); }, 0);
        return root;
    }

    XN.views.register("app.settings", {
        titleKey: "app.nav.settings", icon: "settings", section: "app", order: 10, nav: true,
        render: function (ctx) {
            if (XN.install && XN.install.real()) { return XN.install.settingsView(ctx); } // a real server: the real settings of the base (26-base-settings.js)
            const base = ctx.params[2] ? (app.findBase(ctx.params[2]) || app.currentBase()) : app.currentBase();
            /* a locked base must not show the name of another base in the top bar */
            const shown = app.isUnlocked(base) && base === app.currentBase();
            const root = document.getElementById("app");
            if (root) { if (shown) { root.removeAttribute("data-xn-neutral"); } else { root.setAttribute("data-xn-neutral", "1"); } }
            if (!app.isUnlocked(base)) { return markHit(ctx, lockedView(ctx, base)); }
            const id = ORDER.indexOf(ctx.params[0]) >= 0 ? ctx.params[0] : "general";
            const sub = ctx.params[1] && ctx.params[1] !== "-" ? ctx.params[1] : "";
            const pending = app.pendingProposals(base);
            /* the categories, in a sidebar: one row each, the current one marked */
            const nav = XN.ui.nav({ label: XN.t("app.set.title"), sections: [{ items: ORDER.map(function (s) {
                return { icon: TAB_ICON[s], label: XN.t("app.set.tab." + s), active: s === id, href: XN.router.href("app.settings", s, "-", base.id),
                    badge: s === "mcp" && pending ? XN.ui.tag(String(pending), "warn") : null };
            }) }] });
            const flags = app.baseFlags(base);
            return markHit(ctx, h("div.app-settings", frame({ sub: base.name, lead: XN.t(["author", "content", "appearance"].indexOf(id) >= 0 ? "app.set.lead_app" : "app.set.lead"),
                actions: [XN.ui.levelBadge(base.level), flags.sensitive ? h("span.badge.warn", XN.icon("fingerprint"), XN.t("level.sensitive_badge")) : null].filter(Boolean) },
                app.settingsFilter(ctx, base, ORDER),
                XN.ui.split({ sideWidth: "200px", side: nav, main: app.sections[id](Object.assign({}, ctx, { sub: sub }), base, app.settingsOf(base)) }))));
        },
    });
})();
