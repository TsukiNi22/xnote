/* xnote - XN.bases: the bases of the install through the real API (ARCHITECTURE section 6, "Bases, levels, lock and wipe").
     XN.bases.list() -> Promise<[base]>            GET /bases (never opens one)
     XN.bases.create(form) -> Promise<base>        POST /bases, the secrets of the form are zeroed whatever happens
     XN.bases.unlock(base, bytes, {readOnly}) -> Promise<base>   POST /bases/{b}/unlock, `bytes` (Uint8Array) zeroed whatever happens
     XN.bases.open(base, {readOnly}) -> Promise<base>   POST /bases/{b}/open, an Open base (level 0 or 2): no passphrase
     XN.bases.lock(base) -> Promise<base>          POST /bases/{b}/lock
     XN.bases.secretFrom(input) -> Uint8Array      the text of a password field as UTF-8 bytes, the field is emptied
     XN.bases.zero(bytes), same(a, b), b64(bytes)  secrets live in Uint8Array only, zeroed after use
     XN.bases.label(base), marks(base), rules(mode, role), validate(form), message(err) -> text of a refused call
   A passphrase is never kept in a string by this file: the field text goes to bytes at once, the bytes to base64 for the body, then
   the bytes are zeroed (the base64 text of the request body is the one copy the JSON wire needs). */
