/* xnote POC - application screens: settings > MCP. Off at every launch (enable switch), automatic or chosen port, the
   table of the 5 modes with their warnings, the author name and the "<name> · ai" tag, the notice sent to the AI for a
   sensitive base, the AI call log and the inbox of proposals (diff, accept / edit / refuse). Simulated: no server runs.
   Registers XN.app.sections.mcp. Sub-views: #/app/settings/mcp/setup | log | inbox. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;

    function setup(ctx, base, set) {
        const mcp = set.mcp;
        const flags = app.baseFlags(base);
        const endpoint = "http://127.0.0.1:" + (mcp.port === "auto" ? 41902 : mcp.portValue) + "/mcp";

        /* port: automatic or chosen (1024 to 65535, checked while typing) */
        const portInput = h("input", { type: "number", min: "1024", max: "65535", value: String(mcp.portValue), disabled: mcp.port === "auto", style: { width: "8em" } });
        const portField = XN.ui.field(XN.t("app.mcp.port"), portInput, { help: XN.t("app.mcp.port_help") });
        portInput.addEventListener("input", function () {
            const n = Number(portInput.value);
            const bad = !isFinite(n) || n < 1024 || n > 65535 || Math.floor(n) !== n;
            portField.setError(bad ? XN.t("app.set.err.range", { min: 1024, max: 65535 }) : "");
            if (!bad) { mcp.portValue = n; }
        });

        const server = XN.ui.panel({ title: XN.t("app.mcp.title"), icon: "bolt",
            footer: mcp.enabled ? [XN.ui.dot("ok", XN.t("app.mcp.running")), h("code.grow", endpoint), XN.ui.copyButton(endpoint, XN.t("app.mcp.endpoint"))] : [XN.ui.dot("", XN.t("app.mcp.stopped"))] },
            h("div.stack-l",
                h("p.muted", XN.t("app.mcp.lead")),
                h("label.app-switch", h("input", { type: "checkbox", checked: mcp.enabled, onchange: function (ev) { mcp.enabled = ev.target.checked; ctx.refresh(); } }),
                    h("span", h("b", XN.t("app.mcp.enable")), h("small", XN.t("app.mcp.enable_note")))),
                h("div.cluster", { style: { alignItems: "flex-start" } },
                    XN.ui.field(XN.t("app.mcp.port"), XN.ui.seg([{ value: "auto", label: XN.t("app.mcp.port_auto") }, { value: "chosen", label: XN.t("app.mcp.port_chosen") }], mcp.port, function (v) { mcp.port = v; ctx.refresh(); }, XN.t("app.mcp.port"))),
                    mcp.port === "chosen" ? portField.el : null)));

        /* the 5 modes: one row each, the chosen one selected, the warnings in a column of its own */
        const modes = XN.ui.panel({ title: XN.t("app.mcp.modes"), icon: "shield", flush: true },
            h("div.app-pad", h("p.muted.small", XN.t("app.mcp.modes_note"))),
            XN.ui.table({
                caption: XN.t("app.mcp.modes"), rows: app.MCP_MODES, rowId: function (m) { return m.id; }, selected: mcp.mode,
                cols: [
                    { key: "mode", label: XN.t("app.mcp.col.mode"), render: function (m) {
                        return h("label.cluster.app-radio", h("input", { type: "radio", name: "mcp-mode", checked: mcp.mode === m.id, "aria-label": XN.t("app.mcp.mode." + m.id), onchange: function () { mcp.mode = m.id; ctx.refresh(); } }), h("code", m.id));
                    } },
                    { key: "reads", label: XN.t("app.mcp.col.reads"), render: function (m) { return XN.t(m.reads ? "app.yes" : "app.no"); } },
                    { key: "writes", label: XN.t("app.mcp.col.writes"), render: function (m) { return XN.t("app.mcp.writes." + m.writes); } },
                    { key: "warning", label: XN.t("app.mcp.col.warning"), render: function (m) { return m.warn ? XN.ui.tag(XN.t("app.mcp.warn." + m.warn), "warn") : "-"; } },
                    { key: "what", label: XN.t("app.mcp.col.what"), render: function (m) { return h("span.small.app-what", XN.t("app.mcp.mode." + m.id)); } },
                ],
            }),
            h("div.app-pad", h("div.callout", XN.t("app.mcp.refused_note"))));

        /* signature: the author name (1 to 24 characters), with the tag the base will show */
        const authorTag = h("span.chip.on", XN.icon("bolt"), app.authorTag(mcp.author));
        const author = h("input", { type: "text", value: mcp.author, maxlength: "40", autocomplete: "off" });
        const authorField = XN.ui.field(XN.t("app.mcp.author"), author, { help: XN.t("app.mcp.author_help"), required: true });
        author.addEventListener("input", function () {
            const v = author.value.trim();
            authorField.setError(!v ? XN.t("app.mcp.author_empty") : v.length > 24 ? XN.t("app.set.err.alias_long") : "");
            if (v && v.length <= 24) { mcp.author = author.value; authorTag.lastChild.textContent = app.authorTag(mcp.author); }
        });
        const signature = XN.ui.panel({ title: XN.t("app.mcp.signature"), icon: "edit", footer: [h("span.muted.small", XN.t("app.mcp.tag_preview")), authorTag] },
            h("div.stack-l", h("p.muted.small", XN.t("app.mcp.signature_note")), authorField.el));

        const notice = XN.ui.panel({ title: XN.t("app.mcp.notice"), icon: "fingerprint",
            actions: flags.sensitive ? [h("span.badge.warn", XN.icon("fingerprint"), XN.t("app.mcp.notice_on"))] : [] },
            h("div.stack-l", h("p.muted.small", XN.t("app.mcp.notice_note")), h("pre.app-wrap", h("code", XN.t("app.mcp.notice_text")))));
        return h("div.stack-l", server, modes, signature, notice);
    }

    function log(ctx, base, set) {
        const mcp = set.mcp;
        const tool = h("select", { "aria-label": XN.t("app.mcp.sim_tool") }, Object.keys(app.MCP_TOOLS).map(function (t) { return h("option", { value: t }, t); }));
        tool.value = "propose_edit";
        return XN.ui.panel({ title: XN.t("app.mcp.log"), icon: "list", flush: true },
            h("div.app-pad.stack-l", h("p.muted.small", XN.t("app.mcp.log_note")),
                !mcp.enabled ? h("div.callout.warn", XN.t("app.mcp.sim_off")) : null,
                XN.ui.toolbar({ filters: [XN.ui.field(XN.t("app.mcp.sim_tool"), tool)], count: app.tn("app.mcp.calls", mcp.log.length),
                    actions: [{ label: XN.t("app.mcp.sim"), icon: "bolt", onClick: function () { app.mcpIncoming({ tool: tool.value, args: "Mooring checklist" }); ctx.refresh(); } }] })),
            XN.ui.table({
                caption: XN.t("app.mcp.log"), rows: mcp.log, rowId: function (c, i) { return i; },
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

    function diffBlock(p) {
        return h("pre.app-diff", { tabindex: "0", role: "region", "aria-label": XN.t("app.mcp.diff") }, app.diffLines(p.before, p.after).map(function (l) {
            return h("div.ln" + (l.t === "+" ? ".add" : l.t === "-" ? ".del" : ""), h("span.sg", l.t === "=" ? " " : l.t), l.text || " ");
        }));
    }
    function editProposal(ctx, p) {
        const area = h("textarea", { rows: 10, "aria-label": XN.t("app.mcp.edit_field"), style: { fontFamily: "var(--mono)" } });
        area.value = p.after;
        XN.ui.modal({ title: XN.t("app.mcp.edit_title", { target: p.target }), width: 640, body: h("div.stack", h("p.muted.small", XN.t("app.mcp.edit_note")), area),
            actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("app.mcp.accept_edit"), primary: true, onClick: function () { p.after = area.value; p.status = "accepted"; XN.ui.toast(XN.t("app.mcp.accepted", { tag: app.authorTag(p.author) })); ctx.refresh(); } }] });
    }
    function inbox(ctx, base, set) {
        const mcp = set.mcp;
        const pending = mcp.inbox.filter(function (p) { return p.status === "pending"; });
        const done = mcp.inbox.filter(function (p) { return p.status !== "pending"; });
        function card(p) {
            const open = p.status === "pending";
            return XN.ui.panel({ title: p.target, icon: "edit", actions: [XN.ui.tag(XN.t("app.mcp.kind." + p.kind), "accent"), h("span.chip", XN.icon("bolt"), app.authorTag(p.author)), h("span.muted.xs.nowrap", p.at)],
                footer: open ? [h("span.grow"),
                    XN.ui.action({ label: XN.t("app.mcp.refuse"), icon: "close", onClick: function () { p.status = "refused"; XN.ui.toast(XN.t("app.mcp.refused_toast")); ctx.refresh(); } }),
                    XN.ui.action({ label: XN.t("ui.edit"), icon: "edit", onClick: function () { editProposal(ctx, p); } }),
                    XN.ui.action({ label: XN.t("app.mcp.accept"), icon: "check", primary: true, onClick: function () { p.status = "accepted"; XN.ui.toast(XN.t("app.mcp.accepted", { tag: app.authorTag(p.author) })); ctx.refresh(); } })]
                    : [XN.ui.dot(p.status === "accepted" ? "ok" : "warn", XN.t("app.mcp.status." + p.status))] },
                diffBlock(p));
        }
        return h("div.stack-l",
            h("p.muted", XN.t("app.mcp.inbox_lead")),
            pending.length ? pending.map(card) : XN.ui.state({ kind: "empty", icon: "inbox", title: XN.t("app.mcp.inbox_empty"), text: XN.t("app.mcp.inbox_empty_text") }),
            done.length ? XN.ui.section(XN.t("app.mcp.inbox_done"), null, done.map(card)) : null);
    }

    app.sections.mcp = function (ctx, base, set) {
        const sub = ["setup", "log", "inbox"].indexOf(ctx.sub) >= 0 ? ctx.sub : "setup";
        const pending = app.pendingProposals(base);
        const tabs = XN.ui.tabs([
            { value: "setup", label: XN.t("app.mcp.tab.setup"), icon: "settings" }, { value: "log", label: XN.t("app.mcp.tab.log"), icon: "list" },
            { value: "inbox", label: XN.t("app.mcp.tab.inbox") + (pending ? " (" + pending + ")" : ""), icon: "inbox" },
        ], sub, function (v) { XN.router.go(XN.router.href("app.settings", "mcp", v, base.id)); });
        return h("div.stack-l", tabs, { setup: setup, log: log, inbox: inbox }[sub](ctx, base, set));
    };
})();
