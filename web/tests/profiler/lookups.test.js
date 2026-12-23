/* Profiler Lookups logic test (node, no dependency): node web/tests/profiler/lookups.test.js
   Loads demo/net.js, demo/profiler.js and js/views/profiler/lib/00-lookups-lib.js in a vm with a stubbed window.XN, then checks the seed
   guessing, the policy on a sensitive base, the "what is sent" preview, the fixed fake answers, the simulated run (synchronous timer, cancel,
   XN.net.addRun), the findings inbox (accept as a field / entity / relation, edit, reject, restore, evidence) and the palette / search hooks. */
"use strict";

const assert = require("assert");
const fs = require("fs");
const path = require("path");
const vm = require("vm");

const ROOT = path.join(__dirname, "..", "..", "js");
const registry = {};
const prefs = { level: "open", custom: { encrypted: false, sensitive: false } };
const events = [];
const XN = {
    data: { register: function (k, v) { registry[k] = v; }, get: function (k) { return registry[k]; } },
    i18n: { register: function () {}, pick: function (v) { return v && typeof v === "object" ? v.en : v; } },
    search: { register: function () {} },
    t: function (k) { return k; },
    util: { today: function () { return "2026-12-02"; } },
    bus: { emit: function (name) { events.push(name); } },
    state: {
        get: function (k) { return prefs[k]; },
        set: function (p) { Object.keys(p).forEach(function (k) { prefs[k] = p[k]; }); },
        flags: function () { return { encrypted: prefs.level !== "open", sensitive: prefs.level !== "open" }; },
    },
};
const win = { XN: XN };
win.window = win;
const context = vm.createContext(win);
["../demo/net.js", "../demo/profiler.js", "views/profiler/lib/00-lookups-lib.js"].forEach(function (f) {
    vm.runInContext(fs.readFileSync(path.join(ROOT, f), "utf8"), context, { filename: f });
});
const lk = XN.profiler.lookups;
const net = XN.net;

function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}
/* a fresh copy of the demo case (the library adds findings and sources to it) */
function fresh() { return JSON.parse(JSON.stringify(registry.profiler)); }
/* a timer that runs at once: the whole run happens inside lk.start */
function syncTimer(fn) { fn(); return 0; }
function level(l) { prefs.level = l; }

/* ---------- seed guessing ---------- */
check("guess: email, phone, domain, ip, username, image, place, company, person", function () {
    const t = function (text) { const g = lk.guess(text); return g ? g.type : null; };
    assert.strictEqual(t("anna@heron-logistics.example"), "email");
    assert.strictEqual(t("+44 20 7946 0158"), "phone");
    assert.strictEqual(t("555-0142"), "phone");
    assert.strictEqual(t("heron-logistics.example"), "domain");
    assert.strictEqual(t("192.0.2.17"), "ip");
    assert.strictEqual(t("2001:db8::1"), "ip");
    assert.strictEqual(t("@harbour_fox"), "username");
    assert.strictEqual(t("harbour_fox"), "username");
    assert.strictEqual(t("dock-photo.jpg"), "image");
    assert.strictEqual(t("Port Alder, Example Coast"), "place");
    assert.strictEqual(t("Heron Logistics Ltd"), "company");
    assert.strictEqual(t("Elena Voss"), "person");
    assert.strictEqual(t("a"), null);
    assert.strictEqual(t(""), null);
    assert.strictEqual(lk.guess("@harbour_fox").value, "harbour_fox");
});
check("guess: every seed type has at least one tool in the catalogue", function () {
    lk.TYPES.forEach(function (type) { assert.ok(lk.tools(type).length > 0, type); });
});
check("seedOf: an entity gives its type and value; mask hides the seed", function () {
    const d = fresh();
    const acc = d.entities.filter(function (e) { return e.type === "account"; })[0];
    const s = lk.seedOf(acc);
    assert.strictEqual(s.type, "username");
    assert.ok(s.value.indexOf("@") !== 0);
    assert.strictEqual(lk.seedOf(null), null);
    assert.notStrictEqual(lk.mask("harbour_fox"), "harbour_fox");
    assert.strictEqual(lk.mask("harbour_fox").charAt(0), "h");
    assert.strictEqual(lk.mask(""), "");
});

