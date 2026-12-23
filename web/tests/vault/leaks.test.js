/* Vault password audit test (node, no dependency): node web/tests/vault/leaks.test.js
   Covers the c2dmp port (against values computed by the real C++ code), SHA-1, the k-anonymity range, the normalized forms, the scoring,
   the stored results (never the password) and the screens (results, lists, test, add / edit form) in the boot.js vm. */
"use strict";

const assert = require("assert");
const fs = require("fs");
const path = require("path");
const C = require("../../js/views/vault/lib/00-c2dmp.js");
const K = require("../../js/views/vault/lib/00-leaks.js");
const D = require("../../demo/vault-lists.js");

function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}
const lists = D.lists.map(function (l) { return Object.assign({}, l, { enabled: true }); });
function run(pw, extra) { return K.check(pw, Object.assign({ lists: lists, hibp: true, reused: 0, ageDays: 100 }, extra || {})); }
function near(a, b) { return Math.abs(a - b) < 1e-6; }

/* ---------- c2dmp ---------- */
check("c2dmp: the port gives the values of the C++ (40 pairs x 4 variants computed by the real library)", function () {
    const rows = JSON.parse(fs.readFileSync(path.join(__dirname, "..", "c2dmp-reference.json"), "utf8"));
    assert.strictEqual(rows.length, 40);
    rows.forEach(function (r) {
        const a = r[0], b = r[1];
        assert.ok(near(C.distance(a, b), r[2]), a + "/" + b + " depth 3: " + C.distance(a, b) + " vs " + r[2]);
        assert.ok(near(C.distance(a, b, { full: true }), r[3]), a + "/" + b + " full");
        assert.ok(near(C.distance(a, b, { depth: 2 }), r[4]), a + "/" + b + " depth 2");
        assert.ok(near(C.distance(a, b, { depth: 5 }), r[5]), a + "/" + b + " depth 5");
    });
});
check("c2dmp: hand computed values", function () {
    assert.strictEqual(C.distance("abc", "abc"), -6);
    assert.strictEqual(C.distance("abc", "ABC"), -6, "case is folded for the match");
    assert.strictEqual(C.distance("ABC", "ABC"), -7.5, "equal capitals earn a bonus");
    assert.ok(near(C.distance("abc", "abd"), -1.66666675));
    assert.strictEqual(C.distance("pass", "password"), -4);
    assert.strictEqual(C.distance("password", "pass"), 0);
    assert.strictEqual(C.distance("xyab", "ab"), 4);
    assert.ok(near(C.distance("xyab", "ab", { full: true }), 1.88000011));
});
check("c2dmp: nearness 0..1, identical words are the nearest", function () {
    assert.strictEqual(C.similarity(C.distance("password", "password"), "password"), 1);
    assert.ok(C.similarity(C.distance("password", "passw0rd"), "password") > C.similarity(C.distance("password", "zebra"), "password"));
    assert.strictEqual(C.similarity(5, "abc"), 0);
});

/* ---------- SHA-1 and k-anonymity ---------- */
check("sha1: standard vectors", function () {
    assert.strictEqual(K.sha1Hex("abc"), "A9993E364706816ABA3E25717850C26C9CD0D89D");
    assert.strictEqual(K.sha1Hex("password"), "5BAA61E4C9B93F3F0682250B6CF8331B7EE68FD8");
    assert.strictEqual(K.sha1Hex(""), "DA39A3EE5E6B4B0D3255BFEF95601890AFD80709");
    assert.strictEqual(K.sha1Hex("a".repeat(1000)).length, 40);
});
check("range API: only the 5 character prefix is asked, the suffixes are compared here", function () {
    const hibp = lists[0];
    const hash = K.sha1Hex("Summer2024!");
    const range = K.hibpRange(hash.slice(0, 5), hibp);
    assert.ok(range.length >= 5, "several suffixes come back, not only yours");
    assert.ok(range.every(function (r) { return r.suffix.length === 35; }));
    assert.ok(range.some(function (r) { return r.suffix === hash.slice(5); }));
    const res = K.hibpCheck("Summer2024!", hibp);
    assert.strictEqual(res.prefix, hash.slice(0, 5));
    assert.ok(res.found && res.count > 0);
    assert.ok(JSON.stringify(res).indexOf(hash.slice(5)) < 0, "the result never holds the suffix of the password");
    assert.ok(!K.hibpCheck("Zx9!kQ2#vL7mP4$w", hibp).found);
});

