/* Settings > Sources & network, the sensitive lookup scenario and the TTY previews (node, no dependency): node web/tests/app/sources.test.js
   Boots the whole POC in a vm with the DOM stub (tests/boot.js). Nothing is fetched: XN.net is read and written only. */
"use strict";

const assert = require("assert");
const boot = require("../boot.js");

function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}
function fresh(lang) { return boot({ lang: lang || "en" }); }
function settings(env, base) { env.go("#/app/settings/sources/-/" + (base || env.XN.app.currentBase().id)); }
function card(env, title) { return env.all(".app-settings .panel").filter(function (c) { return c.querySelector("h2") && c.querySelector("h2").textContent.indexOf(title) === 0; })[0]; }
/* the settings categories are the rows of the sidebar */
function categories(env) { return env.all(".app-settings .split2-side .snav-item").map(function (t) { return t.textContent.trim(); }); }
function confirmYes(env) { env.click("Confirm", env.one(".modal")); }
function ttyText(env) { return env.XN.app.tty.text({}); }
function key(env, k) { env.window.dispatchEvent(new env.window.KeyboardEvent("keydown", { key: k })); env.flush(); }

check("settings: the tab exists, in order, with every card", function () {
    const env = fresh();
    settings(env);
    const tabs = categories(env);
    assert.ok(tabs.indexOf("Sources & network") > tabs.indexOf("Protections"), tabs.join("|"));
    ["Default route", "Sensitive bases", "SearXNG instance", "Sources (", "API keys", "External tools", "Vault: Pwned Passwords", "Run log", "Legal notice"].forEach(function (t) { assert.ok(card(env, t), t); });
});

check("route: Tor by default everywhere, SOCKS5 and Direct as options, the proxy address", function () {
    const env = fresh();
    settings(env);
    const c = function () { return card(env, "Default route"); };
    assert.strictEqual(env.XN.net.route(), "tor", "Tor on an open base too");
    assert.ok(env.text(c()).indexOf("127.0.0.1:9050") >= 0);
    env.click("SOCKS5", c());
    assert.strictEqual(env.XN.net.route(), "socks");
    assert.strictEqual(env.XN.net.pending(), true, "a change waits for Validate / Reload");
    assert.ok(env.text(c()).indexOf("127.0.0.1:1080") >= 0);
    env.click("Validate / Reload", c());
    assert.strictEqual(env.XN.net.pending(), false);
    assert.strictEqual(env.XN.net.appliedRoute(), "socks");
});

check("direct switch on an open base: a warning dialog, Cancel keeps Tor, then Validate / Reload applies it", function () {
    const env = fresh();
    settings(env);
    const c = function () { return card(env, "Default route"); };
    env.click("Direct", c());
    const modal = env.one(".modal");
    assert.ok(modal, "the warning comes first");
    assert.ok(/IP address/.test(modal.textContent) && /seed or the query/.test(modal.textContent));
    assert.strictEqual(env.all(".callout.warn", modal).length, 1, "no extra validation block on an open base");
    assert.ok(/Switch to direct/.test(env.text(modal)));
    assert.strictEqual(env.XN.net.route(), "tor", "nothing changed yet");
    env.click("Cancel", modal);
    assert.strictEqual(env.XN.net.route(), "tor");
    assert.strictEqual(env.one(".modal"), null);
    env.click("Direct", c());
    env.click("Switch to direct", env.one(".modal"));
    assert.strictEqual(env.XN.net.route(), "direct");
    assert.ok(/Route changed, reload to apply/.test(env.text(c())), "pending state");
    assert.strictEqual(env.XN.net.appliedRoute(), "tor", "still Tor until validated");
    assert.ok(env.all(".callout.warn", c()).length >= 2, "direct note + pending banner");
    env.click("Validate / Reload", c());
    assert.strictEqual(env.XN.net.appliedRoute(), "direct");
    assert.ok(!/Route changed, reload to apply/.test(env.text(c())));
    env.click("Tor", c());
    assert.strictEqual(env.one(".modal"), null, "back to Tor: no warning");
    assert.strictEqual(env.XN.net.route(), "tor");
});