(function () {
    "use strict";

    const XN = window.XN;
    const api = XN.api;
    const MAX_PASS = 1024; // bytes of a passphrase (server limit)
    const ALIAS_RE = /^[A-Za-z0-9 _()-]{1,48}$/; // alias of a sealed base
    const B64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const bases = (XN.bases = { THEMES: ["animals", "objects", "plants", "minerals"], MAX_PASS: MAX_PASS, role: null, launchBase: null });

    /* ---------- Secrets: Uint8Array only ---------- */
    bases.zero = function (bytes) { if (bytes && typeof bytes.fill === "function") { bytes.fill(0); } };
    bases.b64 = function (bytes) {
        let out = "";
        for (let i = 0; i < bytes.length; i += 3) {
            const n = (bytes[i] << 16) | ((i + 1 < bytes.length ? bytes[i + 1] : 0) << 8) | (i + 2 < bytes.length ? bytes[i + 2] : 0);
            out += B64[(n >> 18) & 63] + B64[(n >> 12) & 63] + (i + 1 < bytes.length ? B64[(n >> 6) & 63] : "=") + (i + 2 < bytes.length ? B64[n & 63] : "=");
        }
        return out;
    };
    bases.same = function (a, b) {
        if (!a || !b || a.length !== b.length) { return false; }
        let diff = 0;
        for (let i = 0; i < a.length; i += 1) { diff |= a[i] ^ b[i]; }
        return diff === 0;
    };
    /* the field is read once into bytes and emptied: the text does not stay in the DOM */
    bases.secretFrom = function (input) {
        const bytes = new TextEncoder().encode(input.value);
        input.value = "";
        if (XN.guard) { XN.guard.secret(bytes); }
        return bytes;
    };
    function release(bytes) { bases.zero(bytes); if (XN.guard) { XN.guard.forget(bytes); } }

    /* ---------- Reading ---------- */
    bases.label = function (base) { return base.displayName || base.alias || base.id; };
    /* the marks of a listed base: {encrypted, sensitive} from the level (1 = encrypted, 2 = sensitive, 3 = both) */
    bases.marks = function (base) {
        const level = Number(base.level) || 0;
        return { encrypted: base.encrypted !== undefined ? !!base.encrypted : (level & 1) === 1, sensitive: base.sensitive !== undefined ? !!base.sensitive : (level & 2) === 2 };
    };
    bases.list = function () {
        return api.get("/bases").then(function (res) {
            return (res.data || []).slice().sort(function (a, b) { return bases.label(a).localeCompare(bases.label(b)); });
        });
    };
    /* the role of this window ("main" opens Open bases only), read once from GET /session */
    bases.loadRole = function () {
        if (bases.role) { return Promise.resolve(bases.role); }
        return api.get("/session").then(function (res) {
            /* appRole (main | launcher | serve) decides what this window may do; role stays the device role ("owner") */
            bases.session = res.data || {};
            const appRole = res.data && res.data.appRole;
            bases.appRole = appRole || null;
            bases.role = appRole === "main" ? "main" : (res.data && res.data.role) || "owner";
            bases.launchBase = (res.data && res.data.launchBase) || null; /* the locked base given on the command line: the picker selects it */
            return bases.role;
        }, function () { return "owner"; });
    };

    /* ---------- Rules by mode (SPEC "Levels"): notebook Open only, vault encrypted, profiler any ---------- */
    /* -> {presets: [...], encryptedLocked, sensitiveLocked} for the mode (the main role only creates Open bases) */
    bases.rules = function (mode, role) {
        if (role === "main" || mode === "notebook") { return { presets: ["open"], encryptedLocked: true, sensitiveLocked: true }; }
        if (mode === "vault") { return { presets: ["restricted", "custom"], encryptedLocked: true, sensitiveLocked: false }; }
        return { presets: ["open", "restricted", "custom"], encryptedLocked: false, sensitiveLocked: false };
    };
    /* {encrypted, sensitive} of a preset (custom: the two switches), forced by the rules of the mode */
    bases.flags = function (form, role) {
        const rules = bases.rules(form.mode, role);
        let enc = form.preset === "restricted" || (form.preset === "custom" && !!form.encrypted);
        let sens = form.preset === "restricted" || (form.preset === "custom" && !!form.sensitive);
        if (form.preset === "open") { enc = false; sens = false; }
        if (form.mode === "vault" && form.preset !== "open") { enc = true; }
        if (rules.presets.length === 1) { enc = false; sens = false; }
        return { encrypted: enc, sensitive: sens, level: (enc ? 1 : 0) + (sens ? 2 : 0) };
    };

    /* ---------- Creating ---------- */
    /* form: {mode, preset, encrypted, sensitive, name, owner, alias, theme, displayName, displayNameAck, passphrase, confirm, duress (bytes|null),
       duressAction, maxFailures}; -> {field: key} of what is wrong (empty = valid); `key` is the end of bases.err.<key> */
    bases.validate = function (form, role) {
        const bad = {};
        const flags = bases.flags(form, role);
        if (bases.rules(form.mode, role).presets.indexOf(form.preset) < 0) { bad.preset = "level"; }
        const name = new TextEncoder().encode(String(form.name || "").trim()).length;
        if (name < 1 || name > 128) { bad.name = "name"; }
        if (new TextEncoder().encode(String(form.owner || "")).length > 128) { bad.owner = "owner"; }
        if (flags.encrypted) {
            if (form.alias && !ALIAS_RE.test(form.alias)) { bad.alias = "alias"; }
            if (form.displayName && !ALIAS_RE.test(form.displayName)) { bad.displayName = "alias"; }
            if (form.displayName && !form.displayNameAck) { bad.displayNameAck = "ack"; }
            const p = form.passphrase;
            if (!p || p.length < 1) { bad.passphrase = "pass_empty"; } else if (p.length > MAX_PASS) { bad.passphrase = "pass_long"; }
            if (!bad.passphrase && !bases.same(p, form.confirm)) { bad.confirm = "pass_mismatch"; }
            if (form.duress && form.duress.length) {
                if (form.duress.length > MAX_PASS) { bad.duress = "pass_long"; } else if (bases.same(form.duress, p)) { bad.duress = "duress_same"; }
            }
            const max = Number(form.maxFailures);
            if (!(Number.isInteger(max) && max >= 0 && max <= 50)) { bad.maxFailures = "max"; }
        }
        return bad;
    };
    /* the body of POST /bases for a valid form */
    function createBody(form, role) {
        const flags = bases.flags(form, role);
        const body = { mode: form.mode, preset: form.preset, name: String(form.name).trim() };
        if (form.preset === "custom") { body.encrypted = flags.encrypted; body.sensitive = flags.sensitive; }
        if (form.owner) { body.owner = form.owner; }
        if (flags.encrypted) {
            body.passphrase = bases.b64(form.passphrase);
            body.maxFailures = Number(form.maxFailures);
            if (form.alias) { body.alias = form.alias; } else if (form.theme) { body.theme = form.theme; }
            if (form.displayName) { body.displayName = form.displayName; body.displayNameAck = true; }
            if (form.duress && form.duress.length) { body.duress = { passphrase: bases.b64(form.duress), action: form.duressAction === "wipe" ? "wipe" : "decoy" }; }
        }
        return body;
    }
    bases.create = function (form, role) {
        let body = null;
        try { body = createBody(form, role); } catch (e) { release(form.passphrase); release(form.confirm); release(form.duress); return Promise.reject(e); }
        release(form.passphrase);
        release(form.confirm);
        release(form.duress);
        return api.post("/bases", body).then(function (res) { body = null; return res.data; }, function (err) { body = null; throw err; });
    };

    /* ---------- Unlock, lock ---------- */
    bases.unlock = function (base, bytes, opts) {
        let body = null;
        try { body = { passphrase: bases.b64(bytes), readOnly: !!(opts && opts.readOnly) }; } finally { release(bytes); }
        return api.post("/bases/" + encodeURIComponent(base.id) + "/unlock", body).then(function (res) { body = null; return res.data; }, function (err) { body = null; throw err; });
    };
    /* an Open base has no passphrase: the picker asks the server to open it (read-only when asked) */
    bases.open = function (base, opts) {
        return api.post("/bases/" + encodeURIComponent(base.id) + "/open", { readOnly: !!(opts && opts.readOnly) }).then(function (res) { return res.data; });
    };
    bases.lock = function (base) {
        return api.post("/bases/" + encodeURIComponent(base.id) + "/lock", {}).then(function (res) { return res.data; });
    };

    /* ---------- The text of a refused call ---------- */
    bases.message = function (err, base) {
        const code = err && err.code ? err.code : "";
        const info = (err && err.info) || {};
        if (code === "install.wrong_passphrase") {
            return info.remaining === null || info.remaining === undefined ? XN.t("bases.err.wrong") : XN.i18n.tn("bases.err.wrong_left", Number(info.remaining));
        }
        const known = { "install.base_destroyed": "destroyed", "install.unlock_busy": "busy", "install.already_unlocked": "unlocked", "install.not_sealed": "not_sealed", "install.sealed": "sealed", "storage.base_locked": "in_use", "storage.not_sealed": "not_sealed",
            "install.level_refused": "refused", "install.base_exists": "exists", "install.invalid_level": "level", "install.invalid_alias": "alias",
            "install.invalid_passphrase": "pass_bad", "api.timeout": "timeout", "net.unreachable": "net", "storage.io": "io" }[code];
        if (known) { return XN.t("bases.err." + known, { name: base ? bases.label(base) : "" }); }
        return XN.t("bases.err.other", { status: err && err.status !== undefined ? err.status : 0 });
    };
})();
