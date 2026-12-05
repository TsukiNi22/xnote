/* xnote - the real picker of the bases (view app.bases) and the unlock dialog.
   The list comes from GET /bases (alias or display name, mode, level marks, locked); a base the main application refuses comes
   with its warning; an Open base opens at once; a sealed one asks its passphrase: read into a Uint8Array, sent, zeroed. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const bases = XN.bases;
    const MODE_ICON = { notebook: "book", profiler: "graph", vault: "key" };

    /* ---------- Unlock dialog ---------- */
    /* opts.onDone(base) after an unlock, opts.onGone(base) when the base was destroyed; returns the modal api */
    bases.unlockDialog = function (base, opts) {
        opts = opts || {};
        const input = h("input", { type: "password", autocomplete: "off", spellcheck: "false", autocapitalize: "off", "aria-label": XN.t("bases.unlock.field") });
        const ro = h("input", { type: "checkbox" });
        const msg = h("p.bases-msg", { role: "status", "aria-live": "polite" });
        let modal = null;
        let working = false;
        let submitBtn = null;

        function say(text, kind) { msg.textContent = text; msg.className = "bases-msg" + (kind ? " " + kind : ""); }
        function busy(on) {
            working = on;
            input.disabled = on;
            ro.disabled = on;
            if (submitBtn) { submitBtn.disabled = on; }
            if (on) { say(XN.t("bases.unlock.working")); }
        }
        function submit() {
            if (working) { return; }
            const bytes = bases.secretFrom(input); // the field is empty from here on
            if (!bytes.length) { bases.zero(bytes); input.focus(); return; }
            busy(true);
            bases.unlock(base, bytes, { readOnly: ro.checked }).then(function (unlocked) {
                modal.close();
                if (opts.onDone) { opts.onDone(unlocked); }
            }, function (err) {
                busy(false);
                const destroyed = err && err.code === "install.base_destroyed";
                say(bases.message(err, base), destroyed || (err.info && err.info.remaining <= 1) ? "danger" : "warn");
                if (destroyed) {
                    input.disabled = true;
                    if (submitBtn) { submitBtn.disabled = true; }
                    if (opts.onGone) { opts.onGone(base); }
                } else { input.focus(); }
            });
        }
        input.addEventListener("keydown", function (ev) { if (ev.key === "Enter") { ev.preventDefault(); submit(); } });
        submitBtn = h("button.btn.primary", { type: "button", onclick: submit }, XN.icon("unlock"), XN.t("bases.unlock.submit"));
        modal = XN.ui.modal({
            title: XN.t("bases.unlock.title", { name: bases.label(base) }), width: 460,
            onClose: function () { input.value = ""; },
            body: h("div.stack-l",
                h("div.cluster", XN.icon("lock"), h("span", XN.t("bases.unlock.lead"))),
                XN.ui.field(XN.t("bases.unlock.field"), input),
                h("label.cluster.small", ro, h("span", XN.t("bases.unlock.readonly"))),
                msg),
            actions: [{ label: XN.t("bases.unlock.cancel") }],
        });
        modal.el.querySelector(".modal-foot").appendChild(submitBtn);
        input.focus();
        modal.input = input;
        modal.submit = submit;
        modal.readOnly = ro;
        modal.message = function () { return msg.textContent; };
        return modal;
    };

    /* ---------- One base of the list ---------- */
    function marksOf(base) {
        const m = bases.marks(base);
        return [
            m.encrypted ? h("span.tag", { title: XN.t("bases.encrypted") }, XN.icon("lock"), XN.t("bases.encrypted")) : null,
            m.sensitive ? h("span.tag.warn", { title: XN.t("bases.sensitive") }, XN.icon("shield"), XN.t("bases.sensitive")) : null,
            m.encrypted && base.displayName ? h("span.tag.warn", { title: XN.t("bases.clear_name") }, XN.icon("eye"), XN.t("bases.clear_name")) : null,
        ];
    }
    function row(base, handlers) {
        const sealed = !!base.encrypted || (Number(base.level) & 1) === 1;
        const locked = !!base.locked;
        const refused = !!base.refused;
        let action = null;
        if (refused) { action = null; }
        else if (locked) { action = XN.ui.action({ label: XN.t("bases.unlock"), icon: "unlock", primary: true, onClick: function () { handlers.unlock(base); } }); }
        else if (base.open) { action = XN.ui.action({ label: XN.t("bases.open"), icon: "right", primary: true, onClick: function () { handlers.enter(base); } }); }
        else if (!sealed) {
            action = h("div.cluster.xs",
                XN.ui.action({ label: XN.t("bases.open_ro"), icon: "eye", onClick: function () { handlers.open(base, true); } }),
                XN.ui.action({ label: XN.t("bases.open"), icon: "right", primary: true, onClick: function () { handlers.open(base, false); } }));
        } else { action = XN.ui.action({ label: XN.t("bases.open"), icon: "right", primary: true, onClick: function () { handlers.enter(base); } }); }
        return h("li.bases-row" + (refused ? ".refused" : "") + (base.open ? ".current" : ""), { "data-base": base.id },
            h("div.bases-icon", XN.icon(sealed ? (locked ? "lock" : "unlock") : (MODE_ICON[base.mode] || "database"))),
            h("div.bases-main",
                h("div.cluster",
                    h("b.bases-name", bases.label(base)),
                    h("span.tag", XN.t("bases.mode." + base.mode)),
                    locked ? h("span.tag", XN.t("bases.locked")) : (sealed ? h("span.tag.ok", XN.t("bases.unlocked")) : null),
                    base.open ? h("span.tag.ok", XN.t("bases.in_use")) : null,
                    base.readOnly ? h("span.tag", XN.icon("eye"), XN.t("bases.readonly")) : null),
                h("div.cluster.xs", marksOf(base).filter(Boolean), h("span.muted.xs", XN.t("bases.level." + (Number(base.level) || 0)))),
                refused ? h("div.callout.warn.bases-refused", { role: "note" }, XN.icon("alert"), " ", h("b", XN.t("bases.refused.title")), h("p.small", XN.t("bases.refused.text"))) : null),
            action ? h("div.bases-act", action) : null);
    }

    bases.row = row; /* the row of a base, shared with the discovery of the main app (25-install-home.js) */

    XN.views.register("app.bases", {
        titleKey: "bases.nav", icon: "database", section: "app", order: 15, nav: true, layout: "full", wide: true,
        render: function () {
            const holder = h("div.bases-holder", { "aria-busy": "true" }, h("p.muted", XN.t("bases.loading")));
            const handlers = {
                enter: function (base) { XN.guard.activate(base); }, /* already open in the server: this window works on it */
                open: function (base, readOnly) { /* an Open base, not open yet: the server opens it, then this window works on it */
                    bases.open(base, { readOnly: readOnly }).then(function (opened) { XN.guard.activate(opened); }, function (err) { XN.ui.toast(bases.message(err, base), "warn"); load(); });
                },
                unlock: function (base) {
                    bases.unlockDialog(base, {
                        onDone: function (unlocked) { XN.ui.toast(XN.t("bases.unlock.title", { name: bases.label(unlocked) })); XN.guard.activate(unlocked); },
                        onGone: function () { load(); },
                    });
                },
            };
            function show(list) {
                XN.clear(holder);
                holder.removeAttribute("aria-busy");
                if (!list.length) {
                    holder.appendChild(XN.ui.state({ kind: "empty", icon: "database", title: XN.t("bases.none"), text: XN.t("bases.none_text"), action: { label: XN.t("bases.new"), icon: "plus", href: XN.router.href("app.newbase") } }));
                    return;
                }
                holder.appendChild(h("ul.bases-list", { "aria-label": XN.t("bases.list") }, list.map(function (b) { return row(b, handlers); })));
            }
            /* the locked base of the command line: selected in the list, its passphrase asked, once */
            function focusLaunch(list) {
                const id = bases.launchBase;
                const base = id ? list.filter(function (b) { return b.id === id; })[0] : null;
                if (!base) { return; }
                bases.launchBase = null;
                const row = holder.querySelector("[data-base=\"" + id + "\"]");
                if (row) { row.classList.add("selected"); row.setAttribute("aria-current", "true"); if (row.scrollIntoView) { row.scrollIntoView({ block: "center" }); } }
                if (base.locked && !base.refused) { handlers.unlock(base); }
            }
            function load() {
                bases.list().then(function (list) { show(list); return bases.loadRole().then(function () { focusLaunch(list); }); }, function (err) {
                    XN.clear(holder);
                    holder.removeAttribute("aria-busy");
                    holder.appendChild(h("div.callout.warn", XN.icon("alert"), " ", XN.t("bases.failed"), " ",
                        h("button.btn.sm", { type: "button", onclick: function () { load(); } }, XN.icon("refresh"), XN.t("bases.retry"))));
                });
            }
            load();
            return XN.ui.page({ eyebrow: XN.t("bases.eyebrow"), title: XN.t("bases.title"), lead: XN.t("bases.lead"), wide: true,
                primary: { label: XN.t("bases.new"), icon: "plus", href: XN.router.href("app.newbase") } },
                XN.ui.panel({ title: XN.t("bases.list"), icon: "database", flush: true }, holder));
        },
    });
})();