/* ---------- policy and preview ---------- */
check("policy: an open base allows lookups, a sensitive base turns them off until asked", function () {
    level("open");
    assert.strictEqual(net.allowed().ok, true);
    assert.strictEqual(lk.preflight(["wmn"], "direct").allowed, true);
    level("restricted");
    const off = lk.preflight(["wmn"], "tor");
    assert.strictEqual(off.allowed, false);
    assert.strictEqual(off.reason, "sensitive-off");
    net.setSensitiveOn(true);
    assert.strictEqual(lk.preflight(["wmn"], "tor").allowed, true);
    net.setSensitiveOn(false);
    assert.strictEqual(lk.preflight(["wmn"], "tor").allowed, false);
    level("open");
});
check("policy: Tor is preselected on a sensitive base, a direct run asks for a confirmation there", function () {
    level("restricted");
    assert.strictEqual(net.route(), "tor");
    assert.strictEqual(lk.preflight(["wmn"], "direct").confirmDirect, true);
    assert.strictEqual(lk.preflight(["wmn"], "tor").confirmDirect, false);
    assert.strictEqual(lk.preflight(["libphonenumber"], "direct").confirmDirect, false, "an offline tool sends nothing");
    level("open");
    assert.strictEqual(lk.preflight(["wmn"], "direct").confirmDirect, false);
});
check("policy: the legal notice is asked once", function () {
    assert.strictEqual(lk.preflight(["wmn"], "tor").needLegal, !net.legalSeen());
    net.setLegalSeen();
    assert.strictEqual(lk.preflight(["wmn"], "tor").needLegal, false);
});
check("tools: a missing key and a missing external program are not ready", function () {
    const email = lk.tools("email");
    const hibp = email.filter(function (t) { return t.tool.id === "hibp"; })[0];
    assert.ok(hibp);
    assert.strictEqual(hibp.state, net.hasKey("hibp") ? "ready" : "key-missing");
    const sherlock = lk.tools("username").filter(function (t) { return t.tool.id === "sherlock"; })[0];
    assert.strictEqual(sherlock.state, "not-found");
    const maigret = lk.tools("username").filter(function (t) { return t.tool.id === "maigret"; })[0];
    assert.strictEqual(maigret.state, "ready");
});
check("preview: host as text for a network tool, argv and no shell for an external one, nothing for an offline one", function () {
    const p = lk.preview("username", "harbour_fox", ["wmn", "maigret"]);
    const wmn = p.filter(function (x) { return x.id === "wmn"; })[0];
    const mai = p.filter(function (x) { return x.id === "maigret"; })[0];
    assert.strictEqual(wmn.sends, true);
    assert.ok(wmn.host && !/^https?:/.test(wmn.host));
    assert.strictEqual(wmn.data, "harbour_fox");
    assert.ok(Array.isArray(mai.argv) && mai.argv.indexOf("harbour_fox") >= 0);
    assert.ok(mai.argv.every(function (a) { return typeof a === "string"; }));
    const off = lk.preview("phone", "555-0142", ["libphonenumber"])[0];
    assert.strictEqual(off.sends, false);
    assert.strictEqual(off.host, "");
    assert.strictEqual(lk.preview("username", "x", ["no-such-tool"]).length, 0);
});

/* ---------- the fake answers ---------- */
check("answers: deterministic, only reserved values, a fingerprint of the raw answer", function () {
    lk.TYPES.forEach(function (type) {
        const seed = { username: "harbour_fox", email: "anna@heron-logistics.example", phone: "+44 20 7946 0158", domain: "heron-logistics.example", ip: "192.0.2.17",
            place: "Port Alder", company: "Heron Logistics Ltd", person: "Elena Voss", image: "dock-photo.jpg" }[type];
        lk.tools(type).forEach(function (t) {
            const a = lk.answer(t.tool.id, type, seed);
            const b = lk.answer(t.tool.id, type, seed);
            assert.strictEqual(a.raw, b.raw, t.tool.id + " must be deterministic");
            assert.strictEqual(a.fingerprint, net.fingerprint(a.raw));
            assert.ok(/^[0-9a-f]{64}$/.test(a.fingerprint));
            a.rows.forEach(function (r) {
                const text = JSON.stringify(r);
                assert.ok(!r.url || /^(https?:\/\/)?[a-z0-9.-]+\.example(\/|$)/.test(r.url), t.tool.id + " url must be on a reserved host: " + text);
                assert.ok(!/(href|src)=/.test(text), t.tool.id + " must not carry markup");
                assert.ok(lk.KINDS[r.kind], t.tool.id + " unknown kind " + r.kind);
            });
        });
    });
});