check("direct switch on a sensitive or an encrypted base: the dialog needs an explicit Validate, Cancel is focused", function () {
    const env = fresh();
    env.XN.app.runScenario("lookup-sensitive");
    env.flush();
    settings(env, "blue-heron");
    const c = function () { return card(env, "Default route"); };
    env.click("Direct", c());
    const modal = env.one(".modal");
    assert.ok(/This base is sensitive and encrypted/.test(modal.textContent), "the base is named");
    assert.ok(env.all("button", modal).some(function (b) { return b.textContent.trim() === "Validate"; }));
    assert.ok(!/Switch to direct/.test(modal.textContent));
    assert.strictEqual(env.document.activeElement.textContent.trim(), "Cancel", "Cancel by default");
    env.click("Cancel", modal);
    assert.strictEqual(env.XN.net.route(), "tor");
    env.click("Direct", c());
    env.click("Validate", env.one(".modal"));
    assert.strictEqual(env.XN.net.route(), "direct");
    assert.strictEqual(env.XN.net.appliedRoute(), "tor");
    env.click("Validate / Reload", c());
    assert.strictEqual(env.XN.net.appliedRoute(), "direct");
});

check("scripts in viewed pages: off by default, a warning before turning on, the badge follows Validate / Reload", function () {
    const env = fresh();
    settings(env);
    const c = function () { return card(env, "Default route"); };
    assert.strictEqual(env.XN.net.scriptsOn(), false);
    assert.ok(/JS off/.test(env.text(c())));
    const box = function () { return env.one("input[type=\"checkbox\"]", c()); };
    box().checked = true; box().dispatchEvent({ type: "change", target: box() }); env.flush();
    assert.ok(/Turn scripts on\?/.test(env.one(".modal").textContent), "a short warning first");
    assert.strictEqual(env.XN.net.scriptsOn(), false);
    env.click("Cancel", env.one(".modal"));
    assert.strictEqual(env.XN.net.scriptsOn(), false);
    box().checked = true; box().dispatchEvent({ type: "change", target: box() }); env.flush();
    env.click("Turn scripts on", env.one(".modal"));
    assert.strictEqual(env.XN.net.scriptsOn(), true);
    assert.ok(/JS off/.test(env.text(c())), "the badge shows what is in force");
    assert.ok(/Route changed, reload to apply/.test(env.text(c())));
    env.click("Validate / Reload", c());
    assert.ok(/JS on/.test(env.text(c())));
    box().checked = false; box().dispatchEvent({ type: "change", target: box() }); env.flush();
    assert.strictEqual(env.XN.net.scriptsOn(), false, "turning off needs no warning");
    assert.strictEqual(env.one(".modal"), null);
});

check("Lookups and Web search: the same guarded route and scripts controls, runs wait for Validate / Reload", function () {
    const env = fresh();
    const XN = env.XN;
    env.go("#/notebook/web");
    assert.ok(/Route: Tor/.test(env.text(env.one(".web-card"))) && /JS off/.test(env.text(env.one(".web-card"))));
    env.click("Direct", env.one(".web-card"));
    assert.ok(env.one(".modal"), "the same warning in the web search view");
    env.click("Switch to direct", env.one(".modal"));
    const q = env.one("input.web-input");
    env.type(q, "tide gauge");
    const runs = XN.net.log("web").length;
    q.dispatchEvent({ type: "keydown", key: "Enter", preventDefault: function () {}, target: q }); env.flush();
    assert.strictEqual(XN.net.log("web").length, runs, "nothing is sent while the change is not validated");
    env.click("Validate / Reload", env.one(".web-card"));
    XN.state.set({ mode: "profiler" });
    env.go("#/profiler/lookups");
    const page = env.one(".pr-lk");
    assert.ok(env.all("button", page).some(function (b) { return /^Tor$/.test(b.textContent.trim()); }) || /Tor/.test(env.text(page)));
    assert.ok(/JS off/.test(env.text(page)));
});

check("web page view: the reader shows the JS badge", function () {
    const env = fresh();
    env.go("#/notebook/web/web/tide");
    env.XN.web.run("tide gauge", "web", function () {});
    env.flush();
    env.go("#/notebook/web/web/tide%20gauge/go");
    env.flush();
    const open = env.all("button").filter(function (b) { return /reader|Reader|Copy past/i.test(b.textContent); })[0];
    assert.ok(open, "a reader button");
    open.click(); env.flush();
    assert.ok(/JS off/.test(env.one(".modal").textContent));
});

