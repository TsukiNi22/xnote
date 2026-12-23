/* xnote POC - XN.net: the shared contract of the OSINT lookups (Profiler) and the web search (Notebook, Profiler).
   Holds NO UI and NO fake results: the catalogue of sources and tools (real names and licenses, plain text), the route
   (direct / Tor / SOCKS5), the policy on a sensitive base, the SearXNG URL, the masked API keys, the run log, a fake SHA-256
   fingerprint and the argument arrays external tools would get. Everything is simulated: nothing here touches the network.
   State lives in XN.state under keys prefixed "net" (in memory is fine); every change emits XN.bus "net".
   Call XN.net at render time, never at load time. DOM-free: tests/core/net.test.js runs it under node. */
(function () {
    "use strict";

    const root = typeof window !== "undefined" ? window : global;
    const XN = (root.XN = root.XN || {});

    /* ---------- Catalogue ---------- */
    /* seeds: username email phone domain ip place company person image any ; tab (web): web words knowledge images places archive
       access: offline (nothing sent) | keyless (free public API) | key (user's own key) | links (only links the user opens) */
    function src(id, name, license, access, use, seeds, host, rate, extra) {
        return Object.assign({ id: id, name: name, license: license, kind: "builtin", access: access, use: use, seeds: seeds, tab: null, host: host, rate: rate, enabledDefault: true }, extra || {});
    }
    function tool(id, name, license, use, seeds, bin, installed, version, path) {
        return { id: id, name: name, license: license, kind: "external", access: "offline", use: use, seeds: seeds, tab: null, host: "", rate: "", enabledDefault: true, bin: bin, installed: installed, version: installed ? version : "", path: installed ? path : "" };
    }
    const L = ["lookup"];
    const W = ["web"];
    const catalogue = [
        /* built in: lookups */
        src("wmn", "WhatsMyName site list", "CC BY-SA 4.0", "keyless", L, ["username"], "many sites (WhatsMyName list)", "1/s"),
        src("mx", "E-mail syntax + MX (DNS)", "built in", "keyless", L, ["email"], "DNS resolver", "5/s"),
        src("gravatar", "Gravatar profile", "service terms", "keyless", L, ["email"], "gravatar.com", "1/s"),
        src("hibp", "Have I Been Pwned (breach list)", "service terms", "key", L, ["email"], "haveibeenpwned.com", "1/6s", { enabledDefault: false }),
        src("libphonenumber", "libphonenumber rules", "Apache-2.0", "offline", L, ["phone"], "", ""),
        src("rdap", "RDAP (whois)", "open protocol", "keyless", L, ["domain", "ip"], "rdap.org", "1/s"),
        src("dns", "DNS records", "built in", "keyless", L, ["domain", "ip"], "DNS resolver", "5/s"),
        src("crtsh", "crt.sh (certificates, sub-domains)", "service terms", "keyless", L, ["domain"], "crt.sh", "1/s"),
        src("internetdb", "Shodan InternetDB", "free, non-commercial", "keyless", L, ["ip"], "internetdb.shodan.io", "1/s"),
        src("overpass", "Overpass API (OpenStreetMap)", "ODbL", "keyless", L, ["place"], "overpass-api.de", "1/s"),
        src("gleif", "GLEIF (LEI)", "CC0", "keyless", L, ["company"], "api.gleif.org", "1/s"),
        src("fr-entreprises", "recherche-entreprises.api.gouv.fr", "Licence Ouverte 2.0", "keyless", L, ["company"], "recherche-entreprises.api.gouv.fr", "1/s"),
        src("exif", "Metadata read (EXIF / GPS / dates)", "built in", "offline", L, ["image"], "", ""),
        src("revimg", "Reverse image search (links only)", "-", "links", L, ["image"], "links the user opens", ""),
        /* built in: both a lookup and a web tab */
        src("wayback", "Wayback Machine (CDX)", "service terms", "keyless", ["lookup", "web"], ["domain"], "web.archive.org", "1/s", { tab: "archive" }),
        src("nominatim", "Nominatim (OpenStreetMap)", "ODbL", "keyless", ["lookup", "web"], ["place"], "nominatim.openstreetmap.org", "1/s", { tab: "places" }),
        src("wikidata", "Wikidata", "CC0", "keyless", ["lookup", "web"], ["company", "person"], "www.wikidata.org", "1/s", { tab: "knowledge" }),
        src("wikipedia", "Wikipedia", "CC BY-SA 4.0", "keyless", ["lookup", "web"], ["company", "person"], "wikipedia.org", "1/s", { tab: "knowledge" }),
        /* built in: web search only */
        src("searxng", "SearXNG (your instance)", "AGPL-3.0", "keyless", W, [], "your SearXNG instance", "1/s", { tab: "web" }),
        src("wiktionary", "Wiktionary", "CC BY-SA 4.0", "keyless", W, [], "wiktionary.org", "1/s", { tab: "words" }),
        src("openverse", "Openverse", "open licenses only", "keyless", W, [], "api.openverse.org", "1/s", { tab: "images" }),
        src("commons", "Wikimedia Commons", "open licenses only", "keyless", W, [], "commons.wikimedia.org", "1/s", { tab: "images" }),
        /* Vault: optional k-anonymity check, off by default */
        src("pwned-passwords", "Pwned Passwords (k-anonymity)", "service terms", "keyless", ["pwned"], [], "api.pwnedpasswords.com", "1/s", { enabledDefault: false }),
        /* optional external tools (fake detection on PATH) */
        tool("maigret", "Maigret", "MIT", L, ["username"], "maigret", true, "0.5.0", "/usr/bin/maigret"),
        tool("sherlock", "Sherlock", "MIT", L, ["username"], "sherlock", false),
        tool("holehe", "holehe", "GPL-3.0", L, ["email"], "holehe", true, "1.61", "/usr/bin/holehe"),
        tool("phoneinfoga", "PhoneInfoga", "GPL-3.0", L, ["phone"], "phoneinfoga", false),
        tool("theharvester", "theHarvester", "GPL-2.0", L, ["domain", "ip"], "theHarvester", true, "4.6.0", "/usr/bin/theHarvester"),
        tool("amass", "Amass", "Apache-2.0", L, ["domain", "ip"], "amass", false),
        tool("subfinder", "subfinder", "MIT", L, ["domain"], "subfinder", true, "2.6.6", "/usr/bin/subfinder"),
        tool("exiftool", "ExifTool", "Artistic / GPL", L, ["image"], "exiftool", true, "12.76", "/usr/bin/exiftool"),
        tool("spiderfoot", "SpiderFoot", "MIT", L, ["any"], "spiderfoot", false),
        tool("reconng", "recon-ng", "GPL-3.0", L, ["any"], "recon-cli", false),
    ];
    const byId = {};
    catalogue.forEach(function (s) { byId[s.id] = s; });

    /* the argument array of an external tool: no shell, the seed is ONE argument, JSON out where the tool has it */
    const ARGV = {
        maigret: function (s) { return ["maigret", "--json", "simple", s]; },
        sherlock: function (s) { return ["sherlock", "--print-found", "--timeout", "10", s]; },
        holehe: function (s) { return ["holehe", "--only-used", "--no-color", s]; },
        phoneinfoga: function (s) { return ["phoneinfoga", "scan", "-n", s]; },
        theharvester: function (s) { return ["theHarvester", "-d", s, "-b", "crtsh", "-l", "100"]; },
        amass: function (s) { return ["amass", "enum", "-passive", "-json", "/dev/stdout", "-d", s]; },
        subfinder: function (s) { return ["subfinder", "-silent", "-json", "-d", s]; },
        exiftool: function (s) { return ["exiftool", "-json", "-n", s]; },
        spiderfoot: function (s) { return ["spiderfoot", "-s", s, "-q", "-o", "json"]; },
        reconng: function (s) { return ["recon-cli", "-m", "recon/domains-hosts/hackertarget", "-o", "SOURCE=" + s, "-x"]; },
    };

    /* ---------- State (XN.state keys prefixed "net": netRoute, netSensitiveOn, netSearxng, netEnabled, netKeys, netRuns, netLegal, netApplied, netScripts, netScriptsApplied) ---------- */
    function get(key, fallback) { const v = XN.state ? XN.state.get(key) : undefined; return v === undefined ? fallback : v; }
    function put(patch) { if (XN.state) { XN.state.set(patch); } if (XN.bus) { XN.bus.emit("net"); } }
    function sensitive() { return !!(XN.state && XN.state.flags && XN.state.flags().sensitive); }

    const DEFAULT_SEARX = "https://searx.example/";
    const PROXIES = { tor: { type: "tor", label: "Tor", host: "127.0.0.1", port: 9050 }, socks: { type: "socks", label: "SOCKS5", host: "127.0.0.1", port: 1080 } };
    const ROUTES = ["direct", "tor", "socks"];
    /* three fake past runs (dates before the demo day) */
    const PAST = [
        { id: "run-3", kind: "web", seedType: "web", seed: "tide gauge calibration", tools: ["searxng"], route: "direct", findings: 10, date: "2026-11-30" },
        { id: "run-2", kind: "lookup", seedType: "domain", seed: "heron-logistics.example", tools: ["rdap", "dns", "crtsh", "subfinder"], route: "direct", findings: 7, date: "2026-11-27" },
        { id: "run-1", kind: "lookup", seedType: "username", seed: "harbour_fox", tools: ["wmn", "maigret"], route: "tor", findings: 4, date: "2026-11-24" },
    ];

    const net = (XN.net = { ROUTES: ROUTES, SEED_TYPES: ["username", "email", "phone", "domain", "ip", "place", "company", "person", "image"], TABS: ["web", "words", "knowledge", "images", "places", "archive"] });
    net.catalogue = catalogue;

    /* sources({use, seed, tab, enabled}): the catalogue entries that match (a tool seeded "any" matches every seed) */
    net.sources = function (q) {
        q = q || {};
        return catalogue.filter(function (s) {
            return (!q.use || s.use.indexOf(q.use) >= 0)
                && (!q.seed || s.seeds.indexOf(q.seed) >= 0 || s.seeds.indexOf("any") >= 0)
                && (!q.tab || s.tab === q.tab)
                && (!q.enabled || net.enabled(s.id));
        });
    };
    net.get = function (id) { return byId[id] || null; };
    /* on / off as the user set it; a tool not found on the system, or a keyed source without its key, is never on */
    net.enabled = function (id) {
        const s = byId[id];
        if (!s) { return false; }
        if (s.kind === "external" && !s.installed) { return false; }
        if (s.access === "key" && !net.hasKey(id)) { return false; }
        const set = get("netEnabled", {});
        /* a keyed source is on as soon as its key is there, unless the user turned it off */
        return set[id] !== undefined ? !!set[id] : s.access === "key" || s.enabledDefault;
    };
    net.setEnabled = function (id, on) {
        if (!byId[id]) { return; }
        const set = Object.assign({}, get("netEnabled", {}));
        set[id] = !!on;
        put({ netEnabled: set });
    };

    /* ---------- Route ---------- */
    /* Tor everywhere, on every base: leaving it is a choice the user makes (see guard) */
    net.defaultRoute = function () { return "tor"; };
    net.route = function () { const r = get("netRoute", null); return ROUTES.indexOf(r) >= 0 ? r : net.defaultRoute(); };
    /* setRoute(r) takes effect at once; setRoute(r, {defer: true}) waits for apply() (the "Validate / Reload" button of the views) */
    net.setRoute = function (r, opts) {
        if (ROUTES.indexOf(r) < 0) { return; }
        const patch = { netRoute: r };
        if (!(opts && opts.defer)) { patch.netApplied = r; }
        put(patch);
    };
    /* what a switch needs first: {warn, confirm}. Direct always warns (the site sees the IP, and what is sent); on a sensitive or an
       encrypted base the user must also validate it in a dialog. Back to Tor or SOCKS5: nothing. */
    net.guard = function (to) {
        if (to !== "direct" || to === net.route()) { return { warn: false, confirm: false }; }
        const flags = XN.state && XN.state.flags ? XN.state.flags() : {};
        return { warn: true, confirm: !!(flags.sensitive || flags.encrypted) };
    };
    /* the route and the scripts setting really in force (what the page was last loaded with) */
    net.appliedRoute = function () { const r = get("netApplied", null); return ROUTES.indexOf(r) >= 0 ? r : net.defaultRoute(); };
    net.appliedScripts = function () { return get("netScriptsApplied", null) === null ? false : !!get("netScriptsApplied", false); };
    /* a change made but not validated yet */
    net.pending = function () { return net.route() !== net.appliedRoute() || net.scriptsOn() !== net.appliedScripts(); };
    /* "Validate / Reload": the page is loaded again with the new route and scripts setting (simulated) */
    net.apply = function () { put({ netApplied: net.route(), netScriptsApplied: net.scriptsOn() }); };

    /* ---------- Scripts in viewed pages (the cleaned reader, the web page view): off by default, like the safest Tor Browser level ---------- */
    net.scriptsOn = function () { return !!get("netScripts", false); };
    net.setScriptsOn = function (on, opts) {
        const patch = { netScripts: !!on };
        if (!(opts && opts.defer)) { patch.netScriptsApplied = !!on; }
        put(patch);
    };

    /* {type, label, host, port} of the route (the current one by default), null for a direct run */
    net.proxy = function (route) { return PROXIES[route || net.route()] || null; };

    /* ---------- Policy: lookups and web search are off on a sensitive base until the user turns them on ---------- */
    net.sensitiveOn = function () { return !!get("netSensitiveOn", false); };
    net.setSensitiveOn = function (on) { put({ netSensitiveOn: !!on }); };
    /* {ok, reason}: reason is "" or "sensitive-off" (the views map it to a string) */
    net.allowed = function () { return sensitive() && !net.sensitiveOn() ? { ok: false, reason: "sensitive-off" } : { ok: true, reason: "" }; };

    /* ---------- SearXNG instance ---------- */
    net.searxng = function () { return get("netSearxng", DEFAULT_SEARX); };
    net.setSearxng = function (url) { put({ netSearxng: String(url || "").trim() || DEFAULT_SEARX }); };
    /* public = anything that is not this machine, a private range, a local name or the default demo instance */
    net.isPublicSearx = function () {
        const m = /^[a-z]+:\/\/([^/:?#]+)/i.exec(net.searxng());
        const host = m ? m[1].toLowerCase() : "";
        if (!host || host === "searx.example") { return false; }
        if (host === "localhost" || /\.(local|lan|internal|home)$/.test(host)) { return false; }
        if (/^(127\.|10\.|192\.168\.|169\.254\.)/.test(host) || /^172\.(1[6-9]|2\d|3[01])\./.test(host)) { return false; }
        return true;
    };

    /* ---------- API keys: only a masked marker is kept, never the value ---------- */
    net.hasKey = function (id) { return !!get("netKeys", {})[id]; };
    net.keyMask = function (id) { return get("netKeys", {})[id] || ""; };
    net.setKey = function (id, value) {
        if (!byId[id]) { return; }
        if (!String(value || "").trim()) { net.clearKey(id); return; }
        const keys = Object.assign({}, get("netKeys", {}));
        keys[id] = "••••••••";
        put({ netKeys: keys });
    };
    net.clearKey = function (id) {
        const keys = Object.assign({}, get("netKeys", {}));
        delete keys[id];
        put({ netKeys: keys });
    };

    /* ---------- Run log ---------- */
    function runs() { return get("netRuns", null) || PAST.map(function (r) { return Object.assign({}, r, { tools: r.tools.slice() }); }); }
    /* newest first; log("lookup") / log("web") filters */
    net.log = function (kind) { return runs().filter(function (r) { return !kind || r.kind === kind; }); };
    net.addRun = function (run) {
        const list = runs();
        const rec = { id: "run-" + (list.length + 1), kind: run.kind === "web" ? "web" : "lookup", seedType: run.seedType || "", seed: run.seed || "", tools: (run.tools || []).slice(), route: run.route || net.route(), findings: run.findings || 0, date: XN.util.today() };
        put({ netRuns: [rec].concat(list) });
        return rec;
    };

    /* the log emptied (the settings "Clear" button, after a confirm); the three fake past runs do not come back */
    net.clearLog = function () { put({ netRuns: [] }); };
    /* every net setting back to its default (the demo "Restore") */
    net.reset = function () { put({ netRoute: null, netApplied: null, netScripts: false, netScriptsApplied: null, netSensitiveOn: false, netSearxng: DEFAULT_SEARX, netEnabled: {}, netKeys: {}, netRuns: null, netLegal: false }); };

    /* ---------- Fingerprint: a deterministic fake SHA-256 look-alike (64 hex) of the raw answer ---------- */
    net.fingerprint = function (text) {
        const s = String(text);
        let out = "";
        for (let k = 0; k < 8; k += 1) {
            let a = (0x811c9dc5 ^ Math.imul(k + 1, 0x9e3779b1)) >>> 0;
            for (let i = 0; i < s.length; i += 1) { a = Math.imul(a ^ s.charCodeAt(i), 0x01000193) >>> 0; a = (a ^ (a >>> 15)) >>> 0; }
            a = Math.imul(a ^ (a >>> 16), 0x85ebca6b) >>> 0;
            a = Math.imul(a ^ (a >>> 13), 0xc2b2ae35) >>> 0;
            out += ("00000000" + ((a ^ (a >>> 16)) >>> 0).toString(16)).slice(-8);
        }
        return out;
    };

    /* ---------- Legal notice (first use) ---------- */
    net.legalSeen = function () { return !!get("netLegal", false); };
    net.setLegalSeen = function () { put({ netLegal: true }); };

    /* ---------- External tools: the argument array (no shell), null when the tool has none ---------- */
    net.argv = function (toolId, seed) { return ARGV[toolId] ? ARGV[toolId](String(seed)) : null; };

    if (typeof module !== "undefined" && module.exports) { module.exports = net; }
})();
