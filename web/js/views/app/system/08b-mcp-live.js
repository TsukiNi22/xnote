/* xnote - Settings > MCP on a real server (XN.store.isLive): replaces the simulated section of 08-mcp.js by the routes of
   docs/dev/api/M10.md. The MCP server serves one Notebook base; its token is shown here and nowhere else. A proposal is
   applied only on the user's Accept. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;

    XN.i18n.register({
        en: {
            "web.mcp.loading": "Loading…", "web.mcp.local_only": "The MCP server is set up on the computer that runs xnote, not from a paired device.", "web.mcp.token": "Token", "web.mcp.token_note": "A new one at each start. Give it to the AI client only (Authorization: Bearer).",
            "web.mcp.start": "Start", "web.mcp.restart": "Restart with these settings", "web.mcp.stop": "Stop", "web.mcp.reload": "Refresh", "web.mcp.port": "Port (empty: any free one)",
        },
        fr: {
            "web.mcp.loading": "Chargement…", "web.mcp.local_only": "Le serveur MCP se règle sur l'ordinateur qui exécute xnote, pas depuis un appareil associé.", "web.mcp.token": "Jeton", "web.mcp.token_note": "Un nouveau à chaque démarrage. À donner au seul client IA (Authorization: Bearer).",
            "web.mcp.start": "Démarrer", "web.mcp.restart": "Redémarrer avec ces réglages", "web.mcp.stop": "Arrêter", "web.mcp.reload": "Actualiser", "web.mcp.port": "Port (vide : un port libre)",
        },
    });

    if (!XN.store.isLive) { return; }

    let data = null; // { base, state, log, inbox } once loaded
    let loading = false;
    const form = { mode: "read", author: "", port: "" };

    function report(err) { XN.ui.toast((err && err.message) || XN.t("web.live.failed"), "warn"); }

    function load(ctx) {
        if (loading) { return; }
        loading = true;
        XN.store.load("notebook").then(function () {
            const base = XN.store.baseId("notebook");
            if (!base) { throw new Error(XN.t("web.live.no_base")); }
            // a paired device does not reach the MCP server of the computer: the log and the inbox stay
            const server = XN.api.get("/mcp").catch(function (err) {
                if (XN.api.isError(err, "server.local_only")) { return { data: null }; }
                throw err;
            });
            return Promise.all([server, XN.api.get("/mcp/log", { base: base }), XN.api.get("/mcp/inbox", { base: base })]).then(function (res) {
                data = { base: base, state: res[0].data, log: res[1].data, inbox: res[2].data };
                if (data.state && (data.state.enabled || !form.author)) { form.mode = data.state.mode || "read"; form.author = data.state.author || "AI"; }
                loading = false;
                ctx.refresh();
            });
        }).catch(function (err) {
            loading = false;
            report(err);
        });
    }
    function reload(ctx) { data = null; ctx.refresh(); }

    function send(ctx, call) { call.then(function () { reload(ctx); }, function (err) { report(err); reload(ctx); }); }
    function resolve(ctx, p, action, after) {
        const body = { base: data.base, id: p.id, action: action };
        if (after !== undefined) { body.after = after; }
        send(ctx, XN.api.post("/mcp/inbox", body));
    }

    function secretRow(label, value) { return h("div.cluster", h("span.muted", label), h("code.grow", value), XN.ui.copyButton(value, label)); }

    function setup(ctx) {
        const state = data.state;
        if (!state) { return h("div.callout", XN.t("web.mcp.local_only")); }
        const mode = h("select", { "aria-label": XN.t("app.mcp.col.mode"), onchange: function (ev) { form.mode = ev.target.value; ctx.refresh(); } },
            app.MCP_MODES.map(function (m) { return h("option", { value: m.id }, m.id); }));
        mode.value = form.mode;
        const chosen = app.MCP_MODES.filter(function (m) { return m.id === form.mode; })[0];
        const author = h("input", { type: "text", value: form.author, maxlength: "40", autocomplete: "off", oninput: function (ev) { form.author = ev.target.value; } });
        const port = h("input", { type: "number", min: "1024", max: "65535", value: form.port, style: { width: "8em" }, oninput: function (ev) { form.port = ev.target.value; } });
        const start = function () {
            send(ctx, XN.api.put("/mcp", { enabled: true, base: data.base, mode: form.mode, author: form.author.trim(), port: Number(form.port) || 0 }));
        };

        return XN.ui.panel({ title: XN.t("app.mcp.title"), icon: "bolt",
            footer: [XN.ui.dot(state.enabled ? "ok" : "", XN.t(state.enabled ? "app.mcp.running" : "app.mcp.stopped")), h("span.grow"),
                state.enabled ? XN.ui.action({ label: XN.t("web.mcp.stop"), icon: "close", onClick: function () { send(ctx, XN.api.put("/mcp", { enabled: false })); } }) : null,
                XN.ui.action({ label: XN.t(state.enabled ? "web.mcp.restart" : "web.mcp.start"), icon: "check", primary: true, onClick: start })] },
            h("div.stack-l",
                h("p.muted", XN.t("app.mcp.lead")),
                state.enabled ? h("div.stack", secretRow(XN.t("app.mcp.endpoint"), state.url), secretRow(XN.t("web.mcp.token"), state.token), h("p.muted.small", XN.t("web.mcp.token_note"))) : null,
                h("div.cluster", { style: { alignItems: "flex-start" } },
                    XN.ui.field(XN.t("app.mcp.col.mode"), mode, { help: XN.t("app.mcp.mode." + form.mode) }),
                    XN.ui.field(XN.t("app.mcp.author"), author, { help: XN.t("app.mcp.author_help"), required: true }),
                    XN.ui.field(XN.t("web.mcp.port"), port)),
                chosen && chosen.warn ? h("div.callout.warn", XN.t("app.mcp.warn." + chosen.warn)) : null));
    }

    function log() {
        return XN.ui.panel({ title: XN.t("app.mcp.log"), icon: "list", flush: true },
            XN.ui.table({
                caption: XN.t("app.mcp.log"), rows: data.log, rowId: function (c) { return c.id; },
                empty: XN.ui.state({ kind: "empty", icon: "list", title: XN.t("app.mcp.log_empty"), text: XN.t("app.mcp.log_empty_text") }),
                cols: [
                    { key: "at", label: XN.t("app.mcp.col.time"), align: "num" },
                    { key: "tool", label: XN.t("app.mcp.col.tool"), mono: true },
                    { key: "args", label: XN.t("app.mcp.col.args") },
                    { key: "mode", label: XN.t("app.mcp.col.mode"), mono: true },
                    { key: "result", label: XN.t("app.mcp.col.result"), render: function (c) { return XN.ui.dot(c.result === "refused" ? "warn" : c.result === "inbox" ? "info" : "ok", XN.t("app.mcp.result." + c.result)); } },
                    { key: "note", label: XN.t("app.mcp.col.note"), render: function (c) { return h("span.small", c.note); } },
                ],
            }));
    }

    function edit(ctx, p) {
        const area = h("textarea", { rows: 10, "aria-label": XN.t("app.mcp.edit_field"), style: { fontFamily: "var(--mono)" } });
        area.value = p.after;
        XN.ui.modal({ title: XN.t("app.mcp.edit_title", { target: p.target }), width: 640, body: h("div.stack", h("p.muted.small", XN.t("app.mcp.edit_note")), area),
            actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("app.mcp.accept_edit"), primary: true, onClick: function () { resolve(ctx, p, "accept", area.value); } }] });
    }

    function inbox(ctx) {
        function card(p) {
            const lines = app.diffLines(p.before, p.after).map(function (l) {
                return h("div.ln" + (l.t === "+" ? ".add" : l.t === "-" ? ".del" : ""), h("span.sg", l.t === "=" ? " " : l.t), l.text || " ");
            });
            return XN.ui.panel({ title: p.target, icon: "edit", actions: [XN.ui.tag(XN.t("app.mcp.kind." + p.kind), "accent"), h("span.chip", XN.icon("bolt"), app.authorTag(p.author)), h("span.muted.xs.nowrap", p.at)],
                footer: p.status === "pending" ? [h("span.grow"),
                    XN.ui.action({ label: XN.t("app.mcp.refuse"), icon: "close", onClick: function () { resolve(ctx, p, "refuse"); } }),
                    XN.ui.action({ label: XN.t("ui.edit"), icon: "edit", onClick: function () { edit(ctx, p); } }),
                    XN.ui.action({ label: XN.t("app.mcp.accept"), icon: "check", primary: true, onClick: function () { resolve(ctx, p, "accept"); } })]
                    : [XN.ui.dot(p.status === "accepted" ? "ok" : "warn", XN.t("app.mcp.status." + p.status))] },
                h("pre.app-diff", { tabindex: "0", role: "region", "aria-label": XN.t("app.mcp.diff") }, lines));
        }

        return h("div.stack-l", h("p.muted", XN.t("app.mcp.inbox_lead")),
            data.inbox.length ? data.inbox.map(card) : XN.ui.state({ kind: "empty", icon: "inbox", title: XN.t("app.mcp.inbox_empty"), text: XN.t("app.mcp.inbox_empty_text") }));
    }

    app.sections.mcp = function (ctx, base) {
        const sub = ["setup", "log", "inbox"].indexOf(ctx.sub) >= 0 ? ctx.sub : "setup";
        if (!data) {
            load(ctx);
            return h("p.muted", XN.t("web.mcp.loading"));
        }
        const pending = data.inbox.filter(function (p) { return p.status === "pending"; }).length;
        const tabs = XN.ui.tabs([
            { value: "setup", label: XN.t("app.mcp.tab.setup"), icon: "settings" }, { value: "log", label: XN.t("app.mcp.tab.log"), icon: "list" },
            { value: "inbox", label: XN.t("app.mcp.tab.inbox") + (pending ? " (" + pending + ")" : ""), icon: "inbox" },
        ], sub, function (v) { XN.router.go(XN.router.href("app.settings", "mcp", v, base.id)); });
        const reloadButton = XN.ui.action({ label: XN.t("web.mcp.reload"), icon: "refresh", onClick: function () { reload(ctx); } });

        return h("div.stack-l", h("div.cluster", tabs, h("span.grow"), reloadButton), { setup: setup, log: log, inbox: inbox }[sub](ctx));
    };
})();