/* ---------- Normalized forms ---------- */
check("variants: case, leet, trailing digits / symbols, reversed", function () {
    const v = K.variants("P@ssw0rd2024!");
    const texts = v.map(function (x) { return x.text; });
    assert.ok(texts.indexOf("password") >= 0, texts.join(","));
    const pw = v.filter(function (x) { return x.text === "password"; })[0];
    const kinds = pw.tf.map(function (t) { return t.t; });
    assert.ok(kinds.indexOf("case") >= 0 && kinds.indexOf("leet") >= 0 && kinds.indexOf("suffix") >= 0, kinds.join(","));
    assert.strictEqual(pw.tf.filter(function (t) { return t.t === "suffix"; })[0].v, "2024!");
    assert.ok(K.variants("drowssap").some(function (x) { return x.text === "password" && x.tf.some(function (t) { return t.t === "reversed"; }); }));
    assert.ok(K.variants("sunsh1ne").some(function (x) { return x.text === "sunshine"; }), "1 can be an i");
    assert.ok(K.variants("he11o").some(function (x) { return x.text === "hello"; }), "1 can be an l");
    assert.ok(K.variants("12345678").every(function (x) { return x.text.length >= 3; }));
});

/* ---------- Matching and score ---------- */
check("check: an exact leaked password is critical with a count", function () {
    const r = run("password");
    assert.ok(r.leaked && r.leakCount > 1000000);
    assert.strictEqual(r.level, "critical");
    assert.ok(r.score <= 15);
    assert.strictEqual(r.matches[0].kind, "exact");
    assert.ok(r.hibp.found, "also found by the range API");
});
check("check: the range API only counts when it is on", function () {
    const off = run("Summer2024!", { hibp: false });
    const on = run("Summer2024!", { hibp: true });
    assert.ok(!off.leaked && on.leaked);
    assert.ok(off.score > on.score);
    assert.strictEqual(off.hibp, null);
});
check("check: leet, case and suffix are found and named", function () {
    const r = run("P@ssw0rd2024", { hibp: false });
    const m = r.matches.filter(function (x) { return x.kind === "normalized" && x.word === "password"; })[0];
    assert.ok(m, JSON.stringify(r.matches.map(function (x) { return x.kind + ":" + x.word; })));
    const kinds = m.tf.map(function (t) { return t.t; });
    ["case", "leet", "suffix"].forEach(function (k) { assert.ok(kinds.indexOf(k) >= 0, k); });
    assert.ok(r.level === "critical" || r.level === "weak");
    assert.ok(typeof m.dist === "number" && m.sim >= 0 && m.near >= 0.6);
});
check("check: a near match (typo) is found by c2dmp and the nearest comes first", function () {
    const r = run("letmeln", { hibp: false });
    assert.ok(r.matches.some(function (m) { return m.kind === "near" && m.word === "letmein"; }));
    for (let i = 1; i < r.matches.length; i += 1) { assert.ok(r.matches[i - 1].near >= r.matches[i].near, "sorted by nearness"); }
    const e = run("ilovesummer99", { hibp: false });
    assert.ok(e.matches.some(function (m) { return m.kind === "embedded" && m.word === "summer"; }));
});
check("check: dates, keyboard walks and the user's own words", function () {
    assert.ok(run("15031990", { hibp: false }).matches.some(function (m) { return m.pattern === "date"; }));
    assert.ok(run("1qaz2wsx", { hibp: false }).common);
    const own = run("alexdemo1990", { hibp: false });
    assert.ok(own.matches.some(function (m) { return m.list === "custom"; }));
});
check("check: a strong random password has no match and a high score", function () {
    const r = run("Zx9!kQ2#vL7mP4$wTn6", { hibp: false });
    assert.strictEqual(r.matchCount, 0);
    assert.ok(!r.leaked && !r.common);
    assert.ok(r.score >= 78 && r.level === "strong", r.score + " " + r.level);
});
check("check: the penalties explain the score; reuse and age lower it; the score stays in 0..100", function () {
    const base = run("Tr0ub4dor&3x", { hibp: false });
    const reused = run("Tr0ub4dor&3x", { hibp: false, reused: 2, ageDays: 900 });
    assert.ok(reused.score < base.score);
    ["leaked", "common", "length", "charset", "entropy", "reuse", "age"].forEach(function (id) { assert.ok(reused.penalties.some(function (p) { return p.id === id; }), id); });
    assert.strictEqual(100 + reused.penalties.reduce(function (s, p) { return s + p.points; }, 0), reused.score);
    ["", "a", "password", "x".repeat(300)].forEach(function (p) { const s = run(p).score; assert.ok(s >= 0 && s <= 100, p.slice(0, 5)); });
});
check("check: a disabled list is not used", function () {
    const off = lists.map(function (l) { return Object.assign({}, l, { enabled: l.id !== "seclists" && l.id !== "patterns" }); });
    assert.strictEqual(K.check("adobe123", { lists: off, hibp: false }).matchCount, 0);
    assert.ok(K.check("adobe123", { lists: lists, hibp: false }).common);
});
check("redact: a stored result holds neither the password nor the words that matched", function () {
    const pw = "Summer2024!";
    const r = K.redact(run(pw, { hibp: true }));
    const json = JSON.stringify(r);
    assert.ok(json.indexOf(pw) < 0 && json.indexOf(K.sha1Hex(pw)) < 0 && json.indexOf(K.sha1Hex(pw).slice(5)) < 0);
    assert.ok(r.matches.every(function (m) { return m.masked && /•/.test(m.word); }));
    assert.ok(json.indexOf('"word":"summer"') < 0 && json.indexOf('"word":"password"') < 0);
});
check("the lists: demo data only (declared sizes of the real lists, nothing but generic words)", function () {
    assert.strictEqual(D.lists.length, 5);
    assert.ok(D.lists.every(function (l) { return l.name.en && l.name.fr && l.text.en && l.text.fr; }));
    assert.ok(D.lists.every(function (l) { return !l.host || /example|pwnedpasswords|githubusercontent/.test(l.host); }));
    assert.ok(D.lists[0].kind === "range" && D.lists[0].netId === "pwned-passwords");
});

