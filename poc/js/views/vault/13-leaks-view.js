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

    const SUM = [["leaked", "alert"], ["common", "copy"], ["near", "wand"], ["reused", "refresh"], ["weak", "key"]];
    const EXAMPLES = ["Summer2024!", "P@ssw0rd", "dragonfly1987", "qwerty123", "Tr0ub4dor&3", "correct-horse-battery-staple"];

    /* ---------- Results ---------- */
    function runBar(ctx) {
        const left = lk.nextIn();
        const sel = h("select", { "aria-label": XN.t("vault.lk.sched"), onchange: function (ev) { lk.schedule = ev.target.value; ctx.refresh(); } },
            lk.SCHEDULES.map(function (s) { return h("option", { value: s, selected: lk.schedule === s }, XN.t("vault.lk.sched." + s)); }));
        const next = h("span.small.muted", lk.schedule === "off" ? XN.t("vault.lk.sched_off") : XN.t("vault.lk.next", { when: lk.clock(left === null ? lk.EVERY[lk.schedule] : left) }));
        const when = h("span.small.muted", lk.lastRun ? XN.t("vault.lk.last_run", { when: lk.when(lk.lastRun.at), reason: XN.t("vault.lk.reason." + lk.lastRun.reason) }) : XN.t("vault.lk.never"));
        XN.util.whileConnected(next, function () {
            const n = lk.nextIn();
            if (lk.schedule !== "off" && n !== null) { next.textContent = XN.t("vault.lk.next", { when: lk.clock(n) }); }
        });
        return h("section.card.vault-lk-bar",
            h("div.cluster", h("button.btn.primary", { type: "button", onclick: function () { const s = lk.run("manual"); XN.ui.toast(XN.t("vault.lk.ran", { n: s.checked, bad: s.bad })); ctx.refresh(); } }, XN.icon("refresh"), XN.t("vault.lk.run")),
                XN.ui.field(XN.t("vault.lk.sched"), sel)),
            h("div.stack", when, next));
    }
    function summaryTiles(ctx, st) {
        const s = lk.summary;
        const checked = h("div.tile.vault-tile", XN.icon("shield"), h("span.vault-tile-label", XN.t("vault.lk.sum.checked")), h("div.vault-big", String(s.checked)));
        const tiles = SUM.map(function (k) {
            const on = st.filter === k[0];
            return h("a.tile.vault-tile" + (s[k[0]] ? ".warn" : "") + (on ? ".on" : ""), { href: "#/vault/leaks", title: XN.t("vault.lk.sum." + k[0] + "_help"), "aria-pressed": on ? "true" : "false",
                onclick: function (ev) { ev.preventDefault(); st.filter = on ? "all" : k[0]; ctx.refresh(); } },
                XN.icon(k[1]), h("span.vault-tile-label", XN.t("vault.lk.sum." + k[0])), h("div.vault-big", String(s[k[0]])));
        });
        return h("div.grid", { style: { "--min": "150px" } }, [checked].concat(tiles));
    }
    function entryRow(e) {
        const r = lk.results[e.id];
        const best = r.matches[0];
        const c = lk.classify(r);
        const bad = c.leaked || c.common || c.near || c.reused || c.weak;
        const sub = best ? XN.t("vault.lk.row.best", { kind: XN.t("vault.lk.kind." + best.kind), word: best.word, list: lk.listName(best.list) }) + (r.leaked ? " · " + XN.t("vault.lk.row.seen", { n: lk.fmtInt(r.leakCount) }) : "") : XN.t("vault.lk.row.clean");
        return h("li", h("div.row.vault-audit-row", XN.icon(vault.typeIcon(e.type)),
            h("span.text", h("a.title", { href: vault.href(e.id) }, e.title), h("div.sub.wrap", sub, best && best.tf.length ? " · " + lk.tfText(best.tf) : "")),
            h("span.vault-actions", lk.levelBadge(r.level), h("span.badge", XN.t("vault.lk.score", { n: r.score })),
                bad ? h("a.btn.sm.primary", { href: XN.router.href("vault.form", e.id) }, XN.icon("edit"), XN.t("vault.lk.change")) : null,
                h("a.btn.sm", { href: vault.href(e.id) }, XN.icon("external"), XN.t("ui.open")))));
    }
    function resultsTab(ctx) {
        const st = ctx.local;
        lk.ensure();
        const rows = lk.entriesFor(st.filter);
        const filters = h("div.cluster", h("span.small.muted", XN.t("vault.lk.filter")), [["all", XN.t("vault.lk.filter.all") + " " + lk.summary.checked]].concat(SUM.map(function (k) { return [k[0], XN.t("vault.lk.sum." + k[0]) + " " + lk.summary[k[0]]]; })).map(function (f) {
            return XN.ui.chip(f[1], { on: st.filter === f[0], onClick: function () { st.filter = f[0]; ctx.refresh(); } });
        }));
        const clear = !lk.summary.bad;
        return h("div.stack-l", runBar(ctx), summaryTiles(ctx, st), clear ? h("div.callout.ok", XN.icon("check"), " ", XN.t("vault.lk.all_clear")) : null, filters,
            XN.ui.card(null, rows.length ? h("ul.list", rows.map(entryRow)) : h("p.muted.small", XN.t("vault.lk.none"))), h("p.xs.muted", XN.icon("lock"), " ", XN.t("vault.lk.words_masked")));
    }

    /* ---------- Lists and sources ---------- */
    function routeCard(ctx) {
        const net = XN.net;
        const app = XN.app || {};
        return XN.ui.card(XN.t("vault.lk.route.title"), h("div.stack-l", h("p.small.muted", XN.t("vault.lk.route.text")),
            app.netRouteSeg ? app.netRouteSeg(ctx, XN.t("vault.lk.route.title")) : h("b", XN.t("app.src.route." + net.route())),
            net.pending() ? h("div.callout.warn.small", XN.icon("refresh"), " ", XN.t("vault.lk.route.pending")) : null,
            h("div.cluster", h("span.small.muted", XN.t("app.net.in_force")), app.netBadges ? app.netBadges() : null, h("a.btn.sm", { href: XN.router.href("app.settings") }, XN.icon("settings"), XN.t("vault.lk.route.go")))));
    }
    function kanonCard() {
        const pw = "password";
        const hash = K.sha1Hex(pw);
        const req = lk.requests;
        return XN.ui.card(XN.t("vault.lk.kanon.title"), h("div.stack-l",
            h("ol.small", [1, 2, 3, 4].map(function (i) { return h("li", XN.t("vault.lk.kanon." + i)); })),
            h("p.small.muted", XN.t("vault.lk.kanon.sample", { prefix: hash.slice(0, 5), suffix: hash.slice(5, 14) + "..." })),
            h("div", h("b.small", XN.t("vault.lk.kanon.log")), req.length ? h("ul.list", req.map(function (r) {
                return h("li", h("div.row", XN.icon("globe"), h("span.text", h("span.mono.small", XN.t("vault.lk.kanon.log_row", { prefix: r.prefix, route: XN.t("app.src.route." + r.route), n: r.n }))), h("span.meta", lk.when(r.at))));
            })) : h("p.small.muted", XN.t("vault.lk.kanon.log_none")))));
    }
    function customEditor(ctx, list) {
        const input = h("input", { type: "text", placeholder: XN.t("vault.lk.custom.placeholder"), "aria-label": XN.t("vault.lk.custom.placeholder"), autocomplete: "off", spellcheck: "false" });
        function add() {
            const res = lk.addWord(input.value);
            if (res === "short") { XN.ui.toast(XN.t("vault.lk.custom.short"), "warn"); return; }
            if (res === "dup") { XN.ui.toast(XN.t("vault.lk.custom.dup"), "warn"); return; }
            ctx.refresh();
        }
        input.addEventListener("keydown", function (ev) { if (ev.key === "Enter") { ev.preventDefault(); add(); } });
        return h("div.stack", h("p.small.muted", XN.t("vault.lk.custom.text")),
            h("div.cluster", input, h("button.btn", { type: "button", onclick: add }, XN.icon("plus"), XN.t("vault.lk.custom.add"))),
            list.words.length ? h("div.cluster", list.words.map(function (w) {
                return h("span.chip", w, h("button.icon-btn.sm", { type: "button", "aria-label": XN.t("vault.lk.custom.remove", { word: w }), onclick: function () { lk.removeWord(w); ctx.refresh(); } }, XN.icon("x")));
            })) : h("p.small.muted", XN.t("vault.lk.custom.empty")));
    }
    function listCard(ctx, list) {
        const net = list.kind === "range";
        const on = net ? XN.net.enabled("pwned-passwords") : lk.isOn(list); // the switch is the shared one: a base that forbids the network is told apart below
        const blocked = net && on && !lk.hibpOn();
        const toggle = h("label.vault-check", h("input", { type: "checkbox", checked: on, onchange: function (ev) { lk.setOn(list, ev.target.checked); ctx.refresh(); } }), h("span", XN.t("vault.lk.src.enabled")));
        const rows = [
            h("dt", XN.t("vault.lk.src.size")), h("dd", list.kind === "range" ? XN.t("vault.lk.src.words", { n: lk.fmtInt(lk.size(list)) }) : XN.t("vault.lk.src.words", { n: lk.fmtInt(lk.size(list)) }) + (list.declared ? " · " + XN.t("vault.lk.src.declared", { n: lk.fmtInt(list.declared) }) : "")),
            h("dt", XN.t("vault.lk.src.updated")), h("dd", vault.fmtDate(list.updated)),
            h("dt", XN.t("vault.lk.src.license")), h("dd", list.license),
            h("dt", XN.t("vault.lk.src.host")), h("dd", list.host ? h("span.mono", list.host) : XN.t("vault.lk.src.built_in")),
        ];
        const badges = h("span.cluster", XN.ui.badge(XN.t("vault.lk.src.kind." + list.kind)), list.leak ? XN.ui.badge(XN.t("vault.lk.src.leak"), "warn") : null, list.common ? XN.ui.badge(XN.t("vault.lk.src.common"), "accent") : null);
        return XN.ui.card(null, h("div.stack-l", h("div.card-head", h("h2", XN.i18n.pick(list.name)), badges), h("p.small.muted", XN.i18n.pick(list.text)), toggle,
            net ? h("p.small.muted", XN.icon(on && !blocked ? "check" : "info"), " ", blocked ? XN.t("vault.lk.src.blocked") : (on ? XN.t("vault.lk.src.on_net") : XN.t("vault.lk.src.net_off_note"))) : null,
            h("dl.kv.vault-kv", rows),
            list.id === "custom" ? customEditor(ctx, list) : null,
            list.id === "patterns" ? null : h("div.cluster", h("button.btn", { type: "button", onclick: function () { lk.updateNow(list); ctx.refresh(); } }, XN.icon("refresh"), XN.t("vault.lk.src.update")))), { id: "lk-" + list.id });
    }
    function sourcesTab(ctx) {
        return h("div.stack-l", h("p.muted", XN.t("vault.lk.src.lead")), h("div.callout", XN.icon("lock"), " ", XN.t("vault.lk.src.local_note")), routeCard(ctx), kanonCard(), lk.lists.map(function (l) { return listCard(ctx, l); }));
    }

    /* ---------- Test a password ---------- */
    function testTab(ctx) {
        const st = ctx.local;
        const input = h("input", { type: "password", autocomplete: "off", spellcheck: "false", "aria-label": XN.t("vault.lk.test.field"), placeholder: XN.t("vault.lk.test.field"), class: "grow" });
        const check = vault.leakCheck({ get: function () { return input.value; } });
        const show = h("button.btn", { type: "button", "aria-pressed": "false", onclick: function () {
            const reveal = input.type === "password";
            input.type = reveal ? "text" : "password";
            show.setAttribute("aria-pressed", reveal ? "true" : "false");
            show.lastChild.textContent = XN.t(reveal ? "vault.lk.test.hide" : "vault.lk.test.show");
        } }, XN.icon("eye"), h("span", XN.t("vault.lk.test.show")));
        input.addEventListener("input", function () { check.reset(); });
        input.addEventListener("keydown", function (ev) { if (ev.key === "Enter") { ev.preventDefault(); check.run(); } });
        return XN.ui.card(XN.t("vault.lk.test.title"), h("div.stack-l", h("p.small.muted", XN.t("vault.lk.test.lead")),
            h("div.toolbar", input, show),
            h("div.cluster", h("span.small.muted", XN.t("vault.lk.test.examples")), EXAMPLES.map(function (w) {
                return XN.ui.chip(w, { onClick: function () { input.value = w; check.run(); } });
            })), check));
    }

    XN.views.register("vault.leaks", {
        titleKey: "vault.nav.leaks", icon: "fingerprint", section: "secrets", order: 26, wide: true,
        count: function () { lk.ensure(); return lk.summary.leaked + lk.summary.common; },
        render: function (ctx) {
            const st = ctx.local;
            st.tab = st.tab || "results";
            st.filter = st.filter || "all";
            const tabs = XN.ui.tabs(["results", "sources", "test"].map(function (t) { return { value: t, label: XN.t("vault.lk.tab." + t) }; }), st.tab, function (v) { st.tab = v; ctx.refresh(); });
            const body = st.tab === "sources" ? sourcesTab(ctx) : (st.tab === "test" ? testTab(ctx) : resultsTab(ctx));
            return h("div", vault.header(XN.t("vault.nav.leaks"), XN.t("vault.lk.lead")), tabs, body);
        },
    });

    /* ---------- Add / edit form ---------- */
    function saveEntry(entry, values, password) {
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
            e.title = values.title;
            e.user = values.user;
            e.url = values.url;
            if (password) {
                const f = vault.field(e, "password");
                if (f) { f.value = password; f.sealed = null; } else { e.fields.push({ key: "password", label: { en: "Password", fr: "Mot de passe" }, value: password, secret: true }); }
                e.updated = today;
            }
        }
        vault.seal(data);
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
                return h("div", vault.header(XN.t("vault.nav.form"), null), XN.ui.empty(XN.t("vault.lk.form.not_found"), "key"), h("a.btn", { href: XN.router.href("vault.entries") }, XN.icon("left"), XN.t("vault.entry.back")));
            }
            const st = ctx.local;
            if (st.formFor !== (entry ? entry.id : "new")) { st.formFor = entry ? entry.id : "new"; st.values = { title: entry ? entry.title : "", user: entry ? entry.user || "" : "", url: entry ? entry.url || "" : "" }; }
            const v = st.values;
            function text(key, label, type) {
                return XN.ui.field(label, h("input", { type: type || "text", value: v[key], autocomplete: "off", spellcheck: "false", oninput: function (ev) { v[key] = ev.target.value; } }));
            }
            const pw = h("input", { type: "password", autocomplete: "new-password", spellcheck: "false", class: "grow", "aria-label": XN.t("vault.lk.form.password"), placeholder: isNew ? "" : XN.t("vault.lk.form.password_keep") });
            const check = vault.leakCheck({ get: function () { return pw.value; }, entry: entry });
            pw.addEventListener("input", function () { check.reset(); });
            const show = h("button.btn", { type: "button", "aria-pressed": "false", onclick: function () {
                const reveal = pw.type === "password";
                pw.type = reveal ? "text" : "password";
                show.setAttribute("aria-pressed", reveal ? "true" : "false");
                show.lastChild.textContent = XN.t(reveal ? "vault.lk.form.hide" : "vault.lk.form.show");
            } }, XN.icon("eye"), h("span", XN.t("vault.lk.form.show")));
            const gen = h("button.btn", { type: "button", onclick: function () { pw.value = L.generatePassword({ length: 20 }); check.reset(); } }, XN.icon("wand"), XN.t("vault.lk.form.generate"));
            function finish(password) {
                const e = saveEntry(entry, v, password);
                pw.value = "";
                st.formFor = null;
                XN.ui.toast(XN.t(isNew ? "vault.lk.form.saved_new" : "vault.lk.form.saved_edit", { title: e.title }));
                XN.router.go(vault.href(e.id));
            }
            function save() {
                if (!String(v.title).trim()) { XN.ui.toast(XN.t("vault.lk.form.title_required"), "warn"); return; }
                const password = pw.value;
                if (!password) { finish(""); return; }
                const r = lk.check(password, entry); // warns, never blocks: a leaked password only asks for a confirmation
                if (r.leaked) {
                    XN.ui.modal({ title: XN.t("vault.lk.form.leaked_title"), width: 460, body: h("p", XN.t("vault.lk.form.leaked_text", { n: lk.fmtInt(r.leakCount) })),
                        actions: [{ label: XN.t("vault.lk.form.cancel") }, { label: XN.t("vault.lk.form.save_anyway"), primary: true, onClick: function () { finish(password); } }] });
                    return;
                }
                finish(password);
            }
            const back = entry ? vault.href(entry.id) : XN.router.href("vault.entries");
            return h("div", vault.header(XN.t(isNew ? "vault.lk.form.new" : "vault.lk.form.edit"), XN.t("vault.lk.form.lead")),
                h("form.card.stack-l", { autocomplete: "off", onsubmit: function (ev) { ev.preventDefault(); save(); } },
                    text("title", XN.t("vault.lk.form.title")), text("user", XN.t("vault.lk.form.login")), text("url", XN.t("vault.lk.form.site"), "url"),
                    XN.ui.field(XN.t("vault.lk.form.password"), h("div.toolbar", pw, show, gen)), check,
                    h("div.cluster", h("button.btn.primary", { type: "submit" }, XN.icon("check"), XN.t("vault.lk.form.save")), h("a.btn", { href: back }, XN.t("vault.lk.form.cancel")))));
        },
    });
})();
