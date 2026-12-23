/* Vault pure logic test (node, no dependency): node web/tests/vault/vault.test.js
   Covers the strength / reuse / generator / fake TOTP / audit / import / export policy / search docs of js/views/vault/lib/00-logic.js. */
"use strict";

const assert = require("assert");
const fs = require("fs");
const path = require("path");
const V = require("../../js/views/vault/lib/00-logic.js");

function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}
/* deterministic "random" source for the generators */
function seeded(seed) { const r = V.rng(seed); return function (n) { return Math.floor(r() * n); }; }

/* ---------- strength ---------- */
check("strength: common passwords are very weak", function () {
    ["password123", "admin", "123456", "Qwerty", "welcome"].forEach(function (p) { assert.ok(V.strength(p).score <= 1, p); });
    assert.ok(V.strength("password123").issues.indexOf("common") >= 0);
});
check("strength: a long random password is excellent", function () {
    const s = V.strength("Demo-Only-9f3K!x2Qm7");
    assert.ok(s.score >= 3 && s.bits >= 60, JSON.stringify(s));
});
check("strength: words joined by a separator count as words", function () {
    assert.ok(V.strength("welcome-guest-demo").bits < 50);
    assert.ok(V.strength("Stream-Demo-8812").bits < 60);
});
check("strength: repeats and sequences are penalised", function () {
    assert.ok(V.entropyOf("aaaaaaaaaaaa") < V.entropyOf("kqzvxwmpyjtb"));
    assert.ok(V.entropyOf("abcd1234efgh") < V.entropyOf("xqzv7348mbwk"));
});
check("strength: score grows with the length", function () {
    assert.ok(V.strength("xK9#mQ2$").bits < V.strength("xK9#mQ2$vL7!pR4&").bits);
});
check("crackTime: units grow with the entropy", function () {
    assert.strictEqual(V.crackTime(10).unit, "instant");
    assert.strictEqual(V.crackTime(200).unit, "forever");
    assert.strictEqual(V.crackTime(60).unit, "years");
    assert.ok(V.crackTime(40).n >= 1 && ["seconds", "minutes"].indexOf(V.crackTime(40).unit) >= 0, JSON.stringify(V.crackTime(40)));
});

/* ---------- reuse and audit ---------- */
check("reuse: same signature in 2+ entries", function () {
    const groups = V.findReuse([{ id: "a", sig: "1" }, { id: "b", sig: "1" }, { id: "c", sig: "2" }, { id: "d", sig: null }]);
    assert.deepStrictEqual(groups, [{ sig: "1", ids: ["a", "b"] }]);
});
check("expiryState: expired, soon, ok, none", function () {
    assert.strictEqual(V.expiryState("2026-11-10", "2026-12-02").state, "expired");
    assert.strictEqual(V.expiryState("2026-12-20", "2026-12-02").state, "soon");
    assert.strictEqual(V.expiryState("2028-03-03", "2026-12-02").state, "ok");
    assert.strictEqual(V.expiryState(undefined, "2026-12-02").state, "none");
    assert.strictEqual(V.expiryState("2026-11-10", "2026-12-02").days, -22);
});
check("rotation reminder", function () {
    assert.strictEqual(V.rotation("2026-05-01", 90, "2026-12-02").state, "overdue");
    assert.strictEqual(V.rotation("2026-06-18", 365, "2026-12-02").state, "ok");
    assert.strictEqual(V.rotation("2026-06-18", 0, "2026-12-02").state, "none");
});
check("audit: weak, reused, old, expired, soon, rotation", function () {
    const items = [
        { id: "a", updated: "2026-09-01", pw: { score: 4, bits: 90, sig: "x" } },
        { id: "b", updated: "2026-09-01", pw: { score: 4, bits: 90, sig: "x" } },
        { id: "c", updated: "2024-01-01", pw: { score: 0, bits: 10, sig: "y" } },
        { id: "d", updated: "2026-05-01", expires: "2026-11-10", rotateEvery: 90, pw: null },
        { id: "e", updated: "2026-11-01", expires: "2026-12-20", pw: null },
    ];
    const r = V.audit(items, "2026-12-02");
    assert.deepStrictEqual(r.weak.map(function (x) { return x.id; }), ["c"]);
    assert.deepStrictEqual(r.reused.map(function (x) { return x.id; }), ["a", "b"]);
    assert.deepStrictEqual(r.old.map(function (x) { return x.id; }), ["c"]);
    assert.deepStrictEqual(r.expired.map(function (x) { return x.id; }), ["d"]);
    assert.deepStrictEqual(r.soon.map(function (x) { return x.id; }), ["e"]);
    assert.deepStrictEqual(r.rotation.map(function (x) { return x.id; }), ["d"]);
    assert.ok(r.score < 100 && r.score >= 0);
    assert.strictEqual(V.audit([], "2026-12-02").score, 100);
});

