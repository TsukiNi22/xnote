/* xnote POC - hash router. Route = #/<mode>/<view>/<param>/<param>...  (params URI-encoded).
   XN.router.current = {mode, name, params: [...], viewId, hash}. Emits "route" on XN.bus after each change. */
(function () {
    "use strict";

    const XN = window.XN;
    const router = (XN.router = { current: null });

    function parse(hash) {
        const raw = String(hash || "").replace(/^#\/?/, "");
        const parts = raw ? raw.split("/").map(function (p) { try { return decodeURIComponent(p); } catch (e) { return p; } }) : [];
        const mode = parts[0] || XN.state.get("mode");
        const modeDef = XN.modes.get(mode);
        const name = parts[1] || (modeDef ? modeDef.defaultView : "home");
        return { mode: mode, name: name, params: parts.slice(2), viewId: mode + "." + name };
    }

    /* href("notebook.wiki", "page-id") -> "#/notebook/wiki/page-id" */
    router.href = function (viewId) {
        const params = Array.prototype.slice.call(arguments, 1);
        const parts = viewId.split(".");
        return "#/" + [parts[0], parts.slice(1).join(".")].concat(params).map(encodeURIComponent).join("/");
    };
    router.go = function (target) {
        const hash = target.charAt(0) === "#" ? target : router.href.apply(null, arguments);
        if (location.hash === hash) { router.apply(); } else { location.hash = hash; }
    };
    router.replace = function (hash) { history.replaceState(null, "", hash); router.apply(); };
    router.apply = function () {
        const route = parse(location.hash);
        route.hash = location.hash || router.href(route.viewId);
        const modeChanged = !router.current || router.current.mode !== route.mode;
        router.current = route;
        if (XN.modes.get(route.mode) && route.mode !== "app" && XN.state.get("mode") !== route.mode) {
            XN.state.set({ mode: route.mode, level: XN.modes.get(route.mode).defaultLevel });
        }
        XN.bus.emit("route", { route: route, modeChanged: modeChanged });
    };
    /* ?view=notebook.wiki/page-id (no hash yet): the screenshots and the demos open a view without typing the hash */
    function deepLink() {
        try {
            const v = new URLSearchParams(location.search).get("view");
            if (!v || location.hash) { return; }
            const parts = v.split("/");
            history.replaceState(null, "", router.href.apply(null, [parts[0]].concat(parts.slice(1))));
        } catch (e) { /* no URLSearchParams: ignore */ }
    }
    router.start = function () {
        deepLink();
        window.addEventListener("hashchange", router.apply);
        router.apply();
    };
    /* switch of mode from the POC toolbar: jump to the default view of the mode */
    router.goMode = function (mode) {
        const def = XN.modes.get(mode);
        if (def) { router.go(router.href(mode + "." + def.defaultView)); }
    };
})();
