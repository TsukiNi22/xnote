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
    const ORDER = ["general", "server", "mcp", "protections", "sources", "appearance"];
    const TAB_ICON = { general: "settings", server: "globe", mcp: "bolt", protections: "shield", sources: "globe", appearance: "sun" };

    /* settings of a base can only be edited once it is decrypted: open it here (no navigation), then redraw */
    function unlockHere(base, ctx) {
        app.askPassphrase(base, { onOpen: function () {
            session.baseId = base.id;
            XN.state.set({ mode: base.mode, level: base.level, custom: app.normalizeCustom(base.mode, base.custom) });
            session.unlockedId = base.id;
            ctx.refresh();
        } });
    }

    function lockedCard(title, ctx, base) {
        return h("section.card.app-locked", { "aria-label": title },
            h("div.app-locked-body", { "aria-hidden": "true" }, h("h2", title), h("div.app-skeleton", h("i"), h("i"), h("i"), h("i.short"))),
            h("div.app-locked-over", XN.icon("lock"), h("b", title), h("span.muted.small", XN.t("app.set.locked_card")),
                h("button.btn.primary.sm", { type: "button", onclick: function () { unlockHere(base, ctx); } }, XN.icon("unlock"), XN.t("app.set.unlock"))));
    }

    function aboutCard(base) {
        const inst = app.installOf(base);
        const dl = h("dl.kv",
            h("dt", XN.t("app.set.about.listed")), h("dd.cluster", app.label(base), app.clearMark(base)),
            h("dt", XN.t("app.set.about.level")), h("dd", XN.ui.levelBadge(base.level)),
            h("dt", XN.t("app.set.about.install")), h("dd", h("code", inst ? inst.path : "-")),
            h("dt", XN.t("app.set.about.folder")), h("dd", h("code", base.folder)),
            h("dt", XN.t("app.set.about.size")), h("dd", base.size),
            h("dt", XN.t("app.set.about.opened")), h("dd", XN.i18n.date(base.opened, "short")));
        return XN.ui.card(XN.t("app.set.about.title"), h("div.stack-l", h("p.muted.small", XN.t("app.set.about.note")), dl));
    }

    /* "Settings" stays the title; the base it applies to is a smaller subtitle */
    function header(o) {
        const head = XN.ui.pageHeader({ title: o.title, lead: o.lead, actions: o.actions });
        head.querySelector("h1").after(h("p.app-sub", o.sub));
        return head;
    }

    function lockedView(ctx, base) {
        return h("div",
            header({ title: XN.t("app.set.title"), sub: [XN.icon("lock"), app.label(base)], lead: XN.t("app.set.lead_locked"),
                actions: [h("button.btn.primary", { type: "button", onclick: function () { unlockHere(base, ctx); } }, XN.icon("unlock"), XN.t("app.set.unlock")),
                    h("a.btn", { href: XN.router.href("app.picker") }, XN.icon("database"), XN.t("app.nav.bases"))] }),
            h("div.callout.warn", h("b", XN.t("app.set.locked_title")), h("p", XN.t("app.set.locked_text"))),
            aboutCard(base),
            lockedCard(XN.t("app.set.tab.general"), ctx, base), lockedCard(XN.t("app.set.tab.server"), ctx, base),
            lockedCard(XN.t("app.set.tab.mcp"), ctx, base), lockedCard(XN.t("app.set.tab.protections"), ctx, base), lockedCard(XN.t("app.set.tab.sources"), ctx, base),
            app.sections.appearance(ctx, base, null));
    }

    /* ---------- General ---------- */
    app.sections.general = function (ctx, base) {
        const flags = app.baseFlags(base);
        const inst = app.installOf(base);
        const kv = h("dl.kv",
            h("dt", XN.t("app.set.gen.name")), h("dd", base.name),
            h("dt", XN.t("app.set.gen.mode")), h("dd.cluster", XN.icon(app.modeIcon(base.mode)), app.modeName(base.mode), XN.ui.badge(XN.t("app.set.gen.fixed"))),
            h("dt", XN.t("app.set.gen.level")), h("dd.cluster", XN.ui.levelBadge(base.level), XN.t("app.install.level.eff", { encrypted: XN.t(flags.encrypted ? "app.yes" : "app.no"), sensitive: XN.t(flags.sensitive ? "app.yes" : "app.no") })),
            h("dt", XN.t("app.set.gen.install")), h("dd", h("code", inst ? inst.path : "-")),
            h("dt", XN.t("app.set.gen.os")), h("dd", inst ? app.osLabel(inst.os) : "-"),
            h("dt", XN.t("app.set.gen.size")), h("dd", base.size),
            h("dt", XN.t("app.set.gen.history")), h("dd", XN.t("app.set.gen.history_value", { n: 214 })),
            h("dt", XN.t("app.set.gen.version")), h("dd", app.data().version));
        const cards = [XN.ui.card(XN.t("app.set.gen.title"), h("div.stack-l", kv,
            h("div.callout", XN.t("app.set.gen.mode_note")),
            h("div.cluster",
                flags.encrypted ? h("button.btn", { type: "button", onclick: app.lockCurrent }, XN.icon("lock"), XN.t("app.palette.lock")) : null,
                h("button.btn", { type: "button", onclick: function () { XN.ui.toast(XN.t("app.set.gen.backup_done")); } }, XN.icon("download"), XN.t("app.set.gen.backup")),
                h("button.btn", { type: "button", onclick: function () { XN.ui.confirm(XN.t("app.set.gen.purge"), XN.t("app.set.gen.purge_text"), function () { XN.ui.toast(XN.t("app.set.gen.purged")); }); } }, XN.icon("trash"), XN.t("app.set.gen.purge")))))];
        if (flags.encrypted) {
            const alias = h("input", { type: "text", value: base.alias || "", "aria-label": XN.t("app.install.name.alias"), style: { width: "100%" } });
            const disp = h("input", { type: "text", value: base.display || "", placeholder: XN.t("app.install.name.display_ph"), "aria-label": XN.t("app.install.name.display"), style: { width: "100%" } });
            cards.push(XN.ui.card(XN.t("app.set.gen.listing"), h("div.stack-l",
                h("p.muted.small", XN.t("app.set.gen.listing_note")),
                h("div.callout.warn", h("b", XN.t("app.install.name.display_warn_title")), h("p", XN.t("app.install.name.display_warn"))),
                XN.ui.field(XN.t("app.install.name.alias"), alias), XN.ui.field(XN.t("app.install.name.display") + " (" + XN.t("app.set.optional") + ")", disp),
                h("div.cluster", h("button.btn.primary", { type: "button", onclick: function () {
                    base.alias = alias.value.trim() || base.alias;
                    base.display = disp.value.trim() || undefined;
                    XN.ui.toast(XN.t("app.set.saved"));
                    ctx.refresh();
                } }, XN.icon("check"), XN.t("ui.save")), app.clearMark(base)))));
        }
        return h("div", cards);
    };

    /* ---------- Appearance: the existing preferences (style, theme, language) ---------- */
    app.sections.appearance = function (ctx) {
        const prefs = XN.state.all();
        return XN.ui.card(XN.t("app.set.tab.appearance"), h("div.stack-l",
            h("p.muted.small", XN.t("app.set.app.note")),
            h("div.cols-2",
                XN.ui.field(XN.t("poc.style"), XN.ui.seg(XN.state.STYLES.map(function (s) { return { value: s, label: XN.t("style." + s) }; }), prefs.style, function (v) { XN.state.set({ style: v }); ctx.refresh(); }, XN.t("poc.style"))),
                XN.ui.field(XN.t("poc.theme"), XN.ui.seg([{ value: "light", label: XN.t("app.set.app.light"), icon: "sun" }, { value: "dark", label: XN.t("app.set.app.dark") }], prefs.theme, function (v) { XN.state.set({ theme: v }); ctx.refresh(); }, XN.t("poc.theme"))),
                XN.ui.field(XN.t("poc.lang"), XN.ui.seg([{ value: "en", label: "English" }, { value: "fr", label: "Français" }], prefs.lang, function (v) { XN.state.set({ lang: v }); }, XN.t("poc.lang"))))));
    };

    /* every other screen of the main app is neutral too */
    XN.bus.on("route", function (ev) {
        const route = ev && ev.route;
        const root = document.getElementById("app");
        if (!root || !route) { return; }
        if (route.mode !== "app") { root.removeAttribute("data-xn-neutral"); } else if (route.viewId !== "app.settings") { root.setAttribute("data-xn-neutral", "1"); }
    });

    XN.views.register("app.settings", {
        titleKey: "app.nav.settings", icon: "settings", section: "app", order: 10, nav: true,
        render: function (ctx) {
            const base = ctx.params[2] ? (app.findBase(ctx.params[2]) || app.currentBase()) : app.currentBase();
            /* a locked base must not show the name of another base in the top bar */
            const shown = app.isUnlocked(base) && base === app.currentBase();
            const root = document.getElementById("app");
            if (root) { if (shown) { root.removeAttribute("data-xn-neutral"); } else { root.setAttribute("data-xn-neutral", "1"); } }
            if (!app.isUnlocked(base)) { return lockedView(ctx, base); }
            const id = ORDER.indexOf(ctx.params[0]) >= 0 ? ctx.params[0] : "general";
            const sub = ctx.params[1] && ctx.params[1] !== "-" ? ctx.params[1] : "";
            const tabs = XN.ui.tabs(ORDER.map(function (s) {
                return { value: s, label: XN.t("app.set.tab." + s), icon: TAB_ICON[s] };
            }), id, function (v) { XN.router.go(XN.router.href("app.settings", v, "-", base.id)); });
            const flags = app.baseFlags(base);
            return h("div.app-settings",
                header({ title: XN.t("app.set.title"), sub: [base.name], lead: XN.t("app.set.lead"),
                    actions: [XN.ui.levelBadge(base.level), flags.sensitive ? h("span.badge.warn", XN.icon("fingerprint"), XN.t("level.sensitive_badge")) : null] }),
                tabs, app.sections[id](Object.assign({}, ctx, { sub: sub }), base, app.settingsOf(base)));
        },
    });
})();
