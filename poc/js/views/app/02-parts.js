/* xnote POC - application screens: shared building blocks (mode names / icons, clear-text mark, strength meter, progress
   bar, base opening, passphrase modal with the N-failures counter, duress and self-destruct). Namespace: XN.app. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;
    const session = app.session;

    /* the demo passphrases of the POC (no real crypto: the modal just compares with these) */
    app.DEMO = { pass: "demo-pass", duress: "decoy-demo" };

    /* plural helper: key.one / key.other (tests/check.js cannot follow the suffix, so the calls go through here) */
    app.tn = function (key, n, params) { return XN.tn(key, n, params); };
    app.modeIcon = function (mode) { const def = XN.modes.get(mode); return def ? def.icon : "book"; };
    app.modeName = function (mode) { return XN.t("mode." + mode); };
    app.osLabel = function (list) { return XN.t(list.length > 1 ? "app.os.both" : "app.os." + list[0]); };
    app.kindIcon = function (kind) { return kind === "usb" ? "usb" : "folder"; };

    /* small marker of a label stored in clear text (alias or custom display name) */
    /* with a base (or a {display} object): only a custom display name is flagged, a generated alias is not */
    app.clearMark = function (base) {
        if (base && !app.hasClearLabel(base)) { return null; }
        return h("span.app-clear", { title: XN.t("app.clear.title"), "aria-label": XN.t("app.clear.title") }, XN.icon("eye"), h("span", XN.t("app.clear.short")));
    };

    /* button of the POC toolbar: icon + label; the label gives way (CSS) when the bar would need a second row */
    app.pocButton = function (icon, label, onClick, extra) {
        return h("button.btn.sm", Object.assign({ type: "button", title: label, "aria-label": label, onclick: onClick }, extra || {}), XN.icon(icon), h("span.poc-btn-label", label));
    };

    /* a field whose message is updated while typing, without rebuilding it (the input keeps the focus):
       const f = app.liveField(label, input, {help, required}); f.el is the node, f.set(errorText) shows / clears the error */
    app.liveField = function (label, control, o) {
        o = o || {};
        const msg = h("small.field-msg", { role: "status" }, o.help || "");
        const el = h("label.field", h("span", label, o.required ? h("i.req", { title: XN.t("ui.required") }, " *") : null), control, msg);
        return {
            el: el,
            set: function (err) {
                msg.textContent = err || o.help || "";
                msg.className = "field-msg" + (err ? " err" : "");
                el.className = "field" + (err ? " invalid" : "");
                if (err) { control.setAttribute("aria-invalid", "true"); } else { control.setAttribute("aria-invalid", "false"); }
            },
        };
    };

    /* choice tile (radio-like): app.optTile({icon, title, text, on, disabled, reason, onClick}) */
    app.optTile = function (o) {
        return h("button.app-opt" + (o.on ? ".on" : ""), { type: "button", disabled: o.disabled, role: "radio", "aria-checked": o.on ? "true" : "false", title: o.disabled ? o.reason || "" : "", onclick: o.onClick },
            h("span.app-opt-head", o.icon ? XN.icon(o.icon) : null, h("b", o.title), o.on ? XN.icon("check") : null),
            o.text ? h("span.app-opt-text", o.text) : null,
            o.disabled && o.reason ? h("span.app-opt-reason", XN.icon("alert"), o.reason) : null);
    };

    /* strength meter: 5 steps + label; `info` = app.strength(...) */
    app.meter = function (info) {
        const bars = [0, 1, 2, 3, 4].map(function (i) { return h("i", { class: info.length && i <= info.score ? "on s" + info.score : "" }); });
        return h("div.app-meter", { role: "img", "aria-label": XN.t("app.strength." + info.score) },
            h("div.app-meter-bars", bars),
            h("span.app-meter-label", info.length ? XN.t("app.strength." + info.score) + " · " + info.bits + " " + XN.t("app.strength.bits") : XN.t("app.strength.empty")));
    };

    app.progress = function (pct, label) {
        return h("div.app-progress", { role: "progressbar", "aria-valuemin": "0", "aria-valuemax": "100", "aria-valuenow": String(Math.round(pct)), "aria-label": label || "" },
            h("i", { style: { width: Math.round(pct) + "%" } }));
    };
    /* run `steps` (array of [delay ms, fn(pct)]) while the view `viewId` stays displayed */
    app.runSteps = function (viewId, steps, done) {
        let at = 0;
        function next() {
            if (!XN.router.current || XN.router.current.viewId !== viewId) { return; }
            if (at >= steps.length) { if (done) { done(); } return; }
            const step = steps[at];
            at += 1;
            setTimeout(function () {
                if (!XN.router.current || XN.router.current.viewId !== viewId) { return; }
                step[1]();
                next();
            }, step[0]);
        }
        next();
    };

    /* ---------- Opening a base (state of the demo = mode + level of the base) ---------- */
    /* quiet: only switch the demo to this base (scenarios), without going to its home */
    app.openBase = function (base, quiet) {
        const inst = app.installOf(base);
        if (inst) { session.installId = inst.id; }
        session.baseId = base.id;
        session.unlockedId = app.isEncrypted(base) ? base.id : null;
        XN.bus.emit("vault:unlock", {});
        XN.state.set({ mode: base.mode, level: base.level, custom: app.normalizeCustom(base.mode, base.custom) });
        if (!quiet) { XN.router.go(XN.router.href(base.mode + "." + XN.modes.get(base.mode).defaultView)); }
    };
    /* the passphrase is asked for an encrypted base, nothing for an open one */
    app.requestOpen = function (base) {
        if (session.destroyed[base.id]) { XN.ui.toast(XN.t("app.pass.destroyed"), "warn"); return; }
        if (app.isEncrypted(base)) { app.askPassphrase(base); } else { app.openBase(base); }
    };
    app.lockCurrent = function () {
        const base = app.currentBase();
        session.unlockedId = null;
        XN.ui.toast(XN.t("app.lock.done", { name: app.label(base) }));
        XN.router.go(XN.router.href("app.picker"));
    };

    /* ---------- Passphrase modal with the N-failures counter ----------
       opts: {failures, max, onOpen(base), onCancel} ; a wrong passphrase uses one try, the last one destroys the base. */
    /* the passphrase prompt on screen, if any: {base, max, msg, level} (read by the --tty preview) */
    let prompt = null;
    app.passPrompt = function () { return prompt && prompt.api && document.body.contains(prompt.api.el) ? prompt : null; };
    app.askPassphrase = function (base, opts) {
        opts = opts || {};
        const set = app.settingsOf(base);
        const max = opts.max || set.prot.maxFailures;
        if (opts.failures !== undefined) { session.failures[base.id] = opts.failures; }
        if (session.failures[base.id] === undefined) { session.failures[base.id] = base.failures || 0; }
        const input = h("input", { type: "password", autocomplete: "off", spellcheck: "false", "aria-label": XN.t("app.pass.field"), style: { width: "100%" } });
        const msg = h("p.app-pass-msg", { role: "status", "aria-live": "polite" });
        const dots = h("div.app-attempts");
        let api = null;
        prompt = { base: base, max: max, msg: "", level: "" };
        function draw() {
            const used = session.failures[base.id];
            XN.clear(dots);
            for (let i = 0; i < max; i += 1) { dots.appendChild(h("i", { class: i < used ? "used" : "" })); }
            dots.setAttribute("aria-label", XN.t("app.pass.attempts", { used: used, max: max }));
            dots.title = XN.t("app.pass.attempts", { used: used, max: max });
        }
        function submit() {
            const value = input.value;
            if (value === (base.demoPass || app.DEMO.pass)) {
                session.failures[base.id] = 0;
                api.close();
                (opts.onOpen || app.openBase)(base);
                return;
            }
            if (set.prot.duress && value === (base.demoDuress || app.DEMO.duress)) { api.close(); app.duress(base); return; }
            session.failures[base.id] += 1;
            input.value = "";
            if (session.failures[base.id] >= max) { api.close(); app.selfDestruct(base); return; }
            const left = max - session.failures[base.id];
            msg.textContent = app.tn("app.pass.wrong", left);
            msg.className = "app-pass-msg " + (left <= 1 ? "danger" : "warn");
            prompt.msg = msg.textContent;
            prompt.level = left <= 1 ? "danger" : "warn";
            draw();
            input.focus();
        }
        input.addEventListener("keydown", function (ev) { if (ev.key === "Enter") { ev.preventDefault(); submit(); } });
        draw();
        api = XN.ui.modal({
            title: XN.t("app.pass.title", { name: app.label(base) }), width: 460, onClose: function () { prompt = null; },
            body: h("div.stack-l",
                h("div.cluster", XN.icon("lock"), h("span", XN.t("app.pass.lead"))),
                XN.ui.field(XN.t("app.pass.field"), input), dots, msg,
                h("p.muted.xs", base.demoPass ? XN.t("app.pass.hint_own") : XN.t("app.pass.hint", { pass: app.DEMO.pass, duress: app.DEMO.duress }))),
            actions: [
                { label: XN.t("ui.cancel"), onClick: function () { if (opts.onCancel) { opts.onCancel(); } } },
                { label: XN.t("app.pass.unlock"), primary: true, close: false, onClick: submit },
            ],
        });
        prompt.api = api;
        return api;
    };

    /* duress passphrase: opens a credible decoy, or wipes the real base (SPEC). Opening the decoy looks exactly like a normal
       open (no toast, no badge): only the POC panel is told (app.pocNote). */
    app.duress = function (base) {
        const set = app.settingsOf(base);
        session.duressUsed = base.id;
        if (set.prot.duressAction === "wipe") { app.wipe("duress", base); if (app.pocNote) { app.pocNote(XN.t("app.sc.note.duress_wipe")); } return; }
        session.decoy = base.id;
        app.openBase(base);
        if (app.pocNote) { app.pocNote(XN.t("app.sc.note.duress_decoy")); }
    };
    app.selfDestruct = function (base) {
        session.destroyed[base.id] = true;
        app.wipe("destruct", base);
    };
    /* everything the scenarios changed goes back to the initial demo */
    app.restoreDemo = function () {
        session.destroyed = {};
        session.failures = {};
        session.decoy = null;
        session.duressUsed = null;
        if (app.heartbeatStop) { app.heartbeatStop(); }
        if (app.resetSettings) { app.resetSettings(); }
        if (XN.net && XN.net.reset) { XN.net.reset(); }
        if (app.closeOverlay) { app.closeOverlay(); }
        document.querySelectorAll(".modal-back").forEach(function (m) { m.remove(); });
        if (app.pocNote) { app.pocNote(null); }
        session.installId = "marlowe";
        session.baseId = null;
        const base = app.currentBase();
        session.baseId = base.id;
        session.unlockedId = app.isEncrypted(base) ? base.id : null;
        /* draw the current screen again (a destroyed base comes back in the picker) */
        if (XN.router && XN.router.apply) { XN.router.apply(); }
    };
})();
