/* xnote POC - Vault on a real server: the secrets stay there. The records of the Vault base arrive redacted (a secret
   field, a TOTP seed and a hidden note are masked, the strength of a password is already a verdict); a value is asked
   only when it is shown, copied or used, and the health and TOTP codes are computed by the server.
   Nothing here runs with the demo server (XN.store.live is not called). */
(function () {
    "use strict";

    const XN = window.XN;
    const vault = XN.vault;

    function at(path) { return "/b/" + encodeURIComponent(vault.base) + path; }
    function entryPath(id, what) { return at("/entries/" + encodeURIComponent(id) + "/" + what); }

    /* ---------- Reveal ---------- */
    /* Promise of the bytes of one secret (a field key, or "notes"): the caller zeroes them */
    vault.reveal = function (id, field) {
        return XN.api.post(entryPath(id, "reveal"), { field: field }).then(function (res) {
            const raw = window.atob(res.data.value);
            const out = new Uint8Array(raw.length);
            for (let i = 0; i < raw.length; i += 1) { out[i] = raw.charCodeAt(i); }
            return out;
        });
    };

    /* ---------- TOTP ---------- */
    const codes = new Map(); // entry id -> {code, remaining, period, at, busy, retry}
    vault.remoteTotp = function (entry) {
        const t = codes.get(entry.id) || { code: null, remaining: 0, period: entry.totp.period || 30, at: 0, busy: false, retry: 0 };
        const now = Date.now();
        const left = t.remaining - (now - t.at) / 1000;
        codes.set(entry.id, t);
        if (left <= 0 && !t.busy && now >= t.retry) {
            t.busy = true;
            XN.api.post(entryPath(entry.id, "totp")).then(function (res) {
                Object.assign(t, { code: res.data.code, remaining: res.data.remaining, period: res.data.period, at: Date.now(), busy: false });
            }, function () { Object.assign(t, { busy: false, retry: Date.now() + 5000 }); });
        }
        const rest = Math.max(0, left);
        return { code: left > 0 ? t.code : "------", remaining: Math.ceil(rest), fraction: left > 0 ? 1 - rest / t.period : 0 };
    };

    /* ---------- Health ---------- */
    function refreshAudit() {
        return XN.api.get(at("/vault/audit")).then(function (res) { vault.serverAudit = res.data; }, function () { vault.serverAudit = null; });
    }

    /* ---------- Shape of a record ---------- */
    /* a masked value of the server as the views know it: no value here, f.remote says to ask for it */
    function fromServer(e, item) {
        e.fields = e.fields || [];
        e.tags = e.tags || [];
        e.history = e.history || [];
        e.created = e.created || String(item.created).slice(0, 10);
        e.updated = e.updated || String(item.updated).slice(0, 10);
        e.fields.forEach(function (f) {
            f.label = f.label || f.key;
            f.entry = e.id;
            if (f.masked) { delete f.masked; f.remote = true; f.value = null; }
            if (f.pw) { e._pw = { score: f.pw.score, bits: f.pw.bits, label: f.pw.label, issues: f.pw.issues, sig: "" }; delete f.pw; }
            if (f.card) { e._card = f.card; delete f.card; }
        });
        if (e.totp && e.totp.masked) { delete e.totp.masked; e.totp.remote = true; e.totp.secret = null; codes.delete(e.id); }
        if (e.noteMasked) { delete e.noteMasked; e.noteRemote = true; }
        return e;
    }
    function opened(bytes) { try { return vault.decode(bytes); } finally { vault.zero(bytes); } }
    /* the record as the server stores it: a kept secret goes back as "masked", a new one in clear (over the local API only) */
    function toServer(e) {
        const out = Object.assign({}, e);
        delete out.id;
        delete out._pw;
        delete out._card;
        delete out.noteSealed;
        delete out.noteRemote;
        out.fields = e.fields.map(function (f) {
            const field = Object.assign({}, f);
            ["entry", "remote", "sealed", "salt", "len"].forEach(function (key) { delete field[key]; });
            if (f.remote) { field.value = null; field.masked = true; } else if (f.sealed) { field.value = opened(vault.readField(f)); }
            return field;
        });
        if (e.totp) {
            out.totp = Object.assign({}, e.totp);
            delete out.totp.remote;
            delete out.totp.sealed;
            delete out.totp.salt;
            if (e.totp.remote) { out.totp.secret = null; out.totp.masked = true; } else if (e.totp.sealed) { out.totp.secret = opened(vault.readSeed(e)); }
        }
        if (e.noteRemote) { out.noteMasked = true; out.notes = null; } else if (e.noteSealed) { out.notes = vault.noteValue(e); }
        return out;
    }

    const icons = (XN.data.get("vault") || {}).typeIcon || {}; // not a record: the same on every base
    /* the folders of a real base are the names its entries use */
    function prepare(set) {
        set.typeIcon = icons;
        set.folders = [];
        set.entries.forEach(function (e) {
            if (e.folder && !set.folders.some(function (f) { return f.id === e.folder; })) { set.folders.push({ id: e.folder, name: e.folder }); }
        });
    }

    XN.store.shapes.vault = {
        prepare: prepare,
        from: fromServer,
        to: toServer,
        loaded: function (base) { vault.base = base; vault.forgetNotes(); return refreshAudit(); },
        synced: refreshAudit,
    };
})();