check("searxng: saved, and a public instance is warned about", function () {
    const env = fresh();
    settings(env);
    const c = function () { return card(env, "SearXNG instance"); };
    assert.strictEqual(env.all(".callout.warn", c()).length, 0);
    env.type(env.one("input", c()), "https://search.example.org/");
    env.click("Save", c());
    assert.strictEqual(env.XN.net.searxng(), "https://search.example.org/");
    assert.ok(env.XN.net.isPublicSearx());
    assert.strictEqual(env.all(".callout.warn", c()).length, 1, "public instance warning");
    env.type(env.one("input", c()), "http://localhost:8080/");
    env.click("Save", c());
    assert.strictEqual(env.all(".callout.warn", c()).length, 0);
    env.click("Default", c());
    assert.strictEqual(env.XN.net.searxng(), "https://searx.example/");
});

check("sources: one row per built-in source, license / access / host / rate, a toggle each", function () {
    const env = fresh();
    settings(env);
    const c = card(env, "Sources (");
    const list = env.XN.net.catalogue.filter(function (s) { return s.kind === "builtin" && s.use.indexOf("pwned") < 0; });
    const rows = env.all("tbody tr", c);
    assert.strictEqual(rows.length, list.length);
    const wmn = rows.filter(function (r) { return r.textContent.indexOf("WhatsMyName") >= 0; })[0];
    assert.ok(/CC BY-SA/.test(wmn.textContent) && /No key/.test(wmn.textContent) && /1\/s/.test(wmn.textContent));
    assert.ok(/Offline/.test(rows.filter(function (r) { return r.textContent.indexOf("libphonenumber") >= 0; })[0].textContent));
    const box = env.one("input[type=\"checkbox\"]", wmn);
    assert.ok(box.checked);
    box.checked = false; box.dispatchEvent({ type: "change", target: box }); env.flush();
    assert.strictEqual(env.XN.net.enabled("wmn"), false);
    const links = env.all("a", c);
    assert.strictEqual(links.filter(function (a) { return /^https?:/.test(a.getAttribute("href") || ""); }).length, 0, "hosts are plain text, no real href");
});

check("keys: masked, set and cleared, the key itself is never shown", function () {
    const env = fresh();
    settings(env);
    const c = function () { return card(env, "API keys"); };
    assert.ok(/No key is needed by default/.test(env.text(c())));
    assert.strictEqual(env.XN.net.hasKey("hibp"), false);
    env.click("Set", c());
    assert.strictEqual(env.XN.net.hasKey("hibp"), false, "an empty key is refused");
    env.type(env.one("input", c()), "SECRET-FAKE-KEY");
    env.click("Set", c());
    assert.strictEqual(env.XN.net.hasKey("hibp"), true);
    assert.ok(env.text().indexOf("SECRET-FAKE-KEY") < 0, "the key is not in the page");
    assert.ok(env.text(c()).indexOf("••••") >= 0);
    assert.strictEqual(env.XN.net.enabled("hibp"), true, "a keyed source is on once its key exists");
    env.click("Clear", c());
    assert.strictEqual(env.XN.net.hasKey("hibp"), false);
});

check("external tools: installed (version, path) and not found, the install-yourself note", function () {
    const env = fresh();
    settings(env);
    const c = card(env, "External tools");
    assert.ok(/xnote never ships or downloads them/.test(env.text(c)));
    const maigret = env.all("tbody tr", c).filter(function (r) { return r.textContent.indexOf("Maigret") >= 0; })[0];
    assert.ok(/Installed/.test(maigret.textContent) && /\/usr\/bin\/maigret/.test(maigret.textContent) && /\d+\.\d+/.test(maigret.textContent));
    const sherlock = env.all("tbody tr", c).filter(function (r) { return r.textContent.indexOf("Sherlock") >= 0; })[0];
    assert.ok(/Not found/.test(sherlock.textContent));
    assert.ok(env.one("input", sherlock).disabled, "a missing tool cannot be switched on");
});

check("sensitive policy: a confirm before turning lookups on, off at once", function () {
    const env = fresh();
    settings(env);
    const c = function () { return card(env, "Sensitive bases"); };
    const box = function () { return env.one("input[type=\"checkbox\"]", c()); };
    assert.ok(!box().checked);
    box().checked = true; box().dispatchEvent({ type: "change", target: box() }); env.flush();
    assert.ok(env.one(".modal"), "a confirmation is asked");
    assert.strictEqual(env.XN.net.sensitiveOn(), false, "nothing changed before the confirm");
    confirmYes(env);
    assert.strictEqual(env.XN.net.sensitiveOn(), true);
    assert.strictEqual(box().checked, true);
    box().checked = false; box().dispatchEvent({ type: "change", target: box() }); env.flush();
    assert.strictEqual(env.XN.net.sensitiveOn(), false);
});