/* ---------- the run ---------- */
check("run: tools one after the other, progress, findings added, XN.net.addRun called", function () {
    level("open");
    const d = fresh();
    const before = net.log("lookup").length;
    const seen = [];
    let done = null;
    const run = lk.start(d, { seedType: "username", seed: "newname_01", tools: ["wmn", "maigret"], route: "tor", timer: syncTimer,
        hooks: { onTool: function (id, n) { seen.push(id + ":" + n); }, onDone: function (rec, st) { done = { rec: rec, st: st }; } } });
    assert.strictEqual(run.state.status, "done");
    assert.deepStrictEqual(seen.map(function (s) { return s.split(":")[0]; }), ["wmn", "maigret"]);
    assert.ok(run.state.found > 0);
    assert.strictEqual(run.state.found, d.findings.filter(function (f) { return f.seed === "newname_01"; }).length);
    assert.ok(d.findings.filter(function (f) { return f.seed === "newname_01"; }).every(function (f) { return f.status === "new" && f.fingerprint.length === 64; }));
    const log = net.log("lookup");
    assert.strictEqual(log.length, before + 1);
    const rec = log[0];
    assert.strictEqual(rec.seed, "newname_01");
    assert.strictEqual(rec.seedType, "username");
    assert.strictEqual(rec.route, "tor");
    assert.deepStrictEqual(Array.from(rec.tools), ["wmn", "maigret"]);
    assert.strictEqual(rec.findings, run.state.found);
    assert.ok(done && done.rec && done.rec.id === rec.id);
    assert.ok(events.indexOf("net") >= 0, "XN.net emits on the bus");
});
check("run: running the same seed twice does not duplicate a finding", function () {
    const d = fresh();
    lk.start(d, { seedType: "domain", seed: "dup.example", tools: ["rdap"], route: "tor", timer: syncTimer });
    const n = d.findings.length;
    lk.start(d, { seedType: "domain", seed: "dup.example", tools: ["rdap"], route: "tor", timer: syncTimer });
    assert.strictEqual(d.findings.length, n);
});
check("run: a cancel stops the next tools and only the finished ones are logged", function () {
    const d = fresh();
    const queue = [];
    let handle = 0;
    const before = net.log("lookup").length;
    const run = lk.start(d, { seedType: "username", seed: "cancel_me", tools: ["wmn", "maigret"], route: "tor",
        timer: function (fn) { queue.push(fn); handle += 1; return handle; }, clear: function () { queue.length = 0; },
        hooks: { onTool: function (id) { if (id === "wmn") { run.cancel(); } } } });
    while (queue.length) { queue.shift()(); }
    assert.strictEqual(run.state.status, "cancelled");
    assert.strictEqual(run.state.tools.maigret.status, "cancelled");
    assert.ok(!d.findings.some(function (f) { return f.seed === "cancel_me" && f.tool === "maigret"; }));
    const rec = net.log("lookup")[0];
    assert.deepStrictEqual(Array.from(rec.tools), ["wmn"]);
    run.cancel();
    assert.strictEqual(net.log("lookup").length, before + 1, "cancel twice logs once");
});
check("run: a cancel before anything ran logs nothing", function () {
    const d = fresh();
    const before = net.log("lookup").length;
    const run = lk.start(d, { seedType: "username", seed: "never", tools: ["wmn"], route: "tor", timer: function () { return 1; }, clear: function () {} });
    run.cancel();
    assert.strictEqual(run.state.status, "cancelled");
    assert.strictEqual(net.log("lookup").length, before);
});

