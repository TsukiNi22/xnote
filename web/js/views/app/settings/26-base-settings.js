/* xnote - the settings of a base on a real server (ARCHITECTURE section 6, "Settings lock"): the alias, the display name (clear-text
   warning + acknowledgement) and the number of failed attempts before self-destruct, through GET / PUT /bases/{b}/settings.
   The level, the mode and the name are shown and never change. The fields are read-only, with the reason, while the base is locked
   (the usual passphrase prompt unlocks it), when the app is the main one, or when the base is Open or open read-only.
   View app.settings on a real server (06-settings.js hands over here); route #/app/settings/<baseId>. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const bases = XN.bases;
    const inst = XN.install;
    const REASONS = ["main_role", "base_locked", "not_sealed", "read_only"];

    /* the base the page is about: the one of the route, else the one open in this window, else the first the app can use */
    function pick(list, ctx) {
        const wanted = ctx.params[0] || (XN.guard.current() && XN.guard.current().id);
        const hit = list.filter(function (b) { return b.id === wanted; })[0];
        return hit || list.filter(function (b) { return b.open; })[0] || list.filter(function (b) { return !b.refused && bases.marks(b).encrypted; })[0] || list[0] || null;
    }

    function readOnlyNote(reason, base, unlock) {
        if (!reason) { return null; }
        const key = REASONS.indexOf(reason) >= 0 ? reason : "other";
        return h("div.callout.warn", { role: "note" }, XN.icon(reason === "base_locked" ? "lock" : "alert"), " ", h("b", XN.t("inst.set.locked_title")), h("p", XN.t("inst.set.reason." + key)),
            reason === "base_locked" && unlock ? h("button.btn.primary.sm", { type: "button", onclick: unlock }, XN.icon("unlock"), XN.t("bases.unlock")) : null);
    }

    /* the form: `values` is what the server says, `editable` decides if the fields are live */
    function form(ctx, base, values, onSaved) {
        const editable = !!values.editable;
        const draft = { alias: values.alias || "", displayName: values.displayName || "", displayNameAck: !!values.displayName, maxFailures: values.maxFailures };
        const fields = {};
        const msg = h("p.bases-msg", { role: "status", "aria-live": "polite" });
        const save = h("button.btn.primary", { type: "button", disabled: true }, XN.icon("check"), XN.t("ui.save"));
        function field(key, label, input, help) {
            const f = XN.ui.field(label, input, { help: help || "" });
            fields[key] = f;
            return f;
        }
        function patch() {
            const out = {};
            if (draft.alias !== (values.alias || "")) { out.alias = draft.alias; }
            if (draft.displayName !== (values.displayName || "")) { out.displayName = draft.displayName ? draft.displayName : null; if (draft.displayName) { out.displayNameAck = true; } }
            if (draft.maxFailures !== values.maxFailures) { out.maxFailures = draft.maxFailures; }
            return out;
        }
        function draw() {
            const bad = inst.settings.validate({ alias: draft.alias, displayName: draft.displayName, displayNameAck: draft.displayNameAck, maxFailures: draft.maxFailures });
            if (editable && !draft.alias) { bad.alias = "alias"; } // a sealed base always has an alias
            Object.keys(fields).forEach(function (k) { fields[k].setError(bad[k] ? XN.t("inst.err." + bad[k]) : ""); });
            save.disabled = !editable || !!Object.keys(bad).length || !Object.keys(patch()).length;
        }
        const alias = h("input", { type: "text", value: draft.alias, maxlength: "48", autocomplete: "off", spellcheck: "false", disabled: !editable, oninput: function (ev) { draft.alias = ev.target.value; draw(); } });
        const display = h("input", { type: "text", value: draft.displayName, maxlength: "48", autocomplete: "off", spellcheck: "false", disabled: !editable, placeholder: XN.t("inst.set.display_ph"),
            oninput: function (ev) { draft.displayName = ev.target.value; if (!draft.displayName) { draft.displayNameAck = false; ack.checked = false; } draw(); } });
        const ack = h("input", { type: "checkbox", checked: draft.displayNameAck, disabled: !editable, onchange: function (ev) { draft.displayNameAck = ev.target.checked; draw(); } });
        fields.displayNameAck = { setError: function (text) { ackLabel.className = "cluster small" + (text ? " bases-err" : ""); ackLabel.title = text || ""; } };
        const ackLabel = h("label.cluster.small", ack, h("span", XN.t("bases.new.display_ack")));
        const max = h("input", { type: "number", min: "0", max: String(inst.MAX_FAILURES), value: draft.maxFailures === undefined || draft.maxFailures === null ? "" : String(draft.maxFailures), disabled: !editable, "aria-label": XN.t("bases.new.max"), style: { width: "6em" },
            oninput: function (ev) { draft.maxFailures = ev.target.value === "" ? NaN : Number(ev.target.value); draw(); } });
        save.addEventListener("click", function () {
            const body = patch();
            if (save.disabled || !Object.keys(body).length) { return; }
            save.disabled = true;
            msg.textContent = XN.t("inst.set.saving");
            msg.className = "bases-msg";
            inst.settings.put(base, body).then(function (fresh) {
                XN.ui.toast(XN.t("inst.set.saved"));
                XN.bus.emit("install:settings", { base: base, settings: fresh });
                onSaved(fresh);
            }, function (err) {
                msg.textContent = inst.message(err, base);
                msg.className = "bases-msg warn";
                draw();
            });
        });
        const ro = editable ? null : h("p.muted.small", XN.icon("lock"), " ", XN.t("inst.set.fields_ro"));
        const listing = XN.ui.panel({ title: XN.t("inst.set.listing"), icon: "eye" },
            h("p.muted.small", XN.t("inst.set.listing_note")), ro,
            h("div.callout.warn", { role: "note" }, XN.icon("alert"), " ", h("b", XN.t("inst.name.display_warn_title")), h("p", XN.t("inst.name.display_warn"))),
            h("div.stack-l", field("alias", XN.t("bases.new.alias"), alias, XN.t("inst.set.alias_help")), field("displayName", XN.t("bases.new.display"), display), ackLabel));
        const failures = XN.ui.panel({ title: XN.t("inst.set.failures"), icon: "shield", footer: [msg, h("span.grow"), save] },
            h("div.stack-l", h("p.muted.small", XN.t("inst.failures.lead")), h("div.callout.warn", h("b", XN.t("inst.failures.warn_title")), h("p", XN.t("inst.failures.warn"))),
                h("div.cluster", field("maxFailures", XN.t("bases.new.max"), max, XN.t("bases.new.max_help")))));
        draw();
        const root = h("div.stack-l", listing, failures);
        root.draft = draft;
        root.save = function () { save.click(); };
        root.fields = { alias: alias, displayName: display, ack: ack, max: max };
        return root;
    }

    /* what never changes, as the list says it (the name only while the base is unlocked) */
    function fixedPanel(base) {
        const marks = bases.marks(base);
        return XN.ui.panel({ title: XN.t("inst.set.fixed"), icon: "info" }, h("p.muted.small", XN.t("inst.set.fixed_note")),
            XN.ui.props([{ k: XN.t("inst.sum.name"), v: base.name || XN.t("inst.set.name_locked") }, { k: XN.t("inst.sum.mode"), v: XN.t("bases.mode." + base.mode) },
                { k: XN.t("inst.sum.level"), v: h("span.cluster", XN.t("bases.level." + (Number(base.level) || 0)), marks.sensitive ? XN.ui.tag(XN.t("bases.sensitive"), "warn") : null) },
                { k: XN.t("inst.set.id"), v: base.id, mono: true, copy: true }]));
    }

    inst.settingsView = function (ctx) {
        const local = ctx.local;
        const holder = h("div.stack-l", { "aria-busy": "true" }, XN.ui.state({ kind: "loading", title: XN.t("inst.loading") }));
        function failed(err) {
            if (err && !err.code) { console.error(err); } // a bug of the page, not an answer of the server
            XN.clear(holder);
            holder.removeAttribute("aria-busy");
            holder.appendChild(XN.ui.state({ kind: "error", title: XN.t("inst.failed.title"), text: inst.message(err || {}), onRetry: function () { load(); } }));
        }
        function show(list, base, values) {
            XN.clear(holder);
            holder.removeAttribute("aria-busy");
            if (list.length > 1) {
                holder.appendChild(XN.ui.field(XN.t("inst.set.base"), h("select", { "aria-label": XN.t("inst.set.base"), onchange: function (ev) { XN.router.go(XN.router.href("app.settings", ev.target.value)); } },
                    list.map(function (b) { return h("option", { value: b.id, selected: b.id === base.id }, bases.label(b) + (b.locked ? " (" + XN.t("bases.locked") + ")" : "")); }))));
            }
            const unlock = function () {
                bases.unlockDialog(base, { onDone: function (unlocked) { XN.guard.activate(unlocked); XN.router.go(XN.router.href("app.settings", unlocked.id)); }, onGone: function () { XN.router.go(XN.router.href("app.settings")); } });
            };
            const note = values ? readOnlyNote(values.lockReason, base, unlock) : h("p.muted.small", XN.t("inst.set.unlisted"));
            if (note) { holder.appendChild(note); }
            if (values) { holder.appendChild(form(ctx, base, values, function () { load(); })); }
            holder.appendChild(fixedPanel(base));
            if (!base.locked && base.open !== false && XN.ui.trashPanel) { // the revisions of a base: the trash and the purge (docs/dev/api/M4-4D.md)
                holder.appendChild(XN.ui.trashPanel({ base: base.id }));
                holder.appendChild(XN.ui.purgePanel({ base: base.id, readOnly: !!base.readOnly || (!!values && values.lockReason === "read_only") }));
            }
        }
        function load() {
            bases.list().then(function (list) {
                const base = pick(list, ctx);
                if (!base) { XN.clear(holder); holder.removeAttribute("aria-busy"); holder.appendChild(XN.ui.state({ kind: "empty", icon: "database", title: XN.t("bases.none"), text: XN.t("bases.none_text") })); return; }
                local.base = base;
                return inst.settings.get(base).then(function (values) { show(list, base, values); }, function (err) {
                    if (err && err.status === 404) { show(list, base, null); return; } // opened from its folder: not in the list of the install, no listing settings
                    throw err;
                });
            }).then(null, failed);
        }
        load();
        return XN.ui.page({ eyebrow: XN.t("inst.set.eyebrow"), title: XN.t("app.set.title"), lead: XN.t("inst.set.lead") }, holder,
            XN.app.sections.appearance(ctx));
    };
    inst.settingsForm = form;
})();