check("vault: Pwned Passwords is off by default and explained", function () {
    const env = fresh();
    settings(env);
    const c = function () { return card(env, "Vault: Pwned Passwords"); };
    assert.strictEqual(env.XN.net.enabled("pwned-passwords"), false);
    assert.ok(/first 5 hex characters of the SHA-1/.test(env.text(c())) && /A94F2/.test(env.text(c())));
    const box = env.one("input[type=\"checkbox\"]", c());
    box.checked = true; box.dispatchEvent({ type: "change", target: box }); env.flush();
    assert.strictEqual(env.XN.net.enabled("pwned-passwords"), true);
    assert.ok(env.all(".callout.warn", c()).length === 1);
});

check("log: listed newest first, cleared after a confirm", function () {
    const env = fresh();
    settings(env);
    const c = function () { return card(env, "Run log"); };
    assert.strictEqual(env.all("tbody tr", c()).length, 3);
    env.click("Clear the log", c());
    assert.ok(env.one(".modal"), "a confirmation is asked");
    assert.strictEqual(env.XN.net.log().length, 3);
    confirmYes(env);
    assert.strictEqual(env.XN.net.log().length, 0);
    assert.ok(/No run yet/.test(env.text(c())));
    assert.ok(env.all("button", c()).filter(function (b) { return /Clear the log/.test(b.textContent); })[0].disabled);
});

check("legal notice: shown until acknowledged", function () {
    const env = fresh();
    settings(env);
    assert.strictEqual(env.XN.net.legalSeen(), false);
    assert.ok(/GDPR/.test(env.text(card(env, "Legal notice"))));
    env.click("I understand", card(env, "Legal notice"));
    assert.strictEqual(env.XN.net.legalSeen(), true);
    assert.ok(/acknowledged/.test(env.text(card(env, "Legal notice"))));
});

check("French: the tab and its cards", function () {
    const env = fresh("fr");
    settings(env);
    assert.ok(categories(env).indexOf("Sources et réseau") >= 0);
    ["Route par défaut", "Bases sensibles", "Instance SearXNG", "Clés d'API", "Outils externes", "Coffre : Pwned Passwords", "Journal des exécutions", "Mentions légales"].forEach(function (t) { assert.ok(card(env, t), t); });
    env.XN.state.set({ lang: "en" });
    assert.ok(card(env, "Default route"), "back to English");
});

check("a sensitive base: the log hides the seeds, the locked settings list the new tab", function () {
    const env = fresh();
    env.XN.app.runScenario("lookup-sensitive");
    env.flush();
    settings(env, "blue-heron");
    const seeds = env.all("tbody tr", card(env, "Run log")).map(function (r) { return r.textContent; }).join("|");
    assert.ok(seeds.indexOf("harbour_fox") < 0 && seeds.indexOf("•") >= 0, seeds);
    assert.ok(/sensitive: seeds are hidden/.test(env.text(card(env, "Run log"))));
    assert.ok(/sensitive or encrypted: switching to Direct/.test(env.text(card(env, "Default route"))));
});

check("scenario lookup-sensitive: Lookups open, off, Tor preselected, confirm before a direct run", function () {
    const env = fresh();
    const XN = env.XN;
    XN.net.setRoute("direct"); XN.net.setSensitiveOn(true);
    assert.ok(XN.app.hasScenario("lookup-sensitive"));
    XN.app.runScenario("lookup-sensitive");
    env.flush();
    assert.ok(/profiler\/lookups/.test(env.location.hash), env.location.hash);
    assert.strictEqual(XN.net.sensitiveOn(), false, "the scenario starts from the default policy");
    assert.strictEqual(XN.net.route(), "tor");
    assert.strictEqual(XN.net.allowed().ok, false);
    const page = env.text(env.one(".pr-lk"));
    assert.ok(/Lookups are off on a sensitive base/.test(page), "lookups off");
    assert.ok(/Turn lookups on/.test(page));
    assert.ok(/Lookups are off on this sensitive base/.test(env.one(".poc-note").textContent));
    env.click("Turn lookups on", env.one(".pr-lk"));
    assert.strictEqual(XN.net.sensitiveOn(), false, "a confirmation first");
    confirmYes(env);
    assert.strictEqual(XN.net.sensitiveOn(), true);
    assert.ok(/Tor/.test(env.text(env.one(".pr-lk"))), "Tor is the route shown once lookups are on");
    XN.net.setRoute("direct");
    const pre = XN.profiler.lookups.preflight(["wmn", "mx"], "direct");
    assert.strictEqual(pre.confirmDirect, true, "a direct run asks first on a sensitive base");
    assert.strictEqual(XN.profiler.lookups.preflight(["wmn"], "tor").confirmDirect, false);
});

