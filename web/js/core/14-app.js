/* xnote POC - boot (last core script, loaded after every data / view script): fixes the level of the stored mode,
   mounts the shell, starts the router and the "i18n holes" check (console warning). */
(function () {
    "use strict";

    const XN = window.XN;

    function boot() {
        const mode = XN.state.get("mode");
        const def = XN.modes.get(mode) || XN.modes.get("notebook");
        if (def.levels.indexOf(XN.state.get("level")) < 0) { XN.state.set({ mode: def.id, level: def.defaultLevel }); }
        XN.shell.mount(document.getElementById("app"));
        XN.router.start();
        const holes = XN.i18n.check();
        if (holes.missingFr.length || holes.missingEn.length) { console.warn("[xnote POC] i18n holes", holes); }
        XN.ready = true;
        if (XN.guard && XN.guard.boot) { XN.guard.boot(); } // a real server: the picker when no base is open, the guard for a sealed one
        /* ?palette=<query> opens the palette (demo and screenshots) */
        const asked = /[?&]palette=([^&#]*)/.exec(location.search || "");
        if (asked) { XN.palette.open(decodeURIComponent(asked[1])); }
        /* ?demo=content opens the content-languages and author demo */
        if (/[?&]demo=content(&|$|#)/.test(location.search || "")) { XN.content.demo(); }
    }
    if (document.readyState === "loading") { document.addEventListener("DOMContentLoaded", boot); } else { boot(); }
})();
