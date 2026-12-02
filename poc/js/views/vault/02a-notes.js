/* xnote POC - Vault entry blocks: the notes (plain by default, "hidden note" on request, edited in place), the history and the
   attachments. A hidden note is revealed by holding the button (mouse, touch, Space or Enter), or kept on screen by a short press.
   Adding or downloading an attachment is simulated. Namespace: XN.vault */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const vault = XN.vault;
    const L = vault.logic;

    const HOLD_MS = 350; // a press shorter than this keeps the note on screen, a longer one hides it on release

    /* ---------- Author of a change: the shared field of the core when it exists ---------- */
    vault.authorControl = function () {
        const who = vault.defaultAuthor();
        let picked = who;
        if (XN.ui.authorField) {
            const field = XN.ui.authorField({ value: who, onChange: function (v) { picked = v || who; } });
            const node = field.el || field;
            const input = field.input || node.querySelector("input, select");
            return { node: node, value: function () { return typeof field.value === "function" ? field.value() : (input ? input.value : picked); } };
        }
        const input = h("input", { type: "text", value: who, autocomplete: "off", spellcheck: "false", maxlength: 24 });
        return { node: h("label.field", h("span", XN.t("vault.note.author")), input), value: function () { return input.value; } };
    };

    /* ---------- A hidden note on screen ---------- */
    const shownNotes = [];
    vault.hiders.push(function () { shownNotes.slice().forEach(function (hide) { hide(); }); });

    function hiddenNote(e) {
        let shown = false;
        let down = null; // {at, wasShown} while the pointer or the key is down
        const box = h("div.vault-note-box", { "aria-live": "polite" });
        const label = h("span");
        const button = h("button.btn.sm.reveal-hold.vault-note-reveal", { type: "button", "aria-pressed": "false", title: XN.t("vault.note.reveal_help") }, XN.icon("eye"), label);
        function draw(text) {
            XN.clear(box);
            box.appendChild(text === null ? h("div.secret-mask", "••••••••••••••••••••••", h("br"), "•••••••••••••••") : h("div.vault-note.revealed", text));
            label.textContent = XN.t(text === null ? "vault.note.reveal" : "vault.note.mask");
            button.setAttribute("aria-pressed", text === null ? "false" : "true");
            button.classList.toggle("on", text !== null);
        }
        function show() {
            if (shown) { return; }
            shown = true;
            shownNotes.push(hide);
            vault.stats.alive += 1;
            draw(vault.noteText(e));
        }
        function hide() {
            down = null;
            if (!shown) { return; }
            shown = false;
            shownNotes.splice(shownNotes.indexOf(hide), 1);
            vault.stats.alive -= 1;
            draw(null);
        }
        function press() {
            down = { at: Date.now(), wasShown: shown };
            show();
        }
        function release() {
            if (!down) { return; }
            const over = down.wasShown || Date.now() - down.at >= HOLD_MS;
            down = null;
            if (over) { hide(); }
        }
        const isKey = function (ev) { return ev.key === " " || ev.key === "Enter" || ev.code === "Space"; };
        button.addEventListener("pointerdown", function (ev) {
            ev.preventDefault();
            if (button.focus) { button.focus(); }
            try { button.setPointerCapture(ev.pointerId); } catch (err) { /* no capture: the release still ends the hold */ }
            press();
        });
        button.addEventListener("pointerup", release);
        button.addEventListener("pointercancel", hide);
        button.addEventListener("keydown", function (ev) { if (isKey(ev)) { ev.preventDefault(); if (!ev.repeat) { press(); } } });
        button.addEventListener("keyup", function (ev) { if (isKey(ev)) { ev.preventDefault(); release(); } });
        button.addEventListener("blur", function () { if (down) { hide(); } });
        /* a click with no pointer or key behind it (assistive tools, scripts) toggles */
        button.addEventListener("click", function (ev) { ev.preventDefault(); if (!ev.detail) { if (shown) { hide(); } else { show(); } } });
        button.addEventListener("contextmenu", function (ev) { ev.preventDefault(); });
        draw(null);
        return h("div.stack.vault-note-hidden", h("div.cluster", button, h("span.xs.muted", XN.t("vault.note.reveal_help"))), box);
    }

    /* ---------- Notes panel: view, hide / show, edit in place ---------- */
    vault.notePanel = function (e, ctx) {
        const t = XN.t;
        const body = h("div.stack.vault-notes");
        const head = h("div.panel-actions");
        function hideShown() { shownNotes.slice().forEach(function (hide) { hide(); }); }
        function done() {
            ctx.local.noteEdit = null;
            ctx.refresh(); // the "last change" and the history move with the note
            const again = document.getElementById("vaultNoteEdit");
            if (again && again.focus) { again.focus(); }
        }
        function view() {
            XN.clear(body);
            XN.clear(head);
            if (vault.hasNote(e)) {
                body.appendChild(e.noteHidden ? hiddenNote(e) : h("div.vault-note", vault.noteText(e)));
                head.appendChild(XN.ui.action({ label: t("vault.note.hidden"), icon: "eyeoff", sm: true, ghost: true, pressed: !!e.noteHidden, title: t("vault.note.hidden_help"), onClick: function () {
                    hideShown();
                    vault.saveNote(e, { hidden: !e.noteHidden });
                    done();
                } }));
                head.appendChild(XN.ui.copyButton(null, t("vault.note.body"), function () { vault.copyBytes(L.toBytes(vault.noteText(e)), t("vault.note.body"), e.id); }));
            } else {
                body.appendChild(h("p.small.muted", t("vault.note.none")));
            }
            const edit = XN.ui.action({ label: t(vault.hasNote(e) ? "ui.edit" : "vault.note.add"), icon: vault.hasNote(e) ? "edit" : "plus", sm: true, onClick: function () { ctx.local.noteEdit = e.id; form(); } });
            edit.id = "vaultNoteEdit";
            head.appendChild(edit);
        }
        function form() {
            hideShown();
            XN.clear(body);
            XN.clear(head);
            const area = h("textarea.vault-note-input", { rows: 6, "aria-label": t("vault.note.body"), spellcheck: "false" });
            area.value = vault.noteText(e);
            const hidden = h("input", { type: "checkbox", checked: !!e.noteHidden });
            const author = vault.authorControl();
            function save() {
                const changed = vault.saveNote(e, { text: area.value, hidden: hidden.checked, author: author.value() });
                area.value = "";
                XN.ui.toast(t(changed ? "vault.note.saved" : "vault.note.unchanged"));
                done();
            }
            function cancel() {
                area.value = "";
                ctx.local.noteEdit = null;
                view();
                const edit = head.querySelector("#vaultNoteEdit");
                if (edit && edit.focus) { edit.focus(); }
            }
            const box = h("div.stack", area, h("label.vault-check", hidden, h("span", t("vault.note.hidden"), h("span.muted.xs", " " + t("vault.note.hidden_help")))), author.node,
                h("div.cluster", XN.ui.action({ label: t("vault.note.save"), icon: "check", primary: true, sm: true, onClick: save }), XN.ui.action({ label: t("ui.cancel"), sm: true, ghost: true, onClick: cancel }),
                    h("span.xs.muted", t("vault.note.keys"))));
            box.addEventListener("keydown", function (ev) {
                if (ev.key === "Escape") { ev.preventDefault(); ev.stopPropagation(); cancel(); }
                if (ev.key === "Enter" && (ev.ctrlKey || ev.metaKey)) { ev.preventDefault(); save(); }
            });
            body.appendChild(box);
            if (area.focus) { area.focus(); }
        }
        if (ctx.local.noteEdit === e.id) { form(); } else { ctx.local.noteEdit = null; view(); }
        const panel = XN.ui.panel({ title: t("vault.entry.notes"), icon: "text", class: "vault-note-panel" }, body);
        panel.querySelector(".panel-head").appendChild(head);
        return panel;
    };

    /* ---------- History: who changed what, newest first ---------- */
    vault.historyPanel = function (e) {
        const rows = (e.history || []).map(function (row, i) { return Object.assign({ i: i }, row); }).reverse();
        return XN.ui.panel({ title: XN.t("vault.hist.title"), icon: "clock", count: rows.length, flush: true }, XN.ui.table({ rows: rows, rowId: function (r) { return r.i; }, caption: XN.t("vault.hist.title"), cols: [
            { key: "date", label: XN.t("vault.hist.date"), render: function (r) { return vault.fmtDate(r.date); } },
            { key: "what", label: XN.t("vault.hist.change"), render: function (r) { return XN.t("vault.hist." + r.what); } },
            { key: "author", label: XN.t("vault.note.author"), mono: true },
        ] }));
    };

    /* ---------- Attachments (the files are fake: adding and downloading are simulated) ---------- */
    vault.attachmentsPanel = function (e, ctx) {
        const t = XN.t;
        const files = e.attachments || [];
        function add() {
            const rnd = XN.util.rng("attach" + e.id + files.length);
            e.attachments = files.concat([{ name: "scan-demo-" + (files.length + 1) + ".pdf", size: 20000 + Math.floor(rnd() * 900000) }]);
            vault.touchEntry(e, "attachment");
            XN.ui.toast(t("ui.simulated"));
            ctx.refresh();
        }
        return XN.ui.panel({ title: t("vault.att.title"), icon: "archive", count: files.length, actions: [{ label: t("vault.att.add"), icon: "plus", sm: true, ghost: true, onClick: add }] },
            files.length ? XN.ui.list(files.map(function (f, i) {
                return { id: e.id + "-file-" + i, title: f.name, sub: XN.util.fmtSize(f.size), icon: /\.(png|jpg)$/.test(f.name) ? "image" : (/\.pdf$/.test(f.name) ? "pdf" : "text"),
                    actions: [{ icon: "download", title: t("vault.att.download", { name: f.name }), onClick: function () { XN.ui.toast(t("ui.simulated")); } }] };
            }), { dense: true, actionsVisible: "always" }) : h("p.small.muted", t("vault.att.none")));
    };
})();