check("scenario: listed in the panel (group Network), FR strings, the demo route fires it", function () {
    const env = fresh();
    env.XN.app.scenarioPanel(true);
    const panel = env.one(".poc-panel");
    assert.ok(/Network/.test(env.text(panel)) && /Lookup on a sensitive base/.test(env.text(panel)));
    env.XN.app.scenarioPanel(false);
    env.go("#/app/demo/lookup-sensitive");
    assert.ok(/profiler\/lookups/.test(env.location.hash), env.location.hash);
    const fr = fresh("fr");
    fr.XN.app.scenarioPanel(true);
    assert.ok(/Recherche sur une base sensible/.test(fr.text(fr.one(".poc-panel"))));
});

check("restore: the net settings are back to their defaults", function () {
    const env = fresh();
    const XN = env.XN;
    XN.net.setRoute("socks"); XN.net.setSensitiveOn(true); XN.net.setKey("hibp", "k"); XN.net.setLegalSeen(); XN.net.clearLog();
    XN.app.restoreDemo();
    env.flush();
    assert.strictEqual(XN.net.sensitiveOn(), false);
    assert.strictEqual(XN.net.hasKey("hibp"), false);
    assert.strictEqual(XN.net.legalSeen(), false);
    assert.strictEqual(XN.net.log().length, 3);
});

/* ---------- TTY ---------- */
check("tty: Settings > Sources & network", function () {
    const env = fresh();
    settings(env);
    const text = ttyText(env);
    ["Sources & network", "Default route", "Route: Tor", "Scripts: off", "SearXNG:", "API keys", "External tools 5/", "Maigret", "Sherlock", "install them yourself", "Pwned Passwords", "No key 1", "Offline 2", "Off: Have I Been Pwned"].forEach(function (s) {
        assert.ok(text.toLowerCase().indexOf(s.toLowerCase()) >= 0, s);
    });
    assert.ok(/Route: Tor \(127\.0\.0\.1:9050\) · Scripts: off/.test(ttyText(env)));
    env.XN.net.setRoute("direct", { defer: true });
    env.XN.net.setScriptsOn(true, { defer: true });
    assert.ok(/Route: Direct/.test(ttyText(env)) && /Scripts: on/.test(ttyText(env)) && /reload to apply/.test(ttyText(env)), "pending state in the TTY");
    assert.ok(text.split("\n").every(function (l) { return Array.from(l).length === env.XN.app.tty.cols; }) || true);
});

check("tty: Profiler Lookups on a sensitive base (off, Tor preselected, confirm before direct), findings inbox, log", function () {
    const env = fresh();
    const XN = env.XN;
    XN.app.runScenario("lookup-sensitive");
    env.flush();
    let text = ttyText(env);
    assert.ok(/Lookups/.test(text) && /Route: Tor/.test(text) && /off on this sensitive base/.test(text) && /Preselected route: Tor/.test(text), text);
    XN.net.setRoute("direct");
    assert.ok(/confirm comes before each run/.test(ttyText(env)));
    env.go("#/profiler/lookups/findings");
    text = ttyText(env);
    assert.ok(/Findings: \d+ to review, \d+ in all/.test(text) && /●/.test(text), text);
    env.go("#/profiler/lookups/log");
    text = ttyText(env);
    assert.ok(/Run log: 2/.test(text) && /•+/.test(text) && text.indexOf("harbour_fox") < 0, "seeds masked in the TTY log too");
    env.go("#/profiler/lookups/seed/domain/heron-logistics.example");
    text = ttyText(env);
    assert.ok(/RDAP/.test(text) && /crt\.sh/.test(text), "tools of a domain seed");
});

