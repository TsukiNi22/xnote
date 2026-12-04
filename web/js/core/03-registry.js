/* xnote POC - registries: modes, views, data sets, POC toolbar items.
   A view file only calls XN.views.register("<mode>.<name>", {...}) (see ARCHITECTURE.md).
   Modes of the product: profiler, notebook, vault. "app" is the pseudo-mode of the global screens
   (launch wizard, settings, scenarios...), routed as #/app/<name>. */
(function () {
    "use strict";

    const XN = window.XN;

    /* ---------- Modes ---------- */
    const modes = {};
    XN.modes = {
        /* def: {id, titleKey, icon, defaultView, levels: ["open",...], defaultLevel, baseName} */
        register: function (def) { modes[def.id] = def; },
        get: function (id) { return modes[id] || null; },
        list: function () { return Object.keys(modes).map(function (k) { return modes[k]; }).filter(function (m) { return m.id !== "app"; }); },
    };

    /* ---------- Views ---------- */
    const views = {};
    XN.views = {
        /* def: {mode, name?, titleKey, icon, section, order, nav (default true), layout ("full" hides sidebar),
                 wide (full width content), render(ctx) -> Node | string, count(ctx)? -> number for the sidebar} */
        register: function (id, def) {
            const parts = id.split(".");
            def.id = id;
            def.mode = def.mode || parts[0];
            def.name = def.name || parts.slice(1).join(".");
            def.section = def.section || "main";
            def.order = def.order === undefined ? 50 : def.order;
            views[id] = def;
        },
        get: function (id) { return views[id] || null; },
        find: function (mode, name) { return views[mode + "." + name] || null; },
        /* views shown in the sidebar of a mode, grouped by section: [{section, views: [...]}] */
        sections: function (mode) {
            const list = Object.keys(views).map(function (k) { return views[k]; })
                .filter(function (v) { return v.mode === mode && v.nav !== false; });
            const groups = {};
            list.forEach(function (v) { (groups[v.section] = groups[v.section] || []).push(v); });
            const out = Object.keys(groups).map(function (name) {
                groups[name].sort(function (a, b) { return a.order - b.order; });
                return { section: name, views: groups[name], rank: groups[name][0].order };
            });
            out.sort(function (a, b) { return a.rank - b.rank; });
            return out;
        },
        count: function (mode) { return Object.keys(views).filter(function (k) { return views[k].mode === mode; }).length; },
    };

    /* ---------- Data sets ---------- */
    const datasets = {};
    XN.data = {
        register: function (mode, set) { datasets[mode] = set; },
        get: function (mode) { return datasets[mode] || null; },
        today: function () { return XN.util.today(); },
    };

    /* ---------- POC toolbar extra items (scenarios, TTY preview...) ---------- */
    const pocItems = [];
    XN.pocbar = {
        /* item: {id, order, build() -> Node}; build is called at each toolbar render */
        add: function (item) {
            item.order = item.order === undefined ? 50 : item.order;
            pocItems.push(item);
            pocItems.sort(function (a, b) { return a.order - b.order; });
            XN.bus.emit("pocbar");
        },
        items: function () { return pocItems.slice(); },
    };
})();
