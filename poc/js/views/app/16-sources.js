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
    function table(cols, rows) {
        return h("div.table-wrap", h("table.tbl.app-src-tbl",
            h("thead", h("tr", cols.map(function (c) { return h("th", { scope: "col", class: c.cls || null }, c.label); }))),
            h("tbody", rows)));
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

    /* ---------- cards ---------- */
    function routeCard(ctx, base, flags) {
        const route = net().route();
        const proxy = net().proxy(route);
        return XN.ui.card(XN.t("app.src.route.title"), h("div.stack-l",
            h("p.muted.small", XN.t("app.src.route.lead")),
            app.netRouteSeg(ctx, XN.t("app.src.route.title")),
            h("p.app-src-proxy", XN.icon(ROUTE_ICON[route]), " ",
                proxy ? XN.t("app.src.route.proxy", { label: proxy.label, addr: proxy.host + ":" + proxy.port }) : XN.t("app.src.route.noproxy")),
            route === "direct" ? h("div.callout.warn", XN.icon("alert"), " ", XN.t("app.src.route.direct_note")) : null,
            flags.sensitive || flags.encrypted ? h("p.muted.small", XN.icon("fingerprint"), " ", XN.t("app.src.route.sensitive_note")) : null,
            app.netExtras(ctx),
            h("div.cluster", h("span.muted.small", XN.t("app.net.in_force")), app.netBadges())));
    }

    function searxCard(ctx) {
        const input = h("input", { type: "url", value: net().searxng(), "aria-label": XN.t("app.src.searx.field"), spellcheck: "false", autocomplete: "off", style: { width: "100%" } });
        return XN.ui.card(XN.t("app.src.searx.title"), h("div.stack-l",
            h("p.muted.small", XN.t("app.src.searx.lead")),
            XN.ui.field(XN.t("app.src.searx.field"), input),
            h("div.cluster",
                h("button.btn.primary", { type: "button", onclick: function () { net().setSearxng(input.value); XN.ui.toast(XN.t("app.src.searx.saved")); ctx.refresh(); } }, XN.icon("check"), XN.t("ui.save")),
                h("button.btn", { type: "button", onclick: function () { net().setSearxng(""); ctx.refresh(); } }, XN.icon("refresh"), XN.t("app.src.searx.default"))),
            net().isPublicSearx()
                ? h("div.callout.warn", XN.icon("alert"), h("div", h("b", XN.t("app.src.searx.public_title")), h("p", { style: { margin: 0 } }, XN.t("app.src.searx.public_text"))))
                : h("p.muted.small", XN.icon("check"), " ", XN.t("app.src.searx.private_ok"))));
    }

    function policyCard(ctx, flags) {
        const on = net().sensitiveOn();
        return XN.ui.card(XN.t("app.src.pol.title"), h("div.stack-l",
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

    /* every built-in source: name, license, access, host, rate, on / off */
    function sourcesCard(ctx) {
        const list = net().catalogue.filter(function (s) { return s.kind === "builtin" && s.use.indexOf("pwned") < 0; });
        const rows = list.map(function (s) {
            return h("tr", h("th", { scope: "row" }, s.name, h("div.muted.xs", useText(s))), h("td.nowrap", s.license), h("td", accessBadge(s)),
                h("td", s.host ? h("span.mono", s.host) : h("span.muted", "-")), h("td.nowrap", s.rate || "-"),
                h("td", h("input", { type: "checkbox", checked: net().enabled(s.id), "aria-label": s.name, onchange: function (ev) { net().setEnabled(s.id, ev.target.checked); ctx.refresh(); } })));
        });
        return XN.ui.card(XN.t("app.src.list.title") + " (" + list.length + ")", h("div.stack-l", h("p.muted.small", XN.t("app.src.list.lead")),
            table([{ label: XN.t("app.src.col.name") }, { label: XN.t("app.src.col.license") }, { label: XN.t("app.src.col.access") }, { label: XN.t("app.src.col.host") }, { label: XN.t("app.src.col.rate") }, { label: XN.t("app.src.col.on") }], rows)));
    }

    function keysCard(ctx) {
        const keyed = net().catalogue.filter(function (s) { return s.access === "key"; });
        return XN.ui.card(XN.t("app.src.keys.title"), h("div.stack-l",
            h("p.muted.small", XN.t("app.src.keys.lead")),
            h("div.callout", XN.icon("key"), " ", XN.t("app.src.keys.none")),
            keyed.map(function (s) {
                const input = h("input", { type: "password", autocomplete: "off", placeholder: XN.t("app.src.keys.ph"), "aria-label": XN.t("app.src.keys.field", { name: s.name }), style: { width: "100%" } });
                const has = net().hasKey(s.id);
                return h("div.app-prot.app-src-key",
                    h("div", h("b", s.name), h("div.muted.xs", has ? XN.t("app.src.keys.is_set", { mask: net().keyMask(s.id) }) : XN.t("app.src.keys.not_set"))),
                    h("div.cluster", { style: { flex: "1 1 14em" } }, input,
                        h("button.btn.primary.sm", { type: "button", onclick: function () {
                            if (!input.value.trim()) { XN.ui.toast(XN.t("app.src.keys.empty"), "warn"); return; }
                            net().setKey(s.id, input.value); input.value = ""; XN.ui.toast(XN.t("app.src.keys.saved")); ctx.refresh();
                        } }, XN.icon("check"), XN.t("app.src.keys.set")),
                        has ? h("button.btn.sm", { type: "button", onclick: function () { net().clearKey(s.id); XN.ui.toast(XN.t("app.src.keys.cleared")); ctx.refresh(); } }, XN.icon("trash"), XN.t("app.src.keys.clear")) : null));
            }),
            h("p.muted.small", XN.t("app.src.keys.note"))));
    }

    function toolsCard(ctx) {
        const list = net().catalogue.filter(function (s) { return s.kind === "external"; });
        const rows = list.map(function (s) {
            return h("tr", h("th", { scope: "row" }, s.name, h("div.muted.xs", s.license)), h("td", accessBadge(s)),
                h("td.nowrap", s.installed ? s.version : "-"), h("td", s.installed ? h("span.mono", s.path) : h("span.muted", XN.t("app.src.tools.expected", { bin: s.bin }))),
                h("td", h("input", { type: "checkbox", checked: s.installed && net().enabled(s.id), disabled: !s.installed, "aria-label": s.name, onchange: function (ev) { net().setEnabled(s.id, ev.target.checked); ctx.refresh(); } })));
        });
        return XN.ui.card(XN.t("app.src.tools.title") + " (" + list.filter(function (s) { return s.installed; }).length + "/" + list.length + ")", h("div.stack-l",
            h("p.muted.small", XN.t("app.src.tools.lead")),
            h("div.callout", XN.icon("info"), " ", XN.t("app.src.tools.note")),
            table([{ label: XN.t("app.src.col.name") }, { label: XN.t("app.src.col.access") }, { label: XN.t("app.src.tools.version") }, { label: XN.t("app.src.tools.path") }, { label: XN.t("app.src.col.on") }], rows)));
    }

    function pwnedCard(ctx) {
        const on = net().enabled("pwned-passwords");
        return XN.ui.card(XN.t("app.src.pwn.title"), h("div.stack-l",
            h("p.muted.small", XN.t("app.src.pwn.lead")),
            sw(on, XN.t("app.src.pwn.toggle"), XN.t("app.src.pwn.toggle_text"), function (ev) { net().setEnabled("pwned-passwords", ev.target.checked); ctx.refresh(); }),
            h("dl.kv",
                h("dt", XN.t("app.src.pwn.sent")), h("dd", h("code", "A94F2"), " ", h("span.muted.small", XN.t("app.src.pwn.sent_note"))),
                h("dt", XN.t("app.src.pwn.kept")), h("dd", h("span.muted.small", XN.t("app.src.pwn.kept_note"))),
                h("dt", XN.t("app.src.pwn.host")), h("dd", h("span.mono", net().get("pwned-passwords").host || "-"))),
            on ? h("div.callout.warn", XN.icon("alert"), " ", XN.t("app.src.pwn.on_note")) : h("p.muted.small", XN.icon("lock"), " ", XN.t("app.src.pwn.off_note"))));
    }

    function logCard(ctx, flags) {
        const runs = net().log();
        const body = runs.length ? table([{ label: XN.t("app.src.log.date") }, { label: XN.t("app.src.log.kind") }, { label: XN.t("app.src.log.seed") }, { label: XN.t("app.src.log.tools") }, { label: XN.t("app.src.log.route") }, { label: XN.t("app.src.log.findings"), cls: "num" }],
            runs.map(function (r) {
                return h("tr", h("td.nowrap", XN.i18n.date(r.date, "short")), h("td.nowrap", XN.t("app.src.log.kind." + r.kind)), h("td", h("span.mono", seedText(r.seed, flags.sensitive))),
                    h("td", r.tools.map(function (id) { const t = net().get(id); return t ? t.name : id; }).join(", ")), h("td.nowrap", routeName(r.route)), h("td.num", String(r.findings)));
            })) : XN.ui.empty(XN.t("app.src.log.empty"), "clock");
        return XN.ui.card(XN.t("app.src.log.title"), h("div.stack-l",
            h("p.muted.small", XN.t("app.src.log.lead")),
            flags.sensitive ? h("p.muted.small", XN.icon("fingerprint"), " ", XN.t("app.src.log.masked")) : null,
            body,
            h("div.cluster", h("button.btn", { type: "button", disabled: !runs.length, onclick: function () {
                XN.ui.confirm(XN.t("app.src.log.clear_title"), XN.t("app.src.log.clear_text", { n: runs.length }), function () { net().clearLog(); XN.ui.toast(XN.t("app.src.log.cleared")); ctx.refresh(); });
            } }, XN.icon("trash"), XN.t("app.src.log.clear")))));
    }

    function legalCard(ctx) {
        const seen = net().legalSeen();
        return XN.ui.card(XN.t("app.src.legal.title"), h("div.stack-l",
            h("div.callout" + (seen ? "" : ".warn"), XN.icon("info"), h("div", [XN.t("app.src.legal.p1"), XN.t("app.src.legal.p2"), XN.t("app.src.legal.p3")].map(function (line) { return h("p", { style: { margin: "0 0 var(--gap-s)" } }, line); }))),
            seen ? h("p.muted.small", XN.icon("check"), " ", XN.t("app.src.legal.seen"))
                : h("div.cluster", h("span.muted.small", XN.t("app.src.legal.unseen")),
                    h("button.btn.primary", { type: "button", onclick: function () { net().setLegalSeen(); ctx.refresh(); } }, XN.icon("check"), XN.t("app.src.legal.ack")))));
    }

    app.sections.sources = function (ctx, base) {
        const flags = app.baseFlags(base);
        return h("div.app-src", [
            h("p.muted", XN.t("app.src.lead")),
            routeCard(ctx, base, flags), policyCard(ctx, flags), searxCard(ctx), sourcesCard(ctx), keysCard(ctx), toolsCard(ctx), pwnedCard(ctx), logCard(ctx, flags), legalCard(ctx),
        ]);
    };
})();
