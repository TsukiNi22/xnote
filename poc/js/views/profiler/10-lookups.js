/* xnote POC - Profiler > Lookups: OSINT simulated on fake data. A seed (typed, or taken from an entity), the tools that fit it (XN.net),
   a "what is sent" preview (host, argv, route), the policy of a sensitive base, a simulated streaming run, the findings inbox
   (accept into an entity / new entity / relation, edit, reject, keep the raw answer as evidence) and the run log.
   Nothing is fetched: the answers are fixed fake data (00-lookups-lib.js) and no address here is a link.
   Route: #/profiler/lookups[/findings|/log|/seed/<type>/<value>|/entity/<id>]. View id: profiler.lookups */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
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
    function policyBox(ctx) {
        const a = XN.net.allowed();
        if (!fresh()) { return null; }
        if (!a.ok) {
            return h("div.callout.warn.pr-lk-policy", XN.icon("fingerprint"), h("div", h("p", { style: { margin: 0 } }, XN.t("pr.lk.off")),
                h("button.btn", { type: "button", onclick: function () {
                    XN.ui.confirm(XN.t("pr.lk.on_title"), XN.t("pr.lk.on_text"), function () { XN.net.setSensitiveOn(true); ctx.refresh(); });
                } }, XN.icon("unlock"), XN.t("pr.lk.turn_on"))));
        }
        return h("div.callout.ok.pr-lk-policy", XN.icon("shield"), h("div", h("span", XN.t("pr.lk.on_state")), " ",
            h("button.btn.sm.ghost", { type: "button", onclick: function () { XN.net.setSensitiveOn(false); ctx.refresh(); } }, XN.t("pr.lk.turn_off"))));
    }

    function accessBadge(t) {
        const net = XN.net;
        if (t.tool.kind === "external") {
            return t.tool.installed ? h("span.badge.ok", { title: XN.t("pr.lk.path", { path: t.tool.path }) }, XN.icon("terminal"), XN.t("pr.lk.acc.external", { version: t.tool.version }))
                : h("span.badge.warn", XN.icon("alert"), XN.t("pr.lk.acc.notfound", { bin: t.tool.bin }));
        }
        if (t.tool.access === "offline") { return h("span.badge.ok", XN.icon("lock"), XN.t("pr.lk.acc.offline")); }
        if (t.tool.access === "links") { return h("span.badge", XN.icon("link"), XN.t("pr.lk.acc.links")); }
        if (t.tool.access === "key") {
            return net.hasKey(t.tool.id) ? h("span.badge.ok", XN.icon("key"), XN.t("pr.lk.acc.key_set"))
                : h("span.badge.warn", XN.icon("key"), XN.t("pr.lk.acc.key_missing"), " ", h("a", { href: XN.router.href("app.settings") }, XN.t("pr.lk.settings")));
        }
        return h("span.badge", XN.icon("globe"), XN.t("pr.lk.acc.keyless"));
    }

    function seedCard(ctx, st) {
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
        return XN.ui.card(XN.t("pr.lk.seed"), h("div.stack-l", h("div.pr-lk-seed", XN.ui.field(XN.t("pr.lk.type"), type), XN.ui.field(XN.t("pr.lk.value"), input)),
            XN.ui.field(XN.t("pr.lk.from_entity"), ent)));
    }

    function toolsCard(ctx, st) {
        const list = lk.tools(st.type);
        if (st.selFor !== st.type) {
            st.sel = {};
            list.forEach(function (t) { st.sel[t.tool.id] = t.enabled && t.state === "ready" && t.tool.kind !== "external"; });
            st.selFor = st.type;
        }
        const rows = list.map(function (t) {
            const usable = t.enabled && t.state === "ready";
            const box = h("input", { type: "checkbox", checked: !!st.sel[t.tool.id] && usable, disabled: !usable, "aria-label": t.tool.name, onchange: function (ev) { st.sel[t.tool.id] = ev.target.checked; ctx.refresh(); } });
            return h("li.pr-lk-tool" + (usable ? "" : ".off"), h("label.pr-lk-tool-main", box, h("span.text", h("b", t.tool.name), h("span.chip.xs", XN.t("pr.lk.license", { license: t.tool.license })))),
                h("div.pr-lk-tool-badges", accessBadge(t), usable || t.state !== "ready" ? null : h("span.badge", XN.t("pr.lk.acc.off"))));
        });
        return XN.ui.card(XN.t("pr.lk.tools"), h("div.stack-l", h("p.muted.small", { style: { margin: 0 } }, XN.t("pr.lk.tools_hint")), rows.length ? h("ul.pr-lk-tools", rows) : XN.ui.empty(XN.t("pr.lk.none"), "search")));
    }

    function chosen(st) { return lk.tools(st.type).filter(function (t) { return st.sel && st.sel[t.tool.id] && t.enabled && t.state === "ready"; }).map(function (t) { return t.tool.id; }); }

    /* the preview box is redrawn alone while typing (a full render would drop the focus of the field) */
    function redrawPreview(ctx, st) {
        if (!st.prev || !st.prev.parentNode) { return; }
        XN.clear(st.prev);
        st.prev.appendChild(previewCard(ctx, st));
    }
    function previewCard(ctx, st) {
        const ids = chosen(st);
        const value = st.value.trim();
        const route = XN.net.route();
        const proxy = XN.net.proxy(route);
        const items = lk.preview(st.type, value, ids);
        const routeSeg = XN.ui.seg(XN.net.ROUTES.map(function (r) { return { value: r, label: XN.t("pr.lk.route." + r) }; }), route, function (v) { XN.net.setRoute(v); ctx.refresh(); }, XN.t("pr.lk.route"));
        const rows = items.map(function (it) {
            const line = it.argv ? h("div.stack", h("div.muted.xs", XN.t("pr.lk.argv")), h("code.pr-lk-argv", JSON.stringify(it.argv)), h("div.muted.xs", XN.t("pr.lk.no_shell")))
                : it.sends ? h("div.small", XN.t("pr.lk.sent_to", { host: it.host, type: seedLabel(st.type).toLowerCase(), seed: it.data }))
                    : h("div.small.muted", it.access === "links" ? XN.t("pr.lk.sent_links") : XN.t("pr.lk.sent_nothing"));
            return h("li", h("div.cluster", h("b", it.name), it.external ? h("span.chip.xs", XN.t("pr.lk.external")) : null), line);
        });
        const ready = !!value && ids.length > 0;
        const label = pr.plural("pr.lk.run", ids.length, { n: ids.length, route: routeLabel(route) });
        const running = live && live.handle.state.status === "running";
        const runBtn = h("button.btn.primary.pr-lk-run", { type: "button", disabled: !ready || running, onclick: function () { begin(ctx, st); } }, XN.icon("bolt"), label);
        return XN.ui.card(XN.t("pr.lk.preview"), h("div.stack-l", h("p.muted.small", { style: { margin: 0 } }, XN.t("pr.lk.preview_hint")),
            h("div.cluster", h("span.muted.small", XN.t("pr.lk.route")), routeSeg),
            h("p.small", { style: { margin: 0 } }, XN.icon(proxy ? "shield" : "alert"), " ", XN.t("pr.lk.route_note." + route, { addr: proxyAddr(route) })),
            rows.length && value ? h("ul.pr-lk-sent", rows) : h("p.muted.small", { style: { margin: 0 } }, XN.t("pr.lk.preview_empty")),
            h("p.muted.xs", { style: { margin: 0 } }, XN.t("pr.lk.ua")), runBtn));
    }

    /* ---------------------------------------------------------------- the run */
    function begin(ctx, st) {
        const ids = chosen(st);
        const route = XN.net.route();
        const pre = lk.preflight(ids, route);
        if (!pre.allowed) { XN.ui.toast(XN.t("pr.lk.off"), "warn"); return; }
        function go() {
            const seed = st.value.trim();
            const type = st.type;
            const run = { seedType: type, seed: seed, order: ids.slice(), box: null, handle: null };
            live = run;
            run.handle = lk.start(ctx.data, { seedType: type, seed: seed, tools: ids, route: route,
                hooks: { onProgress: function () { refreshRun(); }, onDone: function (rec, state) {
                    pr.touch();
                    XN.ui.toast(state.status === "done" ? pr.plural("pr.lk.done", state.found, { n: state.found }) : XN.t("pr.lk.cancelled"), state.status === "done" ? "" : "warn");
                    if (XN.router.current && XN.router.current.viewId === "profiler.lookups") { XN.shell.renderChrome(); XN.shell.renderView(); }
                } } });
            ctx.refresh();
        }
        function direct() {
            if (!pre.confirmDirect) { go(); return; }
            XN.ui.confirm(XN.t("pr.lk.direct_title"), pr.plural("pr.lk.direct_text", pre.network.length, { n: pre.network.length }), go);
        }
        if (pre.needLegal) {
            XN.ui.modal({ title: XN.t("pr.lk.legal_title"), width: 520, body: h("div.stack-l", h("p", XN.t("pr.lk.legal_text")), h("p.muted.small", XN.t("pr.lk.legal_more"))),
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
        const foot = st.status === "running" ? h("button.btn", { type: "button", onclick: function () { live.handle.cancel(); } }, XN.icon("close"), XN.t("pr.lk.cancel"))
            : h("div.cluster", h("span", st.status === "done" ? pr.plural("pr.lk.done", st.found, { n: st.found }) : XN.t("pr.lk.cancelled")), h("a.btn.primary", { href: XN.router.href("profiler.lookups", "findings") }, XN.icon("inbox"), XN.t("pr.lk.review")));
        return [h("ul.pr-lk-progs", rows), foot];
    }
    /* targeted redraw of the progress box while a run streams (the page is not rebuilt for every tick) */
    function refreshRun() {
        if (!live || !live.box || !live.box.parentNode) { return; }
        XN.clear(live.box);
        progressNodes().forEach(function (n) { live.box.appendChild(n); });
    }
    function runCard() {
        if (!live) { return null; }
        const box = h("div.stack-l", { "aria-live": "polite" });
        live.box = box;
        progressNodes().forEach(function (n) { box.appendChild(n); });
        return XN.ui.card(XN.t("pr.lk.progress") + " · " + seedLabel(live.seedType) + " " + (fresh() ? lk.mask(live.seed) : live.seed), box);
    }

    function seedTab(ctx, st) {
        const a = XN.net.allowed();
        const parts = [policyBox(ctx)];
        if (a.ok) {
            const left = h("div.stack-l", seedCard(ctx, st), toolsCard(ctx, st)); // the tools card sets the default selection first
            st.prev = h("div");
            st.prev.appendChild(previewCard(ctx, st));
            parts.push(h("div.pr-lk-grid", left, h("div.stack-l", st.prev, runCard())));
        }
        return h("div.stack-l", parts);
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
            body.appendChild(XN.ui.seg(["field", "entity", "relation"].map(function (k) { return { value: k, label: XN.t("pr.lk.a.mode." + k) }; }), m.mode, function (v) { m.mode = v; draw(); }, XN.t("pr.lk.a.title")));
            body.appendChild(h("p.small.muted", { style: { margin: 0 } }, XN.t("pr.lk.a.hint." + m.mode)));
            const relSel = select(REL_TYPES.map(function (r) { return { value: r, label: pr.relLabel(r) }; }), m.relType, function (v) { m.relType = v; }, XN.t("pr.lk.a.rel"));
            if (m.mode === "field") {
                body.appendChild(XN.ui.field(XN.t("pr.lk.a.entity"), h("select", { onchange: function (ev) { m.entityId = ev.target.value; } }, entityOptions(m.entityId))));
                body.appendChild(XN.ui.field(XN.t("pr.lk.a.key"), h("input", { type: "text", value: m.key, oninput: function (ev) { m.key = ev.target.value; } })));
                body.appendChild(XN.ui.field(XN.t("pr.lk.a.value"), h("input", { type: "text", value: m.value, oninput: function (ev) { m.value = ev.target.value; } })));
            } else if (m.mode === "entity") {
                body.appendChild(XN.ui.field(XN.t("pr.lk.a.name"), h("input", { type: "text", value: m.name, oninput: function (ev) { m.name = ev.target.value; } })));
                body.appendChild(XN.ui.field(XN.t("pr.lk.a.type"), select(ENTITY_TYPES.map(function (t) { return { value: t, label: pr.typeLabel(t) }; }), m.entityType, function (v) { m.entityType = v; }, XN.t("pr.lk.a.type"))));
                body.appendChild(XN.ui.field(XN.t("pr.lk.a.link"), h("select", { onchange: function (ev) { m.linkTo = ev.target.value; } }, entityOptions(m.linkTo, XN.t("pr.lk.a.none")))));
                body.appendChild(XN.ui.field(XN.t("pr.lk.a.rel"), relSel));
            } else {
                body.appendChild(XN.ui.field(XN.t("pr.lk.a.from"), h("select", { onchange: function (ev) { m.entityId = ev.target.value; } }, entityOptions(m.entityId))));
                body.appendChild(XN.ui.field(XN.t("pr.lk.a.rel"), relSel));
                body.appendChild(XN.ui.field(XN.t("pr.lk.a.to"), h("select", { onchange: function (ev) { m.linkTo = ev.target.value; } }, entityOptions(m.linkTo))));
            }
            body.appendChild(h("label.small.nowrap", h("input", { type: "checkbox", checked: m.keepRaw, onchange: function (ev) { m.keepRaw = ev.target.checked; } }), " " + XN.t("pr.lk.f.keep_raw")));
        }
        draw();
        XN.ui.modal({ title: XN.t("pr.lk.a.title"), width: 520, body: body, actions: [{ label: XN.t("ui.cancel") },
            { label: XN.t("pr.lk.a.ok"), primary: true, close: false, onClick: function (api) {
                const o = Object.assign({}, m, { value: m.mode === "field" ? m.value : undefined });
                const res = lk.accept(d, f.id, o);
                if (!res.ok) { XN.ui.toast(XN.t("pr.lk.a.error"), "warn"); return; }
                api.close();
                pr.touch();
                XN.ui.toast(XN.t(m.mode === "relation" ? "pr.lk.f.rel_added" : "pr.lk.a.done", { name: entityName(m.mode === "relation" ? m.linkTo : res.entityId) }));
                update(ctx);
            } }] });
    }
    function bulkAccept(ctx, ids) {
        const d = ctx.data;
        const first = lk.find(d, ids[0]);
        const m = { entityId: first ? seedEntity(d, first) : pr.person().id, keepRaw: false };
        XN.ui.modal({ title: pr.plural("pr.lk.a.bulk_title", ids.length, { n: ids.length }), width: 480, body: h("div.stack-l", h("p.small.muted", { style: { margin: 0 } }, XN.t("pr.lk.a.bulk_text")),
            XN.ui.field(XN.t("pr.lk.a.entity"), h("select", { onchange: function (ev) { m.entityId = ev.target.value; } }, entityOptions(m.entityId))),
            h("label.small.nowrap", h("input", { type: "checkbox", onchange: function (ev) { m.keepRaw = ev.target.checked; } }), " " + XN.t("pr.lk.f.keep_raw"))),
        actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("pr.lk.a.ok"), primary: true, onClick: function () {
            const n = lk.acceptMany(d, ids, m);
            pr.touch();
            XN.ui.toast(pr.plural("pr.lk.a.bulk_done", n, { n: n, name: entityName(m.entityId) }));
            ctx.local.checked = {};
            update(ctx);
        } }] });
    }
    function editDialog(ctx, f) {
        const m = { value: valueText(f), url: f.url };
        XN.ui.modal({ title: XN.t("pr.lk.e.title"), width: 480, body: h("div.stack-l", XN.ui.field(XN.t("pr.lk.a.value"), h("input", { type: "text", value: m.value, oninput: function (ev) { m.value = ev.target.value; } })),
            XN.ui.field(XN.t("pr.lk.e.url"), h("input", { type: "text", value: m.url, oninput: function (ev) { m.url = ev.target.value; } }))),
        actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("pr.lk.e.save"), primary: true, onClick: function () { lk.edit(ctx.data, f.id, m); ctx.refresh(); } }] });
    }

    function findingRow(ctx, st, f) {
        const d = ctx.data;
        const isNew = f.status === "new";
        const check = isNew ? h("input", { type: "checkbox", checked: !!st.checked[f.id], "aria-label": valueText(f), onchange: function (ev) { st.checked[f.id] = ev.target.checked; ctx.refresh(); } }) : null;
        const fp = h("span.mono.xs.pr-hash", { title: f.fingerprint }, lk.short(f.fingerprint));
        const copy = h("button.btn.sm.ghost", { type: "button", "aria-label": XN.t("ui.copy"), title: XN.t("pr.lk.f.fp"), onclick: function () { XN.util.copyText(f.fingerprint); XN.ui.toast(XN.t("ui.copied")); } }, XN.icon("copy"));
        let tail;
        if (isNew) {
            tail = h("div.cluster", h("button.btn.sm.primary", { type: "button", onclick: function () { acceptDialog(ctx, f); } }, XN.icon("check"), XN.t("pr.lk.f.accept")),
                h("button.btn.sm", { type: "button", onclick: function () { editDialog(ctx, f); } }, XN.icon("edit"), XN.t("pr.lk.f.edit")),
                h("button.btn.sm", { type: "button", onclick: function () { lk.reject(d, f.id); pr.touch(); update(ctx); } }, XN.icon("close"), XN.t("pr.lk.f.reject")),
                h("label.small.nowrap", h("input", { type: "checkbox", checked: f.keepRaw, onchange: function (ev) { lk.setKeepRaw(d, f.id, ev.target.checked); } }), " " + XN.t("pr.lk.f.keep_raw")));
        } else if (f.status === "accepted") {
            const e = f.target ? pr.entity(f.target.entityId) : null;
            tail = h("div.cluster.small", XN.icon("check"), e ? h("span", XN.t("pr.lk.f.accepted_to", { name: "" }), pr.entityLink(e)) : null, f.sourceId ? pr.sourceChip(f.sourceId) : null);
        } else {
            tail = h("div.cluster", h("span.muted.small", XN.t("pr.lk.flt.rejected")), h("button.btn.sm", { type: "button", onclick: function () { lk.restore(d, f.id); pr.touch(); update(ctx); } }, XN.t("pr.lk.f.restore")));
        }
        return h("li.pr-lk-find" + (check ? "" : ".done"), h("div.pr-lk-find-check", check),
            h("div.pr-lk-find-body", h("div.cluster", h("b.pr-lk-val", valueText(f)), h("span.chip", kindLabel(f.kind)), h("span.chip.xs", toolName(f.tool)),
                h("span.badge.pr-rel.rumor", { title: XN.t("pr.lk.f.verify_hint") }, XN.icon("alert"), XN.t("pr.lk.f.verify"))),
            h("div.cluster.muted.xs", f.url ? h("span.mono", f.url) : null, h("span", pr.date(f.date)), h("span", XN.t("pr.lk.f.from", { tool: toolName(f.tool), seed: fresh() ? lk.mask(f.seed) : f.seed })), fp, copy),
            f.note ? h("div.muted.xs", f.note) : null,
            h("details.pr-lk-raw", h("summary.xs", XN.t("pr.lk.f.raw")), h("pre.pr-pre", f.raw)), tail));
    }

    function findingsTab(ctx, st) {
        const d = ctx.data;
        const all = lk.store(d);
        st.flt = st.flt || "new";
        st.checked = st.checked || {};
        const list = all.filter(function (f) { return st.flt === "all" || f.status === st.flt; });
        const ids = list.filter(function (f) { return f.status === "new" && st.checked[f.id]; }).map(function (f) { return f.id; });
        const newIds = list.filter(function (f) { return f.status === "new"; }).map(function (f) { return f.id; });
        const seg = XN.ui.seg(["new", "accepted", "rejected", "all"].map(function (k) { return { value: k, label: XN.t("pr.lk.flt." + k) + " " + all.filter(function (f) { return k === "all" || f.status === k; }).length }; }), st.flt, function (v) { st.flt = v; ctx.refresh(); }, XN.t("pr.lk.tab.findings"));
        const bar = h("div.toolbar", seg, h("span.grow"),
            newIds.length ? h("label.small.nowrap", h("input", { type: "checkbox", checked: ids.length === newIds.length && newIds.length > 0, onchange: function (ev) { newIds.forEach(function (id) { st.checked[id] = ev.target.checked; }); ctx.refresh(); } }), " " + XN.t("pr.lk.f.select_all")) : null,
            ids.length ? h("span.muted.small", pr.plural("pr.lk.f.selected", ids.length, { n: ids.length })) : null,
            h("button.btn.sm.primary", { type: "button", disabled: !ids.length, onclick: function () { bulkAccept(ctx, ids); } }, XN.icon("check"), XN.t("pr.lk.f.accept_sel")),
            h("button.btn.sm", { type: "button", disabled: !ids.length, onclick: function () { const n = lk.rejectMany(d, ids); pr.touch(); st.checked = {}; XN.ui.toast(pr.plural("pr.lk.f.rejected_n", n, { n: n })); update(ctx); } }, XN.icon("close"), XN.t("pr.lk.f.reject_sel")));
        return h("div.stack-l", h("p.muted.small", { style: { margin: 0 } }, XN.t("pr.lk.f.lead")), bar,
            list.length ? h("ul.pr-lk-finds", list.map(function (f) { return findingRow(ctx, st, f); })) : XN.ui.empty(XN.t("pr.lk.f.none"), "inbox"));
    }

    /* ---------------------------------------------------------------- run log */
    function logTab() {
        const runs = XN.net.log("lookup");
        if (!runs.length) { return XN.ui.empty(XN.t("pr.lk.log.empty"), "clock"); }
        return h("div.stack-l", fresh() ? h("p.muted.small", { style: { margin: 0 } }, XN.icon("fingerprint"), " " + XN.t("pr.lk.log.masked")) : null,
            h("div.card", h("div.table-wrap", h("table.tbl.pr-lk-log",
                h("thead", h("tr", ["date", "seed", "tools", "route", "findings"].map(function (c) { return h("th", { class: c === "findings" ? "num" : null }, XN.t("pr.lk.log." + c)); }))),
                h("tbody", runs.map(function (r) {
                    return h("tr", h("td.nowrap", pr.date(r.date)), h("td", h("div.mono", fresh() ? lk.mask(r.seed) : r.seed), h("div.muted.xs", seedLabel(r.seedType))),
                        h("td", r.tools.map(toolName).join(", ")), h("td.nowrap", routeLabel(r.route)), h("td.num", String(r.findings)));
                }))))));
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
            const tabs = XN.ui.tabs([{ value: "seed", label: XN.t("pr.lk.tab.seed"), icon: "search" }, { value: "findings", label: XN.t("pr.lk.tab.findings") + " " + pending, icon: "inbox" }, { value: "log", label: XN.t("pr.lk.tab.log"), icon: "clock" }], st.tab, function (v) { st.tab = v; ctx.refresh(); });
            const body = st.tab === "findings" ? findingsTab(ctx, st) : st.tab === "log" ? logTab() : seedTab(ctx, st);
            return h("div.pr-lk", pr.head({ title: XN.t("pr.nav.lookups"), lead: XN.t("pr.lk.lead") }), pr.sensBanner(), tabs, body);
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