/* ---------- generators ---------- */
check("password: custom set, exclusions and minimum counts", function () {
    for (let i = 0; i < 20; i += 1) {
        const out = V.generatePassword({ length: 24, symbols: false, custom: true, customSet: "€£¥", exclude: "abc", min: { digits: 5, custom: 3 } }, seeded("c" + i));
        assert.strictEqual(out.length, 24);
        assert.ok(!/[abc]/.test(out), out);
        assert.ok((out.match(/[0-9]/g) || []).length >= 5, out);
        assert.ok((out.match(/[€£¥]/g) || []).length >= 3, out);
    }
});
check("password: no repeated characters caps the length, minimums raise it", function () {
    const capped = { length: 40, upper: false, digits: true, lower: false, symbols: false, noRepeat: true };
    assert.deepStrictEqual(V.passwordPlan(capped).warnings, ["repeat_capped"]);
    const out = V.generatePassword(capped, seeded("n"));
    assert.strictEqual(out.length, 10);
    assert.strictEqual(new Set(out).size, 10);
    const raised = V.passwordPlan({ length: 8, min: { lower: 4, upper: 4, digits: 4, symbols: 4 } });
    assert.strictEqual(raised.length, 16);
    assert.deepStrictEqual(raised.warnings, ["min_raised"]);
    assert.strictEqual(V.generatePassword({ length: 128 }, seeded("l")).length, 128);
    assert.deepStrictEqual(V.passwordPlan({ exclude: V.SETS.lower, upper: false, digits: false, symbols: false }).warnings, ["empty"]);
    assert.strictEqual(V.generatePassword({ exclude: V.SETS.lower, upper: false, digits: false, symbols: false }), "");
});
check("pin: length, no repeats, runs refused", function () {
    assert.ok(V.isTrivialPin("9123") && V.isTrivialPin("5550") && V.isTrivialPin("3210") && !V.isTrivialPin("2580"));
    for (let i = 0; i < 30; i += 1) {
        const pin = V.generatePin({ length: 6, noRepeat: true }, seeded("p" + i));
        assert.ok(/^[0-9]{6}$/.test(pin) && new Set(pin).size === 6 && !V.isTrivialPin(pin), pin);
    }
    assert.strictEqual(V.normalizePinOptions({ length: 30, noRepeat: true }).length, 10);
});
check("pronounceable: alternation, digits, entropy; one entry point for the modes and presets", function () {
    const out = V.generatePronounceable({ length: 12, digits: 2 }, seeded("s"));
    assert.ok(/^[A-Z]([aeiou][bdfghjklmnprstvz])*[aeiou]?[0-9]{2}$/.test(out), out);
    assert.strictEqual(out.length, 12);
    assert.ok(V.pronounceableEntropy({ length: 12, digits: 2 }) < V.passwordEntropy({ length: 12 }));
    V.PRESETS.forEach(function (p) {
        assert.ok(V.GEN_MODES.indexOf(p.mode) >= 0, p.id);
        assert.ok(V.generate(p.mode, p.options, seeded(p.id)).length >= 4, p.id);
        assert.ok(V.generatorEntropy(p.mode, p.options) > 0, p.id);
    });
});
check("password: length, clamping and at least one char of each set", function () {
    for (let seed = 1; seed <= 40; seed += 1) {
        const pw = V.generatePassword({ length: 12 }, seeded(seed));
        assert.strictEqual(pw.length, 12);
        assert.ok(/[a-z]/.test(pw) && /[A-Z]/.test(pw) && /[0-9]/.test(pw) && /[^A-Za-z0-9]/.test(pw), pw);
    }
    assert.strictEqual(V.generatePassword({ length: 1 }, seeded(1)).length, 4);
    assert.strictEqual(V.generatePassword({ length: 999 }, seeded(1)).length, 128);
});
check("password: only the chosen sets, and at least one set always", function () {
    assert.ok(/^[0-9]{16}$/.test(V.generatePassword({ length: 16, lower: false, upper: false, digits: true, symbols: false }, seeded(3))));
    assert.ok(/^[a-z]{16}$/.test(V.generatePassword({ length: 16, lower: false, upper: false, digits: false, symbols: false }, seeded(3))));
});
check("password: avoid ambiguous characters", function () {
    for (let seed = 1; seed <= 60; seed += 1) {
        const pw = V.generatePassword({ length: 40, avoidAmbiguous: true }, seeded(seed));
        assert.ok(!/[O0oIl1|]/.test(pw), pw);
    }
});
check("password: entropy = length x log2(pool)", function () {
    assert.strictEqual(V.passwordEntropy({ length: 10, lower: false, upper: false, digits: true, symbols: false }), Math.round(10 * Math.log2(10) * 10) / 10);
    assert.ok(V.passwordEntropy({ length: 20, avoidAmbiguous: true }) < V.passwordEntropy({ length: 20 }));
});
check("passphrase: words, separator, entropy", function () {
    const p = V.generatePassphrase({ words: 5, separator: "-" }, seeded(9));
    assert.strictEqual(p.split("-").length, 5);
    assert.ok(p.split("-").every(function (w) { return V.WORDS.indexOf(w) >= 0; }));
    assert.strictEqual(V.generatePassphrase({ words: 4, separator: "" }, seeded(1)).match(/[a-z]+/)[0].length > 4, true);
    assert.strictEqual(V.normalizePassphraseOptions({ words: 99 }).words, 12);
    assert.strictEqual(V.normalizePassphraseOptions({ words: 1 }).words, 3);
    assert.ok(V.passphraseEntropy({ words: 6 }) > V.passphraseEntropy({ words: 4 }));
    assert.ok(/^[A-Z]/.test(V.generatePassphrase({ words: 3, capitalize: true }, seeded(5))));
    assert.ok(/-\d{1,2}$/.test(V.generatePassphrase({ words: 3, number: true }, seeded(5))));
});
check("word list: big enough and without duplicates", function () {
    assert.ok(V.WORDS.length >= 256, String(V.WORDS.length));
    assert.strictEqual(new Set(V.WORDS).size, V.WORDS.length);
    assert.ok(V.WORDS.every(function (w) { return /^[a-z]{3,6}$/.test(w); }));
});
check("secureInt stays in range", function () {
    for (let i = 0; i < 200; i += 1) { const n = V.secureInt(7); assert.ok(n >= 0 && n < 7); }
});

