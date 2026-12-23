/* xnote - the real install wizard of the main app (view app.setup, route #/app/setup/<step>).
   Steps: target (folder or removable key), OS, mode, level, name / alias, passphrase, duress, failures, summary, then the progress
   of the job (SSE) and "done" with the launch of the new copy. An Open base skips the three sealed steps. The passphrases are read
   into Uint8Array when the step is left (the field is emptied), sent once, zeroed; leaving the wizard zeroes them too. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;
    const bases = XN.bases;
    const inst = XN.install;
    const MODES = ["notebook", "profiler", "vault"];
    const PRESETS = ["open", "restricted", "custom"];
    const PRESET_ICON = { open: "unlock", restricted: "lock", custom: "settings" };
    const OS_ICON = { linux: "terminal", windows: "fullscreen", both: "database" };

    /* ---------- State of one run of the wizard ---------- */
    function fresh(ctx) {
        const wz = { form: null, info: null, targets: null, phase: "load", job: null, checked: null, checking: false, msg: "", error: null, stop: null, off: null, launched: false };
        wz.off = XN.bus.on("route", function (ev) { // leaving the wizard: the secrets and the job watch go
            if (ev && ev.route && ev.route.viewId !== "app.setup") { reset(ctx); }
        });
        Promise.all([inst.info(), inst.targets()]).then(function (got) {
            if (ctx.local.wiz !== wz) { return; }
            wz.info = got[0];
            wz.targets = got[1];
            wz.form = inst.fit(inst.fresh(wz.info, wz.targets));
            wz.phase = "form";
            ctx.refresh();
        }, function (err) {
            if (ctx.local.wiz !== wz) { return; }
            wz.phase = "refused";
            wz.error = err;
            ctx.refresh();
        });
        return wz;
    }
    function reset(ctx) {
        const wz = ctx.local.wiz;
        if (!wz) { return; }
        if (wz.form) { inst.dropSecrets(wz.form); }
        if (wz.stop) { wz.stop(); }
        if (wz.off) { wz.off(); }
        ctx.local.wiz = null;
    }
    XN.install.resetWizard = reset;

    /* ---------- Pieces ---------- */
    function hint(text, kind) { return h("p.small.app-hint" + (kind ? "." + kind : ""), { role: "status", "aria-live": "polite" }, text || ""); }
    function sw(label, note, checked, disabled, onChange) {
        return h("label.app-switch", h("input", { type: "checkbox", checked: checked, disabled: disabled, onchange: function (ev) { onChange(ev.target.checked); } }), h("span", h("b", label), note ? h("small", note) : null));
    }
    /* a text field that keeps `form[key]`; `after` runs on each input */
    function textField(wz, key, label, o) {
        o = o || {};
        const input = h("input", { type: "text", value: String(wz.form[key] || ""), autocomplete: "off", spellcheck: "false", maxlength: o.max || null, placeholder: o.placeholder || null, style: { width: "100%" }, "aria-label": label,
            oninput: function (ev) { wz.form[key] = ev.target.value; if (o.after) { o.after(); } } });
        return XN.ui.field(label, input, { help: o.help || "", required: !!o.required });
    }

    /* ---------- Steps ---------- */
    function stepTarget(wz, again, redo) {
        const form = wz.form;
        const kind = form.target.kind;
        const pathInput = h("input", { type: "text", value: form.target.path, autocomplete: "off", spellcheck: "false", "aria-label": XN.t("inst.target.path"), style: { width: "100%" },
            oninput: function (ev) { form.target.path = ev.target.value; wz.checked = null; wz.msg = ""; redo(); } });
        let body = null;
        if (kind === "folder") {
            body = h("div.stack", XN.ui.field(XN.t("inst.target.path"), pathInput, { help: XN.t("inst.target.path_help") }),
                app.radios(XN.t("inst.target.folders"), (wz.targets.folders || []).map(function (f) {
                    return app.optTile({ icon: "folder", title: f.path, text: f.bases ? XN.i18n.tn("inst.target.there", f.bases) : XN.t(f.exists ? "inst.target.empty" : "inst.target.new"), on: form.target.path === f.path,
                        disabled: !f.writable, reason: XN.t("inst.target.readonly"), onClick: function () { form.target.path = f.path; wz.checked = null; wz.msg = ""; again(); } });
                })));
        } else {
            const keys = wz.targets.removable || [];
            body = keys.length ? h("div.stack-l", app.radios(XN.t("inst.target.keys"), keys.map(function (k) {
                const place = k.path + "/xnote";
                return app.optTile({ icon: "usb", title: k.label || k.device, text: XN.t("inst.target.free", { free: freeText(k.freeBytes) }) + " · " + k.fs + " · " + k.path, on: form.target.path === place, disabled: !k.writable,
                    reason: XN.t("inst.target.readonly"), onClick: function () { form.target.path = place; wz.checked = null; wz.msg = ""; again(); } });
            })), h("div.callout", XN.t("inst.target.usb_note")))
                : XN.ui.state({ kind: "empty", icon: "usb", title: XN.t("inst.target.no_keys"), text: XN.t("inst.target.no_keys_text"), action: { label: XN.t("inst.target.reload"), icon: "refresh", onClick: function () { reloadTargets(wz, again); } } });
        }
        return h("div.stack-l", XN.ui.seg([{ value: "folder", label: XN.t("inst.target.folder"), icon: "folder" }, { value: "removable", label: XN.t("inst.target.usb"), icon: "usb" }], kind, function (v) {
            form.target.kind = v;
            form.target.path = v === "removable" ? "" : (wz.targets.default || "");
            wz.checked = null;
            wz.msg = "";
            again();
        }, XN.t("inst.target.kind")), body);
    }
    function freeText(bytes) {
        const gb = Number(bytes) / 1e9;
        return gb >= 1 ? gb.toFixed(1) + " GB" : Math.round(Number(bytes) / 1e6) + " MB";
    }
    function reloadTargets(wz, again) { inst.targets().then(function (targets) { wz.targets = targets; again(); }, function () { again(); }); }

    function layoutPreview(wz) {
        const form = wz.form;
        const root = String(form.target.path || "").replace(/\/+$/, "") || "/";
        const lines = [root + "/"];
        if (form.os !== "windows") { lines.push("  xnote              (Linux)"); }
        if (form.os !== "linux") { lines.push("  xnote.exe          (Windows)"); }
        lines.push("  bases/<id>/        (" + XN.t("inst.os.layout_base") + ")");
        return h("pre", { "aria-label": XN.t("inst.os.layout") }, h("code", lines.join("\n")));
    }
    function stepOs(wz, again) {
        const form = wz.form;
        const tiles = ["linux", "windows", "both"].map(function (os) {
            const ok = inst.osAllowed(wz.info, os);
            return app.optTile({ icon: OS_ICON[os], title: XN.t("inst.os." + os), text: XN.t("inst.os." + os + "_text"), on: form.os === os, disabled: !ok, reason: XN.t("inst.os.missing"), onClick: function () { form.os = os; wz.checked = null; again(); } });
        });
        return h("div.stack-l", app.radios(XN.t("inst.step.os"), tiles), inst.defaultOs(wz.info) ? null : h("div.callout.warn", XN.icon("alert"), " ", XN.t("inst.os.none")),
            h("p.muted.small", XN.t("inst.os.note")), layoutPreview(wz));
    }
    function stepMode(wz, again) {
        const form = wz.form;
        return app.radios(XN.t("inst.step.mode"), MODES.map(function (m) {
            return app.optTile({ icon: app.modeIcon(m), title: XN.t("bases.mode." + m), text: XN.t("mode.desc." + m) + " " + XN.t("inst.mode." + m), on: form.mode === m, onClick: function () { form.mode = m; inst.fit(form); again(); } });
        }));
    }
    function stepLevel(wz, again) {
        const form = wz.form;
        const rule = inst.rules(form.mode);
        const flags = inst.flags(form);
        const tiles = PRESETS.map(function (p) {
            return app.optTile({ icon: PRESET_ICON[p], title: XN.t("bases.new.preset." + p), text: XN.t("bases.new.preset." + p + "_text"), on: form.preset === p, disabled: rule.presets.indexOf(p) < 0,
                reason: XN.t("inst.level.not_allowed", { mode: XN.t("bases.mode." + form.mode) }), onClick: function () { form.preset = p; inst.fit(form); again(); } });
        });
        return h("div.stack-l", app.radios(XN.t("inst.step.level"), tiles),
            form.preset === "custom" ? h("div.card", { style: { marginBottom: 0 } }, h("div.stack",
                sw(XN.t("bases.new.encrypted"), form.mode === "vault" ? XN.t("inst.level.forced_on") : "", flags.encrypted, rule.encryptedLocked || form.mode === "vault", function (v) { form.encrypted = v; inst.fit(form); again(); }),
                sw(XN.t("bases.new.sensitive"), "", flags.sensitive, rule.sensitiveLocked, function (v) { form.sensitive = v; again(); }))) : null,
            h("div.callout" + (flags.sensitive ? ".warn" : ""), h("b", XN.t("inst.level.effective")), " ", XN.t("inst.level.eff", { encrypted: XN.t(flags.encrypted ? "app.yes" : "app.no"), sensitive: XN.t(flags.sensitive ? "app.yes" : "app.no") })),
            form.mode !== "profiler" ? h("p.muted.small", XN.icon("info"), " ", XN.t("bases.new.rule." + form.mode)) : null,
            flags.sensitive ? h("p.muted.small", XN.icon("fingerprint"), " ", XN.t("inst.level.sens_note")) : null);
    }
    function stepName(wz, again, redo) {
        const form = wz.form;
        const flags = inst.flags(form);
        const out = [textField(wz, "name", XN.t(flags.encrypted ? "inst.name.real_enc" : "inst.name.real"), { required: true, max: 128, after: redo, help: XN.t(flags.encrypted ? "inst.name.real_note_enc" : "inst.name.real_note") }),
            textField(wz, "owner", XN.t("bases.new.owner"), { max: 128, after: redo })];
        if (flags.encrypted) {
            const theme = h("select", { "aria-label": XN.t("bases.new.theme"), onchange: function (ev) { form.theme = ev.target.value; } },
                [""].concat(bases.THEMES).map(function (t) { return h("option", { value: t, selected: t === form.theme }, XN.t("bases.new.theme." + (t || "random"))); }));
            out.push(XN.ui.panel({ title: XN.t("inst.name.alias_title"), icon: "tag" }, h("div.stack",
                h("p.muted.small", XN.t("inst.name.alias_note")), XN.ui.field(XN.t("bases.new.theme"), theme), textField(wz, "alias", XN.t("bases.new.alias"), { max: 48, after: redo, help: XN.t("inst.name.alias_help") }))));
            const ack = h("input", { type: "checkbox", checked: !!form.displayNameAck, onchange: function (ev) { form.displayNameAck = ev.target.checked; redo(); } });
            out.push(h("section.card.app-display", { style: { borderColor: "var(--warn)" } }, h("h2", XN.icon("eye"), " ", XN.t("inst.name.display_title")),
                h("div.callout.warn", h("b", XN.t("inst.name.display_warn_title")), h("p", XN.t("inst.name.display_warn"))),
                textField(wz, "displayName", XN.t("bases.new.display"), { max: 48, after: function () { if (!form.displayName) { form.displayNameAck = false; } redo(); } }),
                h("label.cluster.small", ack, h("span", XN.t("bases.new.display_ack")))));
        }
        return h("div.stack-l", out);
    }
    function passFields(wz, o) {
        /* two password fields; the text is read for the live hint only (never stored): the bytes are taken when the step is left */
        const form = wz.form;
        const a = h("input", { type: "password", autocomplete: "new-password", spellcheck: "false", autocapitalize: "off", "aria-label": o.label, style: { width: "100%" } });
        const b = h("input", { type: "password", autocomplete: "new-password", spellcheck: "false", autocapitalize: "off", "aria-label": o.confirm, style: { width: "100%" } });
        const meter = h("div");
        const msg = hint("");
        function live() {
            const text = a.value;
            const key = text.length ? inst.passText(text) : "pass_short";
            form.live[o.slot] = key || (a.value !== b.value ? "pass_mismatch" : null);
            form.live[o.slot + "Dirty"] = text.length > 0 || b.value.length > 0;
            XN.clear(meter);
            meter.appendChild(app.meter(app.strength(text)));
            const kept = form[o.key] && form[o.key].length && !text.length && !b.value.length;
            const shown = kept ? null : form.live[o.slot];
            msg.className = "small app-hint" + (shown ? " warn" : " ok");
            msg.textContent = kept ? XN.t("inst.pass.kept") : (shown ? XN.t("inst.err." + shown) : XN.t("inst.pass.ok"));
            o.after();
        }
        a.addEventListener("input", live);
        b.addEventListener("input", live);
        const node = h("div.stack-l", XN.ui.field(o.label, a), meter, XN.ui.field(o.confirm, b), msg);
        live();
        node.fields = { a: a, b: b };
        return node;
    }
    function stepPass(wz, again, redo) {
        const node = passFields(wz, { slot: "pass", key: "pass", label: XN.t("inst.pass.field"), confirm: XN.t("inst.pass.confirm"), after: redo });
        wz.fields = node.fields;
        return h("div.stack-l", h("div.callout.warn", h("b", XN.t("inst.pass.nolost")), h("p", XN.t("inst.pass.nolost_text"))), node, h("p.muted.small", XN.t("inst.pass.tips")));
    }
    function stepDuress(wz, again, redo) {
        const form = wz.form;
        const node = form.duressOn ? passFields(wz, { slot: "duress", key: "duress", label: XN.t("bases.new.duress"), confirm: XN.t("inst.pass.confirm"), after: redo }) : null;
        wz.fields = node ? node.fields : null;
        return h("div.stack-l", h("p.muted", XN.t("inst.duress.lead")),
            sw(XN.t("inst.duress.enable"), XN.t("inst.duress.enable_note"), form.duressOn, false, function (v) { form.duressOn = v; if (!v) { bases.zero(form.duress); form.duress = null; } again(); }),
            node,
            form.duressOn ? app.radios(XN.t("bases.new.duress_action"), ["decoy", "wipe"].map(function (a) {
                return app.optTile({ icon: a === "decoy" ? "shield" : "trash", title: XN.t("bases.new.duress." + a), text: XN.t("inst.duress." + a + "_text"), on: form.duressAction === a, onClick: function () { form.duressAction = a; again(); } });
            })) : null);
    }
    function stepFailures(wz, again, redo) {
        const form = wz.form;
        const input = h("input", { type: "number", min: "0", max: String(inst.MAX_FAILURES), value: String(form.maxFailures), "aria-label": XN.t("bases.new.max"), style: { width: "6em" },
            oninput: function (ev) { form.maxFailures = ev.target.value === "" ? "" : Number(ev.target.value); redo(); } });
        return h("div.stack-l", h("p.muted", XN.t("inst.failures.lead")), h("div.callout.warn", h("b", XN.t("inst.failures.warn_title")), h("p", XN.t("inst.failures.warn"))),
            h("div.cluster", XN.ui.field(XN.t("bases.new.max"), input), h("span.muted.small", XN.t("inst.failures.default"))), h("p.small", XN.t("inst.failures.later")));
    }

    /* the summary asks the server once more (nothing is written): warnings and the final refusals show here */
    function stepSummary(wz, again) {
        const form = wz.form;
        const flags = inst.flags(form);
        const dl = h("dl.kv");
        const target = wz.checked && wz.checked.target ? wz.checked.target : form.target.path;
        const rows = [[XN.t("inst.sum.target"), h("code", target)], [XN.t("inst.sum.os"), XN.t("inst.os." + form.os)], [XN.t("inst.sum.mode"), XN.t("bases.mode." + form.mode)],
            [XN.t("inst.sum.level"), h("span.cluster", XN.t("bases.new.preset." + form.preset), XN.t("inst.level.eff", { encrypted: XN.t(flags.encrypted ? "app.yes" : "app.no"), sensitive: XN.t(flags.sensitive ? "app.yes" : "app.no") }))],
            [XN.t("inst.sum.name"), form.name.trim() || "-"]];
        if (flags.encrypted) {
            rows.push([XN.t("inst.sum.listed"), form.displayName ? h("span.cluster", form.displayName, h("span.tag.warn", XN.icon("eye"), XN.t("bases.clear_name"))) : (form.alias || XN.t("inst.sum.listed_auto", { theme: XN.t("bases.new.theme." + (form.theme || "random")) }))]);
            rows.push([XN.t("inst.sum.pass"), XN.t("inst.sum.pass_set", { n: form.pass ? form.pass.length : 0 })]);
            rows.push([XN.t("inst.sum.duress"), form.duressOn ? XN.t("bases.new.duress." + form.duressAction) : XN.t("app.no")]);
            rows.push([XN.t("inst.sum.failures"), form.maxFailures === 0 ? XN.t("inst.failures.never") : String(form.maxFailures)]);
        }
        rows.forEach(function (r) { dl.appendChild(h("dt", r[0])); dl.appendChild(h("dd", r[1])); });
        const warn = wz.checked && wz.checked.warnings ? wz.checked.warnings : [];
        const kept = warn.some(function (w) { return w.code === "binaries_kept"; });
        return h("div.stack-l", h("p.muted", XN.t("inst.sum.lead")), dl,
            wz.checking ? hint(XN.t("inst.sum.checking")) : null,
            warn.length ? h("div.callout.warn", { role: "note" }, XN.icon("alert"), h("ul", warn.map(function (w) { return h("li", XN.t("inst.warn." + w.code, { n: w.detail || "" })); }))) : null,
            kept ? sw(XN.t("inst.sum.overwrite"), XN.t("inst.sum.overwrite_note"), !!form.overwriteBinaries, false, function (v) { form.overwriteBinaries = v; again(); }) : null,
            flags.sensitive ? h("div.callout.warn", h("b", XN.t("inst.sum.sens_title")), h("p", XN.t("inst.sum.sens"))) : null,
            form.displayName ? h("div.callout.warn", h("p", XN.t("inst.name.display_warn"))) : null);
    }

    const BODY = { target: stepTarget, os: stepOs, mode: stepMode, level: stepLevel, name: stepName, pass: stepPass, duress: stepDuress, failures: stepFailures, summary: stepSummary };

    /* ---------- Leaving a step: the passphrase fields become bytes ---------- */
    /* -> the key of a refusal (the step stays), else null. A step that has its secret already and empty fields keeps it. */
    function commitSecret(wz, id) {
        const form = wz.form;
        const slot = id === "pass" ? "pass" : id === "duress" && form.duressOn ? "duress" : null;
        if (!slot || !wz.fields) { return null; }
        const a = wz.fields.a;
        const b = wz.fields.b;
        if (!a.value.length && !b.value.length && form[slot] && form[slot].length) { return null; }
        const first = bases.secretFrom(a);
        const second = bases.secretFrom(b);
        let bad = null;
        if (!first.length) { bad = "pass_empty"; } else if (first.length > bases.MAX_PASS) { bad = "pass_long"; } else if (!bases.same(first, second)) { bad = "pass_mismatch"; }
        bases.zero(second);
        XN.guard.forget(second);
        if (bad) { bases.zero(first); XN.guard.forget(first); return bad; }
        if (form[slot]) { bases.zero(form[slot]); XN.guard.forget(form[slot]); }
        form[slot] = first;
        return null;
    }

    /* ---------- Progress and done ---------- */
    function stageList(wz) {
        const form = wz.form;
        const stages = inst.STAGES.filter(function (s) { return !((s === "linux" && form.os === "windows") || (s === "windows" && form.os === "linux") || (s === "key" && !inst.flags(form).encrypted)); });
        const at = stages.indexOf(wz.job && wz.job.stage);
        return h("ul.app-work", stages.map(function (s, i) {
            const state = wz.phase === "done" || (at >= 0 && i < at) ? "done" : i === at ? "now" : "todo";
            return h("li." + state, XN.icon(state === "done" ? "check" : state === "now" ? "refresh" : "clock"), XN.t("inst.work." + s));
        }));
    }
    function workView(wz) {
        const pct = wz.job ? Number(wz.job.progress) || 0 : 0;
        return XN.ui.panel({ title: XN.t("inst.work.title"), icon: "refresh", actions: [h("span.muted.xs", Math.round(pct) + " %")] },
            h("div.stack-l", app.progress(pct, XN.t("inst.work.title")), stageList(wz), h("p.muted.xs", XN.t("inst.work.key_note"))));
    }
    function doneView(ctx, wz) {
        const result = (wz.job && wz.job.result) || {};
        const base = result.base || {};
        const msg = h("p.bases-msg", { role: "status", "aria-live": "polite" });
        const open = h("button.btn.primary", { type: "button", onclick: function () {
            open.disabled = true;
            inst.launch(wz.job.id).then(function () { wz.launched = true; msg.textContent = XN.t("inst.done.launched"); msg.className = "bases-msg"; }, function (err) {
                open.disabled = false;
                msg.textContent = inst.message(err);
                msg.className = "bases-msg warn";
            });
        } }, XN.icon("right"), XN.t("inst.done.launch"));
        return XN.ui.panel({ tone: "ok" }, h("div.stack-l", { style: { textAlign: "center", alignItems: "center" } },
            h("div.app-wipe-icon.ok", XN.icon("check")),
            h("h2", { style: { margin: 0 } }, XN.t("inst.done.title")),
            h("p.muted", XN.t("inst.done.text", { name: base.displayName || base.alias || "", path: result.target || "" })),
            XN.ui.props([{ k: XN.t("inst.sum.target"), v: result.target || "-", mono: true, copy: !!result.target }, { k: XN.t("inst.done.base"), v: base.folder || "-", mono: true },
                { k: XN.t("inst.done.binaries"), v: (result.binaries || []).map(function (b) { return b.os + (b.skipped ? " (" + XN.t("inst.done.kept") + ")" : ""); }).join(", ") || "-" }]),
            h("p.muted.small", XN.t("inst.done.how")),
            h("div.cluster", { style: { justifyContent: "center" } }, open,
                h("button.btn.ghost", { type: "button", onclick: function () { reset(ctx); XN.router.go(XN.router.href("app.setup")); } }, XN.t("inst.done.another")),
                h("a.btn", { href: XN.router.href(inst.homeView()) }, XN.icon("database"), XN.t("inst.done.home"))),
            msg));
    }
    function failedView(ctx, wz) {
        const err = wz.job && wz.job.error ? wz.job.error : wz.error;
        const sealed = inst.flags(wz.form).encrypted;
        return XN.ui.panel({ tone: "danger", title: XN.t("inst.fail.title"), icon: "alert" }, h("div.stack-l",
            h("p", inst.message(err || {})), h("p.muted.small", XN.t(sealed ? "inst.fail.retype" : "inst.fail.nothing")),
            h("div.cluster", h("button.btn.primary", { type: "button", onclick: function () {
                wz.phase = "form";
                wz.job = null;
                wz.error = null;
                wz.checked = null;
                XN.router.go(XN.router.href("app.setup", sealed ? "pass" : "summary"));
            } }, XN.icon("left"), XN.t("inst.fail.back")))));
    }
    function start(ctx, wz) {
        const form = wz.form;
        wz.phase = "work";
        wz.job = { progress: 0, stage: "folder" };
        XN.router.go(XN.router.href("app.setup", "progress"));
        inst.run(form).then(function (res) {
            wz.job = { id: res.job, state: "running", progress: 0, stage: "folder" };
            wz.stop = inst.watch(res.job, function (job) {
                if (ctx.local.wiz !== wz) { return; }
                wz.job = job;
                if (job.state === "done") { wz.phase = "done"; } else if (job.state === "failed") { wz.phase = "failed"; }
                ctx.refresh();
            });
            ctx.refresh();
        }, function (err) {
            if (ctx.local.wiz !== wz) { return; }
            wz.phase = "failed";
            wz.error = err;
            ctx.refresh();
        });
    }

    /* a new step starts on its chosen tile, else its first field */
    function focusStep(panel) {
        const el = panel.querySelector("[role=radio][aria-checked=true]") || panel.querySelector("input") || panel.querySelector("[role=radio]") || panel.querySelector("button.primary");
        if (el && el.focus) { el.focus(); }
    }

    /* ---------- The view ---------- */
    function refused(wz) {
        const err = wz.error;
        const role = err && err.code === "install.role_refused";
        return XN.ui.page({ eyebrow: XN.t("inst.eyebrow"), title: XN.t("inst.title"), lead: XN.t("inst.lead") },
            XN.ui.state({ kind: "error", icon: role ? "lock" : "alert", title: XN.t(role ? "inst.refused.title" : "inst.failed.title"), text: role ? XN.t("inst.refused.text") : inst.message(err || {}),
                action: { label: XN.t("inst.refused.back"), icon: "database", href: XN.router.href("app.bases") } }));
    }

    XN.views.register("app.setup", {
        titleKey: "inst.nav", icon: "plus", nav: false, layout: "full",
        render: function (ctx) {
            if (ctx.local.wiz && ctx.local.wiz.phase === "done" && ctx.params[0] !== "progress") { reset(ctx); } // a finished install: the next visit starts a new one
            if (!ctx.local.wiz) { ctx.local.wiz = fresh(ctx); }
            const wz = ctx.local.wiz;
            const spec = { eyebrow: XN.t("inst.eyebrow"), title: XN.t("inst.title"), lead: XN.t("inst.lead"), secondary: [{ label: XN.t("ui.cancel"), icon: "close", href: XN.router.href(inst.homeView()) }] };
            if (wz.phase === "load") { return XN.ui.page(spec, XN.ui.state({ kind: "loading", title: XN.t("inst.loading") })); }
            if (wz.phase === "refused") { return refused(wz); }
            const route = ctx.params[0];
            if (route === "progress") {
                if (wz.phase === "form") { XN.router.replace(XN.router.href("app.setup", "summary")); return null; }
                return XN.ui.page(spec, wz.phase === "done" ? doneView(ctx, wz) : wz.phase === "failed" ? failedView(ctx, wz) : workView(wz));
            }
            const form = wz.form;
            const ids = inst.steps(form);
            const id = ids.indexOf(route) >= 0 ? route : ids[0];
            if (id !== "summary") { wz.checked = null; } // the summary asks the server again with the form as it is then
            const at = ids.indexOf(id);
            function go(stepId) { wz.msg = ""; ctx.local.enter = true; XN.router.go(XN.router.href("app.setup", stepId)); }
            const foot = h("div.app-wiz-foot");
            function problem() { return inst.problem(form, id, { info: wz.info }); }
            function drawFoot() {
                const bad = problem();
                XN.clear(foot);
                foot.appendChild(h("button.btn", { type: "button", disabled: at === 0, onclick: function () { commitBack(); } }, XN.icon("left"), XN.t("ui.back")));
                foot.appendChild(h("span.grow.small.app-hint.warn", wz.msg || (bad && id !== "pass" && id !== "duress" ? XN.t("inst.err." + bad) : "")));
                if (id === "summary") {
                    foot.appendChild(h("button.btn.primary", { type: "button", disabled: wz.checking || !wz.checked || !wz.checked.ok, onclick: function () { start(ctx, wz); } }, XN.icon("check"), XN.t("inst.start")));
                } else {
                    foot.appendChild(h("button.btn.primary", { type: "button", disabled: !!bad || wz.checking, onclick: function () { next(); } }, XN.t("inst.next"), XN.icon("right")));
                }
            }
            function again() { ctx.refresh(); }
            /* a back step never refuses: a half-typed passphrase is dropped, a complete one is kept */
            function commitSecretSafe() { commitSecret(wz, id); }
            function commitBack() { commitSecretSafe(); go(ids[at - 1]); }
            function next() {
                if (problem() || wz.checking) { return; }
                const bad = commitSecret(wz, id);
                if (bad) { wz.msg = XN.t("inst.err." + bad); drawFoot(); return; }
                wz.msg = "";
                if (id === "target") { // the server checks the target before the wizard goes on
                    wz.checking = true;
                    drawFoot();
                    inst.check(inst.fit(form), true).then(function (res) { wz.checking = false; go(ids[at + 1]); }, function (err) { wz.checking = false; wz.msg = inst.message(err); ctx.refresh(); });
                    return;
                }
                go(ids[at + 1]);
            }
            if (id === "summary" && !wz.checked && !wz.checking) { // the summary asks once more, with the whole form
                wz.checking = true;
                inst.check(form).then(function (res) { wz.checking = false; wz.checked = res; ctx.refresh(); }, function (err) { wz.checking = false; wz.checked = { ok: false, warnings: [] }; wz.msg = inst.message(err); ctx.refresh(); });
            }
            const stepper = XN.ui.stepper(ids.map(function (sid, i) { return { label: XN.t("inst.step." + sid), disabled: i > at, onClick: function () { commitSecretSafe(); go(sid); } }; }), at, { label: XN.t("inst.steps") });
            wz.fields = null;
            const body = BODY[id](wz, again, drawFoot);
            drawFoot();
            const panel = XN.ui.panel({ title: XN.t("inst.step." + id), actions: [h("span.muted.xs", XN.t("inst.stepof", { n: at + 1, total: ids.length }))], footer: foot },
                h("div.stack-l", h("p.muted", XN.t("inst.help." + id)), body));
            if (ctx.local.enter) { ctx.local.enter = false; setTimeout(function () { focusStep(panel); }, 0); }
            const page = XN.ui.page(spec, stepper, panel, h("p.muted.xs", XN.t("inst.keys")));
            /* Enter in a field or on the chosen tile goes on, Esc goes one step back */
            page.addEventListener("keydown", function (ev) {
                const el = ev.target;
                if (ev.ctrlKey || ev.metaKey || ev.altKey || !el || !el.getAttribute) { return; }
                const field = el.tagName === "INPUT" && el.getAttribute("type") !== "checkbox";
                const chosen = el.getAttribute("aria-checked") === "true" && el.getAttribute("role") === "radio";
                if (ev.key === "Enter" && (field || chosen)) { ev.preventDefault(); if (id !== "summary") { next(); } }
                else if (ev.key === "Escape" && at > 0) { ev.preventDefault(); commitBack(); }
            });
            return page;
        },
    });
})();