/* ---------- the inbox ---------- */
function pendingOf(d, tool) { return lk.store(d).filter(function (f) { return f.status === "new" && (!tool || f.tool === tool); }); }
check("inbox: the demo case starts with findings to review, the count follows the status", function () {
    const d = fresh();
    const n = lk.pending(d);
    assert.ok(n > 0);
    const f = pendingOf(d)[0];
    assert.ok(f.fingerprint && f.raw && f.kind && f.tool && f.seed);
    assert.ok(!f.url || /^(https?:\/\/)?[a-z0-9.-]+\.example(\/|$)/.test(f.url), "a finding url is on a reserved host: " + f.url);
    lk.reject(d, f.id);
    assert.strictEqual(lk.pending(d), n - 1);
    assert.strictEqual(lk.find(d, f.id).status, "rejected");
});
check("inbox: reject, restore, and a second reject / accept on a decided finding does nothing", function () {
    const d = fresh();
    const f = pendingOf(d)[0];
    assert.strictEqual(lk.reject(d, f.id), true);
    assert.strictEqual(lk.reject(d, f.id), false);
    assert.strictEqual(lk.accept(d, f.id, { mode: "field", entityId: d.entities[0].id }).ok, false);
    assert.strictEqual(lk.restore(d, f.id), true);
    assert.strictEqual(lk.find(d, f.id).status, "new");
    assert.strictEqual(lk.restore(d, f.id), false);
});
check("inbox: accept as a field adds an attribute to the entity, a source and keeps it 'rumor'", function () {
    const d = fresh();
    const e = d.entities.filter(function (x) { return x.type === "account"; })[0];
    const f = pendingOf(d)[0];
    const attrs = e.attrs.length;
    const sources = d.sources.length;
    const res = lk.accept(d, f.id, { mode: "field", entityId: e.id });
    assert.strictEqual(res.ok, true);
    assert.strictEqual(e.attrs.length, attrs + 1);
    const a = e.attrs[e.attrs.length - 1];
    assert.strictEqual(a.source, res.sourceId);
    const s = d.sources.filter(function (x) { return x.id === res.sourceId; })[0];
    assert.strictEqual(s.kind, "lookup");
    assert.strictEqual(s.reliability, "rumor");
    assert.strictEqual(s.sha256, f.fingerprint);
    assert.strictEqual(d.sources.length, sources + 1);
    assert.strictEqual(lk.find(d, f.id).status, "accepted");
    assert.strictEqual(lk.find(d, f.id).target.entityId, e.id);
    assert.strictEqual(lk.accept(d, f.id, { mode: "field", entityId: e.id }).ok, false, "accepted once only");
    assert.strictEqual(lk.accept(d, pendingOf(d)[0].id, { mode: "field" }).ok, false, "a field needs an entity");
});
check("inbox: an edit before accepting changes what is added", function () {
    const d = fresh();
    const e = d.entities[0];
    const f = pendingOf(d)[0];
    assert.strictEqual(lk.edit(d, f.id, { value: "edited value", url: "edited.example/x" }), true);
    lk.accept(d, f.id, { mode: "field", entityId: e.id, key: "custom-key" });
    const a = e.attrs[e.attrs.length - 1];
    assert.strictEqual(a.key, "custom-key");
    assert.strictEqual(a.value, "edited value");
    assert.strictEqual(lk.edit(d, f.id, { value: "late" }), false, "an accepted finding is not editable");
});
check("inbox: accept as a new entity (with a relation to an existing one)", function () {
    const d = fresh();
    const from = d.entities[0];
    const f = pendingOf(d)[0];
    const ents = d.entities.length;
    const rels = d.relations.length;
    const res = lk.accept(d, f.id, { mode: "entity", name: "New Thing", entityType: "account", linkTo: from.id, relType: "uses" });
    assert.strictEqual(res.ok, true);
    assert.strictEqual(d.entities.length, ents + 1);
    assert.strictEqual(d.relations.length, rels + 1);
    const ne = d.entities.filter(function (x) { return x.id === res.entityId; })[0];
    assert.strictEqual(ne.name, "New Thing");
    assert.ok(ne.id && d.entities.filter(function (x) { return x.id === ne.id; }).length === 1);
    const r = d.relations[d.relations.length - 1];
    assert.strictEqual(r.from, from.id);
    assert.strictEqual(r.to, ne.id);
    assert.strictEqual(r.source, res.sourceId);
});
check("inbox: accept as a relation links two existing entities, never the same one twice", function () {
    const d = fresh();
    const a = d.entities[0];
    const b = d.entities[1];
    const f = pendingOf(d)[0];
    const rels = d.relations.length;
    assert.strictEqual(lk.accept(d, f.id, { mode: "relation", entityId: a.id, linkTo: a.id }).ok, false);
    assert.strictEqual(d.relations.length, rels);
    const res = lk.accept(d, f.id, { mode: "relation", entityId: a.id, linkTo: b.id, relType: "knows" });
    assert.strictEqual(res.ok, true);
    assert.strictEqual(d.relations.length, rels + 1);
    assert.strictEqual(d.relations[rels].type, "knows");
    assert.strictEqual(lk.find(d, f.id).target.mode, "relation");
});
check("inbox: keep the raw answer as evidence puts an archive on the source", function () {
    const d = fresh();
    const e = d.entities[0];
    const f = pendingOf(d)[0];
    lk.setKeepRaw(d, f.id, true);
    const res = lk.accept(d, f.id, { mode: "field", entityId: e.id });
    const s = d.sources.filter(function (x) { return x.id === res.sourceId; })[0];
    assert.ok(s.archive && s.archive.sha256 === f.fingerprint);
    const g = pendingOf(d)[0];
    const res2 = lk.accept(d, g.id, { mode: "field", entityId: e.id, keepRaw: false });
    const s2 = d.sources.filter(function (x) { return x.id === res2.sourceId; })[0];
    if (s2.id !== s.id) { assert.ok(!s2.archive); }
    assert.ok(s2.reader && s2.reader.en.length > 0, "the raw answer is readable in the source");
});
check("inbox: bulk accept and bulk reject", function () {
    const d = fresh();
    const e = d.entities[0];
    const ids = pendingOf(d).slice(0, 3).map(function (f) { return f.id; });
    const attrs = e.attrs.length;
    assert.strictEqual(lk.acceptMany(d, ids, { entityId: e.id }), 3);
    assert.strictEqual(e.attrs.length, attrs + 3);
    assert.strictEqual(lk.acceptMany(d, ids, { entityId: e.id }), 0, "already decided");
    const more = pendingOf(d).slice(0, 2).map(function (f) { return f.id; });
    assert.strictEqual(lk.rejectMany(d, more), more.length);
    more.forEach(function (id) { assert.strictEqual(lk.find(d, id).status, "rejected"); });
});
check("inbox: accepted data never leaks into another copy of the case", function () {
    const a = fresh();
    const b = fresh();
    lk.accept(a, pendingOf(a)[0].id, { mode: "field", entityId: a.entities[0].id });
    assert.strictEqual(lk.pending(b), lk.pending(fresh()));
});