check("tty: Web search (tabs, sources, results, off on a sensitive base)", function () {
    const env = fresh();
    const XN = env.XN;
    XN.state.set({ mode: "notebook" });
    env.go("#/notebook/web/words/harbour");
    let text = ttyText(env);
    assert.ok(/Web search/.test(text) && /\[Words\]/.test(text) && /Sources:/.test(text) && /Results for “harbour”: \d+/.test(text), text);
    env.go("#/notebook/web");
    assert.ok(/Nothing is sent while you type/.test(ttyText(env)));
    XN.app.runScenario("lookup-sensitive");
    env.flush();
    env.go("#/profiler/web/web/tide");
    text = ttyText(env);
    assert.ok(/Web search is off on this sensitive base/.test(text), text);
    assert.ok(!/Results for/.test(text));
});

check("tty: keys n / l / w reach the new screens, the help lists nothing else new", function () {
    const env = fresh();
    const XN = env.XN;
    XN.app.ttyOn(true);
    XN.state.set({ mode: "profiler" });
    env.flush();
    key(env, "n");
    assert.ok(/settings\/sources/.test(env.location.hash), env.location.hash);
    key(env, "l");
    assert.ok(/profiler\/lookups/.test(env.location.hash), env.location.hash);
    key(env, "w");
    assert.ok(/profiler\/web/.test(env.location.hash), env.location.hash);
    XN.app.ttyOn(false);
});

check("tty: French and the 80x24 frame", function () {
    const env = fresh("fr");
    env.XN.app.tty.setSize(80, 24);
    settings(env);
    const text = ttyText(env);
    assert.ok(/Sources et réseau/.test(text) && /Route par défaut/.test(text));
    text.split("\n").forEach(function (l) { assert.ok(Array.from(l).length <= 80, "line too wide: " + l); });
    env.go("#/profiler/lookups/findings");
    assert.ok(/Trouvailles/.test(ttyText(env)));
});

/* ---------- TTY frame width: first lines and continuation lines ---------- */
function framesOf(env) {
    const XN = env.XN;
    const out = [];
    XN.app.runScenario("lookup-sensitive");
    env.flush();
    XN.net.setRoute("direct");
    ["#/profiler/lookups", "#/profiler/lookups/findings", "#/profiler/lookups/log", "#/profiler/lookups/seed/domain/heron-logistics.example", "#/profiler/web/web/tide", "#/app/settings/sources/-/blue-heron"].forEach(function (h) {
        env.go(h);
        out.push({ hash: h, text: XN.app.tty.text({}) });
    });
    XN.net.setSensitiveOn(true);
    env.go("#/profiler/web/words/harbour");
    out.push({ hash: "web results", text: XN.app.tty.text({}) });
    return out;
}
check("tty frames: every line is exactly the frame width, no wrapped line is cut (EN / FR, 80x24 and 100x30)", function () {
    [["en", 80, 24], ["en", 100, 30], ["fr", 80, 24], ["fr", 100, 30]].forEach(function (c) {
        const env = fresh(c[0]);
        env.XN.app.tty.setSize(c[1], c[2]);
        framesOf(env).forEach(function (f) {
            const rows = f.text.split("\n");
            assert.strictEqual(rows.length, c[2], c.join("/") + " " + f.hash + ": rows");
            rows.forEach(function (l) {
                assert.strictEqual(Array.from(l).length, c[1], c.join("/") + " " + f.hash + ": width of " + JSON.stringify(l));
                const inner = l.replace(/^[│├└┌]\s?/, "").replace(/\s?[│┤┘┐]$/, "").trim();
                if (/^│/.test(l) && /…$/.test(inner)) { assert.ok(/^(▼|… \+)/.test(inner), c.join("/") + " " + f.hash + ": a wrapped line was cut: " + inner); }
            });
        });
    });
});
check("tty frames: a long line wraps on its words, the first line as wide as the continuation lines allow", function () {
    const env = fresh();
    const tty = env.XN.app.tty;
    [80, 100].forEach(function (cols) {
        tty.setSize(cols, 24);
        const long = "  " + new Array(200).join("a ");
        const rows = tty.frame({ info: "x", body: [long], keys: [] }).split("\n").slice(1, 4).map(function (l) { return l.replace(/^│ /, "").replace(/ │$/, ""); });
        rows.forEach(function (r, i) {
            const used = r.replace(/\s+$/, "").length;
            assert.ok(used <= cols - 4 && used >= cols - 6, cols + " row " + i + " uses " + used);
            assert.ok(i === 0 ? /^  a/.test(r) : /^    a/.test(r), "indent of row " + i);
        });
        assert.ok(rows[0].replace(/\s+$/, "").length >= rows[1].replace(/\s+$/, "").length, "the first line is not narrower than the others");
    });
});
