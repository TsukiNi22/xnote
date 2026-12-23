/* xnote POC - application screens: install wizard (main app). Steps: target, OS, mode, level, name / alias, passphrase,
   duress passphrase, failures before self-destruct, summary, then a FAKE progress bar and "done". The three steps
   about the passphrase are skipped for a base that is not encrypted. Route: #/app/install/<step>. View: app.install. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;

    const STEPS = ["target", "os", "mode", "level", "name", "pass", "duress", "failures", "summary"];
    const FAKE_KEYS = [{ label: "KEY-DEMO", path: "/media/demo/KEY-DEMO", free: "14.8 GB" }, { label: "BACKUP-KEY", path: "/media/demo/BACKUP-KEY", free: "3.2 GB" }];
    const FAKE_FOLDERS = ["/home/demo/xnote", "/home/demo/Documents/xnote", "/opt/xnote-demo"];

    function freshState() {
        return {
            target: { kind: "folder", path: "/home/demo/xnote" }, os: "both", mode: "profiler", level: "restricted", custom: { encrypted: true, sensitive: false },
            theme: "animals", alias: "", realName: "", useDisplay: false, display: "", pass: "", pass2: "", showPass: false,
            duress: false, duressPass: "", duressAction: "decoy", maxFailures: 5, phase: "form", pct: 0, stage: 0, created: null,
        };
    }
    function flags(st) { return app.flagsOf(st.mode, st.level, st.custom); }
    function stepsFor(st) { return flags(st).encrypted ? STEPS : STEPS.filter(function (s) { return ["pass", "duress", "failures"].indexOf(s) < 0; }); }
    /* labels already used in the install the base goes to (an unknown folder is a new, empty install) */
    function takenLabels(st) {
        const inst = app.installs().filter(function (i) { return i.path === st.target.path; })[0];
        return inst ? Object.values(app.baseLabels(inst.bases)) : [];
    }
    function rnd() { return XN.util.rng("alias-" + Date.now() + "-" + Math.random()); }
    function newAlias(st) { st.alias = app.generateAlias(st.theme, takenLabels(st), rnd(), XN.state.get("lang")); }

    /* null when the step can go on, else the key of the reason */
    function problem(st, id) {
        const f = flags(st);
        if (id === "target") { return st.target.path.trim() ? null : "app.install.err.target"; }
        if (id === "name") {
            if (!st.realName.trim()) { return "app.install.err.name"; }
            if (f.encrypted && !st.alias.trim()) { return "app.install.err.alias"; }
            if (f.encrypted && st.useDisplay && !st.display.trim()) { return "app.install.err.display"; }
            return null;
        }
        if (id === "pass") {
            if (st.pass.length < 8) { return "app.install.err.pass_short"; }
            if (app.strength(st.pass).score < 2) { return "app.install.err.pass_weak"; }
            if (st.pass !== st.pass2) { return "app.install.err.pass_match"; }
            return null;
        }
        if (id === "duress" && st.duress) {
            if (st.duressPass.length < 8) { return "app.install.err.pass_short"; }
            if (st.duressPass === st.pass) { return "app.install.err.duress_same"; }
        }
        if (id === "failures") { return st.maxFailures >= 3 && st.maxFailures <= 20 ? null : "app.install.err.failures"; }
        return null;
    }

    /* ---------- Step bodies ---------- */
    function basesAt(path) {
        const inst = app.installs().filter(function (i) { return i.path === path; })[0];
        return inst ? app.listedBases(inst).length : 0;
    }
    function stepTarget(st, change, again) {
        const pathInput = h("input", { type: "text", value: st.target.path, "aria-label": XN.t("app.install.target.path"), style: { width: "100%" }, oninput: function (ev) { st.target.path = ev.target.value; change(); } });
        const body = st.target.kind === "folder"
            ? h("div.stack", XN.ui.field(XN.t("app.install.target.path"), pathInput),
                app.radios(XN.t("app.install.target.folders"), FAKE_FOLDERS.map(function (path) {
                    const there = basesAt(path);
                    return app.optTile({ icon: "folder", title: path, text: there ? app.tn("app.install.target.there", there) : XN.t("app.install.target.empty"), on: st.target.path === path, onClick: function () { st.target.path = path; again(); } });
                })))
            : app.radios(XN.t("app.install.target.keys"), FAKE_KEYS.map(function (k) {
                return app.optTile({ icon: "usb", title: k.label, text: XN.t("app.install.target.free", { free: k.free }) + " · " + k.path, on: st.target.path === k.path + "/xnote", onClick: function () { st.target.path = k.path + "/xnote"; again(); } });
            }));
        return h("div.stack-l",
            XN.ui.seg([{ value: "folder", label: XN.t("app.install.target.folder"), icon: "folder" }, { value: "usb", label: XN.t("app.install.target.usb"), icon: "usb" }], st.target.kind, function (v) {
                st.target.kind = v;
                st.target.path = v === "usb" ? FAKE_KEYS[0].path + "/xnote" : FAKE_FOLDERS[0];
                again();
            }, XN.t("app.install.target.kind")),
            body,
            st.target.kind === "usb" ? h("div.callout", XN.t("app.install.target.usb_note")) : null);
    }
    function layoutPreview(st) {
        const root = st.target.path.replace(/\/+$/, "") || "/";
        const lines = [root + "/"];
        if (st.os !== "windows") { lines.push("  xnote              (Linux, static, no .so)"); }
        if (st.os !== "linux") { lines.push("  xnote.exe          (Windows)"); }
        lines.push("  " + (flags(st).encrypted ? "b-" + XN.util.hash(st.realName || "x").toString(16).slice(0, 4) : XN.util.slug(st.realName) || "my-base") + "/    (the base: one SQLite file)");
        return h("pre", { "aria-label": XN.t("app.install.os.layout") }, h("code", lines.join("\n")));
    }
    function stepOs(st, change, again) {
        const opts = [["linux", "terminal"], ["windows", "fullscreen"], ["both", "database"]];
        return h("div.stack-l",
            app.radios(XN.t("app.install.step.os"), opts.map(function (o) {
                return app.optTile({ icon: o[1], title: XN.t("app.os." + o[0]), text: XN.t("app.install.os." + o[0]), on: st.os === o[0], onClick: function () { st.os = o[0]; again(); } });
            })),
            h("p.muted.small", XN.t("app.install.os.note")), layoutPreview(st));
    }
    function stepMode(st, change, again) {
        return app.radios(XN.t("app.install.step.mode"), app.MODES.map(function (m) {
            return app.optTile({ icon: app.modeIcon(m), title: app.modeName(m), text: XN.t("mode.desc." + m) + " " + XN.t("app.install.mode." + m), on: st.mode === m, onClick: function () {
                st.mode = m;
                st.level = app.defaultLevel(m);
                st.custom = app.normalizeCustom(m, st.custom);
                again();
            } });
        }));
    }
    function stepLevel(st, change, again) {
        const rules = app.customRules(st.mode);
        const f = flags(st);
        const tiles = app.LEVELS.map(function (l) {
            const ok = app.levelAllowed(st.mode, l);
            return app.optTile({ icon: { open: "unlock", restricted: "lock", custom: "settings" }[l], title: XN.t("level." + l), text: XN.t("level.desc." + l) + ". " + XN.t("app.install.level." + l),
                on: st.level === l, disabled: !ok, reason: XN.t("level.not_allowed", { mode: app.modeName(st.mode) }), onClick: function () { st.level = l; st.custom = app.normalizeCustom(st.mode, st.custom); again(); } });
        });
        function sw(key) {
            const rule = rules[key];
            const box = h("input", { type: "checkbox", checked: rule.forced ? rule.value : st.custom[key], disabled: rule.forced, onchange: function (ev) { st.custom[key] = ev.target.checked; again(); } });
            return h("label.app-switch", box, h("span", h("b", XN.t("level." + key)), h("small", XN.t("app.install.level.sw_" + key) + (rule.forced ? " " + XN.t(rule.value ? "app.install.level.forced_on" : "app.install.level.forced_off") : ""))));
        }
        return h("div.stack-l",
            app.radios(XN.t("app.install.step.level"), tiles),
            st.level === "custom" ? h("div.card", { style: { marginBottom: 0 } }, h("div.stack", sw("encrypted"), sw("sensitive"))) : null,
            h("div.callout" + (f.sensitive ? ".warn" : ""), h("b", XN.t("app.install.level.effective")), " ",
                XN.t("app.install.level.eff", { encrypted: XN.t(f.encrypted ? "app.yes" : "app.no"), sensitive: XN.t(f.sensitive ? "app.yes" : "app.no") })),
            f.sensitive ? h("p.muted.small", XN.icon("fingerprint"), " ", XN.t("app.install.level.sens_note")) : null);
    }
    function stepName(st, change, again) {
        const f = flags(st);
        const preview = h("div.app-listed");
        function drawPreview() {
            XN.clear(preview);
            if (!f.encrypted) { preview.appendChild(h("div.row", { style: { cursor: "default" } }, XN.icon(app.modeIcon(st.mode)), h("span.title", st.realName || XN.t("app.install.name.placeholder")))); return; }
            const shown = st.useDisplay && st.display.trim() ? st.display.trim() : (st.alias || "?");
            preview.appendChild(h("div.row", { style: { cursor: "default" } }, XN.icon("lock"), h("span.title", app.uniqueLabel(shown, takenLabels(st))), app.clearMark({ display: st.useDisplay ? st.display : "" }), XN.ui.levelBadge(st.level)));
        }
        const real = h("input", { type: "text", value: st.realName, placeholder: XN.t("app.install.name.placeholder"), "aria-label": XN.t("app.install.name.real"), style: { width: "100%" }, oninput: function (ev) { st.realName = ev.target.value; drawPreview(); change(); } });
        const out = [XN.ui.field(f.encrypted ? XN.t("app.install.name.real_enc") : XN.t("app.install.name.real"), real)];
        out.push(h("p.muted.small", f.encrypted ? XN.t("app.install.name.real_note_enc") : XN.t("app.install.name.real_note")));
        if (f.encrypted) {
            const aliasInput = h("input", { type: "text", value: st.alias, "aria-label": XN.t("app.install.name.alias"), style: { width: "100%" }, oninput: function (ev) { st.alias = ev.target.value; drawPreview(); change(); } });
            out.push(XN.ui.card(XN.t("app.install.name.alias_title"), h("div.stack",
                h("p.muted.small", XN.t("app.install.name.alias_note")),
                h("div.cluster", XN.ui.seg(app.ALIAS_THEMES.map(function (t) { return { value: t, label: XN.t("app.install.theme." + t) }; }), st.theme, function (v) { st.theme = v; newAlias(st); again(); }, XN.t("app.install.name.theme"))),
                h("div.cluster", { style: { alignItems: "flex-end" } }, XN.ui.field(XN.t("app.install.name.alias"), aliasInput),
                    h("button.btn", { type: "button", onclick: function () { newAlias(st); again(); } }, XN.icon("refresh"), XN.t("app.install.name.another"))))));
            const disp = h("input", { type: "text", value: st.display, disabled: !st.useDisplay, placeholder: XN.t("app.install.name.display_ph"), "aria-label": XN.t("app.install.name.display"), style: { width: "100%" }, oninput: function (ev) { st.display = ev.target.value; drawPreview(); change(); } });
            out.push(h("section.card.app-display", { style: { borderColor: "var(--warn)" } }, h("h2", XN.icon("eye"), " ", XN.t("app.install.name.display_title")),
                h("div.callout.warn", h("b", XN.t("app.install.name.display_warn_title")), h("p", XN.t("app.install.name.display_warn"))),
                h("label.app-switch", h("input", { type: "checkbox", checked: st.useDisplay, onchange: function (ev) { st.useDisplay = ev.target.checked; again(); } }), h("span", h("b", XN.t("app.install.name.display_use")), h("small", XN.t("app.install.name.display_use_note")))),
                XN.ui.field(XN.t("app.install.name.display"), disp)));
        }
        out.push(h("div", h("h3", XN.t("app.install.name.listed")), preview));
        drawPreview();
        return h("div.stack-l", out);
    }
    function stepPass(st, change, again) {
        const meter = h("div");
        const hint = h("p.small.app-hint");
        function draw() {
            meter.replaceChildren(app.meter(app.strength(st.pass)));
            const key = problem(st, "pass");
            hint.className = "small app-hint" + (key ? " warn" : " ok");
            hint.textContent = key ? XN.t(key) : XN.t("app.install.pass.ok");
        }
        const type = st.showPass ? "text" : "password";
        const p1 = h("input", { type: type, autocomplete: "new-password", spellcheck: "false", value: st.pass, "aria-label": XN.t("app.install.pass.field"), style: { width: "100%" }, oninput: function (ev) { st.pass = ev.target.value; draw(); change(); } });
        const p2 = h("input", { type: type, autocomplete: "new-password", spellcheck: "false", value: st.pass2, "aria-label": XN.t("app.install.pass.confirm"), style: { width: "100%" }, oninput: function (ev) { st.pass2 = ev.target.value; draw(); change(); } });
        const node = h("div.stack-l", h("div.callout.warn", h("b", XN.t("app.install.pass.nolost")), h("p", XN.t("app.install.pass.nolost_text"))),
            XN.ui.field(XN.t("app.install.pass.field"), p1), meter, XN.ui.field(XN.t("app.install.pass.confirm"), p2),
            h("label.app-switch", h("input", { type: "checkbox", checked: st.showPass, onchange: function (ev) { st.showPass = ev.target.checked; again(); } }), h("span", h("b", XN.t("app.install.pass.show")))),
            hint, h("p.muted.small", XN.t("app.install.pass.tips")));
        draw();
        return node;
    }
    function stepDuress(st, change, again) {
        const field = h("input", { type: "password", autocomplete: "new-password", value: st.duressPass, disabled: !st.duress, "aria-label": XN.t("app.install.duress.field"), style: { width: "100%" }, oninput: function (ev) { st.duressPass = ev.target.value; change(); } });
        return h("div.stack-l", h("p.muted", XN.t("app.install.duress.lead")),
            h("label.app-switch", h("input", { type: "checkbox", checked: st.duress, onchange: function (ev) { st.duress = ev.target.checked; again(); } }), h("span", h("b", XN.t("app.install.duress.enable")), h("small", XN.t("app.install.duress.enable_note")))),
            XN.ui.field(XN.t("app.install.duress.field"), field),
            app.radios(XN.t("app.install.duress.action"), ["decoy", "wipe"].map(function (a) {
                return app.optTile({ icon: a === "decoy" ? "shield" : "trash", title: XN.t("app.duress.action." + a), text: XN.t("app.duress.action." + a + "_text"), on: st.duressAction === a, disabled: !st.duress, onClick: function () { st.duressAction = a; again(); } });
            })),
            problem(st, "duress") && st.duress ? h("p.small.app-hint.warn", XN.t(problem(st, "duress"))) : null);
    }
    function stepFailures(st, change) {
        const out = h("strong.num", String(st.maxFailures));
        const input = h("input", { type: "number", min: "3", max: "20", value: String(st.maxFailures), "aria-label": XN.t("app.install.failures.field"), style: { width: "6em" }, oninput: function (ev) { st.maxFailures = Number(ev.target.value) || 0; out.textContent = String(st.maxFailures); change(); } });
        return h("div.stack-l", h("p.muted", XN.t("app.install.failures.lead")),
            h("div.callout.warn", h("b", XN.t("app.install.failures.warn_title")), h("p", XN.t("app.install.failures.warn"))),
            h("div.cluster", XN.ui.field(XN.t("app.install.failures.field"), input), h("span.muted.small", XN.t("app.install.failures.default"))),
            h("p.small", XN.t("app.install.failures.later")));
    }
    function summaryRows(st) {
        const f = flags(st);
        const rows = [
            [XN.t("app.install.sum.target"), h("code", st.target.path)], [XN.t("app.install.sum.os"), app.osLabel(st.os === "both" ? ["linux", "windows"] : [st.os])],
            [XN.t("app.install.sum.mode"), app.modeName(st.mode)], [XN.t("app.install.sum.level"), h("span.cluster", XN.ui.levelBadge(st.level), XN.t("app.install.level.eff", { encrypted: XN.t(f.encrypted ? "app.yes" : "app.no"), sensitive: XN.t(f.sensitive ? "app.yes" : "app.no") }))],
            [XN.t("app.install.sum.name"), st.realName || "-"],
        ];
        if (f.encrypted) {
            rows.push([XN.t("app.install.sum.listed"), h("span.cluster", st.useDisplay && st.display.trim() ? st.display.trim() : st.alias, app.clearMark({ display: st.useDisplay ? st.display : "" }))]);
            rows.push([XN.t("app.install.sum.pass"), XN.t("app.strength." + app.strength(st.pass).score)]);
            rows.push([XN.t("app.install.sum.duress"), st.duress ? XN.t("app.duress.action." + st.duressAction) : XN.t("app.no")]);
            rows.push([XN.t("app.install.sum.failures"), String(st.maxFailures)]);
        }
        return rows;
    }
    function stepSummary(st) {
        const f = flags(st);
        const dl = h("dl.kv");
        summaryRows(st).forEach(function (r) { dl.appendChild(h("dt", r[0])); dl.appendChild(h("dd", r[1])); });
        return h("div.stack-l", h("p.muted", XN.t("app.install.sum.lead")), dl,
            f.sensitive ? h("div.callout.warn", h("b", XN.t("app.install.sum.sens_title")), h("p", XN.t("app.install.sum.sens"))) : null,
            st.useDisplay && st.display.trim() ? h("div.callout.warn", h("p", XN.t("app.install.name.display_warn"))) : null);
    }

    /* ---------- Progress + done ---------- */
    const WORK = ["folder", "linux", "windows", "base", "key", "write"];
    function createBase(st) {
        const f = flags(st);
        let inst = app.installs().filter(function (i) { return i.path === st.target.path; })[0];
        if (!inst) {
            inst = { id: XN.util.uid("inst"), name: st.target.path.split("/").filter(Boolean).slice(-2).join("/") || "xnote", path: st.target.path, kind: st.target.kind === "usb" ? "usb" : "folder", os: st.os === "both" ? ["linux", "windows"] : [st.os], created: XN.util.today(), bases: [] };
            app.installs().push(inst);
        }
        const id = XN.util.slug(st.realName) + "-" + XN.util.hash(st.realName + Date.now()).toString(16).slice(0, 4);
        const base = { id: id, folder: f.encrypted ? "b-" + id.slice(-4) : XN.util.slug(st.realName) || id, mode: st.mode, level: st.level, custom: app.normalizeCustom(st.mode, st.custom), name: st.realName.trim(), size: "0.1 MB", opened: XN.util.today(), failures: 0, maxFailures: st.maxFailures };
        if (f.encrypted) {
            base.alias = st.alias.trim();
            if (st.useDisplay && st.display.trim()) { base.display = st.display.trim(); }
            base.demoPass = st.pass;
            if (st.duress) { base.demoDuress = st.duressPass; }
        }
        inst.bases.push(base);
        app.session.installId = inst.id;
        if (f.encrypted) { const set = app.settingsOf(base); set.prot.duress = st.duress; set.prot.duressAction = st.duressAction; }
        return base;
    }
    function startWork(ctx, st) {
        st.phase = "work";
        st.pct = 0;
        st.stage = 0;
        XN.router.go(XN.router.href("app.install", "progress"));
        const steps = WORK.map(function (key, i) {
            return [i === 4 ? 900 : 550, function () {
                st.stage = i + 1;
                st.pct = Math.round(((i + 1) / WORK.length) * 100);
                if (i === WORK.length - 1) { st.phase = "done"; st.created = createBase(st); }
                ctx.refresh();
            }];
        });
        app.runSteps("app.install", steps);
    }
    function workView(ctx, st) {
        const items = WORK.filter(function (k) { return !((k === "linux" && st.os === "windows") || (k === "windows" && st.os === "linux") || (k === "key" && !flags(st).encrypted)); });
        return XN.ui.panel({ title: XN.t("app.install.work.title"), icon: "refresh", actions: [h("span.muted.xs", st.pct + " %")] }, h("div.stack-l",
            app.progress(st.pct, XN.t("app.install.work.title")),
            h("ul.app-work", items.map(function (k) {
                const at = WORK.indexOf(k);
                const state = st.stage > at ? "done" : st.stage === at ? "now" : "todo";
                return h("li." + state, XN.icon(state === "done" ? "check" : state === "now" ? "refresh" : "clock"), XN.t("app.install.work." + k));
            })),
            h("p.muted.xs", XN.t("app.install.work.simulated"))));
    }
    function doneView(ctx, st) {
        const base = st.created;
        return XN.ui.panel({ tone: "ok" }, h("div.stack-l", { style: { textAlign: "center", alignItems: "center" } },
            h("div.app-wipe-icon.ok", XN.icon("check")),
            h("h2", { style: { margin: 0 } }, XN.t("app.install.done.title")),
            h("p.muted", XN.t("app.install.done.text", { path: st.target.path })),
            h("div.cluster", { style: { justifyContent: "center" } },
                h("button.btn.primary", { type: "button", onclick: function () { app.requestOpen(base); } }, XN.icon("unlock"), XN.t("app.install.done.open")),
                h("a.btn", { href: XN.router.href("app.picker") }, XN.icon("database"), XN.t("app.install.done.picker")),
                h("button.btn.ghost", { type: "button", onclick: function () { ctx.local.st = null; XN.router.go(XN.router.href("app.install")); } }, XN.t("app.install.done.another")))));
    }

    /* a new step starts on its chosen tile, else its first field */
    function focusStep(panel) {
        const el = panel.querySelector("[role=radio][aria-checked=true]") || panel.querySelector("input") || panel.querySelector("[role=radio]") || panel.querySelector("button.primary");
        if (el && el.focus) { el.focus(); }
    }

    /* ---------- The view ---------- */
    XN.views.register("app.install", {
        titleKey: "app.nav.install", icon: "plus", nav: false, layout: "full",
        render: function (ctx) {
            if (XN.install && XN.install.real()) { setTimeout(function () { XN.router.replace(XN.router.href("app.setup")); }, 0); return null; } // a real server: the real wizard (24-install-wizard.js)
            if (!ctx.local.st) { ctx.local.st = freshState(); }
            const st = ctx.local.st;
            if (!st.alias && flags(st).encrypted) { newAlias(st); }
            const route = ctx.params[0];
            const spec = { eyebrow: XN.t("app.install.eyebrow"), title: XN.t("app.install.title"), lead: XN.t("app.install.lead"), secondary: [{ label: XN.t("ui.cancel"), icon: "close", href: XN.router.href("app.launch") }] };
            if (route === "progress") {
                if (st.phase === "form") { XN.router.replace(XN.router.href("app.install", "summary")); return null; }
                return XN.ui.page(spec, st.phase === "done" ? doneView(ctx, st) : workView(ctx, st));
            }
            const ids = stepsFor(st);
            const id = ids.indexOf(route) >= 0 ? route : ids[0];
            const at = ids.indexOf(id);
            function go(stepId) { ctx.local.enter = true; XN.router.go(XN.router.href("app.install", stepId)); }
            function next() { if (!problem(st, id) && at < ids.length - 1) { go(ids[at + 1]); } }
            function again() { ctx.refresh(); }
            const stepper = XN.ui.stepper(ids.map(function (sid, i) { return { label: XN.t("app.install.step." + sid), disabled: i > at, onClick: function () { go(sid); } }; }), at, { label: XN.t("app.install.steps") });
            const foot = h("div.app-wiz-foot");
            function drawFoot() {
                const bad = problem(st, id);
                XN.clear(foot);
                foot.appendChild(h("button.btn", { type: "button", disabled: at === 0, onclick: function () { go(ids[at - 1]); } }, XN.icon("left"), XN.t("ui.back")));
                foot.appendChild(h("span.grow.small.app-hint.warn", bad ? XN.t(bad) : ""));
                if (id === "summary") { foot.appendChild(h("button.btn.primary", { type: "button", onclick: function () { startWork(ctx, st); } }, XN.icon("check"), XN.t("app.install.start"))); }
                else { foot.appendChild(h("button.btn.primary", { type: "button", disabled: !!bad, onclick: function () { go(ids[at + 1]); } }, XN.t("app.install.next"), XN.icon("right"))); }
            }
            const body = {
                target: stepTarget, os: stepOs, mode: stepMode, level: stepLevel, name: stepName, pass: stepPass, duress: stepDuress, failures: stepFailures, summary: stepSummary,
            }[id](st, drawFoot, again);
            drawFoot();
            const panel = XN.ui.panel({ title: XN.t("app.install.step." + id), actions: [h("span.muted.xs", XN.t("app.install.stepof", { n: at + 1, total: ids.length }))], footer: foot },
                h("div.stack-l", h("p.muted", XN.t("app.install.help." + id)), body));
            if (ctx.local.enter) {
                ctx.local.enter = false;
                setTimeout(function () { focusStep(panel); }, 0);
            }
            const page = XN.ui.page(spec, stepper, panel, h("p.muted.xs", XN.t("app.install.keys")));
            /* Enter in a field or on the chosen tile goes on, a double-click on a tile too, Esc goes one step back */
            page.addEventListener("keydown", function (ev) {
                const el = ev.target;
                if (ev.ctrlKey || ev.metaKey || ev.altKey) { return; }
                const field = el.tagName === "INPUT" && el.getAttribute("type") !== "checkbox";
                const chosen = el.getAttribute && el.getAttribute("aria-checked") === "true" && el.getAttribute("role") === "radio";
                if (ev.key === "Enter" && (field || chosen)) { ev.preventDefault(); if (id === "summary") { return; } next(); }
                else if (ev.key === "Escape" && at > 0) { ev.preventDefault(); go(ids[at - 1]); }
            });
            page.addEventListener("dblclick", function (ev) { if (ev.target.closest && ev.target.closest(".app-opt")) { next(); } });
            return page;
        },
    });
})();
