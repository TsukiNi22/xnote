/* xnote POC - styles page: the boot. Three tabs (graphical styles / terminal styles / shared components), the page theme (Auto / Light / Dark), the language, the
   animations switch (off by default when the system asks for reduced motion) and the TTY style tabs. The state lives in the URL hash
   (#gui, #tty, #tty-powerline, #components, #components-link) so a view can be linked. Everything is re-rendered when the language or the theme changes. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const t = function (k, p) { return XN.t(k, p); };
    const T = XN.tty;
    const G = XN.gui;
    const C = XN.components;
    const root = document.documentElement;
    const dark = window.matchMedia ? window.matchMedia("(prefers-color-scheme: dark)") : null;

    const state = { tab: "gui", style: "rounded", part: "", theme: "auto", lang: "en", anim: T.motion.on };
    let screen = null;

    function readHash() {
        const m = /^#(gui|tty|components)(?:-([a-z]+))?$/.exec(window.location.hash || "");
        if (!m) { return; }
        state.tab = m[1];
        if (m[1] === "tty" && m[2] && T.STYLE_IDS.indexOf(m[2]) >= 0) { state.style = m[2]; }
        state.part = m[1] === "components" && C.IDS.indexOf(m[2]) >= 0 ? m[2] : "";
    }
    function writeHash() {
        const want = state.tab === "tty" ? "#tty-" + state.style : state.tab === "components" ? "#components" + (state.part ? "-" + state.part : "") : "#gui";
        if (window.location.hash !== want && window.history && window.history.replaceState) { window.history.replaceState(null, "", want); }
    }
    function resolved() { return state.theme === "auto" ? (dark && dark.matches ? "dark" : "light") : state.theme; }

    function seg(items, current, onPick, label) {
        return h("div.pseg", { role: "group", "aria-label": label }, items.map(function (it) {
            return h("button", { type: "button", "aria-pressed": it[0] === current ? "true" : "false", onclick: function () { onPick(it[0]); } }, it[1]);
        }));
    }
    function group(label, el) { return h("div.grp", h("span", label), el); }

    function bar() {
        const logo = h("span");
        logo.innerHTML = "<svg viewBox='0 0 32 32' fill='none' aria-hidden='true'><rect x='6.5' y='7' width='19' height='14' rx='1' stroke='currentColor' stroke-width='1.8'/><path d='M11 11l10 6M21 11 11 17' stroke='currentColor' stroke-width='1.8'/><path d='M12 25h8' stroke='currentColor' stroke-width='1.8'/></svg>";
        return h("header.page-bar",
            h("a.back", { href: "index.html" }, t("pg.back")),
            h("div.brand", logo, "xnote ", h("span.muted", "styles")),
            h("div.grow"),
            group(t("pg.theme"), seg([["auto", t("pg.theme.auto")], ["light", t("pg.theme.light")], ["dark", t("pg.theme.dark")]], state.theme, function (v) { state.theme = v; render(); }, t("pg.theme"))),
            group(t("pg.lang"), seg([["en", "EN"], ["fr", "FR"]], state.lang, function (v) { state.lang = v; XN.i18n.set(v); render(); }, t("pg.lang"))),
            group(t("pg.anim"), seg([["on", t("pg.anim.on")], ["off", t("pg.anim.off")]], state.anim ? "on" : "off", function (v) { state.anim = v === "on"; T.setMotion(state.anim); render(); }, t("pg.anim"))));
    }

    function tabs() {
        return h("div.page-tabs", { role: "tablist" }, [["gui", t("pg.tab.gui")], ["tty", t("pg.tab.tty")], ["components", t("pg.tab.cmp")]].map(function (it) {
            return h("button", { type: "button", role: "tab", "aria-selected": state.tab === it[0] ? "true" : "false", onclick: function () { state.tab = it[0]; render(); } }, it[1]);
        }));
    }

    function guiTab() {
        return h("main.page", h("p.hint", t("pg.gui.hint")), G.IDS.map(function (id) { return G.section(id); }));
    }

    function ttyTab() {
        const wrap = h("div.tty-wrap", { "data-style": state.style });
        const main = h("main.page",
            h("p.hint", t("pg.tty.hint", { cols: T.COLS })),
            h("div.tty-bar", group(t("pg.tty.style"), seg(T.STYLE_IDS.map(function (id) { return [id, t("tty.style." + id)]; }), state.style, function (v) { state.style = v; render(); }, t("pg.tty.style"))),
                h("span.muted.mono", t("pg.cols", { cols: T.COLS }))),
            h("p.tty-desc", t("tty.desc." + state.style)), wrap);
        if (!document.createElement("canvas").getContext) { wrap.appendChild(h("p.nocanvas", t("pg.canvas"))); return main; }
        try {
            const pal = T.palette(resolved(), state.style);
            wrap.style.setProperty("--tty-bg", pal.bg);
            screen = T.render(wrap, state.style, resolved());
        } catch (e) { wrap.appendChild(h("p.nocanvas", t("pg.canvas") + " " + e.message)); }
        return main;
    }

    /* jump to one component: the section is scrolled into view, and the link keeps it */
    function jump() {
        const target = state.part ? document.getElementById("cmp-" + state.part) : null;
        if (target && target.scrollIntoView) { target.scrollIntoView(); }
    }
    function componentsTab() {
        return h("main.page", h("p.hint", t("pg.cmp.hint")),
            h("div.tty-bar", group(t("pg.cmp.jump"), seg(C.IDS.map(function (id) { return [id, t("cmp." + id + ".name")]; }), state.part, function (v) { state.part = v; render(); }, t("pg.cmp.jump")))),
            C.IDS.map(function (id) { return C.section(id); }));
    }

    function render() {
        if (screen) { T.unmount(screen); screen = null; }
        root.setAttribute("data-th", resolved());
        document.title = t("pg.title");
        const app = document.getElementById("app");
        XN.clear(app);
        app.appendChild(bar());
        app.appendChild(h("div.page-head", h("h1", t("pg.title")), h("p", t("pg.sub"))));
        app.appendChild(tabs());
        app.appendChild(state.tab === "gui" ? guiTab() : state.tab === "tty" ? ttyTab() : componentsTab());
        app.appendChild(h("footer.page-foot", t("pg.footer")));
        writeHash();
        jump();
    }

    if (dark && dark.addEventListener) { dark.addEventListener("change", function () { if (state.theme === "auto") { render(); } }); }
    window.addEventListener("hashchange", function () { readHash(); render(); });
    state.lang = /^fr\b/i.test(navigator.language || "") ? "fr" : "en";
    XN.i18n.set(state.lang);
    readHash();
    T.setMotion(state.anim);
    render();
})();
