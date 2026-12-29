/* xnote POC - boot (last core script, loaded after every data / view script): fixes the level of the stored mode,
   mounts the shell, starts the router and the "i18n holes" check (console warning). */
(function () {
    "use strict";

    const XN = window.XN;

    function start() {
        XN.router.start();
        const holes = XN.i18n.check();
        if (holes.missingFr.length || holes.missingEn.length) { console.warn("[xnote POC] i18n holes", holes); }
        XN.ready = true;
        /* ?palette=<query> opens the palette (demo and screenshots) */
        const asked = /[?&]palette=([^&#]*)/.exec(location.search || "");
        if (asked) { XN.palette.open(decodeURIComponent(asked[1])); }
        /* ?demo=content opens the content-languages and author demo */
        if (/[?&]demo=content(&|$|#)/.test(location.search || "")) { XN.content.demo(); }
    }

    function boot() {
        const mode = XN.state.get("mode");
        const def = XN.modes.get(mode) || XN.modes.get("notebook");
        if (def.levels.indexOf(XN.state.get("level")) < 0) { XN.state.set({ mode: def.id, level: def.defaultLevel }); }
        XN.shell.mount(document.getElementById("app"));
        if (!(XN.guard && XN.guard.needsBoot && XN.guard.needsBoot())) { start(); return; } // the demo: nothing to ask the server
        /* a real server: what is open decides the first screen (no base open: the picker, never a mode view without data) */
        XN.store.emptyDemo(); // nothing of the demo is shown for a base that is not loaded
        XN.guard.boot().then(function (open) {
            start();
            if (open && (Number(open.level) || 0) > 0) { XN.guard.activate(open); } // a sensitive or encrypted base left open: the guard takes it over
        });
    }
    if (document.readyState === "loading") { document.addEventListener("DOMContentLoaded", boot); } else { boot(); }
})();
