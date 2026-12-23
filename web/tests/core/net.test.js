/* XN.net contract unit test (node, no dependency): node web/tests/core/net.test.js */
"use strict";

const assert = require("assert");

function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}

/* a tiny XN: prefs in memory, the flags of the three levels, a bus counter */
const prefs = { level: "open", custom: { encrypted: false, sensitive: false } };
const events = [];
global.XN = {
    util: { today: function () { return "2026-12-02"; } },
    bus: { emit: function (name) { events.push(name); } },
    state: {
        get: function (k) { return prefs[k]; },
        set: function (p) { Object.keys(p).forEach(function (k) { prefs[k] = p[k]; }); },
        flags: function () { return prefs.level === "open" ? { encrypted: false, sensitive: false } : prefs.level === "restricted" ? { encrypted: true, sensitive: true } : prefs.custom; },
    },
};
const net = require("../../demo/net.js");
const ids = function (list) { return list.map(function (s) { return s.id; }).sort(); };

check("catalogue: every entry has the contract fields, hosts are plain text", function () {
    assert.ok(net.catalogue.length >= 30);
    const seen = {};
    net.catalogue.forEach(function (s) {
        assert.ok(!seen[s.id], "duplicate " + s.id);
        seen[s.id] = true;
        ["id", "name", "license", "kind", "access", "use", "seeds", "host", "rate"].forEach(function (k) { assert.ok(s[k] !== undefined, s.id + "." + k); });
        assert.ok(["builtin", "external"].indexOf(s.kind) >= 0 && ["offline", "keyless", "key", "links"].indexOf(s.access) >= 0, s.id);
        assert.strictEqual(typeof s.enabledDefault, "boolean");
        assert.ok(!/^https?:/.test(s.host), s.id + " host must not be a link");
        if (s.use.indexOf("web") >= 0) { assert.ok(net.TABS.indexOf(s.tab) >= 0, s.id + " needs a tab"); }
        if (s.kind === "external") { assert.ok(typeof s.installed === "boolean" && "version" in s && "path" in s, s.id); }
    });
});
check("catalogue: the two SPEC tables and Pwned Passwords are there", function () {
    assert.deepStrictEqual(ids(net.sources({ use: "lookup", seed: "username" })).join(), "maigret,sherlock,spiderfoot,reconng,wmn".split(",").sort().join());
    assert.deepStrictEqual(ids(net.sources({ use: "lookup", seed: "email" })).join(), "gravatar,hibp,holehe,mx,spiderfoot,reconng".split(",").sort().join());
    assert.ok(ids(net.sources({ use: "lookup", seed: "phone" })).indexOf("libphonenumber") >= 0);
    assert.ok(ids(net.sources({ use: "lookup", seed: "ip" })).indexOf("internetdb") >= 0);
    assert.deepStrictEqual(ids(net.sources({ use: "web", tab: "images" })), ["commons", "openverse"]);
    ["web", "words", "knowledge", "places", "archive"].forEach(function (t) { assert.ok(net.sources({ use: "web", tab: t }).length >= 1, t); });
    assert.deepStrictEqual(ids(net.sources({ use: "pwned" })), ["pwned-passwords"]);
    assert.strictEqual(net.enabled("pwned-passwords"), false, "off by default");
    assert.strictEqual(net.get("nope"), null);
});
check("external tools: Maigret, holehe, theHarvester, ExifTool, subfinder found; the others not", function () {
    ["maigret", "holehe", "theharvester", "exiftool", "subfinder"].forEach(function (id) { assert.strictEqual(net.get(id).installed, true, id); assert.ok(/^\/usr\/bin\//.test(net.get(id).path) && net.get(id).version, id); });
    ["sherlock", "phoneinfoga", "amass", "spiderfoot", "reconng"].forEach(function (id) { assert.strictEqual(net.get(id).installed, false, id); assert.strictEqual(net.enabled(id), false, id); });
});
check("enabled / setEnabled / keys: HIBP needs the user's own key", function () {
    events.length = 0;
    assert.strictEqual(net.enabled("wmn"), true);
    net.setEnabled("wmn", false);
    assert.strictEqual(net.enabled("wmn"), false);
    assert.deepStrictEqual(ids(net.sources({ use: "lookup", seed: "username", enabled: true })), ["maigret"]);
    net.setEnabled("wmn", true);
    assert.strictEqual(net.hasKey("hibp"), false);
    assert.strictEqual(net.enabled("hibp"), false);
    net.setKey("hibp", "secret-value-123");
    assert.ok(net.hasKey("hibp") && net.enabled("hibp"));
    assert.ok(net.keyMask("hibp").indexOf("secret") < 0 && JSON.stringify(prefs).indexOf("secret-value") < 0, "only a masked marker is stored");
    net.clearKey("hibp");
    assert.strictEqual(net.hasKey("hibp"), false);
    net.setKey("hibp", "  ");
    assert.strictEqual(net.hasKey("hibp"), false);
    assert.ok(events.length >= 5 && events.every(function (e) { return e === "net"; }), "every change emits net");
});
check("route: Tor by default on every base, proxies fixed", function () {
    delete prefs.netRoute;
    ["open", "restricted"].forEach(function (level) {
        prefs.level = level;
        assert.strictEqual(net.defaultRoute(), "tor", level);
        assert.strictEqual(net.route(), "tor", level);
    });
    prefs.level = "open";
    assert.deepStrictEqual(Object.assign({}, net.proxy()), { type: "tor", label: "Tor", host: "127.0.0.1", port: 9050 });
    net.setRoute("socks");
    assert.strictEqual(net.route(), "socks");
    assert.strictEqual(net.proxy().port, 1080);
    net.setRoute("bogus");
    assert.strictEqual(net.route(), "socks");
    net.setRoute("direct");
    assert.strictEqual(net.route(), "direct");
    assert.strictEqual(net.proxy(), null);
    delete prefs.netRoute;
});
check("guard: direct always warns, sensitive or encrypted bases also need a validation, Tor and SOCKS5 need nothing", function () {
    delete prefs.netRoute;
    prefs.level = "open";
    assert.deepStrictEqual(Object.assign({}, net.guard("direct")), { warn: true, confirm: false }, "open base: the warning is enough");
    assert.deepStrictEqual(Object.assign({}, net.guard("tor")), { warn: false, confirm: false });
    assert.deepStrictEqual(Object.assign({}, net.guard("socks")), { warn: false, confirm: false });
    prefs.level = "restricted";
    assert.deepStrictEqual(Object.assign({}, net.guard("direct")), { warn: true, confirm: true }, "sensitive and encrypted base");
    prefs.level = "custom"; prefs.custom = { encrypted: true, sensitive: false };
    assert.strictEqual(net.guard("direct").confirm, true, "encrypted only");
    prefs.custom = { encrypted: false, sensitive: true };
    assert.strictEqual(net.guard("direct").confirm, true, "sensitive only");
    prefs.custom = { encrypted: false, sensitive: false };
    assert.strictEqual(net.guard("direct").confirm, false, "neither");
    net.setRoute("direct");
    assert.strictEqual(net.guard("direct").warn, false, "already direct");
    assert.strictEqual(net.guard("tor").warn, false, "back to Tor: no warning");
    delete prefs.netRoute; prefs.level = "open"; prefs.custom = { encrypted: false, sensitive: false };
});
check("deferred change: pending until apply(), an immediate setRoute applies at once", function () {
    net.reset();
    assert.strictEqual(net.pending(), false);
    net.setRoute("direct");
    assert.strictEqual(net.pending(), false, "setRoute without defer is applied");
    net.setRoute("tor");
    net.setRoute("direct", { defer: true });
    assert.strictEqual(net.route(), "direct");
    assert.strictEqual(net.appliedRoute(), "tor");
    assert.strictEqual(net.pending(), true);
    net.apply();
    assert.strictEqual(net.appliedRoute(), "direct");
    assert.strictEqual(net.pending(), false);
    net.setRoute("tor", { defer: true });
    net.setRoute("direct", { defer: true });
    assert.strictEqual(net.pending(), false, "back to what is in force: nothing to reload");
    net.reset();
});
check("scripts in viewed pages: off by default, deferred like the route, reset puts them off", function () {
    net.reset();
    assert.strictEqual(net.scriptsOn(), false);
    assert.strictEqual(net.appliedScripts(), false);
    net.setScriptsOn(true, { defer: true });
    assert.strictEqual(net.scriptsOn(), true);
    assert.strictEqual(net.appliedScripts(), false);
    assert.strictEqual(net.pending(), true);
    net.apply();
    assert.strictEqual(net.appliedScripts(), true);
    assert.strictEqual(net.pending(), false);
    net.setScriptsOn(false);
    assert.strictEqual(net.appliedScripts(), false, "an immediate change is applied at once");
    net.setScriptsOn(true); net.setRoute("direct", { defer: true });
    net.reset();
    assert.strictEqual(net.scriptsOn(), false);
    assert.strictEqual(net.pending(), false);
    assert.strictEqual(net.route(), "tor");
});
check("policy: lookups and web search are off on a sensitive base until turned on", function () {
    prefs.level = "open";
    assert.deepStrictEqual(Object.assign({}, net.allowed()), { ok: true, reason: "" });
    prefs.level = "restricted";
    assert.strictEqual(net.sensitiveOn(), false);
    assert.deepStrictEqual(Object.assign({}, net.allowed()), { ok: false, reason: "sensitive-off" });
    net.setSensitiveOn(true);
    assert.strictEqual(net.allowed().ok, true);
    net.setSensitiveOn(false);
    prefs.level = "custom";
    prefs.custom = { encrypted: true, sensitive: false };
    assert.strictEqual(net.allowed().ok, true, "custom without sensitive");
    prefs.level = "open";
});
check("SearXNG: default instance, public instance detection", function () {
    assert.strictEqual(net.searxng(), "https://searx.example/");
    assert.strictEqual(net.isPublicSearx(), false);
    net.setSearxng("https://searx.public.example/");
    assert.strictEqual(net.isPublicSearx(), true);
    ["http://localhost:8080/", "http://192.168.1.20/", "http://10.0.0.5:8888", "https://searx.lan/", "http://172.20.0.2/"].forEach(function (u) { net.setSearxng(u); assert.strictEqual(net.isPublicSearx(), false, u); });
    net.setSearxng("");
    assert.strictEqual(net.searxng(), "https://searx.example/");
});
check("run log: 3 fake past runs, addRun puts the new one first with the demo date", function () {
    delete prefs.netRuns;
    assert.strictEqual(net.log().length, 3);
    assert.strictEqual(net.log("web").length, 1);
    assert.strictEqual(net.log("lookup").length, 2);
    const rec = net.addRun({ kind: "lookup", seedType: "domain", seed: "demo.example", tools: ["rdap"], route: "tor", findings: 2 });
    assert.strictEqual(rec.date, "2026-12-02");
    assert.strictEqual(net.log()[0].seed, "demo.example");
    assert.strictEqual(net.log().length, 4);
    assert.strictEqual(net.log("lookup")[0].route, "tor");
});
check("fingerprint: deterministic, 64 hex, different for different answers", function () {
    const a = net.fingerprint("answer one");
    assert.ok(/^[0-9a-f]{64}$/.test(a));
    assert.strictEqual(a, net.fingerprint("answer one"));
    assert.notStrictEqual(a, net.fingerprint("answer two"));
    assert.ok(/^[0-9a-f]{64}$/.test(net.fingerprint("")));
});
check("legal notice and argv (no shell: the seed is one argument)", function () {
    assert.strictEqual(net.legalSeen(), false);
    net.setLegalSeen();
    assert.strictEqual(net.legalSeen(), true);
    assert.deepStrictEqual(net.argv("maigret", "harbour_fox"), ["maigret", "--json", "simple", "harbour_fox"]);
    const evil = "a b; rm -rf /";
    ["maigret", "sherlock", "holehe", "phoneinfoga", "theharvester", "amass", "subfinder", "exiftool", "spiderfoot", "reconng"].forEach(function (id) {
        const a = net.argv(id, evil);
        assert.ok(Array.isArray(a) && a[0] === net.get(id).bin, id);
        assert.ok(a.filter(function (x) { return x.indexOf(evil) >= 0; }).length === 1, id + ": the seed travels as a single argument");
    });
    assert.strictEqual(net.argv("wmn", "x"), null);
});

check("clearLog empties the log for good, reset puts every setting back", function () {
    net.setRoute("socks"); net.setSensitiveOn(true); net.setSearxng("https://s.example.org/"); net.setEnabled("wmn", false); net.setKey("hibp", "k");
    net.addRun({ kind: "web", seed: "x", tools: ["searxng"] });
    assert.ok(net.log().length >= 1);
    net.clearLog();
    assert.strictEqual(net.log().length, 0);
    net.addRun({ kind: "lookup", seed: "y", tools: ["wmn"] });
    assert.strictEqual(net.log().length, 1, "new runs are logged again");
    net.reset();
    assert.strictEqual(net.log().length, 3, "the fake past runs are back");
    assert.strictEqual(net.route(), net.defaultRoute());
    assert.strictEqual(net.sensitiveOn(), false);
    assert.strictEqual(net.searxng(), "https://searx.example/");
    assert.strictEqual(net.enabled("wmn"), true);
    assert.strictEqual(net.hasKey("hibp"), false);
    assert.strictEqual(net.legalSeen(), false);
});
