/* xnote POC - application screens: settings > Server. Off / localhost / LAN / Tailscale / other (discouraged), the short
   session code, the PAKE pairing steps, the connected devices (revocable) and the "page wiped when the server stops
   answering" note. Everything is simulated: no socket is opened. Registers XN.app.sections.server. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;

    const MODES = [
        { id: "off", icon: "close", addr: null }, { id: "localhost", icon: "terminal", addr: "127.0.0.1" }, { id: "lan", icon: "globe", addr: "192.0.2.34" },
        { id: "tailscale", icon: "link", addr: "100.64.12.7" }, { id: "other", icon: "external", addr: "198.51.100.9" },
    ];
    const NEW_DEVICES = [["Hazel (phone)", "phone"], ["Rowan (laptop)", "laptop"], ["Alder (tablet)", "tablet"], ["Linden (laptop)", "laptop"]];
    const CODE_CHARS = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";

    function newCode() {
        const r = XN.util.rng("code-" + Date.now() + Math.random());
        let out = "";
        for (let i = 0; i < 6; i += 1) { out += CODE_CHARS.charAt(Math.floor(r() * CODE_CHARS.length)); if (i === 2) { out += "-"; } }
        return out;
    }
    function address(srv) {
        const m = MODES.filter(function (x) { return x.id === srv.mode; })[0];
        if (!m || !m.addr) { return ""; }
        const host = srv.mode === "other" && srv.host ? srv.host : m.addr;
        return "http://" + host + ":" + (srv.port === "auto" ? 41873 : srv.port);
    }

    function pairDemo(ctx, srv) {
        const steps = ["code", "pake", "key", "device"];
        const list = h("ul.app-work");
        let at = 0;
        let alive = true;
        function draw() {
            XN.clear(list);
            steps.forEach(function (k, i) {
                const state = at > i ? "done" : at === i ? "now" : "todo";
                list.appendChild(h("li." + state, XN.icon(state === "done" ? "check" : state === "now" ? "refresh" : "clock"), XN.t("app.srv.pair_step." + k)));
            });
        }
        draw();
        const api = XN.ui.modal({ title: XN.t("app.srv.pair_title"), width: 460, onClose: function () { alive = false; }, body: h("div.stack-l", h("p", XN.t("app.srv.pair_code", { code: srv.code })), list, h("p.muted.xs", XN.t("app.srv.pair_sim"))), actions: [{ label: XN.t("ui.close") }] });
        (function tick() {
            setTimeout(function () {
                if (!alive) { return; }
                at += 1;
                draw();
                if (at < steps.length) { tick(); return; }
                const pick = NEW_DEVICES[srv.devices.length % NEW_DEVICES.length];
                srv.devices.unshift({ id: XN.util.uid("dev"), name: pick[0], kind: pick[1], net: srv.mode === "tailscale" ? "tailscale" : "lan", addr: srv.mode === "tailscale" ? "100.64.7." + (20 + srv.devices.length) : "192.0.2." + (70 + srv.devices.length), paired: XN.util.today(), seen: XN.util.today() + " 10:12", agent: "Firefox" });
                srv.code = newCode();
                XN.ui.toast(XN.t("app.srv.paired", { name: pick[0] }));
                api.close();
                ctx.refresh();
            }, 700);
        })();
    }

    /* the host of the "other" mode: an IPv4 address or a host name, checked while typing */
    function validHost(v) { return /^(\d{1,3}\.){3}\d{1,3}$/.test(v) ? v.split(".").every(function (n) { return Number(n) <= 255; }) : /^[a-z0-9]([a-z0-9.-]*[a-z0-9])?$/i.test(v); }

    /* what server mode does not protect (audit/SECURITY.md): on screen before it is turned on, in this view and in the live one
       (07b-server-live.js, which holds the strings) */
    app.serverLimits = function () {
        return h("div.callout.warn.app-srv-limits", h("b", XN.t("web.srv.limits_title")),
            h("ul", ["http", "timing", "pairing", "device"].map(function (limit) { return h("li", XN.t("web.srv.limit_" + limit)); })));
    };

    app.sections.server = function (ctx, base, set) {
        const srv = set.server;
        const flags = app.baseFlags(base);
        if (!srv.code) { srv.code = newCode(); }
        const on = srv.mode !== "off";
        const modeTiles = app.radios(XN.t("app.srv.mode"), MODES.map(function (m) {
            return app.optTile({ icon: m.icon, title: XN.t("app.srv.mode." + m.id), text: XN.t("app.srv.mode." + m.id + "_text"), on: srv.mode === m.id, onClick: function () { srv.mode = m.id; ctx.refresh(); } });
        }));
        let hostField = null;
        if (srv.mode === "other") {
            const input = h("input", { type: "text", value: srv.host || "198.51.100.9", autocomplete: "off", spellcheck: "false" });
            hostField = XN.ui.field(XN.t("app.srv.host"), input, { help: XN.t("app.srv.host_help"), required: true });
            input.addEventListener("input", function () {
                const ok = validHost(input.value.trim());
                hostField.setError(ok ? "" : XN.t("app.srv.host_bad"));
                if (ok) { srv.host = input.value.trim(); }
            });
        }
        const panels = [XN.ui.panel({ title: XN.t("app.srv.title"), icon: "globe", footer: on ? [XN.ui.dot("ok", XN.t("app.srv.running")), h("code.grow", address(srv)), XN.ui.copyButton(address(srv), XN.t("app.srv.address"))] : [XN.ui.dot("", XN.t("app.srv.stopped"))] },
            h("div.stack-l",
                h("p.muted", XN.t("app.srv.lead")), app.serverLimits(), modeTiles,
                on && srv.mode !== "localhost" ? h("div.callout.warn", h("b", XN.t("app.srv.discouraged")), h("p", XN.t("app.srv.discouraged_text")), flags.sensitive ? h("p", h("b", XN.t("app.srv.sensitive_warn"))) : null) : null,
                hostField ? hostField.el : null))];
        if (on) {
            panels.push(XN.ui.panel({ title: XN.t("app.srv.pairing"), icon: "link",
                actions: [{ label: XN.t("app.srv.new_code"), icon: "refresh", onClick: function () { srv.code = newCode(); ctx.refresh(); } },
                    { label: XN.t("app.srv.pair"), icon: "plus", primary: true, onClick: function () { pairDemo(ctx, srv); } }] },
                h("div.app-two",
                    h("div", XN.ui.props([{ k: XN.t("app.srv.code"), v: h("span.app-code", { "aria-label": XN.t("app.srv.code") }, srv.code), copy: srv.code }]), h("p.muted.small", XN.t("app.srv.code_note"))),
                    h("ol.app-pake", ["1", "2", "3", "4", "5"].map(function (n) { return h("li", XN.t("app.srv.pake." + n)); })))));
            panels.push(XN.ui.panel({ title: XN.t("app.srv.devices"), icon: "users", flush: true },
                XN.ui.table({
                    caption: XN.t("app.srv.devices"), rows: srv.devices, rowId: function (d) { return d.id; },
                    empty: XN.ui.state({ kind: "empty", icon: "globe", title: XN.t("app.srv.no_devices"), text: XN.t("app.srv.no_devices_text"), action: { label: XN.t("app.srv.pair"), icon: "plus", onClick: function () { pairDemo(ctx, srv); } } }),
                    cols: [
                        { key: "name", label: XN.t("app.srv.col.name"), render: function (d) { return h("span.cluster", XN.icon(d.kind === "phone" ? "pin" : d.kind === "tablet" ? "cards" : "terminal"), h("b", d.name)); } },
                        { key: "net", label: XN.t("app.srv.col.net"), render: function (d) { return XN.ui.tag(XN.t("app.srv.net." + d.net)); } },
                        { key: "addr", label: XN.t("app.srv.col.addr"), mono: true },
                        { key: "paired", label: XN.t("app.srv.col.paired"), render: function (d) { return XN.i18n.date(d.paired, "short"); } },
                        { key: "seen", label: XN.t("app.srv.col.seen") },
                    ],
                    actions: function (d) {
                        return [{ label: XN.t("app.srv.revoke"), icon: "close", danger: true, onClick: function () {
                            XN.ui.confirmDanger(XN.t("app.srv.revoke_title", { name: d.name }), XN.t("app.srv.revoke_text"), function () { srv.devices = srv.devices.filter(function (x) { return x.id !== d.id; }); XN.ui.toast(XN.t("app.srv.revoked", { name: d.name })); ctx.refresh(); }, XN.t("app.srv.revoke"));
                        } }];
                    },
                })));
        }
        panels.push(h("div.callout", XN.icon("alert"), " ", h("b", XN.t("app.srv.wipe_title")), " ", XN.t("app.srv.wipe_text")));
        return h("div.stack-l", panels);
    };
})();
