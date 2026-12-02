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

    app.sections.server = function (ctx, base, set) {
        const srv = set.server;
        const flags = app.baseFlags(base);
        if (!srv.code) { srv.code = newCode(); }
        const on = srv.mode !== "off";
        const modeTiles = h("div.app-opts", { role: "radiogroup", "aria-label": XN.t("app.srv.mode") }, MODES.map(function (m) {
            return app.optTile({ icon: m.icon, title: XN.t("app.srv.mode." + m.id), text: XN.t("app.srv.mode." + m.id + "_text"), on: srv.mode === m.id, onClick: function () { srv.mode = m.id; ctx.refresh(); } });
        }));
        const cards = [];
        cards.push(XN.ui.card(XN.t("app.srv.title"), h("div.stack-l",
            h("p.muted", XN.t("app.srv.lead")), modeTiles,
            on && srv.mode !== "localhost" ? h("div.callout.warn", h("b", XN.t("app.srv.discouraged")), h("p", XN.t("app.srv.discouraged_text")), flags.sensitive ? h("p", h("b", XN.t("app.srv.sensitive_warn"))) : null) : null,
            srv.mode === "other" ? XN.ui.field(XN.t("app.srv.host"), h("input", { type: "text", value: srv.host || "198.51.100.9", "aria-label": XN.t("app.srv.host"), oninput: function (ev) { srv.host = ev.target.value; } })) : null,
            on ? h("div.cluster",
                h("span.badge.ok", XN.icon("check"), XN.t("app.srv.running")), h("code", address(srv)),
                h("button.btn.sm", { type: "button", onclick: function () { XN.util.copyText(address(srv)); XN.ui.toast(XN.t("ui.copied")); } }, XN.icon("copy"), XN.t("ui.copy")))
                : h("div.cluster", h("span.badge", XN.t("app.srv.stopped"))))));
        if (on) {
            cards.push(XN.ui.card(XN.t("app.srv.pairing"), h("div.stack-l",
                h("div.cols-2", h("div", h("div.eyebrow", XN.t("app.srv.code")), h("div.app-code", { "aria-label": XN.t("app.srv.code") }, srv.code), h("p.muted.small", XN.t("app.srv.code_note")),
                    h("div.cluster", h("button.btn", { type: "button", onclick: function () { srv.code = newCode(); ctx.refresh(); } }, XN.icon("refresh"), XN.t("app.srv.new_code")),
                        h("button.btn.primary", { type: "button", onclick: function () { pairDemo(ctx, srv); } }, XN.icon("plus"), XN.t("app.srv.pair")))),
                    h("ol.app-pake", ["1", "2", "3", "4", "5"].map(function (n) { return h("li", XN.t("app.srv.pake." + n)); }))))));
            const rows = srv.devices.map(function (d) {
                const lab = function (k) { return { "data-label": XN.t("app.srv.col." + k) }; };
                return h("tr", h("td", lab("name"), h("span.cluster", XN.icon(d.kind === "phone" ? "pin" : d.kind === "tablet" ? "cards" : "terminal"), h("b", d.name))), h("td", lab("net"), XN.ui.badge(XN.t("app.srv.net." + d.net))),
                    h("td", lab("addr"), h("code", d.addr)), h("td.nowrap", lab("paired"), XN.i18n.date(d.paired, "short")), h("td.nowrap", lab("seen"), d.seen),
                    h("td", h("button.btn.sm", { type: "button", onclick: function () { XN.ui.confirm(XN.t("app.srv.revoke_title", { name: d.name }), XN.t("app.srv.revoke_text"), function () { srv.devices = srv.devices.filter(function (x) { return x.id !== d.id; }); XN.ui.toast(XN.t("app.srv.revoked", { name: d.name })); ctx.refresh(); }); } }, XN.icon("close"), XN.t("app.srv.revoke"))));
            });
            cards.push(XN.ui.card(XN.t("app.srv.devices"), srv.devices.length
                ? h("div.table-wrap", h("table.tbl.app-stack", h("thead", h("tr", ["name", "net", "addr", "paired", "seen", ""].map(function (k) { return h("th", { scope: "col" }, k ? XN.t("app.srv.col." + k) : ""); }))), h("tbody", rows)))
                : XN.ui.empty(XN.t("app.srv.no_devices"), "globe")));
        }
        cards.push(h("div.callout", XN.icon("alert"), " ", h("b", XN.t("app.srv.wipe_title")), " ", XN.t("app.srv.wipe_text")));
        return h("div", cards);
    };
})();
