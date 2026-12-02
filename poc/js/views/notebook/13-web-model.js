/* xnote POC - Web search model (shared by the Notebook and Profiler views and the palette scope). Namespace: XN.web.
   Everything is simulated: fixed fake results built from the query (the same query always gives the same results), every URL is
   plain text on *.example or example.org, nothing is fetched. Sources by tab, the route, the policy, the SearXNG URL and the
   run log come from XN.net, read at call time (never at load time, never copied here).
   result = {id, tab, title, url, site, snippet, date, source, ...tab fields}. */
(function () {
    "use strict";

    const XN = window.XN;
    const web = (XN.web = { TABS: ["web", "words", "knowledge", "images", "places", "archive"], LICENSES: ["CC BY", "CC BY-SA", "CC0"] });
    const TAB_ICON = { web: "globe", words: "text", knowledge: "book", images: "image", places: "pin", archive: "archive" };
    const PALETTE_PREFIXES = ["?", "web:"];

    web.icon = function (tab) { return TAB_ICON[tab] || "globe"; };
    web.tabs = function () { return web.TABS.filter(function (t) { return XN.net.TABS.indexOf(t) >= 0; }); };

    /* ---------- Sources, policy, route (all from XN.net) ---------- */
    web.sources = function (tab, enabledOnly) { return XN.net.sources({ use: "web", tab: tab, enabled: !!enabledOnly }); };
    web.sourceNames = function (tab, enabledOnly) { return web.sources(tab, enabledOnly).map(function (s) { return s.name; }).join(", "); };
    web.allowed = function () { return XN.net.allowed(); };
    web.needsConfirm = function () { return XN.net.route() === "direct"; };
    web.routeLabel = function () {
        const p = XN.net.proxy();
        return p ? XN.t("web.route.badge.proxy", { label: p.label, addr: p.host + ":" + p.port }) : XN.t("web.route.badge.direct");
    };

    /* ---------- Recent searches (memory only) ---------- */
    const recents = [];
    web.recent = function () { return recents.slice(); };
    web.addRecent = function (q, tab) {
        const at = recents.findIndex(function (r) { return r.q === q && r.tab === tab; });
        if (at >= 0) { recents.splice(at, 1); }
        recents.unshift({ q: q, tab: tab, date: XN.util.today() });
        recents.length = Math.min(recents.length, 8);
    };
    web.clearRecent = function () { recents.length = 0; };
    /* the text shown for a recent query: masked on a sensitive base */
    web.recentLabel = function (r) { return XN.state.flags().sensitive ? "•".repeat(Math.max(4, Math.min(12, r.q.length))) : r.q; };

    /* ---------- Fake results ---------- */
    function pickN(rnd, count, pool) {
        const ids = [];
        for (let i = 1; i <= pool; i += 1) { ids.push(i); }
        for (let i = ids.length - 1; i > 0; i -= 1) { const j = Math.floor(rnd() * (i + 1)); const tmp = ids[i]; ids[i] = ids[j]; ids[j] = tmp; }
        return ids.slice(0, count);
    }
    function titleCase(q) { return q.replace(/\b[a-zà-ÿ]/gi, function (c) { return c.toUpperCase(); }); }
    /* a host that is always on a reserved name: the first word of what was typed + ".example" */
    function safeHost(text) {
        const raw = String(text).replace(/^[a-z]+:\/\//i, "").split(/[/?#\s]/)[0].toLowerCase();
        if (/(^|\.)example(\.org|\.com)?$/.test(raw) && /^[a-z0-9.-]+$/.test(raw)) { return raw; }
        return (XN.util.slug(raw.replace(/\.[a-z]{2,}$/, "")) || "site") + ".example";
    }
    web.archiveHost = safeHost;
    function slugOf(q) { return XN.util.slug(q) || "topic"; }
    function para(q, rnd, n) { return pickN(rnd, n, 4).map(function (i) { return XN.t("web.fake.para." + i, { q: q }); }); }

    const SITES = ["docs.example", "wiki.example", "blog.example", "forum.example", "news.example", "example.org", "guides.example", "notes.example"];
    const GIVEN = ["Ada", "Noor", "Mika", "Tomas", "Lena", "Iris", "Paolo", "Yuki"];
    const FAMILY = ["Lindqvist", "Okafor", "Marchetti", "Haldane", "Sato", "Rivera", "Kowalczyk", "Berg"];

    function webResults(q, tab) {
        const rnd = XN.util.rng("web:" + q);
        return pickN(rnd, 8, 8).map(function (i, k) {
            const site = SITES[Math.floor(rnd() * SITES.length)];
            const title = XN.t("web.fake.title." + i, { q: titleCase(q) });
            return { id: "web-" + slugOf(q) + "-" + k, tab: tab, title: title, site: site, url: "https://" + site + "/" + slugOf(q) + "/" + (k + 1), snippet: XN.t("web.fake.snip." + i, { q: q }),
                date: XN.util.addDays(XN.util.today(), -Math.floor(rnd() * 400)), source: "SearXNG", reader: para(q, rnd, 3) };
        });
    }
    function wordResults(q, tab) {
        const rnd = XN.util.rng("words:" + q);
        const base = q.toLowerCase().replace(/\s+/g, "-");
        const defs = [1, 2, 3].map(function (i) { return XN.t("web.fake.def." + i, { q: q }); });
        const tr = [["fr", base + "ette"], ["de", titleCase(base) + "ung"], ["es", base + "ito"], ["it", base + "ino"]];
        const etymology = XN.t("web.fake.ety.1", { q: q });
        return [{ id: "word-" + slugOf(q), tab: tab, title: q, site: "wiktionary.example", url: "https://wiktionary.example/wiki/" + slugOf(q), pos: XN.t("web.words.pos"),
            definitions: defs, etymology: etymology, translations: tr, ipa: "/" + base.replace(/[^a-z]/g, "").slice(0, 6) + "/", snippet: defs.join(" "), date: XN.util.today(), source: "Wiktionary", reader: [defs[0], etymology], seed: rnd() }];
    }
    function knowledgeResults(q, tab) {
        const rnd = XN.util.rng("know:" + q);
        const num = 1000 + Math.floor(rnd() * 8999);
        const year = 1700 + Math.floor(rnd() * 300);
        const summary = [1, 2, 3].map(function (i) { return XN.t("web.fake.sum." + i, { q: titleCase(q) }); }).join(" ");
        const facts = [["web.fact.instance", XN.t("web.fact.instance_v")], ["web.fact.country", XN.t("web.fact.country_v")], ["web.fact.inception", String(year)],
            ["web.fact.website", "https://" + slugOf(q) + ".example.org/"], ["web.fact.id", "Q" + num]];
        const related = pickN(rnd, 3, 6).map(function (i) { return titleCase(q) + " " + XN.t("web.fake.kind." + i); });
        return [{ id: "know-" + slugOf(q), tab: tab, title: titleCase(q), site: "wikipedia.example", url: "https://wikipedia.example/wiki/" + slugOf(q), summary: summary, facts: facts, related: related,
            snippet: summary, date: XN.util.today(), source: "Wikipedia / Wikidata", reader: [summary].concat(para(q, rnd, 2)) }];
    }
    function imageResults(q, tab) {
        const rnd = XN.util.rng("img:" + q);
        return pickN(rnd, 8, 8).map(function (i, k) {
            const lic = web.LICENSES[Math.floor(rnd() * web.LICENSES.length)];
            const source = k % 2 ? "Wikimedia Commons" : "Openverse";
            const host = k % 2 ? "commons.example" : "openverse.example";
            return { id: "img-" + slugOf(q) + "-" + k, tab: tab, title: titleCase(q) + " " + XN.t("web.fake.kind." + (((i - 1) % 6) + 1)), site: host, url: "https://" + host + "/image/" + (1000 + Math.floor(rnd() * 8999)),
                author: GIVEN[Math.floor(rnd() * GIVEN.length)] + " " + FAMILY[Math.floor(rnd() * FAMILY.length)], license: lic, source: source, seed: "web-" + slugOf(q) + "-" + k,
                size: 600000 + Math.floor(rnd() * 3000000), snippet: titleCase(q), date: XN.util.addDays(XN.util.today(), -Math.floor(rnd() * 900)) };
        });
    }
    function placeResults(q, tab) {
        const rnd = XN.util.rng("place:" + q);
        const lat0 = 48.0 + rnd() * 2;
        const lon0 = -4.5 + rnd() * 2;
        return pickN(rnd, 5, 6).map(function (i, k) {
            const lat = lat0 + (rnd() - 0.5) * 0.06;
            const lon = lon0 + (rnd() - 0.5) * 0.09;
            return { id: "place-" + slugOf(q) + "-" + k, tab: tab, title: titleCase(q) + " " + XN.t("web.fake.kind." + i), kind: XN.t("web.fake.kind." + i), site: "osm.example",
                address: (10 + Math.floor(rnd() * 80)) + " " + XN.t("web.fake.street") + ", " + XN.t("web.fake.town"), lat: Math.round(lat * 10000) / 10000, lon: Math.round(lon * 10000) / 10000,
                url: "https://osm.example/node/" + (100000 + Math.floor(rnd() * 899999)), source: "Nominatim", snippet: "", date: XN.util.today() };
        }).map(function (p) { p.snippet = p.title + ", " + p.address + " (" + p.lat + ", " + p.lon + ")"; return p; });
    }
    function archiveResults(q, tab) {
        const host = safeHost(q);
        const rnd = XN.util.rng("arch:" + host);
        const out = [];
        let days = 12 + Math.floor(rnd() * 20);
        for (let k = 0; k < 8; k += 1) {
            const date = XN.util.addDays(XN.util.today(), -days);
            const stamp = date.replace(/-/g, "") + "0" + Math.floor(rnd() * 9) + "1" + Math.floor(rnd() * 9) + "00";
            out.push({ id: "arch-" + host + "-" + k, tab: tab, title: host + " - " + date, site: "web.archive.example", url: "https://web.archive.example/web/" + stamp + "/https://" + host + "/", target: "https://" + host + "/",
                status: rnd() < 0.85 ? 200 : 301, size: 14000 + Math.floor(rnd() * 90000), date: date, source: "Wayback Machine", snippet: host + " (" + date + ")", reader: para(host, rnd, 3) });
            days += 20 + Math.floor(rnd() * 160);
        }
        return out;
    }
    const BUILD = { web: webResults, words: wordResults, knowledge: knowledgeResults, images: imageResults, places: placeResults, archive: archiveResults };
    /* the fixed fake results of a query in a tab (deterministic) */
    web.results = function (q, tab) { return BUILD[tab] ? BUILD[tab](String(q).trim(), tab) : []; };

    /* ---------- Run: policy, then a simulated delay, then the fake results and the run log ---------- */
    /* run(q, tab, done): {ok:false, reason} at once when the policy forbids it (nothing is logged, nothing is scheduled);
       else {ok:true} and done(results, run) after the delay. The caller asked the user for the direct-route confirmation before. */
    web.run = function (q, tab, done) {
        const text = String(q || "").trim();
        const allowed = XN.net.allowed();
        if (!allowed.ok) { return { ok: false, reason: allowed.reason }; }
        if (!text || BUILD[tab] === undefined) { return { ok: false, reason: "empty" }; }
        const tools = web.sources(tab, true).map(function (s) { return s.id; });
        if (!tools.length) { return { ok: false, reason: "no-source" }; }
        const delay = 350 + Math.floor(XN.util.rng("delay:" + text + tab)() * 500);
        setTimeout(function () {
            const items = web.results(text, tab);
            const rec = XN.net.addRun({ kind: "web", seedType: tab, seed: text, tools: tools, route: XN.net.route(), findings: items.length });
            web.addRecent(text, tab);
            if (done) { done(items, rec); }
        }, delay);
        return { ok: true, delay: delay };
    };

    /* ---------- Actions on a result ---------- */
    web.citation = function (r) {
        const lic = r.license ? ", " + r.license : "";
        const by = r.author ? r.author + ". " : "";
        return by + "\"" + r.title + "\". " + r.source + ", " + r.url + " (accessed " + XN.util.today() + ")" + lic + ".";
    };
    /* the Markdown quote appended to a page: the text, then the source, the URL and the date (plain text, no link) */
    web.clipText = function (r) {
        const body = String(r.snippet || r.title).replace(/\s+/g, " ").trim();
        return "\n> " + body + "\n> - " + r.title + " (" + r.source + "), " + r.url + ", " + XN.util.today() + "\n";
    };
    web.pointText = function (r) { return "\n- **" + r.title + "**, " + r.address + " (" + r.lat + ", " + r.lon + ") - " + r.url + ", " + XN.util.today() + "\n"; };
    function nb() { return XN.notebook; }
    web.pages = function () { return nb().data().pages.map(function (p) { return { id: p.id, title: p.title }; }); };
    /* the page being read in the wiki, kept to preselect it in the chooser */
    web.lastPage = "";
    XN.bus.on("route", function (ev) {
        const r = ev && ev.route;
        if (r && r.mode === "notebook" && r.name === "wiki" && r.params[0] && r.params[0] !== "new" && nb().page(r.params[0])) { web.lastPage = r.params[0]; }
    });
    web.defaultPage = function () { return web.lastPage && nb().page(web.lastPage) ? web.lastPage : (nb().page("home") ? "home" : nb().data().pages[0].id); };
    /* append text to a Notebook page, in memory; pageId "new:<title>" creates the page first. Returns the page. */
    web.appendTo = function (pageId, text) {
        let page;
        if (String(pageId).indexOf("new:") === 0) { page = nb().createPage(pageId.slice(4), "blank"); } else { page = nb().page(pageId); }
        if (!page) { return null; }
        page.body = page.body.replace(/\s+$/, "") + "\n" + text;
        page.updated = XN.util.today();
        nb().touch();
        return page;
    };
    web.clip = function (r, pageId) { return web.appendTo(pageId, web.clipText(r)); };
    web.createPageFrom = function (r) {
        const page = nb().createPage(r.title, "blank");
        page.body = page.body.replace(/\s+$/, "") + "\n\n" + r.snippet + "\n" + web.clipText({ snippet: "", title: r.title, source: r.source, url: r.url });
        page.updated = XN.util.today();
        nb().touch();
        return page;
    };
    web.mediaIdFor = function (r) { return "m-" + r.id; };
    /* save an image result to the media library with its license, author and source URL (in memory). Returns the media item. */
    web.saveImage = function (r) {
        const id = web.mediaIdFor(r);
        const media = nb().data().media;
        let item = XN.util.byId(media, id);
        if (!item) {
            item = { id: id, type: "image", title: r.title, ext: "jpg", size: r.size, seed: r.seed, tags: ["web", r.license.toLowerCase().replace(/\s+/g, "-")],
                caption: r.license + " - " + r.author + " - " + r.url, license: r.license, author: r.author, source: r.url, saved: XN.util.today() };
            media.unshift(item);
            nb().touch();
        }
        return item;
    };
    /* points added to the map of the base (memory only) */
    const points = [];
    web.points = function () { return points.slice(); };
    web.addPoint = function (r, pageId) {
        if (!points.some(function (p) { return p.id === r.id; })) { points.push({ id: r.id, title: r.title, lat: r.lat, lon: r.lon, address: r.address }); }
        return pageId ? web.appendTo(pageId, web.pointText(r)) : null;
    };
    web.clearPoints = function () { points.length = 0; };
    /* the fake page the reader shows for a result */
    web.readerPage = function (r) {
        return { id: r.id, url: r.url, title: r.title, site: r.site, saved: XN.util.today(), reader: (r.reader || [r.snippet]).concat([XN.t("web.reader.note")]), blocked: 6 + (r.title.length % 9), tags: [] };
    };

    /* ---------- Palette scope: "?query" or "web:query" ---------- */
    web.paletteEnabled = function (mode) { return mode !== "vault" && mode !== "app" && !!XN.views.find(mode, "web"); };
    web.hashFor = function (mode, tab, q, run) { return XN.router.href.apply(null, [mode + ".web", tab, q].concat(run ? ["go"] : [])); };
    XN.palette.addPrefix(PALETTE_PREFIXES, web.paletteEnabled);
    function paletteRows(mode, q) {
        const off = !XN.net.allowed().ok;
        const rows = [["web", "globe"], ["words", "text"], ["knowledge", "book"], ["images", "image"], ["places", "pin"]];
        if (/\./.test(q)) { rows.push(["archive", "archive"]); }
        return rows.map(function (r) {
            return { title: XN.t("web.pal." + r[0], { q: q }), icon: r[1], group: "web", meta: off ? XN.t("web.pal.meta_off") : XN.t("web.pal.meta"), run: function () { XN.router.go(web.hashFor(mode, r[0], q, true)); } };
        });
    }
    ["notebook", "profiler"].forEach(function (mode) {
        XN.palette.addAction(mode, function (query, scope) { return scope && scope.q && web.paletteEnabled(mode) ? paletteRows(mode, scope.q) : []; });
    });
    web.paletteRows = paletteRows;
})();
