/* xnote POC - application settings: "Author / editor" and "Content languages" (preferences of the whole app, not of one
   base) and the "/" filter over every setting (label, description, keywords), which jumps to the section and marks it.
   State keys: author.default, content.defaultLang, content.langs, content.fallback, content.untranslatedTags. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;
    const MAX_AUTHOR = 40;
    const MAX_HITS = 12;

    function pref(key, fallback) { const v = XN.state.get(key); return v === undefined || v === null || v === "" ? fallback : v; }
    function save(key, value) { const patch = {}; patch[key] = value; XN.state.set(patch); }

    app.authorDefault = function () { return String(pref("author.default", "Anonymous")).trim() || "Anonymous"; };
    app.contentPrefs = function () {
        const defaultLang = pref("content.defaultLang", "en");
        return {
            defaultLang: defaultLang,
            langs: app.contentLangs(XN.state.get("content.langs"), defaultLang),
            fallback: app.FALLBACKS.indexOf(pref("content.fallback", "default")) >= 0 ? pref("content.fallback", "default") : "default",
            tags: XN.state.get("content.untranslatedTags") !== false,
        };
    };
    function langName(id) { const l = app.CONTENT_LANGS.filter(function (x) { return x.id === id; })[0]; return l ? l.name : id; }

    /* ---------- Author / editor ---------- */
    app.sections.author = function () {
        const input = h("input", { type: "text", value: app.authorDefault(), maxlength: "60", autocomplete: "off", "data-focus": "author.default" });
        const field = XN.ui.field(XN.t("app.set.author.field"), input, { help: XN.t("app.set.author.help") });
        const preview = h("b", app.authorDefault());
        function apply() {
            const v = input.value.trim();
            field.setError(v.length > MAX_AUTHOR ? XN.t("app.set.err.display_long") : "");
            if (v.length > MAX_AUTHOR) { return; }
            save("author.default", v || "Anonymous");
            preview.textContent = app.authorDefault();
        }
        input.addEventListener("input", apply);
        return XN.ui.panel({ title: XN.t("app.set.tab.author"), icon: "edit",
            footer: [h("span.muted.small", XN.t("app.set.author.preview")), preview, h("span.grow"),
                XN.ui.action({ label: XN.t("app.set.author.reset"), icon: "refresh", sm: true, onClick: function () { input.value = "Anonymous"; apply(); } })] },
            h("div.stack-l", h("p.muted.small", XN.t("app.set.appwide")), field));
    };

    /* ---------- Content languages ---------- */
    /* what a reader asking `wanted` gets from a page written in `available`: {lang | null, translated} */
    app.resolveContent = function (available, wanted, defaultLang, fallback) {
        if (available.indexOf(wanted) >= 0) { return { lang: wanted, translated: true }; }
        if (fallback === "hide") { return { lang: null, translated: false }; }
        if (available.indexOf(defaultLang) >= 0) { return { lang: defaultLang, translated: false }; }
        return { lang: fallback === "any" && available.length ? available[0] : null, translated: false };
    };

    app.sections.content = function (ctx) {
        const p = app.contentPrefs();
        const redraw = function () { app.keepFocus(function () { ctx.refresh(); }); };
        const select = h("select", { "aria-label": XN.t("app.set.content.default"), onchange: function (ev) {
            save("content.defaultLang", ev.target.value);
            save("content.langs", app.contentLangs(p.langs, ev.target.value));
            redraw();
        } }, p.langs.map(function (id) { return h("option", { value: id, selected: id === p.defaultLang }, langName(id)); }));
        const boxes = app.CONTENT_LANGS.map(function (l) {
            const isDefault = l.id === p.defaultLang;
            return h("label.app-switch", h("input", { type: "checkbox", "data-focus": "lang:" + l.id, checked: p.langs.indexOf(l.id) >= 0, disabled: isDefault, onchange: function (ev) {
                const next = ev.target.checked ? p.langs.concat(l.id) : p.langs.filter(function (x) { return x !== l.id; });
                save("content.langs", app.contentLangs(next, p.defaultLang));
                redraw();
            } }), h("span", h("b", l.name), isDefault ? h("small", XN.t("app.set.content.is_default")) : null));
        });
        const fallback = app.radios(XN.t("app.set.content.fallback"), app.FALLBACKS.map(function (f) {
            return app.optTile({ title: XN.t("app.set.content.fb." + f), text: XN.t("app.set.content.fb." + f + "_text"), on: p.fallback === f, onClick: function () { save("content.fallback", f); redraw(); } });
        }));
        const tags = h("label.app-switch", h("input", { type: "checkbox", "data-focus": "content.tags", checked: p.tags, onchange: function (ev) { save("content.untranslatedTags", ev.target.checked); redraw(); } }),
            h("span", h("b", XN.t("app.set.content.tags")), h("small", XN.t("app.set.content.tags_note"))));
        /* a page written in the default language only, read in another one */
        const other = p.langs.filter(function (id) { return id !== p.defaultLang; })[0] || (p.defaultLang === "en" ? "fr" : "en");
        const got = app.resolveContent([p.defaultLang], other, p.defaultLang, p.fallback);
        const preview = h("div.callout.app-set-preview",
            h("span", XN.t("app.set.content.preview", { source: langName(p.defaultLang), wanted: langName(other) })), " ",
            h("b", got.lang ? XN.t("app.set.content.preview_shown", { lang: langName(got.lang) }) : XN.t("app.set.content.preview_hidden")), " ",
            got.lang && p.tags ? XN.ui.tag(XN.t("app.set.content.untranslated"), "warn") : null);
        return h("div.stack-l",
            XN.ui.panel({ title: XN.t("app.set.content.langs_title"), icon: "globe" },
                h("p.muted.small", XN.t("app.set.appwide")),
                h("div.app-two",
                    XN.ui.field(XN.t("app.set.content.ui"), XN.ui.seg([{ value: "en", label: "English" }, { value: "fr", label: "Français" }], XN.state.get("lang"), function (v) { XN.state.set({ lang: v }); }, XN.t("app.set.content.ui")), { help: XN.t("app.set.content.ui_help") }),
                    XN.ui.field(XN.t("app.set.content.default"), select, { help: XN.t("app.set.content.default_help") })),
                XN.ui.section(XN.t("app.set.content.available"), null, h("div.app-langs", boxes))),
            XN.ui.panel({ title: XN.t("app.set.content.missing"), icon: "info" }, h("div.stack-l", fallback, tags, preview)));
    };

    /* ---------- The filter over every setting ---------- */
    /* [section, label key, description key | null, keywords (both languages, never shown), sub tab] */
    const INDEX = [
        ["general", "app.set.gen.name", null, "base name nom"],
        ["general", "app.set.gen.mode", "app.set.gen.mode_note", "application notebook profiler vault"],
        ["general", "app.set.gen.level", null, "encrypted sensitive open restricted chiffre niveau"],
        ["general", "app.set.gen.install", null, "path folder dossier chemin emplacement"],
        ["general", "app.set.gen.size", null, "disk space taille poids"],
        ["general", "app.set.gen.history", null, "versions undo historique"],
        ["general", "app.set.gen.version", null, "release update"],
        ["general", "app.set.gen.backup", null, "export copy sauvegarde"],
        ["general", "app.install.name.alias", "app.set.help.alias", "listing label nom affiche", null, "encrypted"],
        ["general", "app.install.name.display", "app.set.help.display", "listing clear text clair", null, "encrypted"],
        ["general", "app.set.gen.purge", "app.set.gen.purge_text", "delete wipe history supprimer effacer"],
        ["server", "app.srv.title", null, "sync lan tailscale network reseau serveur synchro"],
        ["server", "app.srv.pairing", null, "code phone device appairage telephone"],
        ["server", "app.srv.devices", null, "revoke paired appareils revoquer"],
        ["mcp", "app.mcp.title", null, "ai assistant ia endpoint", "setup"],
        ["mcp", "app.mcp.port", null, "network reseau", "setup"],
        ["mcp", "app.mcp.modes", null, "read write propose full lecture ecriture", "setup"],
        ["mcp", "app.mcp.author", "app.mcp.author_help", "signature tag auteur ia", "setup"],
        ["mcp", "app.mcp.log", null, "calls history journal appels", "log"],
        ["protections", "app.prot.panic", "app.prot.panic_text", "wipe key urgence effacement"],
        ["protections", "app.prot.usb", "app.prot.usb_text", "unplug cle debranchement"],
        ["protections", "app.prot.server", "app.prot.server_text", "lost heartbeat perdu"],
        ["protections", "app.prot.screen", "app.prot.screen_text", "lock session verrouillage ecran"],
        ["protections", "app.prot.idle", "app.prot.idle_text", "inactivity timeout minutes inactivite delai"],
        ["protections", "app.prot.duress", null, "decoy passphrase contrainte leurre"],
        ["protections", "app.prot.failures", null, "attempts self destruct essais autodestruction"],
        ["sources", "app.src.route.title", null, "tor socks proxy direct route reseau"],
        ["sources", "app.src.searx.title", null, "searxng web search recherche instance"],
        ["sources", "app.src.list.title", null, "osint lookups sources"],
        ["sources", "app.src.keys.title", null, "api key token cle"],
        ["sources", "app.src.tools.title", null, "external binaries outils"],
        ["sources", "app.src.log.title", null, "runs journal executions"],
        ["author", "app.set.author.field", "app.set.author.help", "editor name anonymous editeur auteur anonyme signature"],
        ["content", "app.set.content.ui", "app.set.content.ui_help", "interface language english francais langue"],
        ["content", "app.set.content.default", "app.set.content.default_help", "translation language langue traduction"],
        ["content", "app.set.content.available", null, "languages german spanish italian langues"],
        ["content", "app.set.content.fallback", null, "missing translation repli traduction manquante"],
        ["content", "app.set.content.tags", "app.set.content.tags_note", "badge not translated non traduit"],
        ["appearance", "poc.theme", "app.set.help.theme", "dark light sombre clair couleur"],
        ["appearance", "poc.lang", "app.set.help.lang", "language english francais langue"],
    ];

    /* the entries of the sections shown (and of the base: some exist only when it is encrypted) */
    app.settingsEntries = function (sections, base) {
        const enc = !!base && app.isEncrypted(base);
        return INDEX.filter(function (e) { return sections.indexOf(e[0]) >= 0 && (e[5] !== "encrypted" || enc); }).map(function (e) {
            return { section: e[0], key: e[1], label: XN.t(e[1]), desc: e[2] ? XN.t(e[2]) : "", keywords: e[3], sub: e[4] || null, tab: XN.t("app.set.tab." + e[0]) };
        });
    };
    app.settingsSearch = function (query, entries) {
        if (!String(query || "").trim()) { return []; }
        const fields = ["label", "keywords", "tab", "desc"].map(function (k) { return { key: k === "label" ? "title" : k === "desc" ? "body" : "keywords", get: function (e) { return e[k]; } }; });
        const found = XN.search.filter ? XN.search.filter(entries, query, { fields: fields }) : app.matchItems(entries, query, fields);
        return found.slice(0, MAX_HITS);
    };

    /* open the section of a setting; the view marks it once drawn (app.markSetting) */
    app.gotoSetting = function (ctx, entry, base) {
        const href = XN.router.href("app.settings", entry.section, entry.sub || "-", base.id);
        ctx.local.hit = entry.label;
        if (XN.router.current && XN.router.current.hash === href) { ctx.refresh(); } else { XN.router.go(href); }
    };
    app.markSetting = function (root, label) {
        const all = root.querySelectorAll("dt, h2, h3, h4, b, th, label > span, .field > span, button");
        let found = null;
        for (let i = 0; i < all.length && !found; i += 1) {
            const text = all[i].textContent.replace(/\s*\*$/, "").trim();
            if (text === label || text.indexOf(label + " (") === 0) { found = all[i]; }
        }
        if (!found) { return null; }
        const box = found.closest(".prop, .field, tr, label, .panel") || found;
        box.classList.add("app-hit");
        if (box.scrollIntoView) { box.scrollIntoView({ block: "center" }); }
        let target = box.querySelector("input, select, textarea, button, [role=radio]");
        if (!target) { box.setAttribute("tabindex", "-1"); target = box; }
        if (target.focus) { target.focus(); }
        return box;
    };

    app.settingsFilter = function (ctx, base, sections) {
        const entries = app.settingsEntries(sections, base);
        const list = h("div.app-set-hits", { role: "listbox", "aria-label": XN.t("app.set.filter.results"), id: "app-set-hits", hidden: true });
        let hits = [];
        let at = 0;
        let input = null;
        function marked(text, query) {
            const ranges = XN.search.ranges ? XN.search.ranges(query, text) : [];
            return ranges.length ? XN.search.markNodes(text, ranges) : text;
        }
        function paint() {
            Array.prototype.forEach.call(list.querySelectorAll("[role=option]"), function (el, i) {
                el.classList.toggle("kb-active", i === at);
                el.setAttribute("aria-selected", i === at ? "true" : "false");
                if (i === at && el.scrollIntoView) { el.scrollIntoView({ block: "nearest" }); }
            });
            if (input) { input.setAttribute("aria-activedescendant", hits.length ? "app-set-hit-" + at : ""); }
        }
        function draw(query) {
            hits = app.settingsSearch(query, entries);
            at = 0;
            XN.clear(list);
            list.hidden = !String(query || "").trim();
            if (!list.hidden && !hits.length) { list.appendChild(h("p.muted.small.app-pad", XN.t("ui.no_results"))); }
            hits.forEach(function (e, i) {
                list.appendChild(h("div.app-set-hit", { role: "option", id: "app-set-hit-" + i, "data-section": e.section, onclick: function () { app.gotoSetting(ctx, e, base); } },
                    h("b", marked(e.label, query)), XN.ui.tag(e.tab), e.desc ? h("span.muted.xs", marked(e.desc, query)) : null));
            });
            paint();
        }
        const field = XN.ui.searchField({ complete: false, placeholder: XN.t("app.set.filter.ph"), label: XN.t("app.set.filter.ph"), onInput: draw });
        input = field.querySelector("input");
        input.setAttribute("aria-controls", "app-set-hits");
        input.addEventListener("keydown", function (ev) {
            const to = ev.key === "Home" || ev.key === "End" ? -1 : app.listMove(ev.key, at, hits.length);
            if (to >= 0) { at = to; paint(); }
            else if (ev.key === "Enter" && hits[at]) { app.gotoSetting(ctx, hits[at], base); }
            else if (ev.key === "Escape" && input.value) { input.value = ""; draw(""); }
            else { return; }
            ev.preventDefault();
            ev.stopPropagation();
        });
        return h("div.app-set-filter", { role: "search" }, field, h("span.muted.xs", h("kbd", "/"), " ", XN.t("app.set.filter.hint")), list);
    };

    /* "/" on the settings screen focuses this filter instead of the palette (Ctrl+K keeps the palette) */
    if (XN.palette && XN.palette.claimSlash) {
        XN.palette.claimSlash("app.settings", function () {
            const input = document.querySelector(".app-set-filter input");
            if (!input) { return false; }
            input.focus();
            if (input.select) { input.select(); }
            return true;
        });
    }
    /* the two new categories in the palette */
    if (XN.palette && XN.palette.addSource) {
        XN.palette.addSource(function () {
            return ["author", "content"].map(function (s) {
                return { id: "set:" + s, section: "settings", title: XN.t("app.set.tab." + s), icon: "settings", meta: XN.t("app.set.title"), route: XN.router.href("app.settings", s), tags: [] };
            });
        });
    }
})();