/* ---------- fake TOTP ---------- */
check("totp: deterministic, digits, changes with the step", function () {
    const t = Date.UTC(2026, 11, 2, 9, 0, 0);
    const a = V.totp("JBSWY3DPEHPK3PXP", t);
    assert.strictEqual(a.code, V.totp("JBSWY3DPEHPK3PXP", t).code);
    assert.strictEqual(a.code.length, 6);
    assert.ok(/^\d{6}$/.test(a.code));
    assert.notStrictEqual(a.code, V.totp("JBSWY3DPEHPK3PXP", t + 30000).code);
    assert.notStrictEqual(a.code, V.totp("GEZDGNBVGY3TQOJQ", t).code);
    assert.strictEqual(V.totp("ORUGS4ZANFZSAYJA", t, { digits: 8 }).code.length, 8);
});
check("totp: same code inside one 30 s window, remaining counts down", function () {
    const t0 = Date.UTC(2026, 11, 2, 9, 0, 0);
    const a = V.totp("ABC", t0 + 1000);
    const b = V.totp("ABC", t0 + 29000);
    assert.strictEqual(a.code, b.code);
    assert.strictEqual(a.remaining, 29);
    assert.strictEqual(b.remaining, 1);
    assert.ok(a.fraction < b.fraction);
    assert.notStrictEqual(a.code, V.totp("ABC", t0 + 30000).code);
});
check("totp: accepts bytes like a string", function () {
    assert.strictEqual(V.totp(new Uint8Array([65, 66, 67]), 0).code, V.totp("ABC", 0).code);
    assert.strictEqual(V.groupCode("123456"), "123 456");
    assert.strictEqual(V.groupCode("12345678"), "1234 5678");
});