/* ---------- search documents ---------- */
check("docs: every finding is a searchable document in the 'findings' section, as plain text", function () {
    const d = fresh();
    const docs = lk.docs(d, "#/profiler/lookups/findings", "en");
    assert.strictEqual(docs.length, lk.store(d).length);
    docs.forEach(function (x) {
        assert.strictEqual(x.section, "findings");
        assert.strictEqual(typeof x.title, "string");
        assert.ok(x.id.indexOf("finding:") === 0 && x.route.indexOf("#/profiler/") === 0);
    });
});

check("confidence: by kind, deterministic (records high, profiles medium, guesses low)", function () {
    const c = lk.confidence;
    assert.strictEqual(c({ kind: "mx" }), "high");
    assert.strictEqual(c({ kind: "registrar" }), "high");
    assert.strictEqual(c({ kind: "breach" }), "high");
    assert.strictEqual(c({ kind: "account" }), "medium");
    assert.strictEqual(c({ kind: "profile" }), "medium");
    assert.strictEqual(c({ kind: "nearby" }), "low");
    assert.strictEqual(c({ kind: "link" }), "low");
    assert.strictEqual(c({ kind: "mx" }), c({ kind: "mx" }));
    assert.ok(["high", "medium", "low"].indexOf(c({})) >= 0, "never throws on an empty finding");
});

/* ---------- the view (the whole POC in a node vm with a tiny DOM: tests/boot.js) ---------- */
const boot = require("../boot.js");
function open(lang, extra) { return boot({ lang: lang || "en", search: "?mode=profiler&level=" + (extra || "open") }); }
function count(env) { const c = env.all(".sidebar .count, nav .count, .count").filter(function (x) { return /^\d+$/.test(x.textContent); }); return c; }

