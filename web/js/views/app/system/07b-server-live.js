/* xnote - Settings > Server on a real server (XN.store.isLive): replaces the simulated section of 07-server.js by the routes of
   docs/dev/api/M10.md. The mode, the address and the pairing code are managed on the computer that runs xnote only; a paired device
   sees the state and can revoke devices. The rights of a device (run tools, lower the network route) are given on the computer only. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;

    XN.i18n.register({
        en: { "web.srv.loading": "Loading…", "web.srv.limits_title": "What server mode does not protect", "web.srv.limit_http": "The page travels over plain HTTP: an active attacker on the network can serve a changed one and read your pairing code. Use Tailscale on a network you do not trust.", "web.srv.limit_timing": "The cryptography of the page does not run in constant time.", "web.srv.limit_pairing": "Another device of the network can keep a pairing from succeeding.", "web.srv.limit_device": "A paired device acts as you: it reads and changes the unlocked bases and their settings, and sends their lookups and web searches. It runs no tool on this computer and lowers no protection of the network route unless you allow it, device by device.", "web.srv.rights": "Allowed", "web.srv.right_tools": "Run tools on this PC", "web.srv.right_route": "Change the network route", "web.srv.next": "Rights of the next paired device", "web.srv.rights_note": "Off by default. Without them a device can still make the route more private (direct, then SOCKS5, then Tor). Removing a right stops its running tool.", "web.srv.none_allowed": "Nothing more", "web.srv.denied_tools": "Not allowed for this device. On the computer that runs xnote: Settings > Server > paired devices, 'Run tools on this PC'.", "web.srv.denied_protection": "Not allowed from a paired device: it would lower the protection of a base. Do it on the computer that runs xnote.", "web.srv.denied_route": "Not allowed for this device. On the computer that runs xnote: Settings > Server > paired devices, 'Change the network route'.", "web.srv.renew": "New code", "web.srv.apply": "Listen on this address", "web.srv.none": "No address on this kind of network.", "web.srv.remote": "Change the server mode on the computer that runs xnote." },
        fr: { "web.srv.loading": "Chargement…", "web.srv.limits_title": "Ce que le mode serveur ne protège pas", "web.srv.limit_http": "La page voyage en HTTP simple : un attaquant actif sur le réseau peut en servir une modifiée et lire votre code d'association. Utilisez Tailscale sur un réseau peu sûr.", "web.srv.limit_timing": "La cryptographie de la page ne s'exécute pas en temps constant.", "web.srv.limit_pairing": "Un autre appareil du réseau peut empêcher une association d'aboutir.", "web.srv.limit_device": "Un appareil associé agit comme vous : il lit et modifie les bases déverrouillées et leurs réglages, et envoie leurs recherches. Il ne lance aucun outil sur cet ordinateur et ne baisse aucune protection de la route réseau sans votre autorisation, appareil par appareil.", "web.srv.rights": "Autorisé", "web.srv.right_tools": "Lancer des outils sur ce PC", "web.srv.right_route": "Changer la route réseau", "web.srv.next": "Droits du prochain appareil associé", "web.srv.rights_note": "Désactivés par défaut. Sans eux, un appareil peut toujours rendre la route plus privée (directe, puis SOCKS5, puis Tor). Retirer un droit arrête son outil en cours.", "web.srv.none_allowed": "Rien de plus", "web.srv.denied_tools": "Non autorisé pour cet appareil. Sur l'ordinateur qui exécute xnote : Réglages > Serveur > appareils associés, « Lancer des outils sur ce PC ».", "web.srv.denied_protection": "Refusé depuis un appareil associé : cela baisserait la protection d'une base. Faites-le sur l'ordinateur qui exécute xnote.", "web.srv.denied_route": "Non autorisé pour cet appareil. Sur l'ordinateur qui exécute xnote : Réglages > Serveur > appareils associés, « Changer la route réseau ».", "web.srv.renew": "Nouveau code", "web.srv.apply": "Écouter sur cette adresse", "web.srv.none": "Aucune adresse sur ce type de réseau.", "web.srv.remote": "Changez le mode serveur sur l'ordinateur qui exécute xnote." },
    });

    if (!XN.store.isLive) { return; }

    const MODES = [{ id: "off", icon: "close" }, { id: "lan", icon: "globe" }, { id: "tailscale", icon: "link" }, { id: "other", icon: "external" }];
    let data = null; // { server, devices } once loaded
    let loading = false;
    let asked = ""; // "other" picked, waiting for its address
    let host = "";

    function report(err) { XN.ui.toast((err && err.message) || XN.t("web.live.failed"), "warn"); }

    function load(ctx) {
        if (loading) { return; }
        loading = true;
        Promise.all([XN.api.get("/server"), XN.api.get("/devices")]).then(function (res) {
            data = { server: res[0].data, devices: res[1].data.devices };
            loading = false;
            ctx.refresh();
        }, function (err) {
            loading = false;
            report(err);
        });
    }
    function reload(ctx) { data = null; ctx.refresh(); }
    function send(ctx, call) { call.then(function () { reload(ctx); }, function (err) { report(err); reload(ctx); }); }
    function apply(ctx, body) { send(ctx, XN.api.put("/server", body)); }

    function pick(ctx, mode) {
        asked = mode === "other" ? mode : "";
        if (mode === "other") { ctx.refresh(); } else { apply(ctx, { mode: mode }); }
    }

    function setup(ctx) {
        const server = data.server;
        const remote = !!(XN.remote && XN.remote.active);
        const current = asked || server.mode;
        const tiles = app.radios(XN.t("app.srv.mode"), MODES.map(function (m) {
            const none = !remote && !!server.available && Array.isArray(server.available[m.id]) && !server.available[m.id].length;
            return app.optTile({ icon: m.icon, title: XN.t("app.srv.mode." + m.id), text: XN.t("app.srv.mode." + m.id + "_text"), on: current === m.id, disabled: remote || none, reason: XN.t(remote ? "web.srv.remote" : "web.srv.none"), onClick: function () { pick(ctx, m.id); } });
        }));
        const input = h("input", { type: "text", value: host, autocomplete: "off", spellcheck: "false", oninput: function (ev) { host = ev.target.value; } });
        return XN.ui.panel({ title: XN.t("app.srv.title"), icon: "globe",
            footer: server.enabled ? [XN.ui.dot("ok", XN.t("app.srv.running")), h("code.grow", server.url), XN.ui.copyButton(server.url, XN.t("app.srv.address"))] : [XN.ui.dot("", XN.t("app.srv.stopped"))] },
            h("div.stack-l",
                h("p.muted", XN.t("app.srv.lead")),
                app.serverLimits(),
                tiles,
                current === "other" ? h("div.callout.warn", XN.t("app.srv.discouraged_text")) : null,
                asked ? h("div.cluster", XN.ui.field(XN.t("app.srv.host"), input, { help: XN.t("app.srv.host_help"), required: true }),
                    XN.ui.action({ label: XN.t("web.srv.apply"), icon: "check", primary: true, onClick: function () { apply(ctx, { mode: "other", host: host.trim() }); asked = ""; } })) : null));
    }

    /* the two rights as check boxes; `save` receives the one which changed */
    function boxes(rights, save) {
        return h("div.stack", ["tools", "route"].map(function (right) {
            return h("label.cluster", h("input", { type: "checkbox", checked: !!rights[right], "data-right": right, onchange: function (ev) {
                const change = {};
                change[right] = ev.target.checked;
                save(change);
            } }), " ", XN.t("web.srv.right_" + right));
        }));
    }
    /* only the computer which runs xnote gives rights: a paired device reads what it has */
    function rightsOf(ctx, d) {
        const rights = d.rights || {};
        if (data.server.next) { return boxes(rights, function (change) { send(ctx, XN.api.put("/devices/" + encodeURIComponent(d.id), change)); }); }
        const given = ["tools", "route"].filter(function (right) { return rights[right]; }).map(function (right) { return XN.t("web.srv.right_" + right); });
        return given.join(", ") || XN.t("web.srv.none_allowed");
    }

    function code(ctx) {
        const value = data.server.code;
        return XN.ui.panel({ title: XN.t("app.srv.pair"), icon: "plus", actions: [XN.ui.action({ label: XN.t("web.srv.renew"), icon: "refresh", onClick: function () { apply(ctx, { renew: true }); } })] },
            h("div.stack", XN.ui.props([{ k: XN.t("app.srv.code"), v: h("span.app-code", { "aria-label": XN.t("app.srv.code") }, value), copy: value }]), h("p.muted.small", XN.t("app.srv.code_note")),
                h("b", XN.t("web.srv.next")), boxes(data.server.next || {}, function (change) { apply(ctx, { next: change }); }), h("p.muted.small", XN.t("web.srv.rights_note"))));
    }

    function devices(ctx) {
        return XN.ui.panel({ title: XN.t("app.srv.devices"), icon: "users", flush: true },
            XN.ui.table({
                caption: XN.t("app.srv.devices"), rows: data.devices, rowId: function (d) { return d.id; },
                empty: XN.ui.state({ kind: "empty", icon: "globe", title: XN.t("app.srv.no_devices"), text: XN.t("app.srv.no_devices_text") }),
                cols: [
                    { key: "name", label: XN.t("app.srv.col.name"), render: function (d) { return h("b", d.name); } },
                    { key: "paired", label: XN.t("app.srv.col.paired"), render: function (d) { return XN.i18n.date(d.paired.slice(0, 10), "short"); } },
                    { key: "seen", label: XN.t("app.srv.col.seen"), render: function (d) { return d.seen.replace("T", " ").slice(0, 16); } },
                    { key: "rights", label: XN.t("web.srv.rights"), render: function (d) { return rightsOf(ctx, d); } },
                ],
                actions: data.server.next ? function (d) { /* from this computer only */
                    return [{ label: XN.t("app.srv.revoke"), icon: "close", danger: true, onClick: function () {
                        XN.ui.confirmDanger(XN.t("app.srv.revoke_title", { name: d.name }), XN.t("app.srv.revoke_text"), function () { send(ctx, XN.api.del("/devices/" + encodeURIComponent(d.id))); }, XN.t("app.srv.revoke"));
                    } }];
                } : null,
            }));
    }

    app.sections.server = function (ctx) {
        if (!data) {
            load(ctx);
            return h("p.muted", XN.t("web.srv.loading"));
        }
        return h("div.stack-l", setup(ctx), data.server.enabled && data.server.code ? code(ctx) : null, devices(ctx),
            h("div.callout", XN.icon("alert"), " ", h("b", XN.t("app.srv.wipe_title")), " ", XN.t("app.srv.wipe_text")));
    };
})();
