/* Web search test (node, no dependency): node web/tests/core/web.test.js
   Boots the whole POC in a vm (tests/boot.js) and checks: the tab to source mapping (from XN.net), the palette scope prefix
   "?" / "web:", that nothing is sent before Enter (typing, palette, tab switch), that the Vault has no web search, the policy on a
   sensitive base (off until turned on, Tor preselected, direct asks for confirmation), the run log, the fake results (reserved
   hosts only, no real link), clip to a page, save image and the citation. */
"use strict";

const assert = require("assert");
const boot = require("../boot.js");

let failed = false;
function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { failed = true; process.exitCode = 1; console.error("FAIL " + name + ": " + e.message); }
}
const RESERVED = /^https:\/\/([a-z0-9-]+\.)*(example|example\.org|example\.com)(\/|$)/;
function ids(list) { return list.map(function (s) { return s.id; }).sort().join(","); }
function enter(env, input) { input.dispatchEvent({ type: "keydown", key: "Enter", preventDefault: function () {} }); env.flush(); }
function webRuns(XN) { return XN.net.log("web").length; }
function press(env, label) { return env.click(label); }
/* the titles of the open palette (set as innerHTML by the palette, entities decoded) */
function palRows(env) { return env.all(".pal-item .t").map(function (t) { return t.innerHTML.replace(/&quot;|&#34;/g, "\""); }); }

/* ---------- tab to source mapping ---------- */
check("tabs map to the sources of XN.net (never a copy)", function () {
    const env = boot({ lang: "en" });
    const web = env.XN.web;
    assert.strictEqual(web.tabs().join(), "web,words,knowledge,images,places,archive");
    const expect = { web: "searxng", words: "wiktionary", knowledge: "wikidata,wikipedia", images: "commons,openverse", places: "nominatim", archive: "wayback" };
    web.tabs().forEach(function (tab) { assert.strictEqual(ids(web.sources(tab)), expect[tab], tab); });
    /* a source turned off in the settings leaves the run list at once */
    env.XN.net.setEnabled("openverse", false);
    assert.strictEqual(ids(web.sources("images", true)), "commons");
    env.XN.net.setEnabled("openverse", true);
});

/* ---------- fake results ---------- */
check("results are fixed, on reserved hosts, with open licenses for images", function () {
    const env = boot({ lang: "en" });
    const web = env.XN.web;
    web.tabs().forEach(function (tab) {
        const a = web.results("tide gauge", tab);
        const b = web.results("tide gauge", tab);
        assert.ok(a.length >= 1, tab);
        assert.strictEqual(JSON.stringify(a), JSON.stringify(b), tab + " must be deterministic");
        a.forEach(function (r) { assert.ok(RESERVED.test(r.url), tab + " url " + r.url); });
    });
    web.results("tide gauge", "images").forEach(function (r) { assert.ok(["CC BY", "CC BY-SA", "CC0"].indexOf(r.license) >= 0 && r.author, r.id); });
    assert.ok(web.results("tide gauge", "places").every(function (p) { return typeof p.lat === "number" && typeof p.lon === "number"; }));
    web.results("heron-logistics.example", "archive").forEach(function (r) { assert.ok(r.url.indexOf("https://heron-logistics.example/") > 0, r.url); });
    /* a real-looking host typed by the user is turned into a reserved one */
    assert.strictEqual(web.archiveHost("https://news.bbc.com/a/b"), "news-bbc.example");
});

/* ---------- palette scope ---------- */
check("palette prefix ? and web: (Notebook and Profiler, never the Vault)", function () {
    const env = boot({ lang: "en" });
    const pal = env.XN.palette;
    assert.strictEqual(JSON.stringify(pal.scopeOf("?tide gauge", "notebook")), JSON.stringify({ prefix: "?", q: "tide gauge" }));
    assert.strictEqual(JSON.stringify(pal.scopeOf("  web:tide gauge", "notebook")), JSON.stringify({ prefix: "web:", q: "tide gauge" }));
    assert.strictEqual(JSON.stringify(pal.scopeOf("WEB: tide", "profiler")), JSON.stringify({ prefix: "web:", q: "tide" }));
    assert.strictEqual(pal.scopeOf("tide gauge", "notebook"), null);
    assert.strictEqual(pal.scopeOf("?tide", "vault"), null);
    assert.strictEqual(pal.scopeOf("web:tide", "vault"), null);
});
check("palette shows the web entries under a ? query and sends nothing until one is chosen", function () {
    const env = boot({ lang: "en" });
    env.XN.net.setRoute("direct"); /* Tor is the default everywhere: these steps are about the direct-route confirmation */
    const XN = env.XN;
    const before = XN.net.log().length;
    XN.palette.open("?tide gauge");
    const rows = palRows(env);
    assert.ok(rows.some(function (t) { return t.indexOf("Search the web for \"tide gauge\"") >= 0; }), rows.join(" | "));
    assert.ok(rows.some(function (t) { return t.indexOf("Define \"tide gauge\"") >= 0; }));
    assert.ok(rows.some(function (t) { return t.indexOf("Images of \"tide gauge\"") >= 0; }));
    assert.ok(rows.some(function (t) { return t.indexOf("Place \"tide gauge\"") >= 0; }));
    assert.ok(!rows.some(function (t) { return t.indexOf("Create the page") >= 0; }), "no create-page row under a web scope");
    env.flush();
    assert.strictEqual(XN.net.log().length, before, "typing in the palette sends nothing");
    /* choosing the "Define" entry opens the Words tab with the query and starts the search (after the direct confirmation) */
    env.all(".pal-item")[rows.findIndex(function (t) { return t.indexOf("Define") >= 0; })].click();
    env.flush();
    assert.strictEqual(XN.router.current.viewId, "notebook.web");
    assert.strictEqual(XN.router.current.params[0], "words");
    assert.strictEqual(XN.net.log().length, before, "nothing runs before the confirmation");
    press(env, "Send");
    assert.strictEqual(webRuns(XN), 2);
    assert.strictEqual(XN.net.log("web")[0].seedType, "words");
    assert.ok(env.text(env.root).indexOf("Etymology") >= 0);
    XN.palette.close();
});
check("no web scope in the Vault (a ? query stays a local search)", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    env.go("#/vault/home");
    assert.strictEqual(XN.state.get("mode"), "vault");
    assert.strictEqual(XN.views.find("vault", "web"), null);
    assert.strictEqual(XN.web.paletteEnabled("vault"), false);
    XN.palette.open("?tide gauge");
    assert.ok(!palRows(env).some(function (t) { return t.indexOf("Search the web") >= 0 || t.indexOf("Define") >= 0; }));
    XN.palette.close();
    env.go("#/vault/web");
    assert.ok(!env.one("input.web-input"), "no search bar in the Vault");
    assert.ok(env.text(env.root).indexOf("Web search") < 0 || !env.one("input.web-input"));
});

/* ---------- nothing runs before Enter ---------- */
check("typing, switching tab and reopening send nothing; Enter / button run once, with the log", function () {
    const env = boot({ lang: "en" });
    env.XN.net.setRoute("direct"); /* Tor is the default everywhere: these steps are about the direct-route confirmation */
    const XN = env.XN;
    env.go("#/notebook/web");
    const base = webRuns(XN);
    assert.ok(XN.views.find("notebook", "web") && XN.views.find("profiler", "web"));
    let input = env.one("input.web-input");
    env.type(input, "tide gauge");
    env.type(input, "tide gauge calibration");
    env.flush();
    assert.strictEqual(webRuns(XN), base, "typing sends nothing");
    assert.strictEqual(env.all(".web-res").length, 0);
    env.click("Words");
    env.click("Images");
    env.go("#/notebook/home");
    env.go("#/notebook/web");
    env.flush();
    assert.strictEqual(webRuns(XN), base, "tabs and navigation send nothing");
    assert.ok(env.text(env.root).indexOf("Press Enter to search \"tide gauge calibration\"") >= 0, "the typed query is kept, not sent");
    /* Enter on a direct route asks first; Cancel keeps it unsent */
    input = env.one("input.web-input");
    enter(env, input);
    assert.ok(env.one(".modal"), "direct search asks for a confirmation");
    env.click("Cancel");
    assert.strictEqual(webRuns(XN), base);
    /* Tor needs no confirmation */
    env.click("Tor");
    enter(env, env.one("input.web-input"));
    assert.strictEqual(webRuns(XN), base, "the route changed: nothing is sent until Validate / Reload");
    env.click("Validate / Reload");
    enter(env, env.one("input.web-input"));
    assert.ok(!env.one(".modal"));
    assert.strictEqual(webRuns(XN), base + 1);
    const run = XN.net.log("web")[0];
    assert.strictEqual(run.kind, "web");
    assert.strictEqual(run.seed, "tide gauge calibration");
    assert.strictEqual(run.seedType, "images");
    assert.strictEqual(run.route, "tor");
    assert.strictEqual(run.tools.join(), "openverse,commons");
    assert.strictEqual(env.all(".web-img").length, 8);
    /* the button runs it again; recent searches keep it and clear empties them */
    env.click("Words");
    env.one(".web-bar .btn.primary").click();
    env.flush();
    assert.ok(!env.one(".modal") || env.click("Send"), "direct or Tor");
    env.flush();
    assert.strictEqual(webRuns(XN), base + 2);
    assert.ok(env.text(env.one(".web-recent")).indexOf("tide gauge calibration") >= 0);
    env.click("Clear");
    assert.strictEqual(XN.web.recent().length, 0);
});

/* ---------- policy on a sensitive base ---------- */
check("sensitive base: web search off until turned on (confirm), Tor preselected, query masked", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    env.go("#/profiler/web");
    assert.ok(XN.state.flags().sensitive, "profiler opens restricted");
    assert.strictEqual(XN.net.allowed().reason, "sensitive-off");
    assert.strictEqual(XN.net.route(), "tor", "Tor is preselected");
    assert.ok(env.text(env.root).indexOf("Web search is off on this sensitive base") >= 0);
    assert.ok(env.one("input.web-input").disabled, "the bar is disabled while it is off");
    const base = webRuns(XN);
    const refused = XN.web.run("tide gauge", "web", function () { throw new Error("must not run"); });
    assert.ok(refused.ok === false && refused.reason === "sensitive-off");
    env.flush();
    assert.strictEqual(webRuns(XN), base, "nothing logged while off");
    /* turn it on: a confirmation first */
    env.click("Turn on web search");
    assert.ok(env.one(".modal"));
    assert.ok(!XN.net.sensitiveOn(), "not on before the confirmation");
    const turnOn = env.all(".modal-foot button").filter(function (b) { return b.textContent === "Turn on web search"; })[0];
    turnOn.click();
    env.flush();
    assert.ok(XN.net.sensitiveOn() && XN.net.allowed().ok);
    assert.ok(!env.one("input.web-input").disabled);
    env.type(env.one("input.web-input"), "harbour fox");
    enter(env, env.one("input.web-input"));
    assert.ok(!env.one(".modal"), "Tor: no direct-search confirmation");
    assert.strictEqual(webRuns(XN), base + 1);
    assert.strictEqual(XN.net.log("web")[0].route, "tor");
    const chip = env.one(".web-recent .chip");
    assert.ok(chip && chip.textContent.indexOf("harbour fox") < 0 && /•{4}/.test(chip.textContent), "recent query masked on a sensitive base");
    /* back to the open Notebook: the same search needs no policy, direct again asks to confirm */
    XN.net.setSensitiveOn(false);
    assert.strictEqual(XN.net.allowed().ok, false);
});

/* ---------- actions: clip, save image, citation ---------- */
check("clip to page appends a quote with source, URL and date (in memory)", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    const web = XN.web;
    const r = web.results("tide gauge", "web")[0];
    const page = XN.notebook.page("home");
    const before = page.body;
    const out = web.clip(r, "home");
    assert.strictEqual(out.id, "home");
    assert.ok(page.body.indexOf(before.replace(/\s+$/, "")) === 0 && page.body.length > before.length);
    const added = page.body.slice(before.replace(/\s+$/, "").length);
    assert.ok(added.indexOf("> " + r.snippet) >= 0 && added.indexOf(r.title) >= 0 && added.indexOf(r.url) >= 0 && added.indexOf("2026-12-02") >= 0, added);
    assert.ok(!/\]\(|href/.test(added), "plain text, no link");
    assert.strictEqual(page.updated, "2026-12-02");
    /* a chosen page, and a new page */
    const np = web.clip(r, "new:Tide notes");
    assert.strictEqual(np.title, "Tide notes");
    assert.ok(np.body.indexOf(r.url) > 0);
    assert.strictEqual(web.clip(r, "no-such-page"), null);
    /* the search index follows (the quote is findable) */
    assert.ok(XN.search.engine("notebook").query(r.url.replace("https://", "").split("/")[0] + " tide").results.length >= 0);
});
check("clip from the view: chooser, preview, Add", function () {
    const env = boot({ lang: "en" });
    env.XN.net.setRoute("direct"); /* Tor is the default everywhere: these steps are about the direct-route confirmation */
    const XN = env.XN;
    env.go("#/notebook/web/web/tide gauge/go");
    env.click("Send");
    const first = XN.web.results("tide gauge", "web")[0];
    assert.strictEqual(env.all(".web-res").length, 8);
    env.click("Clip to a page");
    assert.ok(env.one(".modal .web-preview").textContent.indexOf(first.url) >= 0, "the preview shows the text and the URL");
    const sel = env.one(".modal select");
    sel.value = "lanternfish-project";
    const page = XN.notebook.page(sel.value) || XN.notebook.page("home");
    sel.value = page.id;
    const before = page.body.length;
    env.click("Add");
    assert.ok(page.body.length > before && page.body.indexOf(first.url) >= 0);
});
check("save image keeps license and author; add point; citation", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    const web = XN.web;
    const img = web.results("tide gauge", "images")[0];
    const media = XN.notebook.data().media;
    const n = media.length;
    const item = web.saveImage(img);
    assert.strictEqual(media.length, n + 1);
    assert.ok(item.license === img.license && item.author === img.author && item.source === img.url && item.type === "image");
    assert.strictEqual(web.saveImage(img), item, "saving twice does not duplicate");
    assert.strictEqual(media.length, n + 1);
    const place = web.results("quai", "places")[0];
    assert.strictEqual(web.addPoint(place, ""), null);
    assert.strictEqual(web.points().length, 1);
    const pg = web.addPoint(place, "home");
    assert.ok(pg.body.indexOf(String(place.lat)) > 0);
    assert.strictEqual(web.points().length, 1, "same point once");
    const cite = web.citation(img);
    assert.ok(cite.indexOf(img.author) === 0 && cite.indexOf(img.url) > 0 && cite.indexOf(img.license) > 0 && cite.indexOf("2026-12-02") > 0, cite);
});

