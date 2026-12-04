/* xnote - create a base through POST /bases (view app.newbase): mode, preset Open / Restricted / Custom with the rules of the mode,
   alias theme or display name (clear-text warning + acknowledgement), passphrase + confirmation, optional duress passphrase and
   action, number of failures before self-destruct. The passphrase fields are read into Uint8Array at submit and emptied. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const bases = XN.bases;
    const MODES = ["notebook", "profiler", "vault"];
    const PRESETS = ["open", "restricted", "custom"];

    XN.views.register("app.newbase", {
        titleKey: "bases.new", icon: "plus", section: "app", order: 16, nav: false, layout: "full", wide: true,
        render: function () {
            const form = { mode: "profiler", preset: "restricted", encrypted: true, sensitive: true, name: "", owner: "", alias: "", theme: "", displayName: "", displayNameAck: false,
                duressOn: false, duressAction: "decoy", maxFailures: 5 };
            const root = h("div.bases-new");
            const fields = {}; // name -> ui.field handle, to show the error under its control
            let role = bases.role || "owner";
            let working = false;

            function rules() { return bases.rules(form.mode, role); }
            function fit() { // the rules of the mode decide what the form can be
                const allowed = rules().presets;
                if (allowed.indexOf(form.preset) < 0) { form.preset = allowed[0]; }
                if (form.preset === "restricted") { form.encrypted = true; form.sensitive = true; }
                if (form.preset === "open") { form.encrypted = false; form.sensitive = false; }
                if (form.mode === "vault" && form.preset === "custom") { form.encrypted = true; }
            }
            fit();

            function text(name, opts) {
                opts = opts || {};
                const input = h("input", { type: opts.type || "text", autocomplete: "off", spellcheck: "false", value: opts.type === "password" ? "" : String(form[name] || ""), maxlength: opts.max || null });
                if (opts.type !== "password") { input.addEventListener("input", function () { form[name] = input.value; }); }
                const f = XN.ui.field(opts.label, input, { help: opts.help || "", required: !!opts.required });
                fields[name] = f;
                f.control = input;
                return f;
            }
            function chips(list, value, label, pick, disabledFn) {
                return h("div.cluster", { role: "radiogroup" }, list.map(function (id) {
                    const off = disabledFn ? disabledFn(id) : false;
                    return h("button.chip" + (id === value ? ".on" : ""), { type: "button", role: "radio", "aria-checked": String(id === value), disabled: off, "data-value": id, onclick: function () { pick(id); } }, label(id));
                }));
            }
            function setError(name, key) {
                if (fields[name]) { fields[name].setError(key ? XN.t("bases.err." + key) : ""); }
            }

            function submit() {
                if (working) { return; }
                const pass = fields.passphrase ? bases.secretFrom(fields.passphrase.control) : null;
                const confirm = fields.confirm ? bases.secretFrom(fields.confirm.control) : null;
                const duress = form.duressOn && fields.duress ? bases.secretFrom(fields.duress.control) : null;
                const full = Object.assign({}, form, { passphrase: pass, confirm: confirm, duress: duress });
                const bad = bases.validate(full, role);
                Object.keys(fields).forEach(function (name) { setError(name, bad[name] || ""); });
                if (bad.preset) { XN.ui.toast(XN.t("bases.err.level"), "warn"); }
                if (Object.keys(bad).length) {
                    [pass, confirm, duress].forEach(bases.zero); // the user retypes: nothing secret stays around
                    [pass, confirm, duress].forEach(function (b) { if (b) { XN.guard.forget(b); } });
                    const first = Object.keys(bad).filter(function (k) { return fields[k]; })[0];
                    if (first && fields[first].control) { fields[first].control.focus(); }
                    return;
                }
                working = true;
                root.setAttribute("aria-busy", "true");
                const status = root.querySelector(".bases-msg");
                if (status) { status.textContent = XN.t("bases.new.working"); status.className = "bases-msg"; }
                const btn = root.querySelector("button.primary");
                if (btn) { btn.disabled = true; }
                bases.create(full, role).then(function (base) {
                    XN.ui.toast(XN.t("bases.new.created", { name: bases.label(base) }));
                    XN.guard.activate(base);
                }, function (err) {
                    working = false;
                    root.removeAttribute("aria-busy");
                    if (btn) { btn.disabled = false; }
                    if (status) { status.textContent = bases.message(err); status.className = "bases-msg warn"; }
                });
            }

            function draw() {
                fit();
                XN.clear(root);
                Object.keys(fields).forEach(function (k) { delete fields[k]; });
                const flags = bases.flags(form, role);
                const rule = rules();
                const note = role === "main" ? "bases.new.rule.main" : form.mode === "notebook" ? "bases.new.rule.notebook" : form.mode === "vault" ? "bases.new.rule.vault" : null;
                const parts = [];
                parts.push(XN.ui.panel({ title: XN.t("bases.new.mode"), icon: "database" },
                    chips(MODES, form.mode, function (m) { return XN.t("bases.mode." + m); }, function (m) { form.mode = m; draw(); })));
                parts.push(XN.ui.panel({ title: XN.t("bases.new.level"), icon: "shield" },
                    h("div.stack-l",
                        chips(PRESETS, form.preset, function (p) { return XN.t("bases.new.preset." + p); }, function (p) { form.preset = p; draw(); }, function (p) { return rule.presets.indexOf(p) < 0; }),
                        h("p.muted.small", XN.t("bases.new.preset." + form.preset + "_text")),
                        form.preset === "custom" ? h("div.stack-s",
                            h("label.cluster.small", h("input", { type: "checkbox", checked: flags.encrypted, disabled: rule.encryptedLocked || form.mode === "vault",
                                onchange: function (ev) { form.encrypted = ev.target.checked; draw(); } }), h("span", XN.t("bases.new.encrypted"))),
                            h("label.cluster.small", h("input", { type: "checkbox", checked: flags.sensitive, disabled: rule.sensitiveLocked,
                                onchange: function (ev) { form.sensitive = ev.target.checked; draw(); } }), h("span", XN.t("bases.new.sensitive")))) : null,
                        note ? h("p.muted.small", XN.icon("info"), " ", XN.t(note)) : null)));
                const identity = [text("name", { label: XN.t("bases.new.name"), help: XN.t("bases.new.name_help"), required: true, max: 128 }), text("owner", { label: XN.t("bases.new.owner"), max: 128 })];
                parts.push(XN.ui.panel({ title: XN.t("bases.new.name"), icon: "edit" }, h("div.stack-l", identity)));
                if (flags.encrypted) {
                    const theme = h("select", { "aria-label": XN.t("bases.new.theme"), onchange: function (ev) { form.theme = ev.target.value; } },
                        [""].concat(bases.THEMES).map(function (t) { return h("option", { value: t, selected: t === form.theme }, XN.t("bases.new.theme." + (t || "random"))); }));
                    const ack = h("label.cluster.small", h("input", { type: "checkbox", checked: !!form.displayNameAck, onchange: function (ev) { form.displayNameAck = ev.target.checked; } }), h("span", XN.t("bases.new.display_ack")));
                    fields.displayNameAck = { setError: function (msg) { ack.setAttribute("data-error", msg); ack.className = "cluster small" + (msg ? " bases-err" : ""); if (msg) { ack.title = msg; } }, control: ack.querySelector("input") };
                    parts.push(XN.ui.panel({ title: XN.t("bases.new.listing"), icon: "tag" },
                        h("div.stack-l",
                            h("p.muted.small", XN.t("bases.new.listing_text")),
                            XN.ui.field(XN.t("bases.new.theme"), theme),
                            text("alias", { label: XN.t("bases.new.alias"), max: 48 }),
                            text("displayName", { label: XN.t("bases.new.display"), max: 48 }),
                            h("div.callout.warn", { role: "note" }, XN.icon("alert"), " ", XN.t("bases.new.display_warn")),
                            ack)));
                    const duressBox = h("input", { type: "checkbox", checked: form.duressOn, onchange: function (ev) { form.duressOn = ev.target.checked; draw(); } });
                    const action = h("select", { "aria-label": XN.t("bases.new.duress_action"), onchange: function (ev) { form.duressAction = ev.target.value; } },
                        ["decoy", "wipe"].map(function (a) { return h("option", { value: a, selected: a === form.duressAction }, XN.t("bases.new.duress." + a)); }));
                    parts.push(XN.ui.panel({ title: XN.t("bases.new.pass"), icon: "key" },
                        h("div.stack-l",
                            text("passphrase", { label: XN.t("bases.new.pass"), type: "password", help: XN.t("bases.new.pass_help"), required: true }),
                            text("confirm", { label: XN.t("bases.new.confirm"), type: "password", required: true }),
                            h("label.cluster.small", duressBox, h("span", XN.t("bases.new.duress_on"))),
                            form.duressOn ? h("div.stack-l", h("p.muted.small", XN.t("bases.new.duress_text")),
                                text("duress", { label: XN.t("bases.new.duress"), type: "password" }), XN.ui.field(XN.t("bases.new.duress_action"), action)) : null,
                            text("maxFailures", { label: XN.t("bases.new.max"), help: XN.t("bases.new.max_help"), max: 2 }))));
                }
                parts.push(h("p.bases-msg", { role: "status", "aria-live": "polite" }));
                parts.push(h("div.cluster",
                    h("button.btn.primary", { type: "button", onclick: submit }, XN.icon("plus"), XN.t("bases.new.submit")),
                    h("a.btn", { href: XN.router.href("app.bases") }, XN.icon("left"), XN.t("bases.new.cancel"))));
                parts.forEach(function (p) { root.appendChild(p); });
            }
            draw();
            bases.loadRole().then(function (r) { if (r !== role) { role = r; draw(); } });
            root.form = form;
            root.submit = submit;
            return XN.ui.page({ eyebrow: XN.t("bases.eyebrow"), title: XN.t("bases.new.title"), lead: XN.t("bases.new.lead"), wide: true }, root);
        },
    });
})();
