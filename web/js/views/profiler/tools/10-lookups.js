/* xnote POC - Profiler > Lookups: OSINT simulated on fake data. A seed (typed, or taken from an entity), the tools that fit it (XN.net),
   a "what is sent" preview (host, argv, route), the policy of a sensitive base, a simulated streaming run, the findings inbox
   (accept into an entity / new entity / relation, edit, reject, keep the raw answer as evidence) and the run log.
   Nothing is fetched: the answers are fixed fake data (00-lookups-lib.js) and no address here is a link.
   Route: #/profiler/lookups[/findings|/log|/seed/<type>/<value>|/entity/<id>]. View id: profiler.lookups */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const pr = XN.profiler;
    const lib = pr.lib;
    const lk = pr.lookups;
    const REL_TYPES = ["uses", "registered", "resolves_to", "hosted_on", "subdomain_of", "located_at", "connected_from", "operates", "owns", "possibly", "knows"];
    const ENTITY_TYPES = ["person", "org", "place", "account", "email", "phone", "domain", "ip"];
    let live = null; // the run in progress (or just finished): {seedType, seed, handle, order}

    function seedLabel(type) { return XN.t("pr.lk.seed_type." + type); }
    function routeLabel(route) { return XN.t("pr.lk.route_short." + route); }
    function proxyAddr(route) { const p = XN.net.proxy(route); return p ? p.host + ":" + p.port : ""; }
    function entityName(id) { const e = pr.entity(id); return e ? e.name : id; }
    function entityOptions(selected, none) {
        const opts = none ? [h("option", { value: "" }, none)] : [];
        return opts.concat(pr.data().entities.slice().sort(function (a, b) { return a.name < b.name ? -1 : 1; }).map(function (e) { return h("option", { value: e.id, selected: e.id === selected }, e.name + " · " + pr.typeLabel(e.type)); }));
    }
    function select(options, value, onchange, label) {
        return h("select", { "aria-label": label, onchange: function (ev) { onchange(ev.target.value); } }, options.map(function (o) { return h("option", { value: o.value, selected: o.value === value }, o.label); }));
    }
    function find(d, id) { return lib.byId(d.entities, id); }
    /* the entity a finding was looked up from: the one whose name or alias is the seed, else the current person */
    function seedEntity(d, f) {
        const s = lib.fold(f.seed).replace(/^@/, "");
        const hit = d.entities.filter(function (e) { return [e.name].concat(e.aliases).some(function (n) { return lib.fold(n).replace(/^@/, "") === s; }); })[0];
        return hit ? hit.id : pr.person().id;
    }
    function fresh() { return XN.state.flags().sensitive; }
    /* the sidebar count changes with the inbox: redraw the chrome too */
    function update(ctx) { XN.shell.renderChrome(); ctx.refresh(); }

    /* ---------------------------------------------------------------- seed and tools */
    /* sensitive base: lookups off (a callout with the way to turn them on) or on (with the way back) */
    function policyBox(ctx) {
        const a = XN.net.allowed();
        if (!fresh()) { return null; }
        if (!a.ok) {
            return h("div.callout.warn.pr-lk-policy", XN.icon("fingerprint"), h("div.stack-l", h("p", { style: { margin: 0 } }, XN.t("pr.lk.off")),
                ui.action({ label: XN.t("pr.lk.turn_on"), icon: "unlock", onClick: function () {
                    ui.confirm(XN.t("pr.lk.on_title"), XN.t("pr.lk.on_text"), function () { XN.net.setSensitiveOn(true); ctx.refresh(); });
                } })));
        }
        return h("div.callout.ok.pr-lk-policy", XN.icon("shield"), h("div.cluster", h("span", XN.t("pr.lk.on_state")), ui.action({ label: XN.t("pr.lk.turn_off"), ghost: true, sm: true, onClick: function () { XN.net.setSensitiveOn(false); ctx.refresh(); } })));
    }

    /* the access state of a provider as a status dot + text (and a hint where to fix it) */
    function accessDot(t) {
        const net = XN.net;
        if (t.tool.kind === "external") {
            return t.tool.installed ? ui.dot("ok", XN.t("pr.lk.acc.external", { version: t.tool.version })) : ui.dot("warn", XN.t("pr.lk.acc.notfound", { bin: t.tool.bin }));
        }
        if (t.tool.access === "offline") { return ui.dot("ok", XN.t("pr.lk.acc.offline")); }
        if (t.tool.access === "links") { return ui.dot("", XN.t("pr.lk.acc.links")); }
        if (t.tool.access === "key") {
            return net.hasKey(t.tool.id) ? ui.dot("ok", XN.t("pr.lk.acc.key_set"))
                : h("span.cluster", ui.dot("warn", XN.t("pr.lk.acc.key_missing")), h("a", { href: XN.router.href("app.settings") }, XN.t("pr.lk.settings")));
        }
        return ui.dot("accent", XN.t("pr.lk.acc.keyless"));
    }

    /* the query bar: what to look for (type + value, or an entity), and the route it goes through (Tor by default) */
    function queryPanel(ctx, st) {
        const d = ctx.data;
        const type = select(lk.TYPES.map(function (t) { return { value: t, label: seedLabel(t) }; }), st.type, function (v) { st.type = v; st.entity = ""; st.selFor = ""; ctx.refresh(); }, XN.t("pr.lk.type"));
        const input = h("input", { type: "text", value: st.value, "aria-label": XN.t("pr.lk.value"), placeholder: XN.t("pr.lk.value_ph"), autocomplete: "off", spellcheck: "false",
            oninput: function (ev) { st.value = ev.target.value; st.entity = ""; redrawPreview(ctx, st); }, onchange: function (ev) {
                const g = lk.guess(ev.target.value);
                if (g && g.type !== st.type) { st.type = g.type; st.selFor = ""; ctx.refresh(); }
            } });
        const ent = h("select", { "aria-label": XN.t("pr.lk.from_entity"), onchange: function (ev) {
            const e = find(d, ev.target.value);
            const s = lk.seedOf(e);
            if (s) { st.type = s.type; st.value = s.value; st.entity = e.id; st.selFor = ""; ctx.refresh(); }
        } }, entityOptions(st.entity, XN.t("pr.lk.pick_entity")));
        const route = XN.net.route();
        const proxy = XN.net.proxy(route);
        return ui.panel({ title: XN.t("pr.lk.seed"), icon: "search" }, h("div.stack-l",
            h("div.pr-lk-seed", ui.field(XN.t("pr.lk.type"), type), ui.field(XN.t("pr.lk.value"), input), ui.field(XN.t("pr.lk.from_entity"), ent)),
            h("div.pr-lk-route", h("span.muted.xs.pr-lk-route-label", XN.t("pr.lk.route")), XN.app.netRouteSeg(ctx, XN.t("pr.lk.route")), h("span.pr-lk-route-note.small", XN.icon(proxy ? "shield" : "alert"), " ", XN.t("pr.lk.route_note." + route, { addr: proxyAddr(route) }))),
            XN.app.netExtras(ctx), h("div.cluster", XN.app.netBadges())));
    }

    /* the providers that fit the seed type, one row each: tick, name + licence, access, what leaves the machine */
    function providersPanel(ctx, st) {
        const list = lk.tools(st.type);
        if (st.selFor !== st.type) {
            st.sel = {};
            list.forEach(function (t) { st.sel[t.tool.id] = t.enabled && t.state === "ready" && t.tool.kind !== "external"; });
            st.selFor = st.type;
        }
        const n = list.filter(function (t) { return st.sel[t.tool.id] && t.enabled && t.state === "ready"; }).length;
        return ui.panel({ title: XN.t("pr.lk.tools"), icon: "list", flush: true, count: n + " / " + list.length, footer: XN.t("pr.lk.tools_hint") },
            ui.table({ caption: XN.t("pr.lk.tools"), rows: list, rowId: function (t) { return t.tool.id; }, empty: ui.state({ kind: "empty", icon: "search", title: XN.t("pr.lk.none") }),
                cols: [
                    { key: "use", label: XN.t("pr.lk.col.use"), width: "44px", render: function (t) {
                        const usable = t.enabled && t.state === "ready";
                        return h("input", { type: "checkbox", checked: !!st.sel[t.tool.id] && usable, disabled: !usable, "aria-label": t.tool.name, onchange: function (ev) { st.sel[t.tool.id] = ev.target.checked; ctx.refresh(); } });
                    } },
                    { key: "name", label: XN.t("pr.lk.col.provider"), render: function (t) { return h("div.pr-name", h("span.text", h("b", t.tool.name), h("span.muted.xs", XN.t("pr.lk.license", { license: t.tool.license })))); } },
                    { key: "access", label: XN.t("pr.lk.col.access"), render: function (t) { return h("span.cluster", accessDot(t), t.enabled || t.state !== "ready" ? null : ui.tag(XN.t("pr.lk.acc.off"))); } },
                    { key: "sends", label: XN.t("pr.lk.col.sends"), render: function (t) { return h("span.small" + (lk.sends(t.tool) ? "" : ".muted"), lk.sends(t.tool) ? (t.tool.kind === "external" ? XN.t("pr.lk.sends.local") : XN.t("pr.lk.sends.host", { host: t.tool.host })) : XN.t("pr.lk.sends.none")); } },
                ] }));
    }

    function chosen(st) { return lk.tools(st.type).filter(function (t) { return st.sel && st.sel[t.tool.id] && t.enabled && t.state === "ready"; }).map(function (t) { return t.tool.id; }); }

    /* the "what is sent" panel and the run button are redrawn alone while typing (a full render would drop the focus of the field) */
    function redrawPreview(ctx, st) {
        syncRun(ctx, st);
        if (!st.prev || !st.prev.parentNode) { return; }
        XN.clear(st.prev);
        st.prev.appendChild(previewPanel(ctx, st));
    }
    function previewPanel(ctx, st) {
        const ids = chosen(st);
        const value = st.value.trim();
        const items = lk.preview(st.type, value, ids);
        const rows = items.map(function (it) {
            const line = it.argv ? h("div.stack", h("div.muted.xs", XN.t("pr.lk.argv")), h("code.pr-lk-argv", JSON.stringify(it.argv)), h("div.muted.xs", XN.t("pr.lk.no_shell")))
                : it.sends ? h("div.small", XN.t("pr.lk.sent_to", { host: it.host, type: seedLabel(st.type).toLowerCase(), seed: it.data }))
                    : h("div.small.muted", it.access === "links" ? XN.t("pr.lk.sent_links") : XN.t("pr.lk.sent_nothing"));
            return h("li", h("div.cluster", h("b", it.name), it.external ? ui.tag(XN.t("pr.lk.external")) : null), line);
        });
        return ui.panel({ title: XN.t("pr.lk.preview"), icon: "eye", footer: XN.t("pr.lk.ua") },
            h("div.stack-l", h("p.muted.small", { style: { margin: 0 } }, XN.t("pr.lk.preview_hint")),
                rows.length && value ? h("ul.pr-lk-sent", rows) : h("p.muted.small", { style: { margin: 0 } }, XN.t("pr.lk.preview_empty"))));
    }
    /* the run button sits in the page header: its label and its state follow the seed, the tools and the route */
    function syncRun(ctx, st) {
        const btn = st.runBtn;
        if (!btn) { return; }
        const ids = chosen(st);
        const running = live && live.handle.state.status === "running";
        btn.disabled = !st.value.trim() || ids.length === 0 || !!running;
        XN.clear(btn);
        btn.appendChild(h("span.pr-lk-run-in", XN.icon("bolt"), pr.plural("pr.lk.run", ids.length, { n: ids.length, route: routeLabel(XN.net.route()) })));
    }

    /* ---------------------------------------------------------------- the run */
    function begin(ctx, st) {
        const ids = chosen(st);
        const route = XN.net.route();
        const pre = lk.preflight(ids, route);
        if (!pre.allowed) { ui.toast(XN.t("pr.lk.off"), "warn"); return; }
        if (XN.app.netBlocked()) { return; }
        function go() {
            const seed = st.value.trim();
            const type = st.type;
            const run = { seedType: type, seed: seed, order: ids.slice(), box: null, handle: null };
            live = run;
            run.handle = lk.start(ctx.data, { seedType: type, seed: seed, tools: ids, route: route,
                hooks: { onProgress: function () { refreshRun(); }, onDone: function (rec, state) {
                    pr.touch();
                    ui.toast(state.status === "done" ? pr.plural("pr.lk.done", state.found, { n: state.found }) : XN.t("pr.lk.cancelled"), state.status === "done" ? "" : "warn");
                    if (XN.router.current && XN.router.current.viewId === "profiler.lookups") { XN.shell.renderChrome(); XN.shell.renderView(); }
                } } });
            ctx.refresh();
        }
        function direct() {
            if (!pre.confirmDirect) { go(); return; }
            ui.confirm(XN.t("pr.lk.direct_title"), pr.plural("pr.lk.direct_text", pre.network.length, { n: pre.network.length }), go);
        }
        if (pre.needLegal) {
            ui.modal({ title: XN.t("pr.lk.legal_title"), width: 520, body: h("div.stack-l", h("p", XN.t("pr.lk.legal_text")), h("p.muted.small", XN.t("pr.lk.legal_more"))),
                actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("pr.lk.legal_ok"), primary: true, onClick: function () { XN.net.setLegalSeen(); direct(); } }] });
        } else { direct(); }
    }
    function progressNodes() {
        const st = live.handle.state;
        const rows = live.order.map(function (id) {
            const t = st.tools[id];
            const tool = XN.net.get(id);
            const text = t.status === "done" ? pr.plural("pr.lk.st.done", t.found, { n: t.found }) : XN.t("pr.lk.st." + t.status);
            return h("li.pr-lk-prog", h("span.pr-lk-prog-name", tool ? tool.name : id), h("span.pr-lk-bar", { role: "progressbar", "aria-valuemin": "0", "aria-valuemax": "100", "aria-valuenow": String(t.pct), "aria-label": tool ? tool.name : id }, h("span", { style: { width: t.pct + "%" } })),
                h("span.muted.small.nowrap", text));
        });
        const foot = st.status === "running" ? ui.action({ label: XN.t("pr.lk.cancel"), icon: "close", onClick: function () { live.handle.cancel(); } })
            : h("div.cluster", h("span", st.status === "done" ? pr.plural("pr.lk.done", st.found, { n: st.found }) : XN.t("pr.lk.cancelled")), ui.action({ label: XN.t("pr.lk.review"), icon: "inbox", primary: true, href: XN.router.href("profiler.lookups", "findings") }));
        return [h("ul.pr-lk-progs", rows), foot];
    }
    /* targeted redraw of the progress box while a run streams (the page is not rebuilt for every tick) */
    function refreshRun() {
        if (!live || !live.box || !live.box.parentNode) { return; }
        XN.clear(live.box);
        progressNodes().forEach(function (n) { live.box.appendChild(n); });
    }
    function runPanel() {
        if (!live) { return null; }
        const box = h("div.stack-l", { "aria-live": "polite" });
        live.box = box;
        progressNodes().forEach(function (n) { box.appendChild(n); });
        return ui.panel({ title: XN.t("pr.lk.progress") + " · " + seedLabel(live.seedType) + " " + (fresh() ? lk.mask(live.seed) : live.seed), icon: "bolt" }, box);
    }

    function seedTab(ctx, st) {
        const a = XN.net.allowed();
        const parts = [policyBox(ctx)];
        if (a.ok) {
            const query = queryPanel(ctx, st);
            const providers = providersPanel(ctx, st); // sets the default selection first
            st.prev = h("div");
            st.prev.appendChild(previewPanel(ctx, st));
            parts.push(query, h("div.pr-lk-grid", h("div", providers), h("div", st.prev, runPanel())));
        }
        return h("div", parts);
    }

    /* ---------------------------------------------------------------- findings inbox */
    function valueText(f) { return String(lk.text(f.value, XN.i18n.lang)); }
    function kindLabel(kind) { return XN.t("pr.lk.kind." + kind); }
    function toolName(id) { const t = XN.net.get(id); return t ? t.name : id; }

    function acceptDialog(ctx, f) {
        const d = ctx.data;
        const m = { mode: "field", entityId: seedEntity(d, f), key: f.key, value: valueText(f), name: f.name || valueText(f), entityType: f.entityType || "account", linkTo: seedEntity(d, f), relType: f.rel || "uses", keepRaw: f.keepRaw };
        const body = h("div.stack-l");
        function draw() {
            XN.clear(body);
            body.appendChild(h("p.muted.small", { style: { margin: 0 } }, kindLabel(f.kind) + " · " + toolName(f.tool) + " · " + f.seed));
            body.appendChild(ui.seg(["field", "entity", "relation"].map(function (k) { return { value: k, label: XN.t("pr.lk.a.mode." + k) }; }), m.mode, function (v) { m.mode = v; draw(); }, XN.t("pr.lk.a.title")));
            body.appendChild(h("p.small.muted", { style: { margin: 0 } }, XN.t("pr.lk.a.hint." + m.mode)));
            const relSel = select(REL_TYPES.map(function (r) { return { value: r, label: pr.relLabel(r) }; }), m.relType, function (v) { m.relType = v; }, XN.t("pr.lk.a.rel"));
            if (m.mode === "field") {
                body.appendChild(ui.field(XN.t("pr.lk.a.entity"), h("select", { onchange: function (ev) { m.entityId = ev.target.value; } }, entityOptions(m.entityId))));
                body.appendChild(ui.field(XN.t("pr.lk.a.key"), h("input", { type: "text", value: m.key, oninput: function (ev) { m.key = ev.target.value; } })));
                body.appendChild(ui.field(XN.t("pr.lk.a.value"), h("input", { type: "text", value: m.value, oninput: function (ev) { m.value = ev.target.value; } })));
            } else if (m.mode === "entity") {
                body.appendChild(ui.field(XN.t("pr.lk.a.name"), h("input", { type: "text", value: m.name, oninput: function (ev) { m.name = ev.target.value; } })));
                body.appendChild(ui.field(XN.t("pr.lk.a.type"), select(ENTITY_TYPES.map(function (t) { return { value: t, label: pr.typeLabel(t) }; }), m.entityType, function (v) { m.entityType = v; }, XN.t("pr.lk.a.type"))));
                body.appendChild(ui.field(XN.t("pr.lk.a.link"), h("select", { onchange: function (ev) { m.linkTo = ev.target.value; } }, entityOptions(m.linkTo, XN.t("pr.lk.a.none")))));
                body.appendChild(ui.field(XN.t("pr.lk.a.rel"), relSel));
            } else {
                body.appendChild(ui.field(XN.t("pr.lk.a.from"), h("select", { onchange: function (ev) { m.entityId = ev.target.value; } }, entityOptions(m.entityId))));
                body.appendChild(ui.field(XN.t("pr.lk.a.rel"), relSel));
                body.appendChild(ui.field(XN.t("pr.lk.a.to"), h("select", { onchange: function (ev) { m.linkTo = ev.target.value; } }, entityOptions(m.linkTo))));
            }
            body.appendChild(h("label.small.nowrap", h("input", { type: "checkbox", checked: m.keepRaw, onchange: function (ev) { m.keepRaw = ev.target.checked; } }), " " + XN.t("pr.lk.f.keep_raw")));
        }
        draw();
        ui.modal({ title: XN.t("pr.lk.a.title"), width: 520, body: body, actions: [{ label: XN.t("ui.cancel") },
            { label: XN.t("pr.lk.a.ok"), primary: true, close: false, onClick: function (api) {
                const o = Object.assign({}, m, { value: m.mode === "field" ? m.value : undefined });
                const res = lk.accept(d, f.id, o);
                if (!res.ok) { ui.toast(XN.t("pr.lk.a.error"), "warn"); return; }
                api.close();
                pr.touch();
                ui.toast(XN.t(m.mode === "relation" ? "pr.lk.f.rel_added" : "pr.lk.a.done", { name: entityName(m.mode === "relation" ? m.linkTo : res.entityId) }));
                update(ctx);
            } }] });
    }
    function bulkAccept(ctx, ids) {
        const d = ctx.data;
        const first = lk.find(d, ids[0]);
        const m = { entityId: first ? seedEntity(d, first) : pr.person().id, keepRaw: false };
        ui.modal({ title: pr.plural("pr.lk.a.bulk_title", ids.length, { n: ids.length }), width: 480, body: h("div.stack-l", h("p.small.muted", { style: { margin: 0 } }, XN.t("pr.lk.a.bulk_text")),
            ui.field(XN.t("pr.lk.a.entity"), h("select", { onchange: function (ev) { m.entityId = ev.target.value; } }, entityOptions(m.entityId))),
            h("label.small.nowrap", h("input", { type: "checkbox", onchange: function (ev) { m.keepRaw = ev.target.checked; } }), " " + XN.t("pr.lk.f.keep_raw"))),
        actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("pr.lk.a.ok"), primary: true, onClick: function () {
            const n = lk.acceptMany(d, ids, m);
            pr.touch();
            ui.toast(pr.plural("pr.lk.a.bulk_done", n, { n: n, name: entityName(m.entityId) }));
            ctx.local.checked = {};
            update(ctx);
        } }] });
    }
    function editDialog(ctx, f) {
        const m = { value: valueText(f), url: f.url };
        ui.modal({ title: XN.t("pr.lk.e.title"), width: 480, body: h("div.stack-l", ui.field(XN.t("pr.lk.a.value"), h("input", { type: "text", value: m.value, oninput: function (ev) { m.value = ev.target.value; } })),
            ui.field(XN.t("pr.lk.e.url"), h("input", { type: "text", value: m.url, oninput: function (ev) { m.url = ev.target.value; } }))),
        actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("pr.lk.e.save"), primary: true, onClick: function () { lk.edit(ctx.data, f.id, m); ctx.refresh(); } }] });
    }

    function confTag(f) { const c = lk.confidence(f); return ui.tag(XN.t("pr.lk.conf." + c), c === "high" ? "ok" : c === "medium" ? "accent" : "warn"); }

    /* one tool = one group = one table of findings (value, kind, date, fingerprint, confidence, status) */
    function findingTable(ctx, st, groups) {
        const d = ctx.data;
        return ui.panel({ flush: true, class: "pr-lk-finds" }, ui.table({
            caption: XN.t("pr.lk.tab.findings"), groups: groups, rowId: function (f) { return f.id; }, rowClass: function (f) { return f.status === "rejected" ? "is-dim" : ""; },
            cols: [
                { key: "check", label: "", width: "40px", render: function (f) {
                    return f.status === "new" ? h("input", { type: "checkbox", checked: !!st.checked[f.id], "aria-label": valueText(f), onchange: function (ev) { st.checked[f.id] = ev.target.checked; ctx.refresh(); } }) : "";
                } },
                { key: "value", label: XN.t("pr.sheet.value"), render: function (f) {
                    return h("div.pr-lk-valcell", h("b.pr-lk-val", valueText(f)), f.url ? h("span.mono.xs.muted", f.url) : null, f.note ? h("span.muted.xs", f.note) : null,
                        h("details.pr-lk-raw", h("summary.xs", XN.t("pr.lk.f.raw")), h("pre.pr-pre", f.raw)));
                } },
                { key: "kind", label: XN.t("pr.lk.col.kind"), render: function (f) { return h("div.pr-lk-valcell", h("span", ui.tag(kindLabel(f.kind))), h("span.muted.xs.nowrap", pr.date(f.date))); } },
                { key: "fp", label: XN.t("pr.lk.col.fp"), render: function (f) { return h("span.cluster", h("span.mono.xs.pr-hash", { title: f.fingerprint }, lk.short(f.fingerprint)), ui.copyButton(f.fingerprint, XN.t("pr.lk.col.fp"))); } },
                { key: "conf", label: XN.t("pr.lk.col.conf"), render: confTag },
                { key: "status", label: XN.t("pr.lk.col.status"), render: function (f) {
                    if (f.status === "new") { return h("span.tag.pr-rel.rumor.warn", { title: XN.t("pr.lk.f.verify_hint") }, XN.icon("alert"), XN.t("pr.lk.f.verify")); }
                    if (f.status === "accepted") {
                        const e = f.target ? pr.entity(f.target.entityId) : null;
                        return h("span.cluster.small", ui.tag(XN.t("pr.lk.flt.accepted"), "ok"), e ? pr.entityLink(e) : null, f.sourceId ? pr.sourceChip(f.sourceId) : null);
                    }
                    return ui.tag(XN.t("pr.lk.flt.rejected"));
                } },
            ],
            actions: function (f) {
                if (f.status === "new") {
                    return [{ label: XN.t("pr.lk.f.accept"), icon: "check", ghost: false, primary: true, onClick: function () { acceptDialog(ctx, f); } },
                        { label: XN.t("pr.lk.f.edit"), icon: "edit", onClick: function () { editDialog(ctx, f); } },
                        { label: XN.t("pr.lk.f.reject"), icon: "close", onClick: function () { lk.reject(d, f.id); pr.touch(); update(ctx); } }];
                }
                if (f.status === "rejected") { return [{ label: XN.t("pr.lk.f.restore"), icon: "refresh", onClick: function () { lk.restore(d, f.id); pr.touch(); update(ctx); } }]; }
                return [];
            },
        }));
    }

    function findingsTab(ctx, st) {
        const d = ctx.data;
        const all = lk.store(d);
        st.flt = st.flt || "new";
        st.checked = st.checked || {};
        const list = all.filter(function (f) { return st.flt === "all" || f.status === st.flt; });
        const ids = list.filter(function (f) { return f.status === "new" && st.checked[f.id]; }).map(function (f) { return f.id; });
        const newIds = list.filter(function (f) { return f.status === "new"; }).map(function (f) { return f.id; });
        const seg = ui.seg(["new", "accepted", "rejected", "all"].map(function (k) { return { value: k, label: XN.t("pr.lk.flt." + k) + " " + all.filter(function (f) { return k === "all" || f.status === k; }).length }; }), st.flt, function (v) { st.flt = v; ctx.refresh(); }, XN.t("pr.lk.tab.findings"));
        const selectAll = newIds.length ? h("label.small.nowrap", h("input", { type: "checkbox", checked: ids.length === newIds.length && newIds.length > 0, onchange: function (ev) { newIds.forEach(function (id) { st.checked[id] = ev.target.checked; }); ctx.refresh(); } }), " " + XN.t("pr.lk.f.select_all")) : null;
        const bar = ui.toolbar({ seg: seg, filters: selectAll ? [selectAll] : [], count: ids.length ? pr.plural("pr.lk.f.selected", ids.length, { n: ids.length }) : pr.plural("pr.lk.f.count", list.length, { n: list.length }),
            actions: [{ label: XN.t("pr.lk.f.accept_sel"), icon: "check", primary: true, disabled: !ids.length, onClick: function () { bulkAccept(ctx, ids); } },
                { label: XN.t("pr.lk.f.reject_sel"), icon: "close", disabled: !ids.length, onClick: function () { ui.confirmDanger(pr.plural("pr.lk.f.reject_title", ids.length, { n: ids.length }), XN.t("pr.lk.f.reject_text"), function () { const n = lk.rejectMany(d, ids); pr.touch(); st.checked = {}; ui.toast(pr.plural("pr.lk.f.rejected_n", n, { n: n })); update(ctx); }, XN.t("pr.lk.f.reject_sel")); } }] });
        const groups = [];
        list.forEach(function (f) { let g = groups.filter(function (x) { return x.tool === f.tool; })[0]; if (!g) { g = { tool: f.tool, rows: [] }; groups.push(g); } g.rows.push(f); });
        return h("div", h("p.muted.small", { style: { margin: "0 0 10px" } }, XN.t("pr.lk.f.lead")), bar,
            list.length ? findingTable(ctx, st, groups.map(function (g) { return { title: toolName(g.tool), rows: g.rows }; }))
                : ui.state({ kind: "empty", icon: "inbox", title: XN.t("pr.lk.f.none"), text: XN.t("pr.lk.f.none_text") }));
    }

    /* ---------------------------------------------------------------- run log */
    function logTab() {
        const runs = XN.net.log("lookup");
        if (!runs.length) { return ui.state({ kind: "empty", icon: "clock", title: XN.t("pr.lk.log.empty"), text: XN.t("pr.lk.log.empty_text") }); }
        return h("div", fresh() ? h("div.callout.pr-lk-masked", XN.icon("fingerprint"), " " + XN.t("pr.lk.log.masked")) : null,
            h("div.pr-lk-log", ui.panel({ flush: true }, ui.table({ caption: XN.t("pr.lk.tab.log"), rows: runs, rowId: function (r) { return r.id || r.date + r.seed; },
                cols: [
                    { key: "date", label: XN.t("pr.lk.log.date"), render: function (r) { return h("span.nowrap", pr.date(r.date)); } },
                    { key: "seed", label: XN.t("pr.lk.log.seed"), render: function (r) { return h("div", h("div.mono", fresh() ? lk.mask(r.seed) : r.seed), h("div.muted.xs", seedLabel(r.seedType))); } },
                    { key: "tools", label: XN.t("pr.lk.log.tools"), render: function (r) { return r.tools.map(toolName).join(", "); } },
                    { key: "route", label: XN.t("pr.lk.log.route"), render: function (r) { return ui.tag(routeLabel(r.route), r.route === "direct" ? "warn" : "ok"); } },
                    { key: "findings", label: XN.t("pr.lk.log.findings"), align: "num", render: function (r) { return String(r.findings); } },
                ] }))));
    }

    /* ---------------------------------------------------------------- the view */
    XN.views.register("profiler.lookups", {
        titleKey: "pr.nav.lookups", icon: "search", section: "analysis", order: 55, keywords: "osint lookup lookups enrich username email phone domain ip maigret recherche enrichissement trouvailles findings",
        count: function (ctx) { return lk.pending(ctx.data); },
        render: function (ctx) {
            const st = ctx.local;
            lk.store(ctx.data);
            const key = ctx.params.join("/");
            if (key !== st.appliedKey) {
                st.appliedKey = key;
                const p = ctx.params;
                if (p[0] === "findings" || p[0] === "log") { st.tab = p[0]; }
                else if (p[0] === "seed" && p[1]) { st.tab = "seed"; st.type = p[1]; st.value = p[2] || ""; st.entity = ""; st.selFor = ""; }
                else if (p[0] === "entity" && p[1]) {
                    const s = lk.seedOf(pr.entity(p[1]));
                    st.tab = "seed";
                    if (s) { st.type = s.type; st.value = s.value; st.entity = p[1]; st.selFor = ""; }
                }
            }
            st.tab = st.tab || "seed";
            st.type = st.type || "username";
            st.value = st.value || "";
            st.entity = st.entity || "";
            st.checked = st.checked || {};
            const pending = lk.pending(ctx.data);
            const tabs = { options: [{ value: "seed", label: XN.t("pr.lk.tab.seed"), icon: "search" }, { value: "findings", label: XN.t("pr.lk.tab.findings") + " " + pending, icon: "inbox" }, { value: "log", label: XN.t("pr.lk.tab.log"), icon: "clock" }], value: st.tab, onChange: function (v) { st.tab = v; ctx.refresh(); } };
            let primary = null;
            st.runBtn = null;
            if (st.tab === "seed" && XN.net.allowed().ok) {
                st.runBtn = h("button.btn.primary.pr-lk-run", { type: "button", onclick: function () { begin(ctx, st); } });
                primary = st.runBtn;
            }
            const body = st.tab === "findings" ? findingsTab(ctx, st) : st.tab === "log" ? logTab() : seedTab(ctx, st);
            syncRun(ctx, st);
            return h("div.pr-lk", pr.page({ title: XN.t("pr.nav.lookups"), lead: XN.t("pr.lk.lead"), tabs: tabs, primary: primary, secondary: [{ label: XN.t("pr.nav.tools"), icon: "bolt", href: XN.router.href("profiler.tools") }], noSensBanner: !XN.net.allowed().ok }, body));
        },
    });

    /* ---------------------------------------------------------------- palette rows and search docs (called by 00-model.js) */
    pr.lookupRows = function (query) {
        const rows = [];
        const raw = String(query || "").trim();
        const verb = /^(look\s?up|osint|find|trace|recherche[rz]?|enqu[eê]te[rz]?|enrichi[rz]?)\s+(.+)$/i.exec(raw);
        const g = lk.guess(verb ? verb[2] : raw);
        const strong = g && (verb || ["email", "phone", "ip", "domain", "image"].indexOf(g.type) >= 0 || /^@/.test(raw));
        if (strong) {
            rows.push({ title: XN.t("pr.lk.palette", { q: g.value, type: seedLabel(g.type) }), icon: "search", meta: XN.t("pr.lk.palette_meta"), run: function () { XN.router.go(XN.router.href("profiler.lookups", "seed", g.type, g.value)); } });
        }
        if (/look\s?up|osint|lookups?|recherche|enrichi|trouvaille|findings?/i.test(raw)) {
            rows.push({ title: XN.t("pr.lk.palette_open"), icon: "search", meta: XN.t("pr.lk.palette_open_meta"), run: function () { XN.router.go(XN.router.href("profiler.lookups")); } });
        }
        return rows;
    };
    pr.findingDocs = function (data) { return lk.docs(data, XN.router.href("profiler.lookups", "findings"), XN.i18n.lang); };
})();