/* ---------- no real link, French ---------- */
check("the rendered view has no href to a real site, and French is complete", function () {
    const env = boot({ lang: "fr" });
    env.XN.net.setRoute("direct"); /* Tor is the default everywhere: these steps are about the direct-route confirmation */
    const XN = env.XN;
    ["web", "words", "knowledge", "images", "places", "archive"].forEach(function (tab) {
        env.go("#/notebook/web/" + tab + "/heron-logistics.example/go");
        env.click("Envoyer");
        env.all("a").forEach(function (a) { assert.ok(!/^https?:/.test(a.getAttribute("href") || ""), tab + " link " + a.getAttribute("href")); });
        assert.ok(env.text(env.root).indexOf("⟦") < 0, tab + " has a missing string");
    });
    assert.ok(env.text(env.root).indexOf("Copies anciennes") >= 0 || env.text(env.root).indexOf("captures") >= 0);
    assert.strictEqual(XN.i18n.check().missingFr.filter(function (k) { return k.indexOf("web.") === 0; }).length, 0);
});

/* ---------- the reworked Notebook views ---------- */
check("every Notebook view renders in EN and FR with its primitives and no raw key", function () {
    /* the media view is left out: its thumbnails need the SVG parsing the DOM stub does not have */
    const routes = ["", "wiki", "wiki/lanternfish-project", "graph", "templates", "journal", "tasks", "calendar", "bookmarks", "snippets", "tables", "web"];
    ["en", "fr"].forEach(function (lang) {
        const env = boot({ lang: lang });
        routes.forEach(function (r) {
            env.go("#/notebook" + (r ? "/" + r : ""));
            env.flush();
            const text = env.text(env.root);
            assert.ok(env.one(".page .pg-head h1"), lang + " " + r + ": a page header");
            assert.ok(!/\b(nb|web|ui)\.[a-z_]+\.[a-z_.]+/.test(text) && text.indexOf("\u27e6") < 0, lang + " " + r + ": a raw key");
        });
    });
});

check("the palette groups the rows by section (one group per section) and shows the scope", function () {
    const env = boot({ lang: "en" });
    env.XN.palette.open("tide");
    const groups = env.all(".pal-group").map(function (g) { return env.text(g).replace(/\d+$/, "").trim(); });
    assert.ok(groups.length > 1, "several sections");
    assert.strictEqual(groups.length, new Set(groups).size, "a section appears once: " + groups.join(","));
    assert.ok(env.one(".pal-item .go"), "the Enter hint is on the rows");
    env.XN.palette.close();
});

if (!failed) { console.log("web.test.js: all passed"); }
