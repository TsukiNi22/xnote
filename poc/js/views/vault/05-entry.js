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
        const link = h("a", { href: e.url, rel: "noreferrer noopener", onclick: function (ev) { ev.preventDefault(); XN.ui.toast(XN.t("ui.external_blocked", { url: e.url })); } }, host, XN.icon("external"));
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
        return XN.ui.badge(text, x.state === "expired" ? "warn" : (x.state === "soon" ? "accent" : "ok"));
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
            return [siteRow(e), loginRow(e), pw ? vault.secretField(e, pw) : null, strengthBlock(e), fieldRows(e, ["password"])];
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
            const dl = h("dl.kv.vault-kv",
                h("dt", XN.t("vault.key.service")), h("dd", e.service || e.title),
                scope ? [h("dt", XN.t("vault.key.scope")), h("dd", h("span.cluster", scope.value.split(/\s+/).map(function (s) { return h("code", s); })))] : null,
                h("dt", XN.t("vault.key.created")), h("dd", vault.fmtDate(e.created)),
                h("dt", XN.t("vault.key.expires")), h("dd", e.expires ? [vault.fmtDate(e.expires), " ", expiryBadge(e)] : XN.t("vault.key.no_expiry")),
                h("dt", XN.t("vault.key.rotation")), h("dd", e.rotateEvery ? [XN.t("vault.key.rotate_every", { n: e.rotateEvery }), " · ", XN.t("vault.key.rotate_due", { date: vault.fmtDate(rot.due) }), " ",
                    XN.ui.badge(XN.t("vault.rotation." + rot.state), rot.state === "overdue" ? "warn" : (rot.state === "soon" ? "accent" : "ok"))] : XN.t("vault.key.no_rotation")),
                h("dt", XN.t("vault.key.last_use")), h("dd", e.lastUse ? [vault.fmtDate(e.lastUse), " · ", vault.rel(L.daysBetween(today, e.lastUse))] : XN.t("vault.key.never_used")));
            return [notes, dl, siteRow(e), fieldRows(e, ["scope"]),
                h("div.cluster.vault-rotate", h("button.btn", { type: "button", onclick: function () { vault.rotateKey(e); ctx.refresh(); } }, XN.icon("refresh"), XN.t("vault.key.rotate_now")))];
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
                vault.secretField(e, vault.field(e, "private"), { block: true }), vault.field(e, "passphrase") ? vault.secretField(e, vault.field(e, "passphrase")) : null];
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
            return [cardArt, h("div.cluster.small", XN.ui.badge(info.brand), XN.ui.badge(info.luhn ? XN.t("vault.card.luhn_ok") : XN.t("vault.card.luhn_bad"), info.luhn ? "ok" : "warn")),
                holder ? vault.plain({ label: XN.i18n.pick(holder.label), value: holder.value, entry: e.id }) : null, num ? vault.secretField(e, num, extra) : null, fieldRows(e, ["holder", "number"])];
        },
        wifi: function (e) {
            const ssid = vault.field(e, "ssid");
            const sec = vault.field(e, "security");
            const pw = vault.field(e, "password");
            const qr = vault.secret({ label: XN.t("vault.wifi.qr"), entry: e.id, copy: false, block: true,
                read: function () {
                    const pass = vault.readField(pw);
                    const payload = "WIFI:T:" + (sec ? sec.value.replace(/\d/g, "") : "WPA") + ";S:" + (ssid ? ssid.value : "") + ";P:" + vault.decode(pass) + ";;";
                    vault.zero(pass);
                    return L.toBytes(payload);
                },
                render: function (text, box) { box.appendChild(qrSvg(L.qrLike(text, 25))); },
                mask: function () { const m = qrSvg(L.qrLike("masked-" + e.id, 25)); m.classList.add("masked"); return m; } });
            return [ssid ? vault.plain({ label: XN.i18n.pick(ssid.label), value: ssid.value, entry: e.id }) : null, sec ? vault.plain({ label: XN.i18n.pick(sec.label), value: sec.value, copy: false }) : null,
                pw ? vault.secretField(e, pw) : null, strengthBlock(e), qr, h("p.muted.xs", XN.t("vault.wifi.qr_note"))];
        },
        note: function (e) {
            const body = e.notes ? vault.secret({ label: XN.t("vault.note.body"), entry: e.id, block: true, read: function () { return L.toBytes(XN.i18n.pick(e.notes)); },
                render: function (text, box) { box.appendChild(h("div.vault-note", text)); }, mask: function () { return h("span.vault-mask", ["••••••••••••••••••••••", h("br"), "•••••••••••••••", h("br"), "••••••••••••••••••"]); } }) : null;
            return [siteRow(e), fieldRows(e, []), strengthBlock(e), body];
        },
    };

    function closeDoc(st) {
        if (st.docBytes) { vault.zero(st.docBytes); st.docBytes = null; vault.stats.alive -= 1; }
        st.openDoc = null;
    }
    let lastLocal = null; // the per-view state, to wipe an opened document when the page is left or the vault locks
    XN.bus.on("route", function () { if (lastLocal && XN.router.current.viewId !== "vault.entry") { closeDoc(lastLocal); } });
    XN.bus.on("vault:lock", function () { if (lastLocal) { closeDoc(lastLocal); } });

    XN.views.register("vault.entry", {
        titleKey: "vault.nav.entry", icon: "key", section: "main", order: 5, nav: false,
        render: function (ctx) {
            const e = XN.util.byId(ctx.data.entries, ctx.params[0]);
            lastLocal = ctx.local;
            if (!e) {
                return h("div", vault.header(XN.t("vault.entry.not_found"), null), XN.ui.empty(XN.t("vault.entry.not_found_text"), "key"), h("a.btn", { href: XN.router.href("vault.entries") }, XN.icon("left"), XN.t("vault.entry.back")));
            }
            if (ctx.local.openDoc && ctx.local.openDoc !== e.id) { closeDoc(ctx.local); }
            const audit = vault.audit();
            const flags = vault.flagsOf(e, audit);
            const today = XN.util.today();
            const main = XN.ui.card(XN.t("vault.entry.details"), h("div.vault-fields", (renderers[e.type] || renderers.note)(e, ctx)));

            const info = XN.ui.card(XN.t("vault.entry.info"), h("dl.kv.vault-kv",
                h("dt", XN.t("vault.entry.type")), h("dd", vault.typeLabel(e.type)),
                h("dt", XN.t("vault.entry.folder")), h("dd", vault.folderName(e.folder)),
                h("dt", XN.t("vault.entry.created")), h("dd", vault.fmtDate(e.created)),
                h("dt", XN.t("vault.entry.updated")), h("dd", vault.fmtDate(e.updated) + " · " + vault.rel(-L.daysBetween(e.updated, today))),
                e.expires && e.type !== "apikey" ? [h("dt", XN.t("vault.entry.expires")), h("dd", [vault.fmtDate(e.expires), " ", expiryBadge(e)])] : null),
                h("div.cluster", { style: { marginTop: "10px" } }, e.tags.map(function (t) { return XN.ui.chip("#" + t); })));

            const clipSel = h("select", { "aria-label": XN.t("vault.entry.clip"), onchange: function (ev) {
                const v = Number(ev.target.value);
                if (v) { vault.entryClip[e.id] = v; } else { delete vault.entryClip[e.id]; }
                XN.ui.toast(XN.t("vault.entry.clip_saved", { n: vault.clipSecondsFor(e.id) }));
            } }, [h("option", { value: 0, selected: !vault.entryClip[e.id] }, XN.t("vault.entry.clip_default", { n: vault.settings.clipSeconds }))].concat(vault.CLIP_CHOICES.map(function (n) {
                return h("option", { value: n, selected: vault.entryClip[e.id] === n }, XN.t("vault.seconds", { n: n }));
            })));
            const clip = XN.ui.card(XN.t("vault.entry.clip_title"), h("div.stack", h("p.small.muted", XN.t("vault.entry.clip_text")), XN.ui.field(XN.t("vault.entry.clip"), clipSel)));

            const side = [info];
            if (e.totp && vault.totpWidget) { side.push(XN.ui.card(XN.t("vault.totp.title"), vault.totpWidget(e))); }
            const leak = vault.leaks ? vault.leaks.result(e.id) : null;
            if (leak) {
                side.push(XN.ui.card(XN.t("vault.lk.entry.title"), h("div.stack-l", vault.leakResult(leak, { max: 4 }),
                    h("button.btn", { type: "button", onclick: function () { vault.leaks.run("manual"); ctx.refresh(); } }, XN.icon("refresh"), XN.t("vault.lk.entry.recheck")))));
            }
            side.push(clip);
            if (e.notes && e.type !== "note") { side.push(XN.ui.card(XN.t("vault.entry.notes"), h("p", XN.i18n.pick(e.notes)))); }

            const actions = [
                h("a.btn", { href: XN.router.href("vault.entries") }, XN.icon("left"), XN.t("vault.entry.back")),
                h("button.btn" + (e.favorite ? ".on" : ""), { type: "button", "aria-pressed": e.favorite ? "true" : "false", onclick: function () { e.favorite = !e.favorite; ctx.refresh(); } }, XN.icon("star"), XN.t("vault.entry.favorite")),
                h("a.btn", { href: XN.router.href("vault.form", e.id) }, XN.icon("edit"), XN.t("ui.edit")),
                h("button.btn", { type: "button", onclick: function () { XN.ui.confirm(XN.t("vault.entry.delete_title"), XN.t("vault.entry.delete_text", { title: e.title }), function () { XN.ui.toast(XN.t("ui.simulated")); }); } }, XN.icon("trash"), XN.t("ui.delete")),
            ];
            return h("div", XN.ui.pageHeader({ eyebrow: vault.typeLabel(e.type), title: e.title, lead: flags.length ? h("span.cluster", flags.map(vault.flagBadge)) : null, actions: actions.concat([vault.lockButton()]) }),
                h("div.vault-entry", h("div.vault-entry-main", main), h("div.vault-entry-side", side)));
        },
    });
})();
