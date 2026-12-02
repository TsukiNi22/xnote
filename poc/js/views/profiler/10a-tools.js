/* xnote POC - Profiler > OSINT tools: the catalogue of local programs and online APIs by input (e-mail, user name, phone,
   domain, IP, image, place, name). A tool opens a panel with what it finds, the command with the current input (copy), its
   license, and either a simulated run through the route of the lookups, or the install methods of the OS and a simulated
   automatic install. Route: #/profiler/tools[/<input>[/<tool>]]. View id: profiler.tools. Catalogue: 00-osint-lib.js */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const pr = XN.profiler;
    const osint = pr.osint;
    const ICONS = { email: "mail", username: "user", phone: "phone", domain: "globe", ip: "database", image: "image", place: "pin", name: "users" };
    const added = {};
    const values = {};
    let os = "fedora";
    let drawer = null;

    window.addEventListener("hashchange", function () { if (drawer) { drawer.close(); } });

    function installed(tool) { return tool.mode === "online" || tool.installed || !!added[tool.id]; }
    /* a first value per input, taken from what the case knows of the current person */
    function seeds() {
        const d = pr.data();
        const person = pr.person();
        const near = pr.lib.neighbours(d, person.id).map(function (id) { return pr.entity(id); }).filter(Boolean);
        function first(type, fallback) {
            const e = near.filter(function (x) { return x.type === type; })[0] || d.entities.filter(function (x) { return x.type === type; })[0];
            return e ? e.name : fallback;
        }
        return { email: first("email", "someone@example.org"), username: first("account", "someone").replace(/^@/, ""), phone: first("phone", "+1 555-0100"), domain: first("domain", "example.org"),
            ip: first("ip", "192.0.2.1"), image: "photo.jpg", place: first("place", "Marlowe Harbour"), name: person.name };
    }
    function valueOf(type) { return values[type] !== undefined ? values[type] : seeds()[type]; }
    function routeText() {
        const route = XN.net.route();
        const proxy = XN.net.proxy(route);
        return route + (proxy ? " " + proxy.host + ":" + proxy.port : "");
    }
    function codeLine(text, what) { return h("div.pr-cmd", h("code", text), ui.copyButton(text, what)); }
    function modeTag(tool) { return ui.tag(XN.t("pr.os.mode." + tool.mode), tool.mode === "online" ? "accent" : ""); }
    function stateNode(tool) {
        if (tool.mode === "online") { return h("span.small.muted", tool.key ? XN.t("pr.os.needs_key") : XN.t("pr.os.keyless")); }
        return installed(tool) ? ui.dot("ok", XN.t("pr.os.installed")) : ui.dot("", XN.t("pr.os.missing"));
    }

    /* ---------- the panel of one tool ---------- */
    function openTool(tool, type, refresh) {
        if (drawer) { drawer.close(); }
        const input = h("input", { type: "text", value: valueOf(type), autocomplete: "off", spellcheck: "false" });
        const field = ui.field(XN.t("pr.os.input", { type: XN.t("pr.os.type." + type) }), input, {});
        const command = h("div");
        const out = h("div.stack-l");
        let console_ = null;
        let timer = 0;
        function stop() { if (timer) { clearTimeout(timer); timer = 0; } }
        function ready() { return osint.valid(type, input.value); }
        /* lines appear one by one, then done() */
        function print(lines, done) {
            stop();
            XN.clear(out);
            console_ = h("pre.pr-console", { role: "log", "aria-label": XN.t("pr.os.console"), tabindex: "0" });
            out.appendChild(console_);
            let i = 0;
            function next() {
                console_.textContent += (i ? "\n" : "") + lines[i];
                i += 1;
                if (i < lines.length) { timer = setTimeout(next, 220); } else { timer = 0; if (done) { done(); } }
            }
            next();
        }
        function run() {
            if (!ready()) { field.setError(XN.t("pr.os.bad_input")); input.focus(); return; }
            if (tool.sends && !XN.net.allowed().ok) { ui.toast(XN.t("pr.os.sensitive"), "warn"); return; }
            print(osint.run(tool, type, input.value, tool.sends ? routeText() : XN.t("pr.os.nothing_sent")));
        }
        function drawCommand() {
            XN.clear(command);
            const text = osint.command(tool, type, input.value);
            field.setError(text || !input.value.trim() ? "" : XN.t("pr.os.bad_input"));
            command.appendChild(text ? codeLine(text, XN.t("pr.os.command")) : h("p.small.muted", XN.t("pr.os.no_command")));
        }
        input.addEventListener("input", function () { values[type] = input.value; drawCommand(); });
        input.addEventListener("keydown", function (ev) { if (ev.key === "Enter") { ev.preventDefault(); if (installed(tool)) { run(); } } });

        const action = h("div.stack-l");
        function drawAction(focus) {
            XN.clear(action);
            if (installed(tool)) {
                const open = tool.mode === "online" ? ui.action({ label: XN.t("pr.os.open"), icon: "globe", onClick: function () {
                    if (!ready()) { field.setError(XN.t("pr.os.bad_input")); return; }
                    print([XN.t("pr.os.open_sim"), osint.url(tool, input.value)]);
                } }) : ui.action({ label: XN.t("pr.os.open"), icon: "terminal", onClick: function () { print([XN.t("pr.os.open_sim"), "$ " + tool.cmd[type].split(" ")[0] + " --help"]); } });
                const go = ui.action({ label: XN.t("pr.os.run"), icon: "bolt", primary: true, onClick: run });
                action.appendChild(h("div.cluster", go, open));
                if (tool.sends && !XN.net.allowed().ok) { action.appendChild(h("div.callout.warn", XN.icon("shield"), h("span", XN.t("pr.os.sensitive") + " ", h("a", { href: XN.router.href("profiler.lookups") }, XN.t("pr.nav.lookups"))))); }
                else if (tool.sends) { action.appendChild(h("p.xs.muted", XN.t("pr.os.through", { route: routeText() }))); }
                if (focus) { const b = action.querySelector("button"); if (b) { b.focus(); } }
                return;
            }
            const sel = h("select", { onchange: function (ev) { os = ev.target.value; drawAction(); const s2 = action.querySelector("select"); if (s2) { s2.focus(); } } },
                osint.OSES.map(function (o) { return h("option", { value: o, selected: o === os }, XN.t("pr.os.os." + o)); }));
            const list = osint.installs(tool, os);
            action.appendChild(ui.field(XN.t("pr.os.os"), sel));
            if (!list.length) { action.appendChild(h("p.small.muted", XN.t("pr.os.no_method"))); return; }
            action.appendChild(h("dl.pr-installs", list.map(function (m) { return [h("dt", m.method), h("dd", codeLine(m.cmd, m.method))]; })));
            action.appendChild(h("div.cluster", ui.action({ label: XN.t("pr.os.auto"), icon: "download", primary: true, onClick: function () {
                print(osint.installLog(tool, list[0]), function () {
                    added[tool.id] = true;
                    drawAction(true);
                    refresh();
                });
            } }), h("span.xs.muted", XN.t("pr.os.auto_sim", { method: list[0].method }))));
        }
        drawCommand();
        drawAction();
        const body = h("div.stack-l",
            h("p", { style: { margin: 0 } }, pr.pick(tool.what)),
            ui.props([
                { k: XN.t("pr.os.kind"), v: h("span.cluster", modeTag(tool), stateNode(tool), tool.version ? h("span.xs.muted", "v" + tool.version) : null) },
                { k: XN.t("pr.os.finds_from"), v: tool.inputs.map(function (i) { return XN.t("pr.os.type." + i); }).join(", ") },
                { k: XN.t("pr.os.license"), v: tool.license },
            ]),
            field, command, action, out);
        const self = ui.drawer({ title: tool.name, width: 520, body: body, onClose: function () { stop(); if (drawer === self) { drawer = null; } } });
        drawer = self;
        input.focus();
    }

    XN.views.register("profiler.tools", {
        titleKey: "pr.nav.tools", icon: "bolt", section: "analysis", order: 56, keywords: "osint tools outils holehe maigret sherlock exiftool shodan whois install installer",
        count: function () { return osint.TOOLS.length; },
        render: function (ctx) {
            const st = ctx.local;
            const key = ctx.params.join("/");
            let wanted = null;
            if (key !== st.appliedKey) {
                st.appliedKey = key;
                if (osint.INPUTS.indexOf(ctx.params[0]) >= 0) { st.type = ctx.params[0]; }
                if (ctx.params[1]) { wanted = osint.get(ctx.params[1]); }
            }
            st.type = st.type === undefined ? "" : st.type;
            st.mode = st.mode || "";
            st.query = st.query || "";
            const listBox = h("div");
            const count = h("span.muted.small");

            function rows(type) {
                let list = osint.forInput(type).filter(function (x) {
                    return st.mode === "" || (st.mode === "installed" ? x.mode === "local" && installed(x) : x.mode === st.mode);
                });
                if (st.query.trim()) {
                    const found = list.map(function (x) { return { tool: x, name: x.name, what: pr.pick(x.what), input: XN.t("pr.os.type." + type) }; });
                    list = XN.search.filter(found, st.query, { fields: ["name", "what", "input"], keepOrder: true }).map(function (r) { return r.tool; });
                }
                return list;
            }
            function open(tool, type) { openTool(tool, type, drawList); }
            function drawList() {
                XN.clear(listBox);
                XN.clear(count);
                const groups = (st.type ? [st.type] : osint.INPUTS).map(function (type) {
                    return { title: XN.t("pr.os.type." + type), rows: rows(type).map(function (tool) { return { tool: tool, type: type }; }) };
                });
                const total = groups.reduce(function (n, g) { return n + g.rows.length; }, 0);
                /* a tool listed under several inputs counts once */
                const unique = {};
                groups.forEach(function (g) { g.rows.forEach(function (r) { unique[r.tool.id] = true; }); });
                const tools = Object.keys(unique).length;
                count.appendChild(document.createTextNode(pr.plural("pr.os.count", tools)));
                if (!total) {
                    listBox.appendChild(ui.state({ kind: "empty", icon: "search", title: XN.t("pr.os.none"), action: { label: XN.t("ui.reset"), icon: "refresh", onClick: function () { st.query = ""; st.mode = ""; st.type = ""; ctx.refresh(); } } }));
                    return;
                }
                listBox.appendChild(ui.panel({ flush: true, title: XN.t("pr.os.catalogue"), icon: "list", count: tools }, ui.table({
                    caption: XN.t("pr.nav.tools"), fixed: true, groups: groups, rowId: function (r) { return r.type + "-" + r.tool.id; }, onRow: function (r) { open(r.tool, r.type); },
                    cols: [
                        { key: "name", label: XN.t("pr.os.tool"), width: "22%", render: function (r) { return h("b", r.tool.name); } },
                        { key: "what", label: XN.t("pr.os.finds"), render: function (r) { return pr.pick(r.tool.what); } },
                        { key: "mode", label: XN.t("pr.os.kind"), width: "92px", render: function (r) { return modeTag(r.tool); } },
                        { key: "state", label: XN.t("pr.os.state"), width: "130px", render: function (r) { return stateNode(r.tool); } },
                        { key: "license", label: XN.t("pr.os.license"), width: "120px", render: function (r) { return h("span.xs.muted", r.tool.license); } },
                    ],
                })));
            }

            /* the value used by the commands, for the chosen input */
            const valueBox = h("span.pr-os-value");
            function drawValue() {
                XN.clear(valueBox);
                if (!st.type) { valueBox.appendChild(h("span.xs.muted", XN.t("pr.os.pick_input"))); return; }
                const input = h("input", { type: "text", value: valueOf(st.type), "aria-label": XN.t("pr.os.input", { type: XN.t("pr.os.type." + st.type) }), autocomplete: "off", spellcheck: "false",
                    oninput: function (ev) { values[st.type] = ev.target.value; } });
                const icon = XN.icon(ICONS[st.type]);
                if (icon) { valueBox.appendChild(icon); }
                valueBox.appendChild(input);
            }
            const types = h("div.pr-os-types", { role: "group", "aria-label": XN.t("pr.os.inputs") }, [""].concat(osint.INPUTS).map(function (type) {
                return h("button.chip" + (st.type === type ? ".on" : ""), { type: "button", "aria-pressed": String(st.type === type), onclick: function () {
                    st.type = type;
                    Array.prototype.forEach.call(types.querySelectorAll("button"), function (b) {
                        const on = b.getAttribute("data-type") === type;
                        b.classList.toggle("on", on);
                        b.setAttribute("aria-pressed", String(on));
                    });
                    drawValue();
                    drawList();
                }, "data-type": type }, type ? XN.icon(ICONS[type]) : null, type ? XN.t("pr.os.type." + type) : XN.t("ui.all"));
            }));
            const search = h("input", { type: "search", value: st.query, "aria-label": XN.t("pr.os.search"), placeholder: XN.t("pr.os.search"), autocomplete: "off", spellcheck: "false",
                oninput: function (ev) { st.query = ev.target.value; drawList(); } });
            const mode = h("select", { "aria-label": XN.t("pr.os.kind"), onchange: function (ev) { st.mode = ev.target.value; drawList(); } },
                [["", XN.t("pr.os.all_modes")], ["local", XN.t("pr.os.mode.local")], ["online", XN.t("pr.os.mode.online")], ["installed", XN.t("pr.os.installed")]].map(function (o) { return h("option", { value: o[0], selected: o[0] === st.mode }, o[1]); }));
            drawValue();
            drawList();
            if (wanted) { const type = wanted.inputs.indexOf(st.type) >= 0 ? st.type : wanted.inputs[0]; setTimeout(function () { open(wanted, type); }, 0); }
            return pr.page({ title: XN.t("pr.nav.tools"), lead: XN.t("pr.os.lead"), secondary: [{ label: XN.t("pr.nav.lookups"), icon: "search", href: XN.router.href("profiler.lookups") }] },
                types, h("div.pr-os-bar", valueBox, h("span.grow"), search, mode, count), listBox);
        },
    });
    pr.osintInstalled = installed;
})();
