/* xnote POC - application screens: migration (main app only). The matrix of the mode changes (Profiler <-> Notebook <->
   Vault, three of the six are impossible and say why), the chosen source and target, the warnings of the plan, the
   passphrase of an encrypted source, the confirmations (two when the result is decrypted), then a FAKE progress bar. The old
   base is always kept: the migration writes a new base next to it. Sensitive bases are never migrated here.
   Route: #/app/migration/<baseId>. View: app.migration. Rules: XN.app.migrationPlan (00-model.js). */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;

    const WORK = ["backup", "read", "convert", "write", "verify"];
    /* what the dry-run reports per change (fake counts): key of "app.mig.dry.<key>" and number */
    const DRY = {
        "profiler>notebook": [["pages", 18], ["links", 31], ["dropped", 24], ["history", 214]],
        "notebook>profiler": [["documents", 23], ["relations", 40]],
        "vault>notebook": [["pages", 26], ["secrets", 26], ["history", 214]],
    };

    function freshState(base) {
        const to = app.MODES.filter(function (m) { return m !== base.mode && app.migrationKind(base.mode, m) === "possible"; })[0] || app.MODES.filter(function (m) { return m !== base.mode; })[0];
        return { baseId: base.id, to: to, level: null, custom: { encrypted: true, sensitive: false }, pass: "", pass2: "", pass3: "", conf: [false, false], dry: null, phase: "form", pct: 0, stage: 0, created: null, wrong: false };
    }
    function planOf(st, base) { return app.migrationPlan(base.mode, st.to, base, st.level, st.custom); }

    function matrixCard(base) {
        const head = h("tr", h("th", { scope: "col" }, XN.t("app.mig.matrix.from")), app.MODES.map(function (m) { return h("th", { scope: "col" }, h("span.cluster", XN.icon(app.modeIcon(m)), XN.t("app.mig.matrix.to") + " " + app.modeName(m))); }));
        const rows = app.migrationMatrix().map(function (row, i) {
            return h("tr", h("th", { scope: "row" }, h("span.cluster", XN.icon(app.modeIcon(app.MODES[i])), app.modeName(app.MODES[i]))), row.map(function (c) {
                const cur = c.from === base.mode;
                return h("td", { class: cur && c.kind !== "same" ? "sel" : "" }, c.kind === "same" ? h("span.muted", "-")
                    : c.kind === "possible" ? h("span.badge.ok", XN.icon("check"), XN.t("app.mig.matrix.possible"))
                        : h("span.badge.warn", { title: XN.t("app.mig.no." + c.from + "_" + c.to) }, XN.icon("close"), XN.t("app.mig.matrix.impossible")));
            }));
        });
        return XN.ui.panel({ title: XN.t("app.mig.matrix.title") }, h("div.stack-l", h("p.muted.small", XN.t("app.mig.matrix.note")),
            h("div.table-wrap", h("table.tbl.app-matrix", h("thead", head), h("tbody", rows)))));
    }

    function levelPicker(ctx, st, plan) {
        if (plan.levels.length < 2) { return h("div.cluster", XN.ui.levelBadge(plan.level), h("span.muted.small", XN.t("app.mig.level.forced"))); }
        const seg = XN.ui.seg(plan.levels.map(function (l) { return { value: l, label: XN.t("level." + l) }; }), plan.level, function (v) { st.level = v; st.dry = null; ctx.refresh(); }, XN.t("app.mig.level"));
        if (plan.level !== "custom") { return seg; }
        const sw = function (key, label) {
            return h("label.app-switch", h("input", { type: "checkbox", checked: !!st.custom[key], onchange: function (ev) { st.custom[key] = ev.target.checked; st.dry = null; ctx.refresh(); } }), h("span", h("b", label)));
        };
        return h("div.stack", seg, sw("encrypted", XN.t("level.encrypted")), sw("sensitive", XN.t("level.sensitive")));
    }

    function formCard(ctx, st, base, plan) {
        const inst = app.installOf(base);
        const labels = app.baseLabels(inst.bases);
        const select = h("select", { "aria-label": XN.t("app.mig.src.field"), onchange: function (ev) { XN.router.go(XN.router.href("app.migration", ev.target.value)); } },
            inst.bases.map(function (b) { return h("option", { value: b.id, selected: b.id === base.id }, labels[b.id] + " (" + app.modeName(b.mode) + ")"); }));
        const tiles = h("div.app-opts", { role: "radiogroup", "aria-label": XN.t("app.mig.to.title") }, app.MODES.filter(function (m) { return m !== base.mode; }).map(function (m) {
            const k = app.migrationKind(base.mode, m);
            return app.optTile({ icon: app.modeIcon(m), title: app.modeName(m), text: XN.t(k === "possible" ? "app.mig.to.possible" : "app.mig.to.impossible"), on: st.to === m, onClick: function () { st.to = m; st.level = null; st.conf = [false, false]; st.dry = null; ctx.refresh(); } });
        }));
        const installs = h("select", { "aria-label": XN.t("app.mig.install"), onchange: function (ev) {
            const pick = app.installs().filter(function (i) { return i.id === ev.target.value; })[0];
            if (pick && pick.bases.length) { XN.router.go(XN.router.href("app.migration", pick.bases[0].id)); }
        } }, app.installs().map(function (i) { return h("option", { value: i.id, selected: i.id === inst.id }, i.name + " - " + i.path); }));
        return XN.ui.panel({ title: XN.t("app.mig.src.title") }, h("div.stack-l",
            XN.ui.field(XN.t("app.mig.install"), installs),
            h("div.cluster", XN.icon(app.modeIcon(base.mode)), XN.ui.levelBadge(base.level), h("span.muted.small", XN.t("app.mig.src.note"))),
            XN.ui.field(XN.t("app.mig.src.field"), select),
            h("h3", { style: { margin: 0 } }, XN.t("app.mig.to.title")), tiles,
            plan.kind === "possible" ? XN.ui.field(XN.t("app.mig.level"), levelPicker(ctx, st, plan)) : null));
    }

    function planCard(ctx, st, base, plan) {
        if (plan.kind === "impossible") {
            return XN.ui.panel({ title: XN.t("app.mig.plan.title") }, h("div.callout.warn", h("b", XN.t("app.mig.no.title")), h("p", XN.t(plan.reasonKey))));
        }
        const out = app.flagsOf(plan.to, plan.level, st.custom);
        return XN.ui.panel({ title: XN.t("app.mig.plan.title") }, h("div.stack-l",
            h("div.cluster", h("span.chip", XN.icon(app.modeIcon(base.mode)), app.modeName(base.mode)), XN.icon("right"), h("span.chip.on", XN.icon(app.modeIcon(plan.to)), app.modeName(plan.to)), XN.ui.levelBadge(plan.level),
                plan.lossy ? h("span.badge.warn", XN.icon("alert"), XN.t("app.mig.lossy")) : h("span.badge.ok", XN.icon("check"), XN.t("app.mig.lossless"))),
            h("p.muted.small", XN.t("app.install.level.eff", { encrypted: XN.t(out.encrypted ? "app.yes" : "app.no"), sensitive: XN.t(out.sensitive ? "app.yes" : "app.no") })),
            h("ul.app-warns", plan.warnings.map(function (k) { return h("li", XN.icon("alert"), XN.t("app.mig.w." + k)); })),
            h("div.callout", XN.icon("check"), " ", XN.t("app.mig.kept"))));
    }

    function dryCard(ctx, st, base, plan) {
        if (plan.kind !== "possible" || plan.blocked) { return null; }
        const items = DRY[base.mode + ">" + plan.to] || [];
        return XN.ui.panel({ title: XN.t("app.mig.dry.title") }, h("div.stack-l",
            h("p.muted.small", XN.t("app.mig.dry.lead")),
            h("div.cluster", h("button.btn", { type: "button", onclick: function () { st.dry = { items: items }; ctx.refresh(); } }, XN.icon("search"), XN.t(st.dry ? "app.mig.dry.again" : "app.mig.dry.run")),
                st.dry ? h("span.badge.ok", XN.icon("check"), XN.t("app.mig.dry.done")) : h("span.badge", XN.t("app.mig.dry.need"))),
            st.dry ? h("ul.app-warns.app-dry", st.dry.items.map(function (it) { return h("li", XN.icon("check"), XN.t("app.mig.dry." + it[0], { n: it[1] })); })) : null,
            st.dry ? h("p.muted.xs", XN.t("app.mig.dry.note")) : null));
    }

    function startWork(ctx, st, base, plan) {
        st.phase = "work";
        st.pct = 0;
        st.stage = 0;
        XN.router.go(XN.router.href("app.migration", base.id, "progress"));
        const steps = WORK.map(function (key, i) {
            return [i === 0 || i === 2 ? 900 : 600, function () {
                st.stage = i + 1;
                st.pct = Math.round(((i + 1) / WORK.length) * 100);
                if (i === WORK.length - 1) { st.phase = "done"; st.created = createBase(st, base, plan); }
                ctx.refresh();
            }];
        });
        app.runSteps("app.migration", steps);
    }
    function createBase(st, base, plan) {
        const inst = app.installOf(base);
        const out = app.flagsOf(plan.to, plan.level, st.custom);
        const id = XN.util.slug(base.name) + "-" + plan.to + "-" + XN.util.hash(base.id + Date.now()).toString(16).slice(0, 4);
        const made = { id: id, folder: out.encrypted ? "b-" + id.slice(-4) : id, mode: plan.to, level: plan.level, custom: app.normalizeCustom(plan.to, plan.level === "custom" ? st.custom : base.custom), name: XN.t("app.mig.copy_name", { name: base.name }), size: base.size, opened: XN.util.today(), failures: 0, maxFailures: base.maxFailures };
        if (out.encrypted) {
            const taken = Object.values(app.baseLabels(inst.bases));
            made.alias = app.generateAlias("animals", taken, XN.util.rng("mig-" + id), XN.state.get("lang"));
            made.demoPass = plan.encrypt ? st.pass2 : (base.demoPass || app.DEMO.pass);
        }
        inst.bases.push(made);
        return made;
    }

    function workView(st) {
        return XN.ui.panel({ title: XN.t("app.mig.work.title") }, h("div.stack-l",
            app.progress(st.pct, XN.t("app.mig.work.title")),
            h("ul.app-work", WORK.map(function (k, at) {
                const state = st.stage > at ? "done" : st.stage === at ? "now" : "todo";
                return h("li." + state, XN.icon(state === "done" ? "check" : state === "now" ? "refresh" : "clock"), XN.t("app.mig.work." + k));
            })),
            h("p.muted.xs", XN.t("app.mig.work.simulated"))));
    }
    function doneView(ctx, st, base) {
        const made = st.created;
        return XN.ui.panel({ tone: "ok" }, h("div.stack-l", { style: { textAlign: "center", alignItems: "center" } },
            h("div.app-wipe-icon.ok", XN.icon("check")),
            h("h2", { style: { margin: 0 } }, XN.t("app.mig.done.title")),
            h("p.muted", XN.t("app.mig.done.text", { from: app.label(base), to: app.label(made) })),
            h("p.muted.small", XN.icon("lock"), " ", XN.t("app.mig.done.backup", { path: (app.installOf(base) ? app.installOf(base).path : "") + "/backup/" + base.folder + ".xnbak" })),
            h("p.muted.small", XN.t("app.mig.kept")),
            h("div.cluster", { style: { justifyContent: "center" } },
                h("button.btn.primary", { type: "button", onclick: function () { app.requestOpen(made); } }, XN.icon("unlock"), XN.t("app.mig.done.open")),
                h("a.btn", { href: XN.router.href("app.picker") }, XN.icon("database"), XN.t("app.install.done.picker")),
                h("button.btn.ghost", { type: "button", onclick: function () { ctx.local.st = null; XN.router.go(XN.router.href("app.migration", made.id)); } }, XN.t("app.mig.done.another")))));
    }

    /* what still blocks the Migrate button (a string key) or "" */
    function problem(st, base, plan) {
        if (plan.kind !== "possible") { return "app.mig.no.title"; }
        if (plan.blocked) { return "app.mig.blocked.title"; }
        if (!st.dry) { return "app.mig.dry.need"; }
        if (plan.passphrase && st.pass !== (base.demoPass || app.DEMO.pass)) { return st.pass ? "app.mig.pass.wrong" : "app.mig.pass.need"; }
        if (plan.encrypt) {
            if (app.strength(st.pass2).score < 2) { return "app.mig.new.weak"; }
            if (st.pass2 !== st.pass3) { return "app.mig.new.mismatch"; }
        }
        for (let i = 0; i < plan.confirmations; i += 1) { if (!st.conf[i]) { return "app.mig.conf.need"; } }
        return "";
    }

    function actionCard(ctx, st, base, plan) {
        if (plan.kind !== "possible") { return null; }
        if (plan.blocked) { return XN.ui.panel({ title: XN.t("app.mig.blocked.title") }, h("div.callout.warn", h("p", XN.t("app.mig.blocked.text")))); }
        const foot = h("div.cluster");
        function drawFoot() {
            const bad = problem(st, base, plan);
            XN.clear(foot);
            foot.appendChild(h("button.btn.primary", { type: "button", disabled: !!bad, onclick: function () { startWork(ctx, st, base, plan); } }, XN.icon("refresh"), XN.t("app.mig.start")));
            foot.appendChild(h("span.small.app-hint.warn", bad ? XN.t(bad) : ""));
        }
        const parts = [];
        if (plan.passphrase) {
            parts.push(XN.ui.field(XN.t("app.mig.pass.field"), h("input", { type: "password", autocomplete: "off", value: st.pass, "aria-label": XN.t("app.mig.pass.field"), style: { width: "100%" }, oninput: function (ev) { st.pass = ev.target.value; drawFoot(); } })));
            parts.push(h("p.muted.xs", XN.t("app.mig.pass.hint", { pass: base.demoPass || app.DEMO.pass })));
        }
        if (plan.encrypt) {
            st.pass3 = st.pass3 || "";
            const meter = h("div");
            const showMeter = function () { XN.clear(meter); meter.appendChild(app.meter(app.strength(st.pass2))); };
            showMeter();
            parts.push(h("div.callout", XN.t("app.mig.new.note")));
            parts.push(XN.ui.field(XN.t("app.mig.new.field"), h("input", { type: "password", autocomplete: "off", value: st.pass2, "aria-label": XN.t("app.mig.new.field"), style: { width: "100%" }, oninput: function (ev) { st.pass2 = ev.target.value; showMeter(); drawFoot(); } })), meter);
            parts.push(XN.ui.field(XN.t("app.mig.new.confirm"), h("input", { type: "password", autocomplete: "off", value: st.pass3, "aria-label": XN.t("app.mig.new.confirm"), style: { width: "100%" }, oninput: function (ev) { st.pass3 = ev.target.value; drawFoot(); } })));
        }
        for (let i = 0; i < plan.confirmations; i += 1) {
            const idx = i;
            parts.push(h("label.app-switch", h("input", { type: "checkbox", checked: !!st.conf[idx], onchange: function (ev) { st.conf[idx] = ev.target.checked; drawFoot(); } }),
                h("span", h("b", XN.t("app.mig.conf." + (plan.decrypt ? "decrypt" + (idx + 1) : "one"))))));
        }
        drawFoot();
        return XN.ui.panel({ title: XN.t("app.mig.go.title") }, h("div.stack-l", parts, foot));
    }

    /* the four stages of a migration, read from the state of the form: source and target, plan, dry run, confirmation */
    function stepper(st, plan) {
        const stages = ["source", "plan", "dry", "go"];
        const done = [true, !plan.blocked, !!st.dry, false];
        const at = done.indexOf(false);
        return h("ol.app-steps", { "aria-label": XN.t("app.mig.steps") }, stages.map(function (k, i) {
            const cls = i === at ? "now" : done[i] ? "done" : "";
            return h("li", { class: cls, "aria-current": i === at ? "step" : null }, h("span.app-step", h("span.n", done[i] ? XN.icon("check") : String(i + 1)), h("span.t", XN.t("app.mig.step." + k))));
        }));
    }

    XN.views.register("app.migration", {
        titleKey: "app.nav.migration", icon: "refresh", nav: false, layout: "full",
        render: function (ctx) {
            const inst = app.install();
            const base = (ctx.params[0] && app.findBase(ctx.params[0])) || inst.bases[0];
            if (!ctx.local.st || ctx.local.st.baseId !== base.id) { ctx.local.st = freshState(base); }
            const st = ctx.local.st;
            const spec = { eyebrow: XN.t("app.mig.eyebrow"), title: XN.t("app.mig.title"), lead: XN.t("app.mig.lead"), secondary: [{ label: XN.t("ui.cancel"), icon: "close", href: XN.router.href("app.launch") }] };
            if (ctx.params[1] === "progress") {
                if (st.phase === "form") { XN.router.replace(XN.router.href("app.migration", base.id)); return null; }
                return XN.ui.page(spec, st.phase === "done" ? doneView(ctx, st, base) : workView(st));
            }
            const plan = planOf(st, base);
            if (st.level !== plan.level) { st.level = plan.level; }
            return XN.ui.page(spec, stepper(st, plan), h("div.callout", h("b", XN.t("app.mig.intro_title")), h("p", XN.t("app.mig.intro_text"))),
                matrixCard(base), formCard(ctx, st, base, plan), planCard(ctx, st, base, plan), dryCard(ctx, st, base, plan), actionCard(ctx, st, base, plan));
        },
    });
})();