check("view: renders the seed, tools and the 'what is sent' preview, the run button waits for a seed", function () {
    const env = open();
    env.go("#/profiler/lookups");
    assert.ok(env.one(".pr-lk"), "view rendered");
    assert.ok(env.one(".pr-lk-run").disabled, "no seed: nothing to run");
    env.type(env.one(".pr-lk-seed input"), "harbour_fox");
    const run = env.one(".pr-lk-run");
    assert.ok(!run.disabled);
    assert.ok(/Run \d+ tools? \(/.test(run.textContent), run.textContent);
    const text = env.text(env.one(".pr-lk"));
    assert.ok(/WhatsMyName/.test(text) && /harbour_fox/.test(text));
    assert.ok(/not found: install it yourself/.test(text), "a missing external program is named, not installed for you");
    assert.ok(env.all("a").every(function (a) { return !/^https?:/.test(a.getAttribute("href") || a.href || ""); }), "no link to a real site");
});
check("view: the providers are a table (tick, access, what is sent), the findings are grouped by tool with a confidence column", function () {
    const env = open();
    env.go("#/profiler/lookups");
    const rows = env.all(".pr-lk-grid tbody tr");
    assert.ok(rows.length >= 3, "one row per provider");
    assert.ok(rows.every(function (r) { return r.querySelector("input[type=checkbox]"); }), "a tick each");
    assert.ok(/The seed goes to|Nothing leaves/.test(env.text(env.one(".pr-lk-grid"))), "what is sent per provider");
    env.go("#/profiler/lookups/findings");
    const head = env.all(".pr-lk-finds th").map(function (x) { return x.textContent; }).join("|");
    assert.ok(/Confidence/.test(head) && /Fingerprint/.test(head) && /Status/.test(head), head);
    assert.ok(env.all(".pr-lk-finds tr.grp").length >= 1, "grouped by tool");
});
check("view: a run asks the legal notice once, streams per tool, then the findings are in the inbox and the sidebar count follows", function () {
    const env = open();
    env.go("#/profiler/lookups");
    const before = env.XN.profiler.lookups.pending(env.XN.data.get("profiler"));
    env.type(env.one(".pr-lk-seed input"), "newhandle_9");
    env.one(".pr-lk-run").click();
    env.flush();
    assert.ok(/Before the first lookup/.test(env.text(env.one(".modal"))), "legal notice on first use");
    env.click("I understand");
    env.flush();
    const after = env.XN.profiler.lookups.pending(env.XN.data.get("profiler"));
    assert.ok(after > before, "findings added to the inbox");
    assert.ok(/finding/.test(env.text(env.one(".pr-lk-progs"))), "progress shows the count per tool");
    assert.ok(env.all(".sidebar a, aside a, nav a").some(function (a) { return /Lookups/.test(a.textContent) && a.textContent.indexOf(String(after)) >= 0; }), "sidebar count = " + after);
    env.type(env.one(".pr-lk-seed input"), "newhandle_9");
    env.one(".pr-lk-run").click();
    env.flush();
    assert.ok(!env.one(".modal") || !/Before the first lookup/.test(env.text(env.one(".modal"))), "the notice is shown once");
});
check("view: a sensitive base keeps lookups off until the user turns them on (with a confirm), Tor preselected", function () {
    const env = open("en", "restricted");
    env.go("#/profiler/lookups");
    assert.ok(!env.one(".pr-lk-grid"), "no seed form while off");
    assert.ok(/Lookups are off/.test(env.text(env.one(".pr-lk"))));
    env.click("Turn lookups on");
    assert.ok(env.one(".modal"), "a confirm first");
    assert.ok(!env.one(".pr-lk-grid"), "still off before the confirm");
    env.click("Confirm");
    assert.ok(env.one(".pr-lk-grid"), "on after the confirm");
    assert.ok(/Tor/.test(env.text(env.one(".pr-lk-run"))), env.text(env.one(".pr-lk-run")));
    env.type(env.one(".pr-lk-seed input"), "secret_handle");
    env.XN.profiler.lookups.start(env.XN.data.get("profiler"), { seedType: "username", seed: "secret_handle", tools: ["wmn"], route: "tor", timer: syncTimer });
    env.click("Run log");
    const logText = env.text(env.one(".pr-lk-log"));
    assert.ok(logText.indexOf("secret_handle") < 0, "the seed is masked in the log of a sensitive base");
});
check("view: accept a finding into an entity and the entity page shows it; reject drops it from the count", function () {
    const env = open();
    env.go("#/profiler/lookups/findings");
    const rows = env.all(".pr-lk-finds tbody tr").length;
    assert.ok(rows > 0);
    assert.ok(env.one(".pr-lk-finds .tag.rumor"), "a to-verify badge");
    assert.ok(env.one(".pr-lk-finds .pr-hash").textContent.indexOf("…") > 0, "short fingerprint");
    const d = env.XN.data.get("profiler");
    const lk = env.XN.profiler.lookups;
    const n = lk.pending(d);
    env.click("Reject", env.all(".pr-lk-finds tbody tr").filter(function (r) { return !/(^| )grp( |$)/.test(r.className); })[0]);
    assert.strictEqual(lk.pending(d), n - 1);
    const f = lk.store(d).filter(function (x) { return x.status === "new"; })[0];
    env.click("Accept", env.all(".pr-lk-finds tbody tr").filter(function (r) { return !/(^| )grp( |$)/.test(r.className); })[0]);
    assert.ok(env.one(".modal"), "accept dialog");
    env.click("Accept", env.one(".modal"));
    assert.strictEqual(lk.find(d, f.id).status, "accepted");
    assert.strictEqual(lk.pending(d), n - 2);
    const eid = lk.find(d, f.id).target.entityId;
    env.go("#/profiler/entity/" + eid);
    assert.ok(env.text(env.one(".pr-fields")).indexOf(String(lk.text(f.value, "en"))) >= 0, "the entity page shows the accepted value");
});
check("view: bulk select then accept / reject", function () {
    const env = open();
    env.go("#/profiler/lookups/findings");
    const d = env.XN.data.get("profiler");
    const lk = env.XN.profiler.lookups;
    const n = lk.pending(d);
    const box = env.all("label").filter(function (l) { return /Select all/.test(l.textContent); })[0].querySelector("input");
    box.checked = true;
    box.dispatchEvent({ type: "change", target: box });
    env.flush();
    assert.ok(/9 selected|\d+ selected/.test(env.text(env.one(".pr-lk"))), "the selection is counted");
    env.click("Reject selected");
    assert.ok(env.one(".modal"), "a bulk reject is confirmed");
    assert.strictEqual(lk.pending(d), n, "nothing rejected before the confirm");
    env.click("Reject selected", env.one(".modal"));
    assert.strictEqual(lk.pending(d), 0);
});
check("view: the entity page leads to the lookup of that entity, the seed is taken from it", function () {
    const env = open();
    env.go("#/profiler/entity/elena-voss");
    const link = env.all("a").filter(function (x) { return /Look up/.test(x.textContent); })[0];
    assert.ok(link, "a Look up button on the entity page");
    env.go(link.getAttribute("href"));
    assert.strictEqual(env.one(".pr-lk-seed input").value, "Elena Voss");
});
check("view: palette rows 'Look up <query>' guess the seed and 'Open Lookups' opens the view; the findings are searchable", function () {
    const env = open();
    const rows = function (q) { return env.XN.palette.query ? env.XN.palette.query(q) : null; };
    const pr = env.XN.profiler;
    const titles = function (q) { return pr.lookupRows(q).map(function (r) { return r.title; }); };
    assert.ok(titles("anna@heron-logistics.example").some(function (t) { return /Email/.test(t); }), "an @ is an email");
    assert.ok(titles("+44 20 7946 0158").some(function (t) { return /Phone/.test(t); }));
    assert.ok(titles("heron-logistics.example").some(function (t) { return /Domain/.test(t); }));
    assert.ok(titles("look up harbour_fox").some(function (t) { return /Username/.test(t); }));
    assert.deepStrictEqual(titles("zzz plain words").length, 0);
    assert.ok(titles("open lookups").some(function (t) { return /Open Lookups/.test(t); }));
    pr.lookupRows("heron-logistics.example")[0].run();
    assert.ok(/#\/profiler\/lookups\/seed\/domain\//.test(env.location.hash), env.location.hash);
    env.flush();
    assert.strictEqual(env.one(".pr-lk-seed input").value, "heron-logistics.example");
    assert.ok(rows);
});
check("view: French, the strings are redrawn after a language change", function () {
    const env = open("fr");
    env.go("#/profiler/lookups");
    assert.ok(/Nouvelle recherche/.test(env.text(env.one(".pr-lk"))));
    env.XN.state.set({ lang: "en" });
    env.flush();
    assert.ok(/New lookup/.test(env.text(env.one(".pr-lk"))));
});
