/* xnote POC - Vault > Password audit: the results of the comparison with the leaked / common lists (summary, filters, schedule,
   re-run), the lists and their sources (enabled, size, update, route, k-anonymity), a free test, and the add / edit form with its "Check".
   Routes: #/vault/leaks, #/vault/form/<id|new>. View ids: vault.leaks, vault.form (not listed in the sidebar) */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const vault = XN.vault;
    const lk = vault.leaks;
    const L = vault.logic;
    const K = XN.vaultLeaks;
    const ui = XN.ui;
    const t = XN.t;

    const SUM = [["leaked", "alert"], ["common", "copy"], ["near", "wand"], ["reused", "refresh"], ["weak", "key"]];
    const EXAMPLES = ["Summer2024!", "P@ssw0rd", "dragonfly1987", "qwerty123", "Tr0ub4dor&3", "correct-horse-battery-staple"];

    /* ---------- Results: KPI tiles, a toolbar, the entries on the left, the check of the selected one on the right ---------- */
    function rowSub(r) {
        const best = r.matches[0];
        if (!best) { return t("vault.lk.row.clean"); }
        return t("vault.lk.row.best", { kind: t("vault.lk.kind." + best.kind), word: best.word, list: lk.listName(best.list) }) + (r.leaked ? " · " + t("vault.lk.row.seen", { n: lk.fmtInt(r.leakCount) }) : "");
    }
    function resultsTab(ctx) {
        const st = ctx.local;
        lk.ensure();
        const s = lk.summary;
        const rows = lk.entriesFor(st.filter);
        const kpis = h("div.dash-kpis", ui.kpi({ label: t("vault.lk.sum.checked"), value: s.checked, icon: "shield", tone: s.bad ? null : "ok", sub: s.bad ? t("vault.lk.sum.bad", { n: s.bad }) : t("vault.lk.all_clear"), onClick: function () { st.filter = "all"; ctx.refresh(); } }),
            SUM.map(function (k) { return ui.kpi({ label: t("vault.lk.sum." + k[0]), value: s[k[0]], icon: k[1], tone: s[k[0]] ? (k[0] === "leaked" || k[0] === "common" ? "danger" : "warn") : "ok", onClick: function () { st.filter = st.filter === k[0] ? "all" : k[0]; ctx.refresh(); } }); }));
        const filterSel = h("select", { "aria-label": t("vault.lk.filter"), onchange: function (ev) { st.filter = ev.target.value; ctx.refresh(); } },
            [["all", t("vault.lk.filter.all") + " (" + s.checked + ")"]].concat(SUM.map(function (k) { return [k[0], t("vault.lk.sum." + k[0]) + " (" + s[k[0]] + ")"]; })).map(function (f) { return h("option", { value: f[0], selected: st.filter === f[0] }, f[1]); }));
        const left = lk.nextIn();
        const last = lk.lastRun ? t("vault.lk.last_run", { when: lk.when(lk.lastRun.at), reason: t("vault.lk.reason." + lk.lastRun.reason) }) : t("vault.lk.never");
        const next = h("span.small.muted", lk.schedule === "off" ? t("vault.lk.sched_off") : t("vault.lk.next", { when: lk.clock(left === null ? lk.EVERY[lk.schedule] : left) }));
        XN.util.whileConnected(next, function () { const n = lk.nextIn(); if (lk.schedule !== "off" && n !== null) { next.textContent = t("vault.lk.next", { when: lk.clock(n) }); } });
        const schedSel = h("select", { "aria-label": t("vault.lk.sched"), onchange: function (ev) { lk.schedule = ev.target.value; ctx.refresh(); } },
            lk.SCHEDULES.map(function (k) { return h("option", { value: k, selected: lk.schedule === k }, t("vault.lk.sched") + ": " + t("vault.lk.sched." + k)); }));
        const toolbar = ui.toolbar({ filters: [filterSel, schedSel, h("span.small.muted", last), next], count: t("vault.entries.count", { n: rows.length, m: s.checked }) });

        if (!rows.some(function (e) { return e.id === st.sel; })) { st.sel = rows.length ? rows[0].id : null; }
        const items = rows.map(function (e) {
            const r = lk.results[e.id];
            return { id: e.id, title: e.title, icon: vault.typeIcon(e.type), sub: rowSub(r), badge: lk.levelBadge(r.level), meta: String(r.score), selected: st.sel === e.id, onClick: function () { st.sel = e.id; ctx.refresh(); } };
        });
        const sel = st.sel ? vault.entry(st.sel) : null;
        let detail;
        if (sel) {
            const r = lk.results[sel.id];
            const c = lk.classify(r);
            const bad = c.leaked || c.common || c.near || c.reused || c.weak;
            detail = ui.panel({ title: sel.title, icon: vault.typeIcon(sel.type), actions: [bad ? { label: t("vault.lk.change"), icon: "edit", primary: true, sm: true, href: XN.router.href("vault.form", sel.id) } : null,
                { label: t("ui.open"), icon: "external", ghost: true, sm: true, href: vault.href(sel.id) }].filter(Boolean) }, vault.leakResult(r));
        } else {
            detail = ui.state({ kind: "empty", icon: "fingerprint", title: t(s.bad ? "vault.lk.pick" : "vault.lk.all_clear"), text: t(s.bad ? "vault.lk.pick_text" : "vault.lk.none") });
        }
        return h("div.stack-l", kpis, toolbar,
            ui.split({ side: ui.list(items, { dense: true, empty: ui.state({ kind: "empty", icon: "check", title: t("vault.lk.none") }) }), main: detail, sideWidth: "340px" }),
            h("p.xs.muted", XN.icon("lock"), " ", t("vault.lk.words_masked")));
    }

    /* ---------- Lists and sources: one panel per list, the route and the k-anonymity explained ---------- */
    function routePanel(ctx) {
        const net = XN.net;
        const app = XN.app || {};
        return ui.panel({ title: t("vault.lk.route.title"), icon: "globe", actions: [{ label: t("vault.lk.route.go"), icon: "settings", ghost: true, sm: true, href: XN.router.href("app.settings") }] }, h("div.stack-l", h("p.small.muted", t("vault.lk.route.text")),
            app.netRouteSeg ? app.netRouteSeg(ctx, t("vault.lk.route.title")) : h("b", t("app.src.route." + net.route())),
            net.pending() ? h("div.callout.warn.small", XN.icon("refresh"), " ", t("vault.lk.route.pending")) : null,
            h("div.cluster", h("span.small.muted", t("app.net.in_force")), app.netBadges ? app.netBadges() : null)));
    }
    function kanonPanel() {
        const hash = K.sha1Hex("password");
        const req = lk.requests;
        return ui.panel({ title: t("vault.lk.kanon.title"), icon: "fingerprint" }, h("div.stack-l",
            h("ol.small", [1, 2, 3, 4].map(function (i) { return h("li", t("vault.lk.kanon." + i)); })),
            h("p.small.muted", t("vault.lk.kanon.sample", { prefix: hash.slice(0, 5), suffix: hash.slice(5, 14) + "..." })),
            ui.section(t("vault.lk.kanon.log"), null, ui.list(req.map(function (r) {
                return { title: t("vault.lk.kanon.log_row", { prefix: r.prefix, route: t("app.src.route." + r.route), n: r.n }), icon: "globe", meta: lk.when(r.at) };
            }), { dense: true, empty: h("p.small.muted", t("vault.lk.kanon.log_none")) }))));
    }
    function customEditor(ctx, list) {
        const input = h("input", { type: "text", placeholder: t("vault.lk.custom.placeholder"), "aria-label": t("vault.lk.custom.placeholder"), autocomplete: "off", spellcheck: "false" });
        function add() {
            const res = lk.addWord(input.value);
            if (res === "short") { ui.toast(t("vault.lk.custom.short"), "warn"); return; }
            if (res === "dup") { ui.toast(t("vault.lk.custom.dup"), "warn"); return; }
            ctx.refresh();
        }
        input.addEventListener("keydown", function (ev) { if (ev.key === "Enter") { ev.preventDefault(); add(); } });
        return h("div.stack", h("p.small.muted", t("vault.lk.custom.text")),
            h("div.cluster", input, ui.action({ label: t("vault.lk.custom.add"), icon: "plus", onClick: add })),
            list.words.length ? h("div.cluster", list.words.map(function (w) {
                return h("span.chip", w, h("button.icon-btn.sm", { type: "button", "aria-label": t("vault.lk.custom.remove", { word: w }), onclick: function () { lk.removeWord(w); ctx.refresh(); } }, XN.icon("close")));
            })) : h("p.small.muted", t("vault.lk.custom.empty")));
    }
    function listPanel(ctx, list) {
        const net = list.kind === "range";
        const on = net ? XN.net.enabled("pwned-passwords") : lk.isOn(list); // the switch is the shared one: a base that forbids the network is told apart below
        const blocked = net && on && !lk.hibpOn();
        const toggle = h("label.vault-check", h("input", { type: "checkbox", checked: on, onchange: function (ev) { lk.setOn(list, ev.target.checked); ctx.refresh(); } }), h("span", t("vault.lk.src.enabled")));
        const props = ui.props([
            { k: t("vault.lk.src.size"), v: t("vault.lk.src.words", { n: lk.fmtInt(lk.size(list)) }) + (list.kind !== "range" && list.declared ? " · " + t("vault.lk.src.declared", { n: lk.fmtInt(list.declared) }) : "") },
            { k: t("vault.lk.src.updated"), v: vault.fmtDate(list.updated) },
            { k: t("vault.lk.src.license"), v: list.license },
            { k: t("vault.lk.src.host"), v: list.host ? h("span.mono", list.host) : t("vault.lk.src.built_in") }]);
        const tags = h("span.cluster", ui.tag(t("vault.lk.src.kind." + list.kind)), list.leak ? ui.tag(t("vault.lk.src.leak"), "warn") : null, list.common ? ui.tag(t("vault.lk.src.common"), "accent") : null);
        return ui.panel({ title: XN.i18n.pick(list.name), icon: "database", id: "lk-" + list.id,
            actions: list.id === "patterns" ? [] : [{ label: t("vault.lk.src.update"), icon: "refresh", ghost: true, sm: true, onClick: function () { lk.updateNow(list); ctx.refresh(); } }] },
            h("div.stack-l", tags, h("p.small.muted", XN.i18n.pick(list.text)), toggle,
                net ? h("p.small.muted", XN.icon(on && !blocked ? "check" : "info"), " ", blocked ? t("vault.lk.src.blocked") : (on ? t("vault.lk.src.on_net") : t("vault.lk.src.net_off_note"))) : null,
                props, list.id === "custom" ? customEditor(ctx, list) : null));
    }
    function sourcesTab(ctx) {
        return h("div.stack-l", h("p.muted", t("vault.lk.src.lead")), h("div.callout", XN.icon("lock"), " ", t("vault.lk.src.local_note")),
            h("div.cols-2", routePanel(ctx), kanonPanel()), h("div.cols-2", lk.lists.map(function (l) { return listPanel(ctx, l); })));
    }

    /* ---------- Test a password ---------- */
    function testTab() {
        const input = h("input", { type: "password", autocomplete: "off", spellcheck: "false", "aria-label": t("vault.lk.test.field"), placeholder: t("vault.lk.test.field"), class: "grow" });
        const check = vault.leakCheck({ get: function () { return input.value; } });
        const show = h("button.btn", { type: "button", "aria-pressed": "false", onclick: function () {
            const reveal = input.type === "password";
            input.type = reveal ? "text" : "password";
            show.setAttribute("aria-pressed", reveal ? "true" : "false");
            show.lastChild.textContent = t(reveal ? "vault.lk.test.hide" : "vault.lk.test.show");
        } }, XN.icon("eye"), h("span", t("vault.lk.test.show")));
        input.addEventListener("input", function () { check.reset(); });
        input.addEventListener("keydown", function (ev) { if (ev.key === "Enter") { ev.preventDefault(); check.run(); } });
        return ui.panel({ title: t("vault.lk.test.title"), icon: "fingerprint" }, h("div.stack-l", h("p.small.muted", t("vault.lk.test.lead")),
            h("div.toolbar", input, show),
            h("div.cluster", h("span.small.muted", t("vault.lk.test.examples")), EXAMPLES.map(function (w) {
                return ui.chip(w, { onClick: function () { input.value = w; check.run(); } });
            })), check));
    }

    XN.views.register("vault.leaks", {
        titleKey: "vault.nav.leaks", icon: "fingerprint", section: "secrets", order: 26, wide: true,
        count: function () { lk.ensure(); return lk.summary.leaked + lk.summary.common; },
        render: function (ctx) {
            const st = ctx.local;
            st.tab = st.tab || "results";
            st.filter = st.filter || "all";
            const body = st.tab === "sources" ? sourcesTab(ctx) : (st.tab === "test" ? testTab() : resultsTab(ctx));
            return vault.page({ title: t("vault.nav.leaks"), lead: t("vault.lk.lead"), wide: true,
                primary: { label: t("vault.lk.run"), icon: "refresh", onClick: function () { const s = lk.run("manual"); ui.toast(t("vault.lk.ran", { n: s.checked, bad: s.bad })); ctx.refresh(); } },
                tabs: { options: ["results", "sources", "test"].map(function (k) { return { value: k, label: t("vault.lk.tab." + k) }; }), value: st.tab, onChange: function (v) { st.tab = v; ctx.refresh(); } } }, body);
        },
    });

    /* ---------- Add / edit form ---------- */
    function saveEntry(entry, values, password, note) {
        const data = vault.data();
        const today = XN.util.today();
        let e = entry;
        if (!e) {
            let n = data.entries.length + 1;
            while (XN.util.byId(data.entries, "acc-new-" + n)) { n += 1; }
            e = { id: "acc-new-" + n, type: "account", title: values.title, folder: "accounts", tags: [], created: today, updated: today, user: values.user, url: values.url,
                fields: [{ key: "password", label: { en: "Password", fr: "Mot de passe" }, value: password, secret: true }] };
            data.entries.push(e);
        } else {
            const edited = e.title !== values.title || (e.user || "") !== values.user || (e.url || "") !== values.url;
            e.title = values.title;
            e.user = values.user;
            e.url = values.url;
            if (password) {
                const f = vault.field(e, "password");
                if (f) { f.value = password; f.sealed = null; } else { e.fields.push({ key: "password", label: { en: "Password", fr: "Mot de passe" }, value: password, secret: true }); }
                vault.touchEntry(e, "password", note.author);
                e.secretUpdated = e.updated;
            } else if (edited) {
                vault.touchEntry(e, "edited", note.author);
            }
        }
        vault.seal(data);
        if (!entry) { e.history[0].author = String(note.author || "").trim() || vault.defaultAuthor(); }
        if (note.text !== undefined || note.hidden !== undefined) {
            if (entry) { vault.saveNote(e, note); } else {
                e.notes = String(note.text || "").trim() || null;
                e.noteHidden = !!note.hidden;
                vault.seal(data);
            }
        }
        XN.search.invalidate("vault");
        XN.bus.emit("data", { mode: "vault" });
        return e;
    }
    XN.views.register("vault.form", {
        titleKey: "vault.nav.form", icon: "edit", section: "main", order: 6, nav: false,
        render: function (ctx) {
            const isNew = !ctx.params[0] || ctx.params[0] === "new";
            const entry = isNew ? null : XN.util.byId(ctx.data.entries, ctx.params[0]);
            if (!isNew && !entry) {
                return vault.page({ title: t("vault.nav.form"), secondary: [{ label: t("vault.entry.back"), icon: "left", ghost: true, href: XN.router.href("vault.entries") }] },
                    ui.state({ kind: "empty", icon: "key", title: t("vault.lk.form.not_found"), action: { label: t("vault.entry.back"), icon: "left", href: XN.router.href("vault.entries") } }));
            }
            const st = ctx.local;
            if (st.formFor !== (entry ? entry.id : "new")) { st.formFor = entry ? entry.id : "new"; st.values = { title: entry ? entry.title : "", user: entry ? entry.user || "" : "", url: entry ? entry.url || "" : "" }; }
            const v = st.values;
            let titleInput = null;
            const titleErr = h("small.field-msg.err", { role: "alert", hidden: true }, t("vault.lk.form.title_required"));
            function text(key, label, type, required) {
                const input = h("input", { type: type || "text", value: v[key], autocomplete: "off", spellcheck: "false", "aria-required": required ? "true" : null,
                    oninput: function (ev) { v[key] = ev.target.value; if (key === "title") { titleErr.hidden = true; input.removeAttribute("aria-invalid"); } },
                    onkeydown: function (ev) { if (ev.key === "Enter") { ev.preventDefault(); save(); } } });
                if (key === "title") { titleInput = input; }
                const field = ui.field(label, input, { required: required });
                if (key === "title") { field.appendChild(titleErr); }
                return field;
            }
            const pw = h("input", { type: "password", autocomplete: "new-password", spellcheck: "false", class: "grow", "aria-label": t("vault.lk.form.password"), placeholder: isNew ? "" : t("vault.lk.form.password_keep") });
            const check = vault.leakCheck({ get: function () { return pw.value; }, entry: entry });
            pw.addEventListener("input", function () { check.reset(); });
            pw.addEventListener("keydown", function (ev) { if (ev.key === "Enter") { ev.preventDefault(); save(); } });
            const show = h("button.btn", { type: "button", "aria-pressed": "false", onclick: function () {
                const reveal = pw.type === "password";
                pw.type = reveal ? "text" : "password";
                show.setAttribute("aria-pressed", reveal ? "true" : "false");
                show.lastChild.textContent = t(reveal ? "vault.lk.form.hide" : "vault.lk.form.show");
            } }, XN.icon("eye"), h("span", t("vault.lk.form.show")));
            const gen = h("button.btn", { type: "button", onclick: function () { pw.value = L.generatePassword({ length: 20 }); check.reset(); } }, XN.icon("wand"), t("vault.lk.form.generate"));
            /* a value handed over by the generator ("Save as entry") */
            if (isNew && vault.pendingPassword) { pw.value = vault.decode(vault.pendingPassword); vault.zero(vault.pendingPassword); vault.pendingPassword = null; }
            /* the note: plain unless "hidden note" is ticked; a stored hidden note is only loaded on request */
            const noteArea = h("textarea.vault-note-input", { rows: 4, spellcheck: "false", "aria-label": t("vault.note.body") });
            const noteHidden = h("input", { type: "checkbox", checked: !!(entry && entry.noteHidden) });
            let noteLoaded = !(entry && entry.noteHidden);
            if (noteLoaded && entry) { noteArea.value = vault.noteText(entry); }
            const loadNote = noteLoaded ? null : ui.action({ label: t("vault.note.reveal"), icon: "eye", sm: true, onClick: function () {
                noteArea.value = vault.noteText(entry);
                noteArea.disabled = false;
                noteArea.removeAttribute("disabled");
                noteLoaded = true;
                loadNote.hidden = true;
                noteArea.focus();
            } });
            if (!noteLoaded) { noteArea.disabled = true; noteArea.setAttribute("disabled", ""); noteArea.setAttribute("placeholder", "••••••••••••"); }
            const author = vault.authorControl();
            function finish(password) {
                const e = saveEntry(entry, v, password, { text: noteLoaded ? noteArea.value : undefined, hidden: noteHidden.checked, author: author.value() });
                pw.value = "";
                noteArea.value = "";
                st.formFor = null;
                ui.toast(t(isNew ? "vault.lk.form.saved_new" : "vault.lk.form.saved_edit", { title: e.title }));
                XN.router.go(vault.href(e.id));
            }
            function save() {
                if (!String(v.title).trim()) { titleErr.hidden = false; titleInput.setAttribute("aria-invalid", "true"); titleInput.focus(); return; }
                const password = pw.value;
                if (!password) { finish(""); return; }
                const r = lk.check(password, entry); // warns, never blocks: a leaked password only asks for a confirmation
                if (r.leaked) {
                    ui.modal({ title: t("vault.lk.form.leaked_title"), width: 460, body: h("p", t("vault.lk.form.leaked_text", { n: lk.fmtInt(r.leakCount) })),
                        actions: [{ label: t("vault.lk.form.cancel") }, { label: t("vault.lk.form.save_anyway"), danger: true, onClick: function () { finish(password); } }] });
                    return;
                }
                finish(password);
            }
            const back = entry ? vault.href(entry.id) : XN.router.href("vault.entries");
            return vault.page({ title: t(isNew ? "vault.lk.form.new" : "vault.lk.form.edit"), lead: t("vault.lk.form.lead"),
                primary: { label: t("vault.lk.form.save"), icon: "check", onClick: save }, secondary: [{ label: t("vault.lk.form.cancel"), ghost: true, href: back }] },
                h("form.cols-2", { autocomplete: "off", novalidate: true, onsubmit: function (ev) { ev.preventDefault(); save(); } },
                    ui.panel({ title: t("vault.entry.details"), icon: "key" }, h("div.stack-l", text("title", t("vault.lk.form.title"), "text", true), text("user", t("vault.lk.form.login")), text("url", t("vault.lk.form.site"), "url"))),
                    ui.panel({ title: t("vault.lk.form.password"), icon: "lock" }, h("div.stack-l", ui.field(t("vault.lk.form.password"), h("div.toolbar", pw, show, gen)), check)),
                    ui.panel({ title: t("vault.entry.notes"), icon: "text" }, h("div.stack-l", loadNote, noteArea,
                        h("label.vault-check", noteHidden, h("span", t("vault.note.hidden"), h("span.muted.xs", " " + t("vault.note.hidden_help")))), author.node))));
        },
    });
})();
