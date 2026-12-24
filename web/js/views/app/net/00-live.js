/* xnote - Web search, lookups, link checks and their settings on a real server (XN.store.isLive): the screens are the demo
   ones, the routes of docs/dev/api/M9.md behind them. Nothing is sent before the user asks; a change or a run the server
   wants confirmed is confirmed in a dialog, never on its own. */
(function () {
    "use strict";

    const XN = window.XN;
    if (!XN.store.isLive) { return; }
    const h = XN.h;
    const net = XN.net;
    const DEMO_SEARX = "https://searx.example/";
    const ARCHIVE = /\/web\/(\d{4})(\d{2})(\d{2})\d*[a-z_]*\//i;
    const pulled = {}; // base id -> promise: its settings and tools are known
    const sent = {}; // base id -> the settings the server last had (JSON)
    const checks = {}; // address -> answer of the last check
    let runnable = null; // id -> true: what the server can run
    let mode = "notebook";

    XN.bus.on("route", function (ev) {
        const route = ev && ev.route;
        if (route && XN.store.KINDS[route.mode]) { mode = route.mode; }
    });

    /* the real day: the demo one is fixed */
    XN.util.today = function () {
        const now = new Date();
        return new Date(now.getTime() - now.getTimezoneOffset() * 60000).toISOString().slice(0, 10);
    };
    /* no fake past run, no fake instance */
    if (XN.state && !XN.state.get("netRuns")) { XN.state.set({ netRuns: [] }); }
    const searxng = net.searxng;
    net.searxng = function () {
        const url = searxng();
        return url === DEMO_SEARX ? "" : url;
    };
    const enabled = net.enabled;
    net.enabled = function (id) {
        const source = net.get(id);
        if (source && runnable && source.use[0] === "lookup" && !runnable[id]) { return false; }
        return enabled(id);
    };

    function at(base, tail) { return "/b/" + encodeURIComponent(base) + "/" + tail; }
    /* the base of a mode, loaded when it was not yet */
    function baseOf(wanted) {
        return XN.store.load(wanted).then(function () {
            const base = XN.store.baseId(wanted);
            if (!base) { throw new Error(XN.t("web.live.no_base")); }
            return base;
        });
    }

    /* call(confirmed): sent once unconfirmed; when the server asks for a confirmation, the user is asked */
    function asking(call) {
        return call(false).catch(function (err) {
            if (!err || err.code !== "net.confirmation_required") { throw err; }
            return new Promise(function (resolve, reject) {
                let chosen = false;
                XN.ui.modal({ title: XN.t("web.confirm.title"), width: 460, body: h("p", err.message), onClose: function () { if (!chosen) { reject(err); } },
                    actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("web.confirm.send"), primary: true, onClick: function () { chosen = true; call(true).then(resolve, reject); } }] });
            });
        });
    }
    function flags(body, confirmed) { return confirmed ? Object.assign({ confirm: true, confirmAgain: true }, body) : body; }

    /* ---------- Settings ---------- */
    function disabled() {
        const set = XN.state.get("netEnabled") || {};
        return Object.keys(set).filter(function (id) { return set[id] === false; }).sort();
    }
    function settings() {
        return { route: net.appliedRoute(), searxng: net.searxng(), scripts: net.appliedScripts(), lookups: net.sensitiveOn(), disabled: disabled() };
    }
    function adopt(server) {
        const on = Object.assign({}, XN.state.get("netEnabled") || {});
        (server.disabled || []).forEach(function (id) { on[id] = false; });
        const patch = { netRoute: server.route, netApplied: server.route, netScripts: !!server.scripts, netScriptsApplied: !!server.scripts, netSensitiveOn: !!server.lookups,
            netSearxng: server.searxng || DEMO_SEARX, netEnabled: on };
        if (server.hasHibpKey) { patch.netKeys = Object.assign({}, XN.state.get("netKeys") || {}, { hibp: "••••••••" }); }
        XN.state.set(patch);
    }
    function catalogue(data) {
        runnable = {};
        const installed = {};
        data.tools.forEach(function (tool) { runnable[tool.id] = true; installed[tool.id] = !!tool.installed; });
        data.lookups.forEach(function (id) { runnable[id] = true; });
        net.sources({}).forEach(function (source) { if (source.kind === "external") { source.installed = !!installed[source.id]; } });
    }
    /* the first base asked gives the settings of the screens */
    function pull(base) {
        if (!pulled[base]) {
            const first = !Object.keys(pulled).length;
            pulled[base] = Promise.all([XN.api.get(at(base, "network")), XN.api.get(at(base, "osint/tools"))]).then(function (res) {
                catalogue(res[1].data);
                if (first) { adopt(res[0].data.settings); }
                sent[base] = first ? JSON.stringify(settings()) : "";
                XN.bus.emit("net");
            });
            pulled[base].catch(function () { delete pulled[base]; });
        }
        return pulled[base];
    }
    /* the settings of the screens are on the base before anything is sent through it */
    function sync(base) {
        return pull(base).then(function () {
            const body = settings();
            const text = JSON.stringify(body);
            if (sent[base] === text) { return base; }
            return asking(function (confirmed) { return XN.api.put(at(base, "network"), flags(body, confirmed)); }).then(function () {
                sent[base] = text;
                return base;
            });
        });
    }
    function ready(wanted) { return baseOf(wanted).then(sync); }
    function report(err) { XN.ui.toast((err && err.message) || XN.t("web.live.failed"), "warn"); }

    /* the key goes to the server, the page keeps a mask */
    function sendKey(value) {
        baseOf("profiler").then(function (base) { return XN.api.put(at(base, "network"), { hibpKey: value }); }).catch(report);
    }
    const setKey = net.setKey;
    net.setKey = function (id, value) {
        setKey(id, value);
        if (id === "hibp" && String(value || "").trim()) { sendKey(String(value).trim()); }
    };
    const clearKey = net.clearKey;
    net.clearKey = function (id) {
        clearKey(id);
        if (id === "hibp") { sendKey(""); }
    };

    /* ---------- Web search ---------- */
    function itemOf(tab, query, result) {
        const text = (result.paragraphs && result.paragraphs.length) ? result.paragraphs : [result.snippet || result.title];
        const item = Object.assign({}, result, { tab: tab, id: tab + "-" + result.id, site: hostOf(result.url), reader: text });
        if (tab === "words") { Object.assign(item, { pos: result.kind, ipa: "", definitions: text, etymology: "", translations: [] }); }
        if (tab === "knowledge") { Object.assign(item, { summary: text.join(" "), facts: [], related: [] }); }
        if (tab === "images") { item.seed = item.id; }
        if (tab === "places") { Object.assign(item, { address: result.snippet, lat: Number(result.lat), lon: Number(result.lon) }); }
        if (tab === "archive") { item.target = query; }
        return item;
    }
    function hostOf(url) {
        const found = /^[a-z]+:\/\/([^/?#]+)/i.exec(String(url || ""));
        return found ? found[1] : "";
    }
    const web = XN.web;
    web.run = function (query, tab, done) {
        const text = String(query || "").trim();
        const allowed = net.allowed();
        if (!allowed.ok) { return { ok: false, reason: allowed.reason }; }
        if (!text || web.TABS.indexOf(tab) < 0) { return { ok: false, reason: "empty" }; }
        const tools = web.sources(tab, true).map(function (s) { return s.id; });
        if (!tools.length) { return { ok: false, reason: "no-source" }; }
        const direct = net.route() === "direct"; // the screen asked the user before a direct run
        ready("notebook").then(function (base) {
            return asking(function (confirmed) { return XN.api.post(at(base, "websearch"), { tab: tab, query: text, confirm: direct || confirmed }); });
        }).then(function (res) {
            const items = res.data.results.map(function (r) { return itemOf(tab, text, r); });
            const rec = net.addRun({ kind: "web", seedType: tab, seed: text, tools: tools, route: net.route(), findings: items.length });
            web.addRecent(text, tab);
            if (done) { done(items, rec); }
        }).catch(function (err) {
            report(err);
            if (done) { done([], null); }
        });
        return { ok: true, delay: 0 };
    };

    /* ---------- Lookups ---------- */
    XN.profiler.lookups.ask = function (tool, seedType, seed, done) {
        const direct = net.route() === "direct"; // the screen asked the user before a direct run
        ready("profiler").then(function (base) {
            return asking(function (confirmed) { return XN.api.post(at(base, "osint/run"), { tool: tool, seedType: seedType, seed: seed, confirm: direct || confirmed }); });
        }).then(function (res) { done(res.data); }, function (err) {
            report(err);
            done(null);
        });
    };

    /* ---------- Links: an address is "not checked" until the user asks ---------- */
    function snapshotOf(url) {
        const found = ARCHIVE.exec(url || "");
        return url ? { stamp: found ? found[1] + found[2] + found[3] : "", date: found ? found[1] + "-" + found[2] + "-" + found[3] : "", url: url } : null;
    }
    XN.links.check = function (url) {
        const text = String(url || "").trim();
        return checks[text] || { url: text, state: "unknown", status: "unknown", code: 0, ms: 0, title: hostOf(text) || text, finalUrl: null, snapshot: null, checked: "", href: text };
    };
    XN.links.recheck = function (url) {
        const text = String(url || "").trim();
        ready(mode === "profiler" ? "profiler" : "notebook").then(function (base) {
            return asking(function (confirmed) { return XN.api.post(at(base, "links/check"), { url: text, confirm: confirmed }); });
        }).then(function (res) {
            const found = res.data;
            const state = found.status === "archived" ? (found.code ? "gone" : "dead") : found.status;
            checks[text] = { url: text, state: state, status: found.status, code: found.code, ms: found.elapsed, title: hostOf(text) || text,
                finalUrl: found.status === "redirect" ? found.url : null, snapshot: snapshotOf(found.archive), checked: XN.util.today(),
                href: found.status === "archived" && found.archive ? found.archive : text };
            XN.shell.renderView();
        }).catch(report);
    };
})();
