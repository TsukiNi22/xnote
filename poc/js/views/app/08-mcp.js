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
        const rows = app.MCP_MODES.map(function (m) {
            const picked = mcp.mode === m.id;
            const lab = function (k) { return { "data-label": XN.t("app.mcp.col." + k) }; };
            return h("tr", { class: picked ? "sel" : "" },
                h("td.nowrap", lab("mode"), h("label.cluster.app-radio", h("input", { type: "radio", name: "mcp-mode", checked: picked, "aria-label": XN.t("app.mcp.mode." + m.id), onchange: function () { mcp.mode = m.id; ctx.refresh(); } }), h("code", m.id))),
                h("td", lab("reads"), XN.t(m.reads ? "app.yes" : "app.no")),
                h("td.nowrap", lab("writes"), XN.t("app.mcp.writes." + m.writes)),
                h("td.nowrap", lab("warning"), m.warn ? h("span.badge.warn", XN.icon("alert"), XN.t("app.mcp.warn." + m.warn)) : h("span.muted", "-")),
                h("td.small.app-what", lab("what"), XN.t("app.mcp.mode." + m.id)));
        });
        const portInput = h("input", { type: "number", min: "1024", max: "65535", value: String(mcp.portValue), disabled: mcp.port === "auto", "aria-label": XN.t("app.mcp.port"), style: { width: "7em" }, oninput: function (ev) { mcp.portValue = Number(ev.target.value) || mcp.portValue; } });
        const authorTag = h("span.chip.on", XN.icon("bolt"), app.authorTag(mcp.author));
        const author = h("input", { type: "text", value: mcp.author, "aria-label": XN.t("app.mcp.author"), style: { width: "100%" }, oninput: function (ev) { mcp.author = ev.target.value; authorTag.lastChild.textContent = app.authorTag(mcp.author); } });
        const endpoint = "http://127.0.0.1:" + (mcp.port === "auto" ? 41902 : mcp.portValue) + "/mcp";
        return h("div",
            XN.ui.card(XN.t("app.mcp.title"), h("div.stack-l",
                h("p.muted", XN.t("app.mcp.lead")),
                h("label.app-switch", h("input", { type: "checkbox", checked: mcp.enabled, onchange: function (ev) { mcp.enabled = ev.target.checked; ctx.refresh(); } }),
                    h("span", h("b", XN.t("app.mcp.enable")), h("small", XN.t("app.mcp.enable_note")))),
                mcp.enabled ? h("div.cluster", h("span.badge.ok", XN.icon("check"), XN.t("app.mcp.running")), h("code", endpoint), h("button.btn.sm", { type: "button", onclick: function () { XN.util.copyText(endpoint); XN.ui.toast(XN.t("ui.copied")); } }, XN.icon("copy"), XN.t("ui.copy"))) : h("div.cluster", h("span.badge", XN.t("app.mcp.stopped"))),
                h("div.cluster", { style: { alignItems: "flex-end" } },
                    XN.ui.field(XN.t("app.mcp.port"), XN.ui.seg([{ value: "auto", label: XN.t("app.mcp.port_auto") }, { value: "chosen", label: XN.t("app.mcp.port_chosen") }], mcp.port, function (v) { mcp.port = v; ctx.refresh(); }, XN.t("app.mcp.port"))),
                    portInput))),
            XN.ui.card(XN.t("app.mcp.modes"), h("div.stack-l",
                h("p.muted.small", XN.t("app.mcp.modes_note")),
                h("div.table-wrap", h("table.tbl.app-stack", h("thead", h("tr", ["mode", "reads", "writes", "warning", "what"].map(function (k) { return h("th", { scope: "col" }, XN.t("app.mcp.col." + k)); }))), h("tbody", rows))),
                h("div.callout", XN.t("app.mcp.refused_note")))),
            XN.ui.card(XN.t("app.mcp.signature"), h("div.stack-l",
                h("p.muted.small", XN.t("app.mcp.signature_note")),
                XN.ui.field(XN.t("app.mcp.author"), author),
                h("div.cluster", h("span.muted.small", XN.t("app.mcp.tag_preview")), authorTag))),
            XN.ui.card(XN.t("app.mcp.notice"), h("div.stack-l",
                h("div.cluster", h("p.muted.small", { style: { margin: 0 } }, XN.t("app.mcp.notice_note")), flags.sensitive ? h("span.badge.warn", XN.icon("fingerprint"), XN.t("app.mcp.notice_on")) : h("span.badge", XN.t("app.mcp.notice_off"))),
                h("pre.app-wrap", h("code", XN.t("app.mcp.notice_text"))))));
    }

    function log(ctx, base, set) {
        const mcp = set.mcp;
        const tool = h("select", { "aria-label": XN.t("app.mcp.sim_tool") }, Object.keys(app.MCP_TOOLS).map(function (t) { return h("option", { value: t }, t); }));
        tool.value = "propose_edit";
        const rows = mcp.log.map(function (c) {
            const lab = function (k) { return { "data-label": XN.t("app.mcp.col." + k) }; };
            return h("tr", h("td.nowrap.num", lab("time"), c.at), h("td", lab("tool"), h("code", c.tool)), h("td", lab("args"), c.args || "-"), h("td", lab("mode"), h("code", c.mode)),
                h("td", lab("result"), h("span.badge" + (c.result === "refused" ? ".warn" : c.result === "inbox" ? ".accent" : ".ok"), XN.t("app.mcp.result." + c.result))), h("td.small", lab("note"), c.note));
        });
        return XN.ui.card(XN.t("app.mcp.log"), h("div.stack-l",
            h("p.muted.small", XN.t("app.mcp.log_note")),
            h("div.cluster", { style: { alignItems: "flex-end" } }, XN.ui.field(XN.t("app.mcp.sim_tool"), tool),
                h("button.btn", { type: "button", onclick: function () { app.mcpIncoming({ tool: tool.value, args: "Mooring checklist" }); ctx.refresh(); } }, XN.icon("bolt"), XN.t("app.mcp.sim"))),
            !mcp.enabled ? h("div.callout.warn", XN.t("app.mcp.sim_off")) : null,
            h("div.table-wrap", h("table.tbl.app-stack", h("thead", h("tr", ["time", "tool", "args", "mode", "result", "note"].map(function (k) { return h("th", { scope: "col" }, XN.t("app.mcp.col." + k)); }))), h("tbody", rows)))));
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
            return h("section.card.app-proposal", { class: open ? "" : "done" },
                h("div.card-head", h("h2", p.target), XN.ui.badge(XN.t("app.mcp.kind." + p.kind), "accent"), h("span.chip", XN.icon("bolt"), app.authorTag(p.author)), h("span.muted.xs.nowrap", p.at)),
                diffBlock(p),
                open ? h("div.cluster",
                    h("button.btn.primary", { type: "button", onclick: function () { p.status = "accepted"; XN.ui.toast(XN.t("app.mcp.accepted", { tag: app.authorTag(p.author) })); ctx.refresh(); } }, XN.icon("check"), XN.t("app.mcp.accept")),
                    h("button.btn", { type: "button", onclick: function () { editProposal(ctx, p); } }, XN.icon("edit"), XN.t("ui.edit")),
                    h("button.btn", { type: "button", onclick: function () { p.status = "refused"; XN.ui.toast(XN.t("app.mcp.refused_toast")); ctx.refresh(); } }, XN.icon("close"), XN.t("app.mcp.refuse")))
                    : h("div.cluster", XN.ui.badge(XN.t("app.mcp.status." + p.status), p.status === "accepted" ? "ok" : "warn")));
        }
        return h("div",
            h("p.muted", XN.t("app.mcp.inbox_lead")),
            pending.length ? pending.map(card) : XN.ui.empty(XN.t("app.mcp.inbox_empty"), "inbox"),
            done.length ? h("h3", XN.t("app.mcp.inbox_done")) : null, done.map(card));
    }

    app.sections.mcp = function (ctx, base, set) {
        const sub = ["setup", "log", "inbox"].indexOf(ctx.sub) >= 0 ? ctx.sub : "setup";
        const pending = app.pendingProposals(base);
        const tabs = XN.ui.tabs([
            { value: "setup", label: XN.t("app.mcp.tab.setup"), icon: "settings" }, { value: "log", label: XN.t("app.mcp.tab.log"), icon: "list" },
            { value: "inbox", label: XN.t("app.mcp.tab.inbox") + (pending ? " (" + pending + ")" : ""), icon: "inbox" },
        ], sub, function (v) { XN.router.go(XN.router.href("app.settings", "mcp", v, base.id)); });
        return h("div", tabs, { setup: setup, log: log, inbox: inbox }[sub](ctx, base, set));
    };
})();
