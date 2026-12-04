/* xnote POC - application screens: settings > Sources & network. The default route (direct / Tor / SOCKS5) and its proxy address, the
   SearXNG instance, the policy of a sensitive base, every source and external tool of XN.net.catalogue with its license, access,
   host and rate (each one can be turned off), the API keys (masked), the Vault Pwned Passwords check, the run log and the legal notice.
   Everything is read from and written to XN.net at render / click time (nothing is fetched: the POC simulates it all). Registers
   XN.app.sections.sources. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;

    const ROUTE_ICON = { direct: "globe", tor: "shield", socks: "link" };

    function routeName(r) { return XN.t("app.src.route." + r); }
    function net() { return XN.net; }
    function sw(checked, label, text, onchange, disabled) {
        return h("label.app-switch", h("input", { type: "checkbox", checked: !!checked, disabled: !!disabled, onchange: onchange }), h("span", h("b", label), text ? h("small", text) : null));
    }
    /* what the entry needs from the network, as a badge */
    function accessBadge(s) {
        if (s.kind === "external") {
            return s.installed ? h("span.badge.ok", XN.icon("terminal"), XN.t("app.src.tools.installed")) : h("span.badge.warn", XN.icon("alert"), XN.t("app.src.tools.notfound"));
        }
        if (s.access === "offline") { return h("span.badge.ok", XN.icon("lock"), XN.t("app.src.acc.offline")); }
        if (s.access === "links") { return h("span.badge", XN.icon("link"), XN.t("app.src.acc.links")); }
        if (s.access === "key") { return net().hasKey(s.id) ? h("span.badge.ok", XN.icon("key"), XN.t("app.src.acc.key_set")) : h("span.badge.warn", XN.icon("key"), XN.t("app.src.acc.key")); }
        return h("span.badge", XN.icon("globe"), XN.t("app.src.acc.keyless"));
    }
    function useText(s) { return s.use.map(function (u) { return XN.t("app.src.use." + u); }).join(", "); }
    /* a seed in the log: hidden on a sensitive base (the same rule as the Lookups run log) */
    function seedText(seed, sensitive) { return sensitive ? "•".repeat(Math.max(4, Math.min(12, String(seed).length))) : seed; }

    /* ---------- Shared route / scripts controls (settings, Lookups, Web search): the guard logic lives here and in XN.net.guard ---------- */
    /* a dialog whose Cancel button has the focus, and the view redrawn when it closes (cancelled or not) */
    function ask(ctx, title, body, yes, onYes) {
        const api = XN.ui.modal({ title: title, width: 480, body: body, onClose: function () { ctx.refresh(); },
            actions: [{ label: XN.t("ui.cancel") }, { label: yes, primary: true, onClick: onYes }] });
        const cancel = api.el && api.el.querySelector ? api.el.querySelector(".modal-foot button") : null;
        if (cancel && cancel.focus) { cancel.focus(); }
        return api;
    }
    function askDirect(ctx) {
        const flags = XN.state.flags();
        const g = net().guard("direct");
        const kind = flags.sensitive && flags.encrypted ? "both" : flags.sensitive ? "sensitive" : "encrypted";
        const body = h("div.stack-l",
            h("div.callout.warn", XN.icon("alert"), h("div", h("b", XN.t("app.net.warn.head")), h("p", { style: { margin: 0 } }, XN.t("app.net.warn.text")))),
            h("ul.app-src-rules", [XN.t("app.net.warn.ip"), XN.t("app.net.warn.sent"), XN.t("app.net.warn.back")].map(function (line) { return h("li", line); })),
            g.confirm ? h("div.callout.warn", XN.icon("fingerprint"), h("div", h("b", XN.t("app.net.warn.base_" + kind)), h("p", { style: { margin: 0 } }, XN.t("app.net.warn.base_text")))) : null);
        ask(ctx, XN.t("app.net.warn.title"), body, XN.t(g.confirm ? "app.net.validate" : "app.net.warn.go"), function () { net().setRoute("direct", { defer: true }); });
    }
    /* the route as a seg: leaving Tor for a direct connection is guarded, the other changes are not; either way the new route waits for "Validate / Reload" */
    app.netRouteSeg = function (ctx, label) {
        return XN.ui.seg(net().ROUTES.map(function (r) { return { value: r, label: routeName(r), icon: ROUTE_ICON[r] }; }), net().route(), function (v) {
            if (v === net().route()) { return; }
            if (net().guard(v).warn) { askDirect(ctx); return; }
            net().setRoute(v, { defer: true });
            ctx.refresh();
        }, label || XN.t("app.src.route.title"));
    };
    /* scripts in viewed pages: off unless turned on (a short warning first) */
    function scriptsSwitch(ctx) {
        return sw(net().scriptsOn(), XN.t("app.net.js.toggle"), XN.t("app.net.js.text"), function (ev) {
            if (!ev.target.checked) { net().setScriptsOn(false, { defer: true }); ctx.refresh(); return; }
            ev.target.checked = false;
            ask(ctx, XN.t("app.net.js.warn_title"), h("div.callout.warn", XN.icon("alert"), h("p", { style: { margin: 0 } }, XN.t("app.net.js.warn"))), XN.t("app.net.js.turn_on"), function () { net().setScriptsOn(true, { defer: true }); });
        });
    }
    function pendingBanner(ctx) {
        if (!net().pending()) { return null; }
        return h("div.callout.warn.app-net-pending", XN.icon("refresh"),
            h("div", h("b", XN.t("app.net.pending.title")), h("p", { style: { margin: 0 } }, XN.t("app.net.pending.text", { route: routeName(net().route()), js: XN.t(net().scriptsOn() ? "app.net.state.on" : "app.net.state.off") }))),
            h("button.btn.primary", { type: "button", onclick: function () {
                net().apply();
                XN.ui.toast(XN.t("app.net.applied", { route: routeName(net().route()), js: XN.t(net().scriptsOn() ? "app.net.state.on" : "app.net.state.off") }));
                ctx.refresh();
            } }, XN.icon("refresh"), XN.t("app.net.apply")));
    }
    /* the scripts switch and the "Validate / Reload" banner, to put under the route seg */
    app.netExtras = function (ctx) { return h("div.stack-l.app-net", scriptsSwitch(ctx), pendingBanner(ctx)); };
    /* the state in force, as badges (a page view shows them) */
    app.netJsBadge = function () { return XN.ui.badge(XN.t(net().appliedScripts() ? "app.net.js.on" : "app.net.js.off"), net().appliedScripts() ? "warn" : "ok"); };
    app.netBadges = function () { return h("span.cluster", XN.ui.badge(XN.t("app.net.badge.route", { route: routeName(net().appliedRoute()) }), net().appliedRoute() === "direct" ? "warn" : "ok"), app.netJsBadge()); };
    /* a run waits while a change is not validated */
    app.netBlocked = function () {
        if (!net().pending()) { return false; }
        XN.ui.toast(XN.t("app.net.blocked"), "warn");
        return true;
    };

    /* ---------- panels ---------- */
    function routePanel(ctx, base, flags) {
        const route = net().route();
        const proxy = net().proxy(route);
        return XN.ui.panel({ title: XN.t("app.src.route.title"), icon: ROUTE_ICON[route], footer: [h("span.muted.small", XN.t("app.net.in_force")), app.netBadges()] },
            h("div.stack-l",
                h("p.muted.small", XN.t("app.src.route.lead")),
                app.netRouteSeg(ctx, XN.t("app.src.route.title")),
                XN.ui.props([{ k: XN.t("app.src.route.proxy_k"), v: proxy ? proxy.label + " " + proxy.host + ":" + proxy.port : XN.t("app.src.route.noproxy"), mono: !!proxy, copy: proxy ? proxy.host + ":" + proxy.port : false }]),
                route === "direct" ? h("div.callout.warn", XN.icon("alert"), " ", XN.t("app.src.route.direct_note")) : null,
                flags.sensitive || flags.encrypted ? h("p.muted.small", XN.icon("fingerprint"), " ", XN.t("app.src.route.sensitive_note")) : null,
                app.netExtras(ctx)));
    }

    function searxPanel(ctx) {
        const input = h("input", { type: "url", value: net().searxng(), spellcheck: "false", autocomplete: "off", placeholder: "https://search.example.org/" });
        const field = XN.ui.field(XN.t("app.src.searx.field"), input, { help: XN.t("app.src.searx.help") });
        function check() { const v = input.value.trim(); const ok = !v || /^https?:\/\/[^\s/]+/.test(v); field.setError(ok ? "" : XN.t("app.src.searx.bad")); save.disabled = !ok; }
        const save = h("button.btn.primary", { type: "button", onclick: function () { net().setSearxng(input.value); XN.ui.toast(XN.t("app.src.searx.saved")); ctx.refresh(); } }, XN.icon("check"), XN.t("ui.save"));
        input.addEventListener("input", check);
        return XN.ui.panel({ title: XN.t("app.src.searx.title"),
            icon: "search", footer: [h("span.grow"), h("button.btn", { type: "button", onclick: function () { net().setSearxng(""); ctx.refresh(); } }, XN.icon("refresh"), XN.t("app.src.searx.default")), save] },
            h("div.stack-l",
                h("p.muted.small", XN.t("app.src.searx.lead")),
                field.el,
                net().isPublicSearx()
                    ? h("div.callout.warn", XN.icon("alert"), h("div", h("b", XN.t("app.src.searx.public_title")), h("p", { style: { margin: 0 } }, XN.t("app.src.searx.public_text"))))
                    : h("p.muted.small", XN.icon("check"), " ", XN.t("app.src.searx.private_ok"))));
    }

    function policyPanel(ctx, flags) {
        const on = net().sensitiveOn();
        return XN.ui.panel({ title: XN.t("app.src.pol.title"), icon: "fingerprint" },
            h("div.stack-l",
                h("p.muted.small", XN.t("app.src.pol.lead")),
                h("ul.app-src-rules", ["off", "tor", "direct"].map(function (k) { return h("li", XN.t("app.src.pol.rule." + k)); })),
                sw(on, XN.t("app.src.pol.toggle"), XN.t("app.src.pol.toggle_text"), function (ev) {
                    if (ev.target.checked) {
                        ev.target.checked = false;
                        XN.ui.confirm(XN.t("app.src.pol.confirm_title"), XN.t("app.src.pol.confirm_text"), function () { net().setSensitiveOn(true); ctx.refresh(); });
                    } else { net().setSensitiveOn(false); ctx.refresh(); }
                }),
                h("p.muted.small", flags.sensitive ? XN.icon("fingerprint") : XN.icon("info"), " ", XN.t(flags.sensitive ? (on ? "app.src.pol.here_on" : "app.src.pol.here_off") : "app.src.pol.here_open"))));
    }

    /* the state of a provider, as a dot: ready, needs its key, or off */
    function providerStatus(s) {
        if (!net().enabled(s.id)) { return XN.ui.dot("", XN.t("app.src.status.off")); }
        if (s.access === "key" && !net().hasKey(s.id)) { return XN.ui.dot("warn", XN.t("app.src.status.needs_key")); }
        return XN.ui.dot("ok", XN.t("app.src.status.ready"));
    }

    /* every built-in source: name, status, license, access, host, rate, on / off */
    function sourcesPanel(ctx) {
        const list = net().catalogue.filter(function (s) { return s.kind === "builtin" && s.use.indexOf("pwned") < 0; });
        return XN.ui.panel({ title: XN.t("app.src.list.title") + " (" + list.length + ")", icon: "globe", flush: true },
            h("div.app-pad", h("p.muted.small", XN.t("app.src.list.lead"))),
            XN.ui.table({
                caption: XN.t("app.src.list.title"), rows: list, rowId: function (s) { return s.id; },
                cols: [
                    { key: "name", label: XN.t("app.src.col.name"), render: function (s) { return h("span.stack", h("b", s.name), h("span.muted.xs", useText(s))); } },
                    { key: "status", label: XN.t("app.src.col.status"), render: providerStatus },
                    { key: "license", label: XN.t("app.src.col.license") },
                    { key: "access", label: XN.t("app.src.col.access"), render: accessBadge },
                    { key: "host", label: XN.t("app.src.col.host"), render: function (s) { return s.host ? h("span.mono", s.host) : h("span.muted", "-"); } },
                    { key: "rate", label: XN.t("app.src.col.rate"), render: function (s) { return s.rate || "-"; } },
                    { key: "on", label: XN.t("app.src.col.on"), render: function (s) {
                        return h("input", { type: "checkbox", checked: net().enabled(s.id), "aria-label": s.name, onchange: function (ev) { net().setEnabled(s.id, ev.target.checked); ctx.refresh(); } });
                    } },
                ],
            }));
    }

    function keysPanel(ctx) {
        const keyed = net().catalogue.filter(function (s) { return s.access === "key"; });
        const inputs = {};
        return XN.ui.panel({ title: XN.t("app.src.keys.title"), icon: "key", flush: true },
            h("div.app-pad.stack-l", h("p.muted.small", XN.t("app.src.keys.lead")), h("div.callout", XN.icon("key"), " ", XN.t("app.src.keys.none"))),
            XN.ui.table({
                caption: XN.t("app.src.keys.title"), rows: keyed, rowId: function (s) { return s.id; }, actionsVisible: "always",
                actions: function (s) {
                    const input = inputs[s.id];
                    return [{ label: XN.t("app.src.keys.set"), icon: "check", ghost: false, primary: true, onClick: function () {
                        if (!input.value.trim()) { XN.ui.toast(XN.t("app.src.keys.empty"), "warn"); return; }
                        net().setKey(s.id, input.value); input.value = ""; XN.ui.toast(XN.t("app.src.keys.saved")); ctx.refresh();
                    } }].concat(net().hasKey(s.id) ? [{ label: XN.t("app.src.keys.clear"), icon: "trash", ghost: false, onClick: function () { net().clearKey(s.id); XN.ui.toast(XN.t("app.src.keys.cleared")); ctx.refresh(); } }] : []);
                },
                cols: [
                    { key: "name", label: XN.t("app.src.col.name"), render: function (s) { return h("b", s.name); } },
                    { key: "status", label: XN.t("app.src.col.status"), render: function (s) { return net().hasKey(s.id) ? XN.ui.dot("ok", XN.t("app.src.keys.is_set", { mask: net().keyMask(s.id) })) : XN.ui.dot("", XN.t("app.src.keys.not_set")); } },
                    { key: "key", label: XN.t("app.src.keys.col"), render: function (s) {
                        const input = h("input.app-keyinput", { type: "password", autocomplete: "off", placeholder: XN.t("app.src.keys.ph"), "aria-label": XN.t("app.src.keys.field", { name: s.name }) });
                        inputs[s.id] = input;
                        return input;
                    } },
                ],
            }),
            h("div.app-pad", h("p.muted.small", XN.t("app.src.keys.note"))));
    }

    function toolsPanel(ctx) {
        const list = net().catalogue.filter(function (s) { return s.kind === "external"; });
        return XN.ui.panel({ title: XN.t("app.src.tools.title") + " (" + list.filter(function (s) { return s.installed; }).length + "/" + list.length + ")", icon: "terminal", flush: true },
            h("div.app-pad.stack-l", h("p.muted.small", XN.t("app.src.tools.lead")), h("div.callout", XN.icon("info"), " ", XN.t("app.src.tools.note"))),
            XN.ui.table({
                caption: XN.t("app.src.tools.title"), rows: list, rowId: function (s) { return s.id; },
                cols: [
                    { key: "name", label: XN.t("app.src.col.name"), render: function (s) { return h("span.stack", h("b", s.name), h("span.muted.xs", s.license)); } },
                    { key: "access", label: XN.t("app.src.col.access"), render: function (s) { return XN.ui.dot(s.installed ? "ok" : "warn", s.installed ? XN.t("app.src.tools.installed") : XN.t("app.src.tools.notfound")); } },
                    { key: "version", label: XN.t("app.src.tools.version"), render: function (s) { return s.installed ? s.version : "-"; } },
                    { key: "path", label: XN.t("app.src.tools.path"), render: function (s) { return s.installed ? h("span.mono", s.path) : h("span.muted", XN.t("app.src.tools.expected", { bin: s.bin })); } },
                    { key: "on", label: XN.t("app.src.col.on"), render: function (s) {
                        return h("input", { type: "checkbox", checked: s.installed && net().enabled(s.id), disabled: !s.installed, "aria-label": s.name, onchange: function (ev) { net().setEnabled(s.id, ev.target.checked); ctx.refresh(); } });
                    } },
                ],
            }));
    }

    function pwnedPanel(ctx) {
        const on = net().enabled("pwned-passwords");
        return XN.ui.panel({ title: XN.t("app.src.pwn.title"), icon: "lock" },
            h("div.stack-l",
                h("p.muted.small", XN.t("app.src.pwn.lead")),
                sw(on, XN.t("app.src.pwn.toggle"), XN.t("app.src.pwn.toggle_text"), function (ev) { net().setEnabled("pwned-passwords", ev.target.checked); ctx.refresh(); }),
                XN.ui.props([
                    { k: XN.t("app.src.pwn.sent"), v: h("span.cluster", h("code", "A94F2"), h("span.muted.small", XN.t("app.src.pwn.sent_note"))) },
                    { k: XN.t("app.src.pwn.kept"), v: h("span.muted.small", XN.t("app.src.pwn.kept_note")) },
                    { k: XN.t("app.src.pwn.host"), v: net().get("pwned-passwords").host || "-", mono: true, copy: !!net().get("pwned-passwords").host }]),
                on ? h("div.callout.warn", XN.icon("alert"), " ", XN.t("app.src.pwn.on_note")) : h("p.muted.small", XN.icon("lock"), " ", XN.t("app.src.pwn.off_note"))));
    }

    function logPanel(ctx, flags) {
        const runs = net().log();
        return XN.ui.panel({ title: XN.t("app.src.log.title"), icon: "clock", flush: true,
            footer: [h("span.muted.small", app.tn("app.src.log.count", runs.length)), h("span.grow"), XN.ui.action({ label: XN.t("app.src.log.clear"), icon: "trash", danger: true, disabled: !runs.length, onClick: function () {
                XN.ui.confirm(XN.t("app.src.log.clear_title"), XN.t("app.src.log.clear_text", { n: runs.length }), function () { net().clearLog(); XN.ui.toast(XN.t("app.src.log.cleared")); ctx.refresh(); });
            } })] },
            h("div.app-pad.stack-l", h("p.muted.small", XN.t("app.src.log.lead")), flags.sensitive ? h("p.muted.small", XN.icon("fingerprint"), " ", XN.t("app.src.log.masked")) : null),
            XN.ui.table({
                caption: XN.t("app.src.log.title"), rows: runs, rowId: function (r, i) { return i; },
                empty: XN.ui.state({ kind: "empty", icon: "clock", title: XN.t("app.src.log.empty"), text: XN.t("app.src.log.empty_text") }),
                cols: [
                    { key: "date", label: XN.t("app.src.log.date"), render: function (r) { return XN.i18n.date(r.date, "short"); } },
                    { key: "kind", label: XN.t("app.src.log.kind"), render: function (r) { return XN.t("app.src.log.kind." + r.kind); } },
                    { key: "seed", label: XN.t("app.src.log.seed"), mono: true, render: function (r) { return seedText(r.seed, flags.sensitive); } },
                    { key: "tools", label: XN.t("app.src.log.tools"), render: function (r) { return r.tools.map(function (id) { const t = net().get(id); return t ? t.name : id; }).join(", "); } },
                    { key: "route", label: XN.t("app.src.log.route"), render: function (r) { return routeName(r.route); } },
                    { key: "findings", label: XN.t("app.src.log.findings"), align: "num", render: function (r) { return String(r.findings); } },
                ],
            }));
    }

    function legalPanel(ctx) {
        const seen = net().legalSeen();
        return XN.ui.panel({ title: XN.t("app.src.legal.title"), icon: "info", tone: seen ? null : "warn",
            footer: seen ? [XN.ui.dot("ok", XN.t("app.src.legal.seen"))] : [h("span.muted.small", XN.t("app.src.legal.unseen")), h("span.grow"),
                XN.ui.action({ label: XN.t("app.src.legal.ack"), icon: "check", primary: true, onClick: function () { net().setLegalSeen(); ctx.refresh(); } })] },
            h("div.stack", [XN.t("app.src.legal.p1"), XN.t("app.src.legal.p2"), XN.t("app.src.legal.p3")].map(function (line) { return h("p", { style: { margin: 0 } }, line); })));
    }

    app.sections.sources = function (ctx, base) {
        const flags = app.baseFlags(base);
        return h("div.app-src.stack-l", [
            h("p.muted", XN.t("app.src.lead")),
            routePanel(ctx, base, flags), policyPanel(ctx, flags), searxPanel(ctx), sourcesPanel(ctx), keysPanel(ctx), toolsPanel(ctx), pwnedPanel(ctx), logPanel(ctx, flags), legalPanel(ctx),
        ]);
    };
})();
