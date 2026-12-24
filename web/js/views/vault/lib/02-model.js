/* xnote POC - Vault model: secret handling (simulation of the SPEC "Sensitive" rule), secure copy with a clipboard countdown,
   inactivity lock, audit helpers, search provider and palette actions. Namespace: XN.vault. No localStorage, no browser storage.

   How the secrets are simulated:
   - at load every secret value of the fake data is "sealed": kept only as masked bytes (XOR with a random per-page key, a
     stand-in for the AES-256-GCM of the real base), the clear string is dropped, only verdicts (strength, reuse signature) stay;
   - a secret that is shown (hold to reveal), copied or used (TOTP seed) is unsealed into a fresh Uint8Array that is zeroed
     (fill(0)) as soon as it is hidden, copied or used. A JS string made for the screen cannot be zeroed: the real app draws
     it from the bytes and wipes them itself (see SPEC "Levels"). */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const L = XN.vaultLogic;
    const vault = (XN.vault = {});

    vault.data = function () { return XN.data.get("vault"); };
    vault.logic = L;

    /* ---------- Settings, statistics, clock ---------- */
    vault.CLIP_CHOICES = [10, 20, 30, 60, 120];
    vault.LOCK_CHOICES = [30, 60, 120, 300, 900, 0];
    /* a paired device may shorten the delay, never make it longer than the default or turn it off */
    vault.lockRefused = function (seconds) {
        return !!(XN.remote && XN.remote.active) && (seconds === 0 || seconds > 300);
    };
    vault.settings = { clipSeconds: 30, lockSeconds: 300 };
    vault.entryClip = {}; // per-entry clipboard delay (seconds), overrides the setting
    vault.stats = { zeroed: 0, alive: 0, copies: 0, sealed: 0 };
    vault.clipSecondsFor = function (entryId) { return vault.entryClip[entryId] || vault.settings.clipSeconds; };

    const BOOT = performance.now();
    const DEMO_START = Date.UTC(2026, 11, 2, 9, 0, 0);
    /* demo clock: 2026-12-02 09:00 UTC at load, then real time (drives the TOTP rings) */
    vault.now = function () { return DEMO_START + (performance.now() - BOOT); };

    /* ---------- Sealing ---------- */
    const KEY = new Uint8Array(32);
    if (window.crypto && window.crypto.getRandomValues) { window.crypto.getRandomValues(KEY); } else { for (let i = 0; i < 32; i += 1) { KEY[i] = Math.floor(Math.random() * 256); } }
    function maskBytes(bytes, salt) {
        const out = new Uint8Array(bytes.length);
        for (let i = 0; i < bytes.length; i += 1) { out[i] = bytes[i] ^ KEY[(i + salt) % 32] ^ ((salt * 7 + i) & 255); }
        return out;
    }
    vault.zero = function (bytes) {
        if (bytes && bytes.fill) { bytes.fill(0); vault.stats.zeroed += 1; }
    };
    vault.decode = function (bytes) { return typeof TextDecoder !== "undefined" ? new TextDecoder().decode(bytes) : String.fromCharCode.apply(null, bytes); };
    /* run fn(bytes) on an unsealed copy, then zero it */
    vault.withBytes = function (bytes, fn) {
        try { return fn(bytes); } finally { vault.zero(bytes); }
    };
    /* ---------- Notes: plain by default; a "hidden note" is sealed like a secret ---------- */
    vault.DEFAULT_AUTHOR = "alex"; // author of the seeded fake history
    function sealNote(e) {
        const bytes = L.toBytes(JSON.stringify(e.notes));
        e.noteSealed = { salt: 1700 + e.id.length * 13 + bytes.length };
        e.noteSealed.sealed = maskBytes(bytes, e.noteSealed.salt);
        vault.zero(bytes);
        e.notes = null;
    }
    /* the note asked to the server (see 03-remote.js), kept until the lock */
    let remoteNotes = new WeakMap();
    vault.forgetNotes = function () { remoteNotes = new WeakMap(); };
    XN.bus.on("vault:lock", vault.forgetNotes);
    /* Promise: the note of the entry is readable (noteText) once it resolves */
    vault.loadNote = function (e) {
        if (!e.noteRemote || remoteNotes.has(e)) { return Promise.resolve(); }
        return vault.reveal(e.id, "notes").then(function (bytes) {
            remoteNotes.set(e, vault.decode(bytes));
            vault.zero(bytes);
        });
    };
    /* fn() as soon as the note is readable: at once when it is already in the page */
    vault.withNote = function (e, fn, failed) {
        if (!e.noteRemote || remoteNotes.has(e)) { fn(); return; }
        vault.loadNote(e).then(fn, failed);
    };
    /* the stored value of the note: a string, or {en, fr} for the demo data; "" without a note */
    function noteValue(e) {
        if (e.noteRemote) { return remoteNotes.get(e) || ""; }
        if (!e.noteSealed) { return e.notes || ""; }
        const bytes = maskBytes(e.noteSealed.sealed, e.noteSealed.salt);
        const value = JSON.parse(vault.decode(bytes));
        vault.zero(bytes);
        return value;
    }
    vault.noteValue = noteValue;
    vault.hasNote = function (e) { return !!(e.notes || e.noteSealed || e.noteRemote); };
    vault.noteText = function (e) { return String(XN.i18n.pick(noteValue(e)) || ""); };
    /* edit: {text, hidden, author}; a missing text keeps the note as it is. Returns true when something changed.
       The password age (audit, rotation) is kept apart from the "last change" of the entry. */
    vault.saveNote = function (e, edit) {
        const before = noteValue(e);
        const hiddenBefore = !!e.noteHidden;
        const hidden = edit.hidden === undefined ? hiddenBefore : !!edit.hidden;
        const kept = edit.text === undefined || edit.text.trim() === String(XN.i18n.pick(before) || "").trim();
        const value = kept ? before : edit.text.trim();
        if (kept && hidden === hiddenBefore) { return false; }
        e.noteHidden = hidden;
        e.notes = value || null;
        e.noteSealed = null;
        delete e.noteRemote; // the text is here now
        if (hidden && e.notes) { sealNote(e); }
        vault.touchEntry(e, kept ? (hidden ? "note_hidden" : "note_shown") : "note", edit.author);
        return true;
    };
    /* one change of an entry: updated date, author, history line */
    vault.touchEntry = function (e, what, author) {
        const who = XN.author.stamp(author).author; // the "default author" setting when none is given
        e.secretUpdated = e.secretUpdated || e.updated;
        e.updated = XN.util.today();
        e.updatedBy = who;
        (e.history = e.history || []).push({ date: e.updated, author: who, what: what });
        XN.search.invalidate("vault");
        XN.bus.emit("data", { mode: "vault" });
    };

    vault.seal = function (data) {
        data.entries.forEach(function (e, n) {
            e.fields.forEach(function (f, i) {
                if (!f.secret || f.sealed || f.value === null || f.value === undefined) { return; }
                const bytes = L.toBytes(f.value);
                f.salt = n * 31 + i;
                f.sealed = maskBytes(bytes, f.salt);
                f.len = bytes.length;
                if (f.key === "password") {
                    const st = L.strength(f.value);
                    e._pw = { score: st.score, bits: st.bits, issues: st.issues, label: st.label, sig: L.hash(bytes).toString(16) + "-" + L.hash(bytes, 7).toString(16) };
                }
                if (e.type === "card" && f.key === "number") { e._card = { brand: L.cardBrand(f.value), luhn: L.luhn(f.value) }; }
                f.value = null;
                vault.stats.sealed += 1;
            });
            if (e.noteHidden && e.notes) { sealNote(e); }
            if (!e.history) {
                e.history = [{ date: e.created, author: vault.DEFAULT_AUTHOR, what: "created" }];
                if (e.updated !== e.created) { e.history.push({ date: e.updated, author: vault.DEFAULT_AUTHOR, what: "changed" }); }
            }
            if (e.totp && e.totp.secret) {
                const bytes = L.toBytes(e.totp.secret);
                e.totp.salt = 900 + n;
                e.totp.sealed = maskBytes(bytes, e.totp.salt);
                e.totp.secret = null;
                vault.stats.sealed += 1;
            }
        });
    };
    /* an unsealed copy of a secret field / TOTP seed: the caller owns it and must zero it */
    vault.readField = function (field) { return field.remote ? vault.reveal(field.entry, field.key) : maskBytes(field.sealed, field.salt); }; // remote: a Promise
    vault.readSeed = function (entry) { return maskBytes(entry.totp.sealed, entry.totp.salt); };
    vault.seal(vault.data());

    /* ---------- Entries and health ---------- */
    vault.entry = function (id) { return XN.util.byId(vault.data().entries, id); };
    vault.href = function (id) { return XN.router.href("vault.entry", id); };
    vault.typeLabel = function (type) { return XN.t("vault.type." + type); };
    vault.typeIcon = function (type) { return vault.data().typeIcon[type] || "key"; };
    vault.field = function (entry, key) { return entry.fields.filter(function (f) { return f.key === key; })[0] || null; };
    vault.folderName = function (id) {
        const f = XN.util.byId(vault.data().folders, id);
        return f ? XN.i18n.pick(f.name) : "";
    };
    vault.items = function () {
        return vault.data().entries.map(function (e) {
            return { id: e.id, type: e.type, title: e.title, updated: e.secretUpdated || e.updated, expires: e.expires, rotateEvery: e.rotateEvery, pw: e._pw || null };
        });
    };
    vault.audit = function () { return vault.serverAudit || L.audit(vault.items(), XN.util.today()); };
    /* number in the locale of the interface (126.4 -> "126,4" in French) */
    vault.num = function (n) { return new Intl.NumberFormat(XN.i18n.locale(), { maximumFractionDigits: 1 }).format(n); };
    vault.scoreNote = function (audit) { return XN.t("vault.home.score_note", { s: audit.score, r: audit.atRisk, n: audit.checked }); };
    /* the health flags of one entry: [{kind, kindClass, days?}] from the audit */
    vault.flagsOf = function (entry, audit) {
        const a = audit || vault.audit();
        const out = [];
        function has(list) { return list.filter(function (x) { return x.id === entry.id; })[0]; }
        const weak = has(a.weak);
        if (weak) { out.push({ kind: "weak", cls: "warn" }); }
        if (has(a.reused)) { out.push({ kind: "reused", cls: "warn" }); }
        const exp = has(a.expired);
        if (exp) { out.push({ kind: "expired", cls: "warn", days: exp.days }); }
        const soon = has(a.soon);
        if (soon) { out.push({ kind: "soon", cls: "accent", days: soon.days }); }
        const leak = vault.leaks ? vault.leaks.flagOf(entry.id) : null; // leaked / common / near a list word (see 11-leaks.js)
        if (leak) { out.push(leak); }
        if (has(a.old)) { out.push({ kind: "old", cls: "" }); }
        const rot = has(a.rotation);
        if (rot) { out.push({ kind: "rotation", cls: "warn", days: rot.days }); }
        return out;
    };
    /* a flag as a tag: leaked / expired are red, the other risks orange, "soon" accent */
    vault.flagBadge = function (flag) {
        const days = flag.days === undefined ? "" : Math.abs(flag.days);
        const kind = flag.kind === "leaked" || flag.kind === "expired" ? "danger" : (flag.cls === "warn" ? "warn" : (flag.cls === "accent" ? "accent" : ""));
        return XN.ui.tag(XN.t("vault.flag." + flag.kind, { n: days }), kind);
    };
    vault.reusedWith = function (entry) {
        const g = vault.audit().groups.filter(function (x) { return x.ids.indexOf(entry.id) >= 0; })[0];
        return g ? g.ids.filter(function (id) { return id !== entry.id; }) : [];
    };

    /* ---------- Clipboard with a countdown ---------- */
    let clip = null;
    function toastBox() {
        let box = document.querySelector(".toasts");
        if (!box) { box = h("div.toasts", { "aria-live": "polite" }); document.body.appendChild(box); }
        return box;
    }
    function clipboardBlank() { XN.util.copyText(" "); }
    function stopClip() {
        if (!clip) { return; }
        clearInterval(clip.timer);
        if (clip.el.isConnected) { clip.el.remove(); }
        clip = null;
    }
    function clearClipboard(why) {
        if (!clip) { return; }
        const el = clip.el;
        const label = clip.label;
        clearInterval(clip.timer);
        clip = null;
        clipboardBlank();
        XN.clear(el);
        const mark = XN.icon("check"); // null only in the test DOM
        if (mark) { el.appendChild(mark); }
        el.appendChild(h("span", XN.t(why === "lock" ? "vault.clip.cleared_lock" : "vault.clip.cleared", { label: label })));
        setTimeout(function () { el.remove(); }, 2600);
    }
    function startClip(label, seconds) {
        stopClip();
        const text = h("span.grow");
        const now = h("button.btn.sm", { type: "button", onclick: function () { clearClipboard("manual"); } }, XN.t("vault.clip.clear_now"));
        const el = h("div.toast.vault-clip", { role: "status", style: { pointerEvents: "auto" } }, XN.icon("copy"), text, now);
        toastBox().appendChild(el);
        const end = Date.now() + seconds * 1000;
        function tick() {
            const n = Math.ceil((end - Date.now()) / 1000);
            if (n <= 0) { clearClipboard("timeout"); } else { text.textContent = XN.t("vault.clip.countdown", { label: label, n: n }); }
        }
        clip = { el: el, label: label, timer: setInterval(tick, 250) };
        tick();
    }
    vault.clipActive = function () { return !!clip; };
    function doCopy(text, label, entryId) {
        XN.util.copyText(text);
        vault.stats.copies += 1;
        startClip(label, vault.clipSecondsFor(entryId));
    }
    /* copy a Uint8Array (zeroed right after) or a string; the clipboard is blanked after the entry's delay */
    vault.copyBytes = function (bytes, label, entryId) {
        if (bytes && bytes.then) { return bytes.then(function (got) { vault.copyBytes(got, label, entryId); }, function () {}); }
        const text = vault.decode(bytes);
        vault.zero(bytes);
        doCopy(text, label, entryId);
    };
    vault.copyText = function (text, label, entryId) { doCopy(String(text), label, entryId); };

    /* ---------- Reveal only while held (the row itself is XN.ui.propRow; the vault adds the zeroing and the clipboard rules) ---------- */
    vault.hiders = []; // what the vault hides besides the secret rows (hidden notes, generator history)
    function hideAll() { XN.ui.hideSecrets(); vault.hiders.forEach(function (fn) { fn(); }); }
    vault.hideAll = hideAll;

    /* a plain row (not secret): label, value, optional copy button (the vault clipboard: cleared after a delay) */
    vault.plain = function (opts) {
        return XN.ui.propRow({ k: opts.label, v: opts.node || opts.value, mono: opts.mono,
            copy: opts.copy === false ? false : function () { vault.copyText(opts.value, opts.label, opts.entry); } });
    };
    /* a secret row. opts: {label, read() -> Uint8Array (a fresh copy), entry (id), block, render(text, box), mask() -> Node, copy} */
    vault.secret = function (opts) {
        let bytes = null;
        let turn = 0;
        function keep(got) { bytes = got; vault.stats.alive += 1; return vault.decode(bytes); }
        return XN.ui.propRow({ k: opts.label, secret: true, block: opts.block, render: opts.render, mask: opts.mask,
            reveal: function () { // read() may give a Promise: the value is asked to the server while the button is held
                const got = opts.read();
                if (!got || !got.then) { return keep(got); }
                const mine = (turn += 1);
                return got.then(function (value) {
                    if (mine !== turn) { vault.zero(value); return ""; }
                    return keep(value);
                });
            },
            onHide: function () { turn += 1; if (bytes) { vault.zero(bytes); bytes = null; vault.stats.alive -= 1; } },
            copy: opts.copy === false ? false : function () { vault.copyBytes(opts.read(), opts.label, opts.entry); } });
    };
    /* the secret row of a sealed field of an entry */
    vault.secretField = function (entry, field, extra) {
        return vault.secret(Object.assign({ label: XN.i18n.pick(field.label), entry: entry.id, read: function () { return vault.readField(field); },
            block: field.len > 60 }, extra || {}));
    };

    /* ---------- Lock after inactivity ---------- */
    let locked = false;
    let overlay = null;
    let lastActivity = Date.now();
    let lockReason = "manual";
    vault.isLocked = function () { return locked; };
    vault.lock = function (reason) { XN.bus.emit("vault:lock", { reason: reason || "manual" }); };
    vault.unlock = function () { XN.bus.emit("vault:unlock", {}); };
    vault.idleLeft = function () { return vault.settings.lockSeconds ? Math.max(0, vault.settings.lockSeconds - (Date.now() - lastActivity) / 1000) : null; };
    vault.touch = function () { if (!locked) { lastActivity = Date.now(); } };

    function buildOverlay() {
        const input = h("input", { type: "password", autocomplete: "off", spellcheck: "false", "aria-label": XN.t("vault.lock.passphrase"), placeholder: XN.t("vault.lock.passphrase") });
        const note = h("p.small.muted", XN.t("vault.lock.poc_hint"));
        function submit(ev) {
            ev.preventDefault();
            if (!input.value) { note.textContent = XN.t("vault.lock.empty"); note.className = "small warn-text"; input.focus(); return; }
            input.value = "";
            vault.unlock();
        }
        const box = h("form.vault-lock-box", { onsubmit: submit, autocomplete: "off" },
            h("div.vault-lock-icon", XN.icon("lock", 44)), h("h2", XN.t("vault.lock.title")),
            h("p.muted", XN.t("vault.lock.reason." + lockReason)),
            XN.ui.field(XN.t("vault.lock.passphrase"), input),
            h("button.btn.primary", { type: "submit" }, XN.icon("unlock"), XN.t("vault.lock.unlock")), note);
        const el = h("div.vault-lock#vaultLock", { role: "dialog", "aria-modal": "true", "aria-label": XN.t("vault.lock.title") }, box);
        el.focusInput = function () { input.focus(); };
        return el;
    }
    function syncOverlay() {
        const app = document.getElementById("app");
        const show = locked && XN.state.get("mode") === "vault";
        if (show && !overlay) {
            document.querySelectorAll(".modal-back").forEach(function (m) { m.remove(); });
            overlay = buildOverlay();
            document.body.appendChild(overlay);
            if (app) { app.inert = true; }
            overlay.focusInput();
        } else if (!show && overlay) {
            overlay.remove();
            overlay = null;
            if (app) { app.inert = false; }
        }
    }
    XN.bus.on("vault:lock", function (ev) {
        if (locked) { return; }
        locked = true;
        lockReason = (ev && ev.reason) || "manual";
        if (!XN.i18n.has("vault.lock.reason." + lockReason)) { lockReason = "manual"; }
        hideAll();
        clearClipboard("lock");
        syncOverlay();
    });
    XN.bus.on("vault:unlock", function () {
        if (!locked) { return; }
        locked = false;
        lastActivity = Date.now();
        syncOverlay();
        XN.bus.emit("route", { route: XN.router.current, modeChanged: false });
    });
    XN.bus.on("pref:mode", syncOverlay);
    /* "pref:lang" fires before the shell applies the language (shell.applyPrefs listens to "pref"): set it first so the overlay is drawn in the new one */
    XN.bus.on("pref:lang", function () { if (overlay) { XN.i18n.set(XN.state.get("lang")); overlay.remove(); overlay = null; syncOverlay(); } });
    XN.bus.on("route", function () { hideAll(); vault.touch(); });
    ["pointerdown", "pointermove", "keydown", "wheel", "touchstart"].forEach(function (name) { document.addEventListener(name, vault.touch, true); });
    window.addEventListener("blur", hideAll);
    window.addEventListener("pagehide", hideAll);
    document.addEventListener("visibilitychange", function () { if (document.hidden) { hideAll(); } });
    setInterval(function () {
        if (locked || XN.state.get("mode") !== "vault" || !vault.settings.lockSeconds) { return; }
        if (Date.now() - lastActivity >= vault.settings.lockSeconds * 1000) { vault.lock("idle"); }
    }, 1000);

    /* ---------- Level: in Vault the encrypted switch is forced on ---------- */
    function enforceLevel() {
        if (XN.state.get("mode") !== "vault") { return; }
        const custom = XN.state.get("custom");
        if (XN.state.get("level") === "custom" && !custom.encrypted) { XN.state.set({ custom: Object.assign({}, custom, { encrypted: true }) }); }
        if (XN.state.get("level") === "open") { XN.state.set({ level: "restricted" }); }
    }
    XN.bus.on("pref", enforceLevel);
    enforceLevel();

    /* ---------- Search: titles, sites, logins and tags only, never a secret ---------- */
    XN.search.register("vault", function (data) {
        const docs = L.searchDocs(data.entries, data.folders, { href: vault.href, icon: vault.typeIcon, typeLabel: vault.typeLabel, pick: XN.i18n.pick });
        const kw = "password passphrase random generate generator mot de passe aleatoire generer phrase secrete";
        docs.push({ id: "act:generate", section: "actions", title: XN.t("vault.pal.generate"), icon: "wand", meta: XN.t("vault.pal.generate_meta"), route: XN.router.href("vault.generator"),
            fields: { title: XN.t("vault.pal.generate"), keywords: kw } });
        docs.push({ id: "act:lock", section: "actions", title: XN.t("vault.lock_now"), icon: "lock", meta: XN.t("vault.pal.lock_meta"),
            fields: { title: XN.t("vault.lock_now"), keywords: "lock vault verrouiller verrou coffre" }, run: function () { vault.lock("manual"); } });
        return docs;
    });

    /* ---------- Palette: generate a password, copy the login of an entry, lock now ---------- */
    XN.palette.addAction("vault", function (query) {
        const fold = XN.search.core.fold;
        const q = fold(query);
        const out = [];
        if (/^(gen|pass|mot|mdp|rand|alea)/.test(q) || /(generate|generer|password|mot de passe)/.test(q)) {
            out.push({ title: XN.t("vault.pal.generate_copy"), icon: "wand", meta: XN.t("vault.pal.generate_copy_meta"), run: function () {
                const pw = L.generatePassword({ length: 20 });
                vault.copyText(pw, XN.t("vault.gen.password"));
            } });
        }
        if (/^(lock|verrou|lock now)/.test(q) || /(lock|verrou|coffre)/.test(q)) {
            out.push({ title: XN.t("vault.lock_now"), icon: "lock", meta: XN.t("vault.pal.lock_meta"), run: function () { vault.lock("manual"); } });
        }
        const needle = q.replace(/^(copy|copier|login|identifiant|user)\s+(the\s+|le\s+|du\s+|of\s+|de\s+)*(login\s+|identifiant\s+)?(of\s+|de\s+|du\s+)?/, "").trim();
        if (needle.length >= 2) {
            const logins = vault.data().entries.filter(function (e) { return e.user; });
            XN.search.filter(logins, needle, { fields: ["title", "user", { key: "host", get: function (e) { return L.hostOf(e.url); } }], limit: 3 }).forEach(function (e) {
                out.push({ title: XN.t("vault.pal.copy_login", { title: e.title }), icon: "copy", meta: e.user, run: function () { vault.copyText(e.user, XN.t("vault.pal.login_label"), e.id); } });
            });
        }
        return out;
    });

    /* ---------- Small shared view helpers ---------- */
    /* ring (progress circle): returns {svg, set(fraction 0..1 of the arc kept)} */
    vault.ring = function (opts) {
        const size = opts.size || 56;
        const stroke = opts.stroke || 5;
        const r = (size - stroke) / 2;
        const c = 2 * Math.PI * r;
        const base = { cx: size / 2, cy: size / 2, r: r, fill: "none", "stroke-width": stroke };
        const fg = XN.s("circle", Object.assign({ class: "vault-ring-fg", "stroke-dasharray": c.toFixed(2), "stroke-dashoffset": c.toFixed(2), transform: "rotate(-90 " + size / 2 + " " + size / 2 + ")" }, base));
        const svg = XN.s("svg", { class: "vault-ring", viewBox: "0 0 " + size + " " + size, width: size, height: size, "aria-hidden": "true" }, XN.s("circle", Object.assign({ class: "vault-ring-bg" }, base)), fg);
        return { svg: svg, set: function (fraction) { fg.setAttribute("stroke-dashoffset", (c * (1 - L.clamp(fraction, 0, 1))).toFixed(2)); } };
    };
    /* strength meter: 5 segments + the label and the bits */
    vault.meter = function (st) {
        const segs = [];
        for (let i = 0; i < 5; i += 1) { segs.push(h("i", { class: i <= st.score ? "on" : "" })); }
        return h("div.vault-meter", { "data-score": st.score, role: "meter", "aria-valuemin": 0, "aria-valuemax": 4, "aria-valuenow": st.score, "aria-label": XN.t("vault.strength") },
            h("div.segs", segs), h("span.lbl", XN.t("vault.strength." + st.label)), h("span.muted.xs.num", XN.t("vault.bits", { n: vault.num(st.bits) })));
    };
    /* simulated key rotation: a new key at the provider, the old one revoked */
    vault.rotateKey = function (entry) {
        vault.touchEntry(entry, "rotated");
        entry.secretUpdated = entry.updated;
        if (entry.expires && L.expiryState(entry.expires, XN.util.today()).state !== "ok") { entry.expires = L.addDays(XN.util.today(), 365); }
        XN.ui.toast(XN.t("vault.rotated", { title: entry.title }));
    };
    /* a Vault page: the title, the ONE primary action top right, the lock button among the secondary ones (never more than 3 visible) */
    vault.page = function (opts) {
        const kids = Array.prototype.slice.call(arguments, 1);
        const lock = { label: XN.t("vault.lock_now"), icon: "lock", ghost: true, onClick: function () { vault.lock("manual"); } };
        return XN.ui.page.apply(null, [Object.assign({ eyebrow: XN.t("mode.vault") }, opts, { secondary: (opts.secondary || []).concat([lock]) })].concat(kids));
    };
    /* delete an entry (in memory, like the rest of the demo) */
    vault.deleteEntry = function (entry) {
        const list = vault.data().entries;
        list.splice(list.indexOf(entry), 1);
        delete vault.entryClip[entry.id];
        XN.search.invalidate("vault");
        XN.bus.emit("data", { mode: "vault" });
    };
    vault.fmtDate = function (iso) { return iso ? XN.i18n.date(iso, "short") : "-"; };
    /* "in 18 days" / "22 days ago" */
    vault.rel = function (days) {
        if (days === 0) { return XN.t("vault.rel.today"); }
        const n = Math.abs(days);
        const one = XN.i18n.lang === "fr" ? n < 2 : n === 1;
        return days > 0 ? XN.t("vault.rel.in." + (one ? "one" : "other"), { n: n }) : XN.t("vault.rel.ago." + (one ? "one" : "other"), { n: n });
    };
})();