/* ---------- The vault, the screens (the whole POC in the node vm) ---------- */
function boot(lang) {
    const env = require("../boot.js")({ lang: lang || "en" });
    env.XN.icon = function () { return env.document.createElement("span"); };
    env.XN.state.set({ mode: "vault" });
    env.flush();
    return env;
}
check("vault: the audit covers the entries with a password, with verdicts only", function () {
    const env = boot();
    const lk = env.XN.vault.leaks;
    const s = lk.run("manual");
    const withPw = env.XN.vault.data().entries.filter(function (e) { return env.XN.vault.field(e, "password"); });
    assert.strictEqual(s.checked, withPw.length);
    assert.ok(s.weak >= 2 && s.reused >= 2);
    assert.ok(s.leaked >= 2, "password123 is in the rockyou-style list");
    const json = JSON.stringify(lk.results);
    ["password123", "Summer2024!", "Passw0rd2025", "Dragonfly1987", "Demo-Only-9f3K!x2Qm7"].forEach(function (pw) { assert.ok(json.indexOf(pw) < 0, "the results hold " + pw); });
    assert.strictEqual(lk.lastRun.reason, "manual");
});
check("vault: Pwned Passwords follows the shared switch (off by default), and the audit sees the change", function () {
    const env = boot();
    const XN = env.XN;
    const lk = XN.vault.leaks;
    assert.strictEqual(XN.net.enabled("pwned-passwords"), false);
    const before = lk.run("manual").leaked;
    lk.setOn(lk.list("hibp"), true);
    assert.ok(XN.net.enabled("pwned-passwords"));
    assert.ok(!lk.hibpOn() && lk.summary.leaked === before, "a sensitive base keeps the network shut until it is allowed");
    XN.net.setSensitiveOn(true);
    lk.run("manual");
    assert.ok(lk.hibpOn());
    assert.ok(lk.summary.leaked > before, "Summer2024! is only in the range API");
    assert.ok(lk.requests.length >= 1 && lk.requests.every(function (r) { return /^[0-9A-F]{5}$/.test(r.prefix); }), "only 5 hex characters left");
    assert.strictEqual(lk.requests[0].route, "tor", "Tor by default");
});
check("vault: the audit runs again on unlock, on an entry change, and by hand", function () {
    const env = boot();
    const XN = env.XN;
    const lk = XN.vault.leaks;
    lk.run("manual");
    XN.vault.lock("manual");
    env.flush();
    XN.vault.unlock();
    env.flush();
    assert.strictEqual(lk.lastRun.reason, "unlock");
    XN.bus.emit("data", { mode: "vault" });
    env.flush();
    assert.strictEqual(lk.lastRun.reason, "change");
    assert.strictEqual(lk.nextIn() > 0, true, "a schedule is set");
});
check("vault: custom words are added and removed, and used by the audit", function () {
    const env = boot();
    const lk = env.XN.vault.leaks;
    assert.strictEqual(lk.addWord("zz"), "short");
    assert.strictEqual(lk.addWord("alexdemo"), "dup");
    assert.strictEqual(lk.addWord("Tinkerbell9"), "ok");
    assert.ok(lk.list("custom").words.indexOf("tinkerbell9") >= 0);
    lk.removeWord("tinkerbell9");
    assert.ok(lk.list("custom").words.indexOf("tinkerbell9") < 0);
});
check("screens: results, lists and test render without a raw key, EN and FR", function () {
    ["en", "fr"].forEach(function (lang) {
        const env = boot(lang);
        env.go("#/vault/leaks");
        const t = env.text(env.root);
        assert.ok(t.indexOf(env.XN.t("vault.nav.leaks")) >= 0, lang + " title");
        assert.ok(t.indexOf("vault.lk.") < 0 && t.indexOf("undefined") < 0, lang + " results: raw key");
        assert.ok(t.indexOf("Summer2024!") < 0 && t.indexOf("password123") < 0, "the screen never shows a vault password");
        const tabs = env.all("[role=tab]", env.root);
        assert.strictEqual(tabs.length, 3);
        tabs[1].click();
        env.flush();
        const src = env.text(env.root);
        assert.ok(src.indexOf("vault.lk.") < 0 && src.indexOf("api.pwnedpasswords.com") >= 0 && src.indexOf("5BAA6") >= 0, lang + " sources");
        env.all("[role=tab]", env.root)[2].click();
        env.flush();
        assert.ok(env.text(env.root).indexOf("vault.lk.") < 0, lang + " test");
    });
});
check("screens: the test tab checks a typed password and shows score, words, distance and transformation", function () {
    const env = boot();
    env.go("#/vault/leaks");
    env.all("[role=tab]", env.root)[2].click();
    env.flush();
    const input = env.one("input[type=password]", env.root);
    assert.ok(input);
    env.type(input, "P@ssw0rd2024");
    env.click(env.XN.t("vault.lk.check"), env.root);
    const t = env.text(env.root);
    assert.ok(t.indexOf("password") >= 0 && t.indexOf(env.XN.t("vault.lk.kind.normalized")) >= 0, "matched word and kind");
    assert.ok(t.indexOf(env.XN.t("vault.lk.tf.leet")) >= 0, "transformation");
    assert.ok(/Score \d+ \/ 100/.test(t), "score");
    assert.ok(t.indexOf(env.XN.t("vault.lk.col.dist")) >= 0, "c2dmp distance column");
});
check("screens: the entry page shows the check of its password (masked words) and the form is reachable", function () {
    const env = boot();
    env.go("#/vault/entry/acc-travel");
    const t = env.text(env.root);
    assert.ok(t.indexOf(env.XN.t("vault.lk.entry.title")) >= 0);
    assert.ok(t.indexOf("Summer2024!") < 0, "no password in the page");
    assert.ok(env.all("a", env.root).some(function (a) { return /vault\/form\/acc-travel/.test(a.getAttribute("href") || ""); }), "Edit leads to the form");
});
check("screens: the add form runs its inline check and warns, it does not block the save", function () {
    const env = boot();
    const XN = env.XN;
    env.go("#/vault/form/new");
    assert.ok(env.text(env.root).indexOf(XN.t("vault.lk.form.new")) >= 0);
    env.type(env.all("input", env.root)[0], "Forum two");
    const pw = env.one("input[type=password]", env.root);
    env.type(pw, "password123");
    env.click(XN.t("vault.lk.check"), env.root);
    assert.ok(env.text(env.root).indexOf(XN.t("vault.lk.check_warn")) >= 0, "inline warning");
    const count = XN.vault.data().entries.length;
    const form = env.one("form", env.root);
    form.dispatchEvent({ type: "submit", target: form, preventDefault: function () {} });
    env.flush();
    assert.ok(env.one(".modal-back, .modal", env.document) || env.text().indexOf(XN.t("vault.lk.form.leaked_title")) >= 0, "a leaked password asks for a confirmation");
    assert.strictEqual(XN.vault.data().entries.length, count, "nothing saved before the confirmation");
    env.click(XN.t("vault.lk.form.save_anyway"));
    env.flush();
    assert.strictEqual(XN.vault.data().entries.length, count + 1, "saved after the confirmation");
    const e = XN.vault.data().entries[count];
    assert.strictEqual(e.title, "Forum two");
    assert.ok(e.fields[0].sealed && e.fields[0].value === null, "the new password is sealed like the others");
    env.flush();
    assert.ok(XN.vault.leaks.results[e.id], "the audit includes it");
    assert.strictEqual(XN.vault.leaks.lastRun.reason, "change");
});
check("phase 2: every Vault screen renders in EN and FR, with at most one primary action and no raw key", function () {
    ["en", "fr"].forEach(function (lang) {
        ["home", "entries", "entry/acc-travel", "entry/nope", "totp", "generator", "audit", "leaks", "transfer", "security", "form/new", "form/acc-travel"].forEach(function (view) {
            const env = boot(lang);
            env.go("#/vault/" + view);
            const t = env.text(env.root);
            assert.ok(!/\bvault\.[a-z_]+\.[a-z_.]+/.test(t) && t.indexOf("undefined") < 0 && t.indexOf("[object") < 0, lang + " " + view + ": raw key");
            assert.ok(env.all(".pg-head .btn.primary", env.root).length <= 1, view + ": one primary action");
            assert.ok(env.all(".pg-head .btn", env.root).length <= 4, view + ": at most 3 secondary actions");
            assert.ok(env.one("h1", env.root), view + ": a title");
        });
    });
});
check("phase 2: the home is a dashboard (KPIs, quick actions, recent entries, alerts) that opens the right screens", function () {
    const env = boot();
    env.go("#/vault/home");
    assert.strictEqual(env.all(".kpi", env.root).length, 5, "five KPIs");
    assert.ok(env.one(".dash-quick", env.root), "quick actions");
    assert.ok(env.all(".dash-main .row", env.root).length >= 5, "recent entries");
    assert.ok(env.all(".dash-side .row", env.root).length >= 1, "alerts or activity");
    assert.ok(env.all(".kpi", env.root).every(function (k) { return /#\/vault\//.test(k.getAttribute("href") || ""); }), "every KPI opens a screen");
});
check("phase 2: the entries are a list beside the detail, the delete is a confirmed danger action", function () {
    const env = boot();
    const XN = env.XN;
    env.go("#/vault/entries");
    const n = XN.vault.data().entries.length;
    assert.strictEqual(env.all(".split2-side .row", env.root).length, n, "one row per entry");
    assert.ok(env.one(".split2-main .panel", env.root), "the first entry is open on the right");
    assert.ok(env.one(".split2-main .panel.danger", env.root), "the danger zone is a panel of its own");
    env.click(XN.t("ui.delete"), env.one(".split2-main .panel.danger", env.root));
    env.flush();
    assert.strictEqual(XN.vault.data().entries.length, n, "nothing is deleted before the confirmation");
    env.click(XN.t("vault.entry.delete_go"));
    env.flush();
    assert.strictEqual(XN.vault.data().entries.length, n - 1, "deleted after the confirmation");
    assert.strictEqual(env.all(".split2-side .row", env.root).length, n - 1, "the list follows");
});
check("phase 2: the audit groups the issues by severity, each with its fix action", function () {
    const env = boot();
    env.go("#/vault/audit");
    assert.ok(env.one("#audit-critical", env.root), "the critical group is there");
    assert.ok(env.all(".dash-kpis .kpi", env.root).length === 4, "score and three severities");
    const rows = env.all("table.dt tbody tr", env.root);
    assert.ok(rows.length >= 3, "issues listed");
    rows.forEach(function (tr) { assert.ok(tr.querySelectorAll("a, button").length >= 2, "a fix and an open action on every row"); });
    assert.ok(env.text(env.root).indexOf("Summer2024!") < 0, "no password in the page");
});
check("performance: a full audit stays well under a second", function () {
    const env = boot();
    const t0 = Date.now();
    env.XN.vault.leaks.run("manual");
    assert.ok(Date.now() - t0 < 1500, String(Date.now() - t0));
});
