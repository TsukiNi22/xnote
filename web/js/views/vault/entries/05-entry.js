/* xnote POC - Vault > Entry: one view per type (account, API key, document, SSH / GPG key, recovery phrase, card, Wi-Fi, secure note).
   Every secret is masked, shown only while held, and copied with a clipboard countdown (see 02-model.js).
   Route: #/vault/entry/<id>. View id: vault.entry (not listed in the sidebar) */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const vault = XN.vault;
    const L = vault.logic;

    /* ---------- Small pieces ---------- */
    function siteRow(e) {
        if (!e.url) { return null; }
        const host = L.hostOf(e.url);
        const link = h("a.vault-url", { href: e.url, rel: "noreferrer noopener", onclick: function (ev) { ev.preventDefault(); XN.ui.toast(XN.t("ui.external_blocked", { url: e.url })); } }, host, XN.icon("external"));
        return vault.plain({ label: XN.t("vault.field.site"), node: link, value: e.url, entry: e.id });
    }
    function loginRow(e) {
        return e.user ? vault.plain({ label: XN.t("vault.field.login"), value: e.user, mono: true, entry: e.id }) : null;
    }
    function codesExtra() {
        return { block: true, render: function (text, box) { box.appendChild(h("div.vault-codes", text.split(/\s+/).filter(Boolean).map(function (c) { return h("code", c); }))); },
            mask: function () { return h("div.vault-codes.masked", [0, 1, 2, 3].map(function () { return h("code", "••••-••••"); })); } };
    }
    /* every field of the entry as a row (secret ones masked); skip = keys already drawn */
    function fieldRows(e, skip) {
        return e.fields.filter(function (f) { return (skip || []).indexOf(f.key) < 0; }).map(function (f) {
            if (f.secret) { return vault.secretField(e, f, f.key === "recovery_codes" ? codesExtra() : (f.key === "private" || f.key === "revocation" ? { block: true } : {})); }
            return vault.plain({ label: XN.i18n.pick(f.label), value: f.value, mono: true, entry: e.id });
        });
    }
    function qrSvg(matrix) {
        const n = matrix.length;
        let d = "";
        matrix.forEach(function (row, r) { row.forEach(function (on, c) { if (on) { d += "M" + (c + 2) + " " + (r + 2) + "h1v1h-1z"; } }); });
        return XN.s("svg", { class: "vault-qr", viewBox: "0 0 " + (n + 4) + " " + (n + 4), role: "img", "aria-label": XN.t("vault.wifi.qr_alt") },
            XN.s("rect", { x: 0, y: 0, width: n + 4, height: n + 4, class: "bg" }), XN.s("path", { d: d, class: "fg" }));
    }
    function art(fingerprint, label) {
        const rows = L.randomart(fingerprint, 17, 9);
        const head = ("[" + label + "]").slice(0, 15);
        const pad = 17 - head.length;
        const top = "+" + new Array(Math.floor(pad / 2) + 1).join("-") + head + new Array(Math.ceil(pad / 2) + 1).join("-") + "+";
        return h("pre.vault-art", { "aria-label": XN.t("vault.key.art"), title: XN.t("vault.key.art") }, [top].concat(rows.map(function (r) { return "|" + r + "|"; })).concat(["+" + new Array(18).join("-") + "+"]).join("\n"));
    }
    function expiryBadge(e) {
        const x = L.expiryState(e.expires, XN.util.today());
        if (x.state === "none") { return null; }
        const text = XN.t("vault.expiry." + x.state, { n: Math.abs(x.days) });
        return XN.ui.tag(text, x.state === "expired" ? "danger" : (x.state === "soon" ? "warn" : "ok"));
    }
    function strengthBlock(e) {
        if (!e._pw) { return null; }
        const reused = vault.reusedWith(e);
        return h("div.vault-health", vault.meter(e._pw),
            e._pw.issues.length ? h("ul.small.vault-issues", e._pw.issues.map(function (i) { return h("li", XN.t("vault.issue." + i)); })) : null,
            reused.length ? h("div.callout.warn", h("b", XN.t("vault.reused_with")), " ", reused.map(function (id, i) {
                const o = vault.entry(id);
                return [i ? ", " : "", h("a", { href: vault.href(id) }, o ? o.title : id)];
            })) : null);
    }

    /* ---------- Renderers by type ---------- */
    const renderers = {
        account: function (e) {
            const pw = vault.field(e, "password");
            return [siteRow(e), loginRow(e), pw ? vault.secretField(e, pw) : null, fieldRows(e, ["password"])];
        },
        totp: function (e) {
            return [siteRow(e), loginRow(e), fieldRows(e, [])];
        },
        apikey: function (e, ctx) {
            const today = XN.util.today();
            const ex = L.expiryState(e.expires, today);
            const rot = L.rotation(e.updated, e.rotateEvery, today);
            const scope = vault.field(e, "scope");
            const notes = [];
            if (ex.state === "expired") { notes.push(h("div.callout.warn.vault-expired", XN.icon("alert"), " ", h("b", XN.t("vault.key.expired_title")), " ", XN.t("vault.key.expired_text", { n: Math.abs(ex.days), date: vault.fmtDate(e.expires) }))); }
            if (rot.state === "overdue") { notes.push(h("div.callout.warn", XN.t("vault.key.rotation_overdue", { n: Math.abs(rot.days) }))); }
            const rotNode = e.rotateEvery ? h("span.cluster", XN.t("vault.key.rotate_every", { n: e.rotateEvery }) + " · " + XN.t("vault.key.rotate_due", { date: vault.fmtDate(rot.due) }),
                XN.ui.tag(XN.t("vault.rotation." + rot.state), rot.state === "overdue" ? "danger" : (rot.state === "soon" ? "warn" : "ok"))) : XN.t("vault.key.no_rotation");
            const dl = XN.ui.props([
                { k: XN.t("vault.key.service"), v: e.service || e.title },
                scope ? { k: XN.t("vault.key.scope"), v: h("span.cluster", scope.value.split(/\s+/).map(function (s) { return XN.ui.tag(s); })) } : null,
                { k: XN.t("vault.key.created"), v: vault.fmtDate(e.created) },
                { k: XN.t("vault.key.expires"), v: e.expires ? h("span.cluster", vault.fmtDate(e.expires), expiryBadge(e)) : XN.t("vault.key.no_expiry") },
                { k: XN.t("vault.key.rotation"), v: rotNode },
                { k: XN.t("vault.key.last_use"), v: e.lastUse ? vault.fmtDate(e.lastUse) + " · " + vault.rel(L.daysBetween(today, e.lastUse)) : XN.t("vault.key.never_used") },
            ]);
            return [notes, dl, siteRow(e), fieldRows(e, ["scope"]),
                h("div.cluster.vault-rotate", XN.ui.action({ label: XN.t("vault.key.rotate_now"), icon: "refresh", onClick: function () { vault.rotateKey(e); ctx.refresh(); } }))];
        },
        document: function (e, ctx) {
            const file = vault.field(e, "file");
            const pages = Number(((file ? file.value : "").match(/(\d+)\s+pages?/) || [0, 3])[1]);
            const st = ctx.local;
            const rows = fieldRows(e, ["file"]);
            const info = file ? vault.plain({ label: XN.i18n.pick(file.label), value: file.value, mono: true, copy: false }) : null;
            let viewer = null;
            if (st.openDoc === e.id) {
                viewer = h("div.stack", h("div.callout", XN.icon("shield"), " ", XN.t("vault.doc.in_ram", { n: pages })), XN.viewers.frame({ id: e.id, type: "pdf", title: e.title, seed: e.id, pages: pages, ext: "pdf" }),
                    h("button.btn", { type: "button", onclick: function () { closeDoc(st); ctx.refresh(); } }, XN.icon("lock"), XN.t("vault.doc.close")));
            } else {
                viewer = h("div.stack", h("p.muted.small", XN.t("vault.doc.locked")),
                    h("button.btn.primary", { type: "button", onclick: function () { closeDoc(st); st.openDoc = e.id; st.docBytes = new Uint8Array(pages * 65536); st.docBytes.fill(7); vault.stats.alive += 1; ctx.refresh(); } }, XN.icon("eye"), XN.t("vault.doc.open")));
            }
            return [info, rows, viewer];
        },
        ssh: function (e) {
            const fp = vault.field(e, "fingerprint");
            const type = vault.field(e, "type");
            const old = type && /rsa-(1024|2048)/.test(type.value);
            return [old ? h("div.callout.warn", XN.t("vault.key.old_algo")) : null, fieldRows(e, ["private", "passphrase"]), fp ? art(fp.value, type ? type.value : "key") : null,
                vault.secretField(e, vault.field(e, "private"), { block: true, render: vault.keyRender }), vault.field(e, "passphrase") ? vault.secretField(e, vault.field(e, "passphrase")) : null];
        },
        gpg: function (e) {
            const id = vault.field(e, "keyid");
            return [expiryBadge(e) ? h("div.cluster", XN.t("vault.key.expires") + ":", expiryBadge(e)) : null, fieldRows(e, []), id ? art(id.value, "pgp") : null];
        },
        seed: function (e) {
            const words = vault.field(e, "words");
            const count = 12;
            const extra = {
                block: true,
                render: function (text, box) { box.appendChild(h("ol.vault-words", text.split(/\s+/).filter(Boolean).map(function (w) { return h("li", w); }))); },
                mask: function () { const out = []; for (let i = 0; i < count; i += 1) { out.push(h("li", "•••")); } return h("ol.vault-words.masked", out); },
            };
            return [h("div.callout.warn", XN.icon("alert"), " ", XN.t("vault.seed.warning")), words ? vault.secretField(e, words, extra) : null, fieldRows(e, ["words"])];
        },
        card: function (e) {
            const num = vault.field(e, "number");
            const holder = vault.field(e, "holder");
            const expiry = vault.field(e, "expiry");
            const info = e._card || { brand: "Card", luhn: false };
            const cardArt = h("div.vault-cardart", h("div.top", h("span.chip-ic", XN.icon("database")), h("b", info.brand)),
                h("div.number", "•••• •••• •••• ••••"), h("div.bottom", h("span", holder ? holder.value : ""), h("span", expiry ? expiry.value : "")));
            const extra = { render: function (text, box) { box.appendChild(h("span.mono", L.groupCard(text))); } };
            return [cardArt, h("div.cluster.small", XN.ui.tag(info.brand), XN.ui.tag(info.luhn ? XN.t("vault.card.luhn_ok") : XN.t("vault.card.luhn_bad"), info.luhn ? "ok" : "warn")),
                holder ? vault.plain({ label: XN.i18n.pick(holder.label), value: holder.value, entry: e.id }) : null, num ? vault.secretField(e, num, extra) : null, fieldRows(e, ["holder", "number"])];
        },
        wifi: function (e) {
            const ssid = vault.field(e, "ssid");
            const sec = vault.field(e, "security");
            const pw = vault.field(e, "password");
            const qr = vault.secret({ label: XN.t("vault.wifi.qr"), entry: e.id, copy: false, block: true,
                read: function () {
                    function payload(pass) {
                        const text = "WIFI:T:" + (sec ? sec.value.replace(/\d/g, "") : "WPA") + ";S:" + (ssid ? ssid.value : "") + ";P:" + vault.decode(pass) + ";;";
                        vault.zero(pass);
                        return L.toBytes(text);
                    }
                    const got = vault.readField(pw);
                    return got.then ? got.then(payload) : payload(got);
                },
                render: function (text, box) { box.appendChild(qrSvg(L.qrLike(text, 25))); },
                mask: function () { const m = qrSvg(L.qrLike("masked-" + e.id, 25)); m.classList.add("masked"); return m; } });
            return [ssid ? vault.plain({ label: XN.i18n.pick(ssid.label), value: ssid.value, entry: e.id }) : null, sec ? vault.plain({ label: XN.i18n.pick(sec.label), value: sec.value, copy: false }) : null,
                pw ? vault.secretField(e, pw) : null, qr, h("p.muted.xs", XN.t("vault.wifi.qr_note"))];
        },
        note: function (e) {
            return [siteRow(e), fieldRows(e, [])];
        },
    };

    function closeDoc(st) {
        if (st.docBytes) { vault.zero(st.docBytes); st.docBytes = null; vault.stats.alive -= 1; }
        st.openDoc = null;
    }
    let lastLocal = null; // the per-view state, to wipe an opened document when the page is left or the vault locks
    XN.bus.on("route", function () { if (lastLocal && ["vault.entry", "vault.entries"].indexOf(XN.router.current.viewId) < 0) { closeDoc(lastLocal); } });
    XN.bus.on("vault:lock", function () { if (lastLocal) { closeDoc(lastLocal); } });

    function favoriteButton(e, ctx) {
        return { label: XN.t("vault.entry.favorite"), icon: "star", ghost: true, sm: true, pressed: !!e.favorite, title: XN.t("vault.entry.favorite"), onClick: function () { e.favorite = !e.favorite; ctx.refresh(); } };
    }
    /* the delete is always confirmed, in red; opts.onDeleted() runs after (leave the page, clear the selection) */
    function askDelete(e, ctx, opts) {
        XN.ui.confirmDanger(XN.t("vault.entry.delete_title"), XN.t("vault.entry.delete_text", { title: e.title }), function () {
            if (ctx.local.openDoc === e.id) { closeDoc(ctx.local); }
            vault.deleteEntry(e);
            XN.ui.toast(XN.t("vault.entry.deleted", { title: e.title }));
            if (opts.onDeleted) { opts.onDeleted(); } else { ctx.refresh(); }
        }, XN.t("vault.entry.delete_go"));
    }

    /* The panels of an entry, in two groups: what is read and edited (main: fields, notes, check details, history) and the facts
       around it (side: security, TOTP, information, attachments, danger zone). The split of the list stacks them (vault.entryPanels). */
    vault.entryColumns = function (e, ctx, opts) {
        opts = opts || {};
        lastLocal = ctx.local;
        if (ctx.local.openDoc && ctx.local.openDoc !== e.id) { closeDoc(ctx.local); }
        const ui = XN.ui;
        const audit = vault.audit();
        const flags = vault.flagsOf(e, audit);
        const today = XN.util.today();
        const body = h("dl.props", opts.split && flags.length ? h("div.cluster.vault-flags-row", flags.map(vault.flagBadge)) : null, (renderers[e.type] || renderers.note)(e, ctx));
        const empty = !body.querySelector(".prop") && !body.childNodes.length;
        const detail = ui.panel({ title: opts.split ? e.title : XN.t("vault.entry.details"), icon: vault.typeIcon(e.type),
            actions: opts.split ? [favoriteButton(e, ctx), { label: XN.t("ui.edit"), icon: "edit", ghost: true, sm: true, href: XN.router.href("vault.form", e.id) },
                { label: XN.t("vault.entry.open_page"), icon: "external", ghost: true, sm: true, href: vault.href(e.id) }] : [] }, body);

        const clipSel = h("select", { "aria-label": XN.t("vault.entry.clip"), onchange: function (ev) {
            const v = Number(ev.target.value);
            if (v) { vault.entryClip[e.id] = v; } else { delete vault.entryClip[e.id]; }
            ui.toast(XN.t("vault.entry.clip_saved", { n: vault.clipSecondsFor(e.id) }));
        } }, [h("option", { value: 0, selected: !vault.entryClip[e.id] }, XN.t("vault.entry.clip_default", { n: vault.settings.clipSeconds }))].concat(vault.CLIP_CHOICES.map(function (n) {
            return h("option", { value: n, selected: vault.entryClip[e.id] === n }, XN.t("vault.seconds", { n: n }));
        })));
        const info = ui.panel({ title: XN.t("vault.entry.info"), icon: "info" }, ui.props([
            { k: XN.t("vault.entry.type"), v: vault.typeLabel(e.type) },
            { k: XN.t("vault.entry.folder"), v: vault.folderName(e.folder) },
            { k: XN.t("vault.entry.created"), v: vault.fmtDate(e.created) },
            { k: XN.t("vault.entry.updated"), v: (e.updatedBy ? XN.t("vault.entry.by", { date: vault.fmtDate(e.updated), author: e.updatedBy }) : vault.fmtDate(e.updated)) + " · " + vault.rel(-L.daysBetween(e.updated, today)) },
            e.expires && e.type !== "apikey" ? { k: XN.t("vault.entry.expires"), v: h("span.cluster", vault.fmtDate(e.expires), expiryBadge(e)) } : null,
            e.tags.length ? { k: XN.t("vault.entry.tags"), v: h("span.cluster", e.tags.map(function (tg) { return ui.tag("#" + tg); })) } : null,
            { k: XN.t("vault.entry.clip_title"), v: clipSel }]));

        const leak = vault.leaks ? vault.leaks.result(e.id) : null;
        const notes = vault.notePanel(e, ctx);
        const strength = strengthBlock(e);
        const security = strength || leak ? ui.panel({ title: XN.t("vault.entry.security"), icon: "shield",
            actions: leak ? [{ label: XN.t("vault.lk.entry.recheck"), icon: "refresh", ghost: true, sm: true, onClick: function () { vault.leaks.run("manual"); ctx.refresh(); } }] : [] },
            h("div.stack-l", strength, leak ? vault.leakSummary(leak) : null)) : null;
        const checks = leak ? ui.panel({ title: XN.t("vault.lk.entry.title"), icon: "fingerprint" }, vault.leakDetails(leak, { max: 4 })) : null;
        const totp = e.totp && vault.totpWidget ? ui.panel({ title: XN.t("vault.totp.title"), icon: "clock" }, vault.totpWidget(e)) : null;
        const danger = ui.panel({ title: XN.t("vault.entry.danger"), icon: "trash", tone: "danger",
            footer: h("div.cluster", ui.action({ label: XN.t("ui.delete"), icon: "trash", danger: true, onClick: function () { askDelete(e, ctx, opts); } })) },
            h("p.small.muted", XN.t("vault.entry.danger_text")));
        const history = vault.historyPanel(e);
        const attachments = vault.attachmentsPanel(e, ctx);
        /* a secure note: the note is the content, it comes first on its page; the split keeps the panel with the title on top */
        const first = empty ? [notes] : (e.type === "note" && !vault.field(e, "password") ? [notes, detail] : [detail, notes]);
        return {
            main: first.concat([checks, history]).filter(Boolean),
            side: [security, totp, info, attachments, danger].filter(Boolean),
            stacked: [detail, security, totp, notes, checks, info, attachments, history, danger].filter(Boolean),
        };
    };
    /* the same panels in one column, for the split of the list */
    vault.entryPanels = function (e, ctx, opts) { return vault.entryColumns(e, ctx, opts).stacked; };

    XN.views.register("vault.entry", {
        titleKey: "vault.nav.entry", icon: "key", section: "main", order: 5, nav: false,
        render: function (ctx) {
            const e = XN.util.byId(ctx.data.entries, ctx.params[0]);
            lastLocal = ctx.local;
            const back = { label: XN.t("vault.entry.back"), icon: "left", ghost: true, href: XN.router.href("vault.entries") };
            if (!e) {
                return vault.page({ title: XN.t("vault.entry.not_found"), secondary: [back] }, XN.ui.state({ kind: "empty", icon: "key", title: XN.t("vault.entry.not_found"), text: XN.t("vault.entry.not_found_text"),
                    action: { label: XN.t("vault.entry.back"), icon: "left", href: XN.router.href("vault.entries") } }));
            }
            const flags = vault.flagsOf(e, vault.audit());
            const cols = vault.entryColumns(e, ctx, { onDeleted: function () { XN.router.go(XN.router.href("vault.entries")); } });
            return vault.page({ eyebrow: vault.typeLabel(e.type), title: e.title, lead: flags.length ? h("span.cluster", flags.map(vault.flagBadge)) : null,
                primary: { label: XN.t("ui.edit"), icon: "edit", href: XN.router.href("vault.form", e.id) }, secondary: [back, Object.assign({}, favoriteButton(e, ctx), { sm: false })] },
                h("div.vault-entry", h("div.vault-entry-main", cols.main), h("div.vault-entry-side", cols.side)));
        },
    });
})();