/* ---------- cards ---------- */
check("card: luhn, brand, grouping", function () {
    assert.strictEqual(V.luhn("4111 1111 1111 1111"), true);
    assert.strictEqual(V.luhn("4111 1111 1111 1112"), false);
    assert.strictEqual(V.cardBrand("4111111111111111"), "Visa");
    assert.strictEqual(V.cardBrand("5555555555554444"), "Mastercard");
    assert.strictEqual(V.cardBrand("378282246310005"), "Amex");
    assert.strictEqual(V.groupCard("4111111111111111"), "4111 1111 1111 1111");
});

/* ---------- key art ---------- */
check("randomart: size, start / end marks, deterministic", function () {
    const art = V.randomart("SHA256:EXAMPLE");
    assert.strictEqual(art.length, 9);
    assert.ok(art.every(function (r) { return r.length === 17; }));
    assert.ok(art.join("").indexOf("S") >= 0 && art.join("").indexOf("E") >= 0);
    assert.deepStrictEqual(art, V.randomart("SHA256:EXAMPLE"));
    assert.notDeepStrictEqual(art, V.randomart("SHA256:OTHER"));
});
check("qrLike: finder squares, timing line, deterministic", function () {
    const m = V.qrLike("WIFI:T:WPA;S:x;P:y;;", 25);
    assert.strictEqual(m.length, 25);
    assert.strictEqual(m[0][0], true);
    assert.strictEqual(m[3][3], true);
    assert.strictEqual(m[1][1], false);
    assert.strictEqual(m[0][24], true);
    assert.strictEqual(m[24][0], true);
    assert.deepStrictEqual(m, V.qrLike("WIFI:T:WPA;S:x;P:y;;", 25));
    assert.notDeepStrictEqual(m, V.qrLike("WIFI:T:WPA;S:x;P:z;;", 25));
});

/* ---------- import ---------- */
check("csv: header guess, a target once", function () {
    assert.deepStrictEqual(V.csvGuess(["Name", "URL", "Username", "Password", "Notes", "Folder", "Weird"]), ["title", "url", "login", "password", "notes", "folder", "ignore"]);
    assert.deepStrictEqual(V.csvGuess(["login_uri", "login_username", "login_password", "login_totp"]), ["url", "login", "password", "totp"]);
    assert.deepStrictEqual(V.csvGuess(["user", "username"]), ["login", "ignore"]);
});
check("duplicates: same site + login, or same title + login", function () {
    const existing = [{ id: "e1", title: "Mailbox (main)", user: "alex.demo@example.org", url: "https://mail.example.org" }, { id: "e2", title: "Router", user: "admin", url: "" }];
    const found = V.findDuplicates([
        { title: "Mail", login: "ALEX.demo@example.org", url: "http://www.mail.example.org/login" },
        { title: "Router", login: "admin", url: "" },
        { title: "New thing", login: "x", url: "https://new.example.net" },
    ], existing);
    assert.deepStrictEqual(found.map(function (f) { return f.dupOf; }), ["e1", "e2", null]);
    assert.strictEqual(found[0].reason, "site_login");
    assert.strictEqual(found[1].reason, "title");
    assert.strictEqual(V.hostOf("https://www.Example.org/a?b"), "example.org");
});

/* ---------- export policy ---------- */
check("export policy: clear text is a danger, only sealed by a password on a sensitive base", function () {
    assert.deepStrictEqual(V.exportPolicy("kdbx", { sensitive: true }), { allowed: true, clear: false, confirmations: 1, password: false });
    assert.deepStrictEqual(V.exportPolicy("csv", { sensitive: false }), { allowed: true, clear: true, confirmations: 2, password: false });
    assert.deepStrictEqual(V.exportPolicy("1pux", { sensitive: true }), { allowed: true, clear: true, confirmations: 0, password: true });
    assert.strictEqual(V.exportPolicy("nope", {}).allowed, false);
    assert.strictEqual(V.EXPORT_FORMATS.map(function (f) { return f.id; }).join(), "kdbx,bitwarden-enc,bitwarden-json,1pux,proton,csv,xnote");
});
check("export text: the real shapes, a placeholder instead of every password", function () {
    const rows = [{ title: "Mail \"main\"", type: "account", folder: "Accounts", url: "https://mail.example.org", user: "alex.demo@example.org", note: "line one\nline two", favorite: true, password: "never-written" },
        { title: "Plan", type: "note", folder: "Accounts", url: "", user: "", note: "", favorite: false }];
    const csv = V.exportText("csv", rows);
    assert.ok(csv.indexOf("\"folder\",\"type\",\"title\"") === 0 && csv.indexOf("\"Mail \"\"main\"\"\"") > 0);
    const bw = JSON.parse(V.exportText("bitwarden-json", rows));
    assert.ok(bw.encrypted === false && bw.folders.length === 1 && bw.items[0].type === 1 && bw.items[1].type === 2 && bw.items[1].folderId === bw.folders[0].id);
    assert.strictEqual(bw.items[0].login.password, V.NO_SECRET);
    const proton = JSON.parse(V.exportText("proton", rows));
    assert.strictEqual(proton.vaults["vault-1"].items[0].data.content.password, V.NO_SECRET);
    [csv, V.exportText("bitwarden-json", rows), V.exportText("proton", rows)].forEach(function (text) { assert.ok(text.indexOf("never-written") < 0); });
    ["kdbx", "bitwarden-enc", "1pux", "xnote"].forEach(function (id) { assert.strictEqual(V.exportText(id, rows), null, id); });
    V.EXPORT_FORMATS.forEach(function (f) { assert.strictEqual(V.exportText(f.id, rows) !== null, f.real, f.id); });
});

