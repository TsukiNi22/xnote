/* xnote - the bits of a native window (a webview or a Chromium / Edge --app window): no tab, no address bar, nothing that needs a browser tab.
     XN.install.windowed            true in such a window (GET /session tells the backend; else a window without location and menu bar is one)
     XN.windowTitle(route)          the document title: the listed name of the open base (never its real name) + "xnote", else "xnote"
   In a window, the controls marked data-browser-only (open in browser, copy the address...) are hidden by css ([data-xn-window]), a link
   never opens a new tab (target removed, the click is refused with a toast), window.open is not used by the app. */
(function () {
    "use strict";

    const XN = window.XN;
    const inst = XN.install;
    const bases = XN.bases;

    /* the listed name only: an alias or a display name chosen to be shown, never the name of a locked or sealed base */
    XN.windowTitle = function (route) {
        const current = XN.guard && XN.guard.current ? XN.guard.current() : null;
        if (current && !(XN.guard.ended && XN.guard.ended())) { return bases.label(current) + " - xnote"; }
        if (inst.real()) { return "xnote"; }
        return route && XN.shell && XN.shell.baseName ? XN.shell.baseName(route.mode) + " - xnote POC" : "xnote";
    };
    function title() { document.title = XN.windowTitle(XN.router.current); }

    function markWindow() {
        const root = document.getElementById("app");
        if (!root) { return; }
        if (inst.windowed) { root.setAttribute("data-xn-window", inst.backend); } else { root.removeAttribute("data-xn-window"); }
    }
    XN.bus.on("install:session", function () { markWindow(); title(); });
    XN.bus.on("route", function () { markWindow(); });
    XN.bus.on("guard:active", title);
    XN.bus.on("install:settings", title);

    /* a link with a target opens nothing in a window: the click is dropped */
    document.addEventListener("click", function (ev) {
        if (!inst.windowed) { return; }
        const a = ev.target && ev.target.closest ? ev.target.closest("a") : null;
        if (!a || !a.getAttribute("target")) { return; }
        a.removeAttribute("target");
        ev.preventDefault();
        if (XN.ui && XN.ui.toast) { XN.ui.toast(XN.t("inst.window.no_tab"), "warn"); }
    }, true);
})();
