/* xnote POC - preferences / demo switches state. Persisted in localStorage (try / catch: file:// may refuse it).
   Prefs: theme, lang, mode, level, custom {encrypted, sensitive}, pocCollapsed, sideRail (icon-only sidebar), navCollapsed (sidebar sections folded). The look is Graphite only
   (a stored old `style` pref is ignored).
   Changing a pref emits "pref" ({changed: [...]}) and "pref:<name>" on XN.bus. */
(function () {
    "use strict";

    const XN = window.XN;
    const KEY = "xnote-poc-prefs";

    function systemTheme() {
        try { return window.matchMedia("(prefers-color-scheme: dark)").matches ? "dark" : "light"; } catch (e) { return "light"; }
    }
    const defaults = {
        theme: systemTheme(),
        lang: /^fr/i.test(navigator.language || "") ? "fr" : "en",
        mode: "notebook",
        level: "open",
        custom: { encrypted: false, sensitive: false },
        pocCollapsed: false,
        sideRail: false,
        navCollapsed: [],
        "author.default": "Anonymous",
        "content.defaultLang": "en",
        "content.langs": ["en", "fr"],
        "content.fallback": "default",
        "content.untranslatedTags": true,
    };
    let prefs = Object.assign({}, defaults);

    try {
        const saved = JSON.parse(localStorage.getItem(KEY) || "{}");
        Object.keys(defaults).forEach(function (k) { if (saved[k] !== undefined) { prefs[k] = saved[k]; } });
    } catch (e) { /* first launch or storage refused: defaults */ }

    /* Deep link for demos and screenshots: index.html?theme=dark&lang=fr&mode=vault&level=restricted overrides the saved choices for this
       load (not saved until a switch is used). `view=<mode>.<name>[/param...]` opens a view (see the router). */
    try {
        const q = new URLSearchParams(location.search);
        ["theme", "lang", "mode", "level"].forEach(function (k) { if (q.get(k)) { prefs[k] = q.get(k); } });
    } catch (e) { /* no URLSearchParams: ignore */ }

    function persist() {
        if (XN.noStorage) { return; } // a sensitive base is open: nothing is written to the browser
        try { localStorage.setItem(KEY, JSON.stringify(prefs)); } catch (e) { /* ignore */ }
    }

    XN.state = {
        get: function (name) { return prefs[name]; },
        all: function () { return Object.assign({}, prefs); },
        /* set({theme: "dark"}) : emits only for really changed keys */
        set: function (patch) {
            const changed = [];
            Object.keys(patch).forEach(function (k) {
                if (JSON.stringify(prefs[k]) !== JSON.stringify(patch[k])) { prefs[k] = patch[k]; changed.push(k); }
            });
            if (!changed.length) { return; }
            persist();
            changed.forEach(function (k) { XN.bus.emit("pref:" + k, prefs[k]); });
            XN.bus.emit("pref", { changed: changed });
        },
        /* the effective protection flags of the current base (level + custom switches) */
        flags: function () {
            if (prefs.level === "open") { return { encrypted: false, sensitive: false }; }
            if (prefs.level === "restricted") { return { encrypted: true, sensitive: true }; }
            return { encrypted: !!prefs.custom.encrypted, sensitive: !!prefs.custom.sensitive };
        },
    };
})();