/* ---------- search: never a secret value ---------- */
check("search docs: titles, sites, logins and tags only, no secret value anywhere", function () {
    const sandbox = { XN: { i18n: { register: function () {} }, data: { register: function (m, set) { sandbox.set = set; } }, search: { register: function () {} }, router: { href: function () { return "#"; } }, t: function (k) { return k; } } };
    const src = fs.readFileSync(path.join(__dirname, "..", "..", "demo", "vault.js"), "utf8");
    require("vm").runInNewContext(src, { window: sandbox, console: console });
    const set = sandbox.set;
    assert.ok(set.entries.length >= 26);
    const docs = V.searchDocs(set.entries, set.folders, { href: function (id) { return "#/vault/entry/" + id; }, icon: function () { return "key"; }, typeLabel: function (t) { return t; }, pick: function (v) { return v.en; } });
    assert.strictEqual(docs.length, set.entries.length);
    const blob = JSON.stringify(docs);
    let secrets = 0;
    set.entries.forEach(function (e) {
        e.fields.filter(function (f) { return f.secret && f.value.length >= 8; }).forEach(function (f) { secrets += 1; assert.ok(blob.indexOf(f.value) < 0, "secret indexed: " + e.id + "." + f.key); });
        if (e.totp) { assert.ok(blob.indexOf(e.totp.secret) < 0, "totp seed indexed: " + e.id); }
    });
    assert.ok(secrets > 20);
    docs.forEach(function (d) { assert.deepStrictEqual(Object.keys(d.fields).sort(), ["alias", "subtitle"]); });
    assert.ok(docs.some(function (d) { return d.fields.alias.indexOf("mail.example.org") >= 0; }));
});
check("the data file itself never indexes a secret", function () {
    /* the provider registered by data/vault.js (if still there) is replaced by the model; both must be clean */
    const src = fs.readFileSync(path.join(__dirname, "..", "..", "js", "views", "vault", "lib", "02-model.js"), "utf8");
    assert.ok(/XN\.search\.register\("vault"/.test(src));
    assert.ok(!/fields:\s*\{[^}]*body/.test(src.split("XN.search.register(\"vault\"")[1].split("}")[0]));
});

/* ---------- lock overlay language (the whole POC in a node vm with the tiny DOM of boot.js) ---------- */
check("lock overlay: locked in EN, switching to FR redraws it in French", function () {
    const env = require("../boot.js")({ lang: "en" });
    const XN = env.XN;
    XN.icon = function () { return env.document.createElement("span"); }; // the stub does not parse the SVG markup of the icons
    XN.state.set({ mode: "vault" });
    env.flush();
    XN.vault.lock("manual");
    env.flush();
    const before = env.one("#vaultLock");
    assert.ok(before, "the lock overlay is shown");
    assert.ok(before.textContent.indexOf(XN.t("vault.lock.title")) >= 0, "EN text first");
    const en = XN.t("vault.lock.title");
    XN.state.set({ lang: "fr" });
    env.flush();
    const after = env.one("#vaultLock");
    assert.ok(after, "the overlay is still shown");
    XN.i18n.set("fr");
    const fr = XN.t("vault.lock.title");
    assert.notStrictEqual(en, fr);
    assert.ok(after.textContent.indexOf(fr) >= 0 && after.textContent.indexOf(en) < 0, "overlay text: " + after.textContent.slice(0, 80));
});
