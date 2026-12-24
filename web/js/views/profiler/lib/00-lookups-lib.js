/* xnote POC - Profiler lookups library: PURE functions (no DOM), tested under node by tests/profiler/lookups.test.js.
   Seed guessing, the policy / preview of a run, the FIXED FAKE answers of every tool (invented sites, *.example, 192.0.2.x,
   555 numbers: nothing real, no fetch), the simulated streaming run, the findings inbox (accept / reject / evidence) and the
   case data it updates. The catalogue, route, policy, keys, run log and fingerprint come from XN.net (demo/net.js), called
   only inside functions (never at load time). The findings live in d.findings, the sources they create in d.sources. */
(function () {
    "use strict";

    const root = typeof window !== "undefined" ? window : globalThis;
    const XN = (root.XN = root.XN || {});
    const pr = (XN.profiler = XN.profiler || {});
    const lk = (pr.lookups = {});

    function today() { return XN.util.today(); } // the demo day, the real one on a real server
    const SITES = ["forum.example", "photos.example", "blog.example", "video.example", "market.example", "chat.example", "devlog.example", "maps.example", "music.example", "recipes.example"];
    const SUBS = ["www", "mail", "vpn", "portal", "dev", "files", "staging", "status"];
    /* default entity field and entity type of each kind of finding (the label keys are pr.key.<key> and pr.lk.kind.<kind>) */
    const KINDS = {
        account: { key: "profile", type: "account", rel: "uses" },
        profile: { key: "profile", type: "account", rel: "uses" },
        syntax: { key: "email-check", type: "", rel: "" },
        mx: { key: "mx-record", type: "domain", rel: "hosted_on" },
        breach: { key: "breach", type: "", rel: "" },
        country: { key: "country", type: "", rel: "" },
        linetype: { key: "type", type: "", rel: "" },
        carrier: { key: "operator", type: "", rel: "" },
        format: { key: "phone-format", type: "", rel: "" },
        registrar: { key: "registrar", type: "", rel: "" },
        created: { key: "created", type: "", rel: "" },
        nameserver: { key: "nameserver", type: "domain", rel: "hosted_on" },
        ip: { key: "ip-address", type: "ip", rel: "resolves_to" },
        subdomain: { key: "subdomain", type: "domain", rel: "subdomain_of" },
        email: { key: "email", type: "email", rel: "uses" },
        txt: { key: "dns-txt", type: "", rel: "" },
        network: { key: "network", type: "", rel: "" },
        hostname: { key: "hostname", type: "domain", rel: "resolves_to" },
        port: { key: "open-port", type: "", rel: "" },
        snapshot: { key: "archived-page", type: "", rel: "" },
        coordinates: { key: "coordinates", type: "place", rel: "located_at" },
        nearby: { key: "nearby", type: "place", rel: "located_at" },
        description: { key: "description", type: "", rel: "" },
        lei: { key: "lei", type: "", rel: "" },
        siren: { key: "siren", type: "", rel: "" },
        camera: { key: "camera", type: "", rel: "" },
        taken: { key: "taken-at", type: "", rel: "" },
        link: { key: "web-link", type: "", rel: "" },
    };
    lk.KINDS = KINDS;
    lk.SITES = SITES;

    /* ---------- tiny deterministic helpers (a tool answers the same thing for the same seed) ---------- */
    function hash(text) { let a = 0x811c9dc5; for (let i = 0; i < text.length; i += 1) { a = Math.imul(a ^ text.charCodeAt(i), 0x01000193) >>> 0; } return a >>> 0; }
    function rng(seed) {
        let a = hash(seed);
        return function () { a = (a + 0x6d2b79f5) >>> 0; let t = a; t = Math.imul(t ^ (t >>> 15), t | 1); t ^= t + Math.imul(t ^ (t >>> 7), t | 61); return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
    }
    function int(r, lo, hi) { return lo + Math.floor(r() * (hi - lo + 1)); }
    function choose(list, n, r) {
        const pool = list.slice();
        const out = [];
        while (out.length < n && pool.length) { out.push(pool.splice(int(r, 0, pool.length - 1), 1)[0]); }
        return out;
    }
    function pad2(n) { return (n < 10 ? "0" : "") + n; }
    function bi(en, fr) { return { en: en, fr: fr }; }
    function txt(value, lang) { return value && typeof value === "object" ? (value[lang] !== undefined ? value[lang] : value.en) : value; }
    lk.text = txt;
    function row(kind, value, extra) { return Object.assign({ kind: kind, value: value, name: typeof value === "string" ? value : "", url: "", key: KINDS[kind].key, entityType: KINDS[kind].type, rel: KINDS[kind].rel }, extra || {}); }
    function digits(text) { return String(text).replace(/\D/g, ""); }
    function slug(text) { return String(text).normalize("NFD").replace(/[̀-ͯ]/g, "").toLowerCase().replace(/[^a-z0-9]+/g, "-").replace(/^-+|-+$/g, "") || "x"; }

    /* ---------- seed: guess the type of a text, the seed of an entity ---------- */
    lk.TYPES = ["username", "email", "phone", "domain", "ip", "place", "company", "person", "image"];
    /* guess(text) -> {type, value} or null: "@" email, leading "@" username, digits phone, dotted ip / domain, image file, "Ltd" company, comma place, two words person */
    lk.guess = function (text) {
        const t = String(text || "").trim();
        if (t.length < 2) { return null; }
        if (/^@[\w.-]{2,}$/.test(t)) { return { type: "username", value: t.slice(1) }; }
        if (/^[^\s@]+@[^\s@]+\.[a-z]{2,}$/i.test(t)) { return { type: "email", value: t }; }
        if (/^(\d{1,3}\.){3}\d{1,3}$/.test(t) || /^[0-9a-f]*:[0-9a-f:]+$/i.test(t)) { return { type: "ip", value: t }; }
        if (/^\+?[\d\s().-]{6,}$/.test(t) && digits(t).length >= 6) { return { type: "phone", value: t }; }
        if (/\.(jpe?g|png|heic|tiff?|webp|gif)$/i.test(t) && t.indexOf(" ") < 0) { return { type: "image", value: t }; }
        if (/^[a-z0-9-]+(\.[a-z0-9-]+)+$/i.test(t)) { return { type: "domain", value: t.toLowerCase() }; }
        if (/\b(ltd|llc|inc|gmbh|sarl|sas|plc|holdings|holding|logistics|insurance|authority|company|corp)\b\.?$/i.test(t)) { return { type: "company", value: t }; }
        if (t.indexOf(",") > 0) { return { type: "place", value: t }; }
        if (/^\S+$/.test(t)) { return { type: "username", value: t }; }
        if (/^[A-ZÀ-Ý][\p{L}'-]+(\s+[A-ZÀ-Ý][\p{L}'-]+)+$/u.test(t)) { return { type: "person", value: t }; }
        return { type: "person", value: t };
    };
    /* the seed an entity suggests: its type and its value */
    lk.seedOf = function (e) {
        if (!e) { return null; }
        const map = { person: "person", org: "company", place: "place", account: "username", email: "email", phone: "phone", domain: "domain", ip: "ip" };
        return { type: map[e.type] || "person", value: e.type === "account" ? e.name.replace(/^@/, "") : e.name };
    };
    /* the value shown in the run log: masked on a sensitive base */
    lk.mask = function (seed) {
        const s = String(seed || "");
        return s ? s.charAt(0) + "•".repeat(Math.max(1, Math.min(s.length - 1, 7))) : "";
    };

    /* ---------- policy and preview of a run (XN.net, at call time) ---------- */
    function sensitive() { return !!(XN.state && XN.state.flags && XN.state.flags().sensitive); }
    /* does this tool send the seed out of the machine? (offline rules, "links only" and a local file read send nothing) */
    lk.sends = function (tool) {
        if (!tool) { return false; }
        if (tool.kind === "external") { return tool.id !== "exiftool"; }
        return tool.access === "keyless" || tool.access === "key";
    };
    /* what the view must check before a run: {allowed, reason, network [ids], confirmDirect, needLegal, route} */
    lk.preflight = function (toolIds, route) {
        const net = XN.net;
        const ids = toolIds.filter(function (id) { return net.get(id); });
        const network = ids.filter(function (id) { return lk.sends(net.get(id)); });
        const a = net.allowed();
        return { allowed: a.ok, reason: a.reason, network: network, confirmDirect: sensitive() && route === "direct" && network.length > 0, needLegal: !net.legalSeen(), route: route };
    };
    /* what is sent, tool by tool: [{id, name, license, sends, host, data, argv}] */
    lk.preview = function (seedType, seed, toolIds) {
        const net = XN.net;
        return toolIds.map(function (id) {
            const tool = net.get(id);
            if (!tool) { return null; }
            const sends = lk.sends(tool);
            return { id: id, name: tool.name, license: tool.license, sends: sends, external: tool.kind === "external", host: sends && tool.kind !== "external" ? tool.host : "", data: sends || tool.kind === "external" ? seed : "", argv: tool.kind === "external" ? net.argv(id, seed) : null, access: tool.access };
        }).filter(Boolean);
    };
    /* tools to offer for a seed type, each with its state: ready | key-missing | not-found */
    lk.tools = function (seedType) {
        const net = XN.net;
        return net.sources({ use: "lookup", seed: seedType }).map(function (t) {
            const state = t.kind === "external" ? (t.installed ? "ready" : "not-found") : t.access === "key" && !net.hasKey(t.id) ? "key-missing" : "ready";
            return { tool: t, state: state, enabled: net.enabled(t.id) };
        });
    };

    /* ---------- the fixed fake answers (one per tool and seed type) ---------- */
    const PREFIX = [["+1", "United States / Canada (NANP)", "États-Unis / Canada (NANP)"], ["+33", "France", "France"], ["+44", "United Kingdom", "Royaume-Uni"], ["+49", "Germany", "Allemagne"], ["+34", "Spain", "Espagne"], ["+39", "Italy", "Italie"]];
    function ip4(r) { return "192.0.2." + int(r, 10, 250); }
    function domainOf(seed) { return /@/.test(seed) ? seed.split("@").pop().toLowerCase() : seed.toLowerCase(); }
    function title(s) { return String(s).split(/[._\s-]+/).filter(Boolean).map(function (w) { return w.charAt(0).toUpperCase() + w.slice(1); }).join(" "); }

    const ANSWERS = {
        wmn: function (u, r) { return choose(SITES, int(r, 3, 4), r).map(function (s) { return row("account", u + " @ " + s, { name: u + " (" + s + ")", url: "https://" + s + "/u/" + u }); }); },
        maigret: function (u, r) { return choose(SITES, int(r, 4, 6), r).map(function (s) { return row("account", u + " @ " + s, { name: u + " (" + s + ")", url: "https://" + s + "/@" + u, note: "tags: " + choose(["photo", "forum", "video", "maps", "music"], 2, r).join(", ") }); }); },
        mx: function (e, r) { const d = domainOf(e); return [row("syntax", bi("Valid address, domain " + d, "Adresse valide, domaine " + d), { name: "" }), row("mx", "mx1." + d + " (10)", { name: "mx1." + d }), row("mx", "mx2." + d + " (20)", { name: "mx2." + d })]; },
        gravatar: function (e, r) { const local = e.split("@")[0]; return [row("profile", "Gravatar: " + title(local), { name: local + " (gravatar.example)", url: "https://gravatar.example/" + hash(e).toString(16) })]; },
        hibp: function () { return [row("breach", "ExampleForum (2019-04)", { note: "e-mail, password hash" }), row("breach", "ShopExample (2021-08)", { note: "e-mail, name, address" })]; },
        holehe: function (e, r) { return choose(SITES, int(r, 2, 3), r).map(function (s) { return row("account", e.split("@")[0] + " @ " + s + " (" + (int(r, 0, 1) ? "registered" : "recovery hint") + ")", { name: e.split("@")[0] + " (" + s + ")", url: "https://" + s + "/login" }); }); },
        libphonenumber: function (p, r) {
            const n = "+" + digits(p).replace(/^0+/, "");
            const hit = PREFIX.filter(function (x) { return n.indexOf(x[0]) === 0; })[0];
            const rest = n.slice(hit ? hit[0].length : 3);
            return [row("country", hit ? bi(hit[1], hit[2]) : bi("Unknown region", "Région inconnue")), row("linetype", int(r, 0, 1) ? bi("Mobile", "Mobile") : bi("Fixed line", "Ligne fixe")), row("carrier", "Example Mobile (range " + rest.slice(0, 3) + ")"), row("format", "E.164 " + n + " · national " + rest)];
        },
        phoneinfoga: function (p, r) { return [row("carrier", "Other Telecom (range " + digits(p).slice(-6, -3) + ")")]; },
        rdap: function (v, r, type) {
            if (type === "ip") { return [row("network", "EXAMPLE-NET-1 (192.0.2.0/24)"), row("registrar", "Example Hosting Ltd", { key: "provider" }), row("country", bi("Marlovia (fictional)", "Marlovie (fictive)"))]; }
            const y = int(r, 2009, 2022);
            return [row("registrar", "Example Registrar, Inc."), row("created", y + "-" + pad2(int(r, 1, 12)) + "-" + pad2(int(r, 1, 28))), row("nameserver", "ns1.hosting-demo.example", { name: "ns1.hosting-demo.example" }), row("nameserver", "ns2.hosting-demo.example", { name: "ns2.hosting-demo.example" })];
        },
        dns: function (v, r, type) {
            if (type === "ip") { return [row("hostname", "host-" + hash(v).toString(16).slice(0, 4) + ".example (PTR)", { name: "host-" + hash(v).toString(16).slice(0, 4) + ".example" })]; }
            return [row("ip", "A " + ip4(r), { name: ip4(r) }), row("mx", "MX mail." + v + " (10)", { name: "mail." + v }), row("txt", "TXT v=spf1 -all")];
        },
        crtsh: function (v, r) { return choose(SUBS, int(r, 3, 5), r).map(function (s) { return row("subdomain", s + "." + v + " (certificate " + int(r, 2019, 2026) + ")", { name: s + "." + v }); }); },
        subfinder: function (v, r) { return choose(SUBS, int(r, 2, 4), r).map(function (s) { return row("subdomain", s + "." + v, { name: s + "." + v }); }); },
        theharvester: function (v, r, type) {
            if (type === "ip") { return [row("hostname", "gw-" + hash(v).toString(16).slice(0, 3) + ".example", { name: "gw-" + hash(v).toString(16).slice(0, 3) + ".example" })]; }
            return [row("email", "contact@" + v, { name: "contact@" + v }), row("email", "info@" + v, { name: "info@" + v }), row("subdomain", "www." + v, { name: "www." + v })];
        },
        amass: function (v, r) { return [row("subdomain", "api." + v, { name: "api." + v })]; },
        internetdb: function (ip, r) { return choose([22, 80, 443, 8080, 8443, 3389, 25], int(r, 2, 4), r).sort(function (a, b) { return a - b; }).map(function (p) { return row("port", String(p) + "/tcp open", { note: "tags: " + choose(["cloud", "self-signed", "cdn"], 1, r)[0] }); }); },
        wayback: function (v, r) {
            return choose([2016, 2018, 2019, 2021, 2023, 2025], int(r, 3, 4), r).sort().map(function (y) { const date = y + "-" + pad2(int(r, 1, 12)) + "-" + pad2(int(r, 1, 28)); return row("snapshot", date + " · 200 · /", { url: "https://archive.example/web/" + date.replace(/-/g, "") + "/" + v + "/" }); });
        },
        nominatim: function (p, r) { return [row("coordinates", (51 + r() * 0.05).toFixed(4) + ", " + (-1 - r() * 0.05).toFixed(4) + " (fictional)", { name: p, url: "https://maps.example/search?q=" + slug(p) }), row("description", bi(p + ", Marlovia (fictional)", p + ", Marlovie (fictive)"))]; },
        overpass: function (p, r) { return choose(["Harbour master office", "Quay 3", "Customs shed", "Fish market", "Lighthouse"], 3, r).map(function (n) { return row("nearby", n, { name: n }); }); },
        wikidata: function (v, r, type) {
            if (type === "person") { return [row("description", bi("Fictional person; occupation not recorded", "Personne fictive ; profession non renseignée"), { url: "https://wikidata.example/entity/Q" + int(r, 1000, 9999) })]; }
            return [row("description", bi("Fictional company; founded " + int(r, 1998, 2018) + "; seat in Greywater", "Société fictive ; fondée en " + int(r, 1998, 2018) + " ; siège à Greywater"), { url: "https://wikidata.example/entity/Q" + int(r, 1000, 9999) })];
        },
        wikipedia: function (v, r, type) {
            if (type === "person") { return []; }
            return [row("description", bi("Short summary (invented): freight and storage activity around the harbour", "Résumé court (inventé) : activité de fret et de stockage autour du port"), { url: "https://wiki.example/" + slug(v) })];
        },
        gleif: function (v, r) { const A = "ABCDEFGHJKLMNPQRSTUVWXYZ0123456789"; let lei = "5493"; for (let i = 0; i < 16; i += 1) { lei += A.charAt(int(r, 0, A.length - 1)); } return [row("lei", lei + " (invented)", { url: "https://lei.example/" + lei })]; },
        "fr-entreprises": function (v, r) { const n = String(int(r, 100000000, 999999999)); return [row("siren", n.slice(0, 3) + " " + n.slice(3, 6) + " " + n.slice(6) + " · 52.10B")]; },
        exif: function (f, r) { return [row("camera", "Example Cam X" + int(r, 100, 900)), row("taken", int(r, 2021, 2026) + "-" + pad2(int(r, 1, 12)) + "-" + pad2(int(r, 1, 28)) + " " + pad2(int(r, 6, 21)) + ":" + pad2(int(r, 0, 59))), row("coordinates", (51 + r() * 0.05).toFixed(4) + ", " + (-1 - r() * 0.05).toFixed(4) + " (GPS, fictional)", { name: f + " (GPS)" })]; },
        exiftool: function (f, r) { return [row("camera", "Lens 35mm f/2 (Example Optics)", { key: "camera" }), row("description", "ISO " + int(r, 100, 1600) + ", software Example Edit " + int(r, 1, 9))]; },
        revimg: function (f) { return [row("link", "images.search.example/?q=" + slug(f), { url: "https://images.search.example/?q=" + slug(f), note: "to open yourself" })]; },
    };

    /* answer(toolId, seedType, seed) -> {tool, seedType, seed, rows, fingerprint, raw}: the same input always gives the same answer */
    lk.answer = function (toolId, seedType, seed) {
        const fn = ANSWERS[toolId];
        const r = rng(toolId + "|" + seedType + "|" + seed);
        const rows = fn ? fn(String(seed), r, seedType) : [];
        const raw = JSON.stringify({ tool: toolId, seedType: seedType, seed: seed, results: rows.map(function (x) { return { kind: x.kind, value: x.value, url: x.url || undefined }; }) }, null, 2);
        return { tool: toolId, seedType: seedType, seed: seed, rows: rows, raw: raw, fingerprint: XN.net.fingerprint(raw) };
    };

    /* ask(tool, seedType, seed, done): the answer of one tool, null when it failed; a real server replaces it */
    lk.ask = function (toolId, seedType, seed, done) { done(lk.answer(toolId, seedType, seed)); };

    /* ---------- the findings inbox (d.findings) ---------- */
    function nextId(list, prefix) { let n = list.length + 1; while (list.some(function (x) { return x.id === prefix + n; })) { n += 1; } return prefix + n; }
    function addFinding(d, ans, row0, runId, date) {
        const dup = d.findings.some(function (f) { return f.tool === ans.tool && f.seed === ans.seed && JSON.stringify(f.value) === JSON.stringify(row0.value); });
        if (dup) { return null; }
        const f = { id: nextId(d.findings, "f"), runId: runId || "", seedType: ans.seedType, seed: ans.seed, tool: ans.tool, kind: row0.kind, key: row0.key, value: row0.value, name: row0.name || "", url: row0.url || "", note: row0.note || "", entityType: row0.entityType, rel: row0.rel,
            date: date || today(), fingerprint: ans.fingerprint, raw: ans.raw, keepRaw: false, status: "new", target: null, sourceId: "" };
        d.findings.push(f);
        return f;
    }
    /* findings of the case: created on first use with a few pending ones from the fake past runs of XN.net */
    lk.store = function (d) {
        if (!d.findings) {
            d.findings = [];
            [["run-1", "username", "harbour_fox", ["wmn", "maigret"], "2026-11-24"], ["run-2", "domain", "heron-logistics.example", ["rdap", "dns", "crtsh"], "2026-11-27"]].forEach(function (p) {
                p[3].forEach(function (t) {
                    const ans = lk.answer(t, p[1], p[2]);
                    ans.rows.slice(0, 2).forEach(function (x) { addFinding(d, ans, x, p[0], p[4]); });
                });
            });
            if (d.findings.length > 6) { d.findings[5].status = "rejected"; }
        }
        return d.findings;
    };
    lk.pending = function (d) { return lk.store(d).filter(function (f) { return f.status === "new"; }).length; };
    lk.find = function (d, id) { return lk.store(d).filter(function (f) { return f.id === id; })[0] || null; };

    /* the run: tools one after the other, 4 progress ticks each, cancellable. hooks: onProgress(id, pct, state), onTool(id, count, state), onDone(rec, state).
       opts.timer(fn, ms) -> handle and opts.clear(handle) are injectable (a test passes a synchronous timer). */
    lk.delayOf = function (toolId, seed) { const t = XN.net.get(toolId); return t && !lk.sends(t) ? 300 : 700 + (hash(toolId + seed) % 700); };
    lk.start = function (d, opts) {
        const timer = opts.timer || function (fn, ms) { return setTimeout(fn, ms); };
        const clear = opts.clear || function (h) { clearTimeout(h); };
        const hooks = opts.hooks || {};
        const state = { status: "running", tools: {}, order: opts.tools.slice(), found: 0, done: [], run: null };
        opts.tools.forEach(function (id) { state.tools[id] = { pct: 0, status: "wait", found: 0 }; });
        lk.store(d);
        let handle = null;
        function finish(status) {
            state.status = status;
            if (state.done.length) { state.run = XN.net.addRun({ kind: "lookup", seedType: opts.seedType, seed: opts.seed, tools: state.done, route: opts.route, findings: state.found }); }
            if (hooks.onDone) { hooks.onDone(state.run, state); }
        }
        const TICKS = 4;
        function step(i, tick) {
            if (state.status !== "running") { return; }
            if (i >= state.order.length) { finish("done"); return; }
            const id = state.order[i];
            const st = state.tools[id];
            st.status = "run";
            if (tick < TICKS) {
                st.pct = Math.round((tick / TICKS) * 100);
                if (hooks.onProgress) { hooks.onProgress(id, st.pct, state); }
                handle = timer(function () { step(i, tick + 1); }, Math.round(lk.delayOf(id, opts.seed) / TICKS));
                return;
            }
            lk.ask(id, opts.seedType, opts.seed, function (ans) {
                if (state.status !== "running") { return; }
                let n = 0;
                if (ans) { ans.rows.forEach(function (x) { if (addFinding(d, ans, x, opts.runId || "", today())) { n += 1; } }); }
                st.pct = 100;
                st.status = ans ? "done" : "error";
                st.found = n;
                state.found += n;
                if (ans) { state.done.push(id); }
                if (hooks.onProgress) { hooks.onProgress(id, 100, state); }
                if (hooks.onTool) { hooks.onTool(id, n, state); }
                handle = timer(function () { step(i + 1, 0); }, 120);
            });
        }
        handle = timer(function () { step(0, 0); }, 150);
        return {
            state: state,
            cancel: function () {
                if (state.status !== "running") { return; }
                clear(handle);
                Object.keys(state.tools).forEach(function (id) { if (state.tools[id].status === "wait" || state.tools[id].status === "run") { state.tools[id].status = "cancelled"; } });
                finish("cancelled");
            },
        };
    };

    /* ---------- accept / reject ---------- */
    function sourceFor(d, f, keepRaw, author) {
        const key = f.tool + "|" + f.seedType + "|" + f.seed;
        let s = d.sources.filter(function (x) { return x.lookupKey === key; })[0];
        const tool = XN.net.get(f.tool);
        const lines = f.raw.split("\n");
        if (!s) {
            const name = tool ? tool.name : f.tool;
            s = { id: nextId(d.sources, "sl"), title: bi("Lookup: " + name + " on " + f.seed, "Recherche : " + name + " sur " + f.seed), kind: "lookup", date: f.date, reliability: "rumor",
                note: bi("Simulated lookup result, to verify. The fingerprint is the one of the raw answer.", "Résultat de recherche simulé, à vérifier. L'empreinte est celle de la réponse brute."),
                url: f.url, file: "", size: 0, site: tool ? tool.host : "", sha256: f.fingerprint, reader: { en: lines, fr: lines }, archive: null, blocked: 0, lookupKey: key, author: author };
            d.sources.push(s);
        }
        if (keepRaw && !s.archive) { s.archive = { date: today(), blocked: 0, sha256: f.fingerprint }; }
        return s;
    }
    function uniqueEntityId(d, base) { let id = base; let n = 2; while (d.entities.some(function (e) { return e.id === id; })) { id = base + "-" + n; n += 1; } return id; }
    function mark(f, mode, target, sourceId) { f.status = "accepted"; f.target = Object.assign({ mode: mode }, target); f.sourceId = sourceId; }
    /* accept(d, id, o): o = {mode: "field" | "entity" | "relation", entityId, key, value, name, entityType, linkTo, relType, keepRaw}. Nothing is merged on its own. */
    lk.accept = function (d, id, o) {
        const f = lk.find(d, id);
        o = o || {};
        if (!f || f.status !== "new") { return { ok: false, error: "state" }; }
        const author = "Lookup · " + (XN.net.get(f.tool) ? XN.net.get(f.tool).name : f.tool);
        const mode = o.mode || "field";
        if (o.value !== undefined && o.value !== "") { f.value = o.value; }
        if (o.url !== undefined) { f.url = o.url; }
        const src = sourceFor(d, f, o.keepRaw !== undefined ? !!o.keepRaw : f.keepRaw, author);
        const e = o.entityId ? d.entities.filter(function (x) { return x.id === o.entityId; })[0] : null;
        if (mode === "field") {
            if (!e) { return { ok: false, error: "entity" }; }
            e.attrs.push({ key: o.key || f.key, value: f.value, date: today(), author: author, source: src.id });
            mark(f, "field", { entityId: e.id }, src.id);
            return { ok: true, entityId: e.id, sourceId: src.id };
        }
        if (mode === "entity") {
            const name = (o.name || f.name || txt(f.value, "en")).trim();
            const type = o.entityType || f.entityType || "account";
            const ne = { id: uniqueEntityId(d, slug(type + "-" + name)), type: type, name: name, aliases: [], tags: ["lookup"], summary: bi("Added from a lookup (to verify).", "Ajoutée depuis une recherche (à vérifier)."), attrs: [{ key: o.key || f.key, value: f.value, date: today(), author: author, source: src.id }] };
            d.entities.push(ne);
            const out = { ok: true, entityId: ne.id, sourceId: src.id };
            const to = o.linkTo ? d.entities.filter(function (x) { return x.id === o.linkTo; })[0] : null;
            if (to) {
                const rel = { id: nextId(d.relations, "r"), from: to.id, to: ne.id, type: o.relType || f.rel || "uses", since: today(), source: src.id };
                d.relations.push(rel);
                out.relationId = rel.id;
            }
            mark(f, "entity", { entityId: ne.id, relationId: out.relationId || "" }, src.id);
            return out;
        }
        const to2 = o.linkTo ? d.entities.filter(function (x) { return x.id === o.linkTo; })[0] : null;
        if (!e || !to2 || e.id === to2.id) { return { ok: false, error: "entity" }; }
        const rel2 = { id: nextId(d.relations, "r"), from: e.id, to: to2.id, type: o.relType || f.rel || "uses", since: today(), source: src.id, note: typeof f.value === "string" ? f.value : bi(f.value.en, f.value.fr) };
        d.relations.push(rel2);
        mark(f, "relation", { entityId: e.id, linkTo: to2.id, relationId: rel2.id }, src.id);
        return { ok: true, entityId: e.id, relationId: rel2.id, sourceId: src.id };
    };
    /* the same field of the same entity for several findings (bulk accept) */
    lk.acceptMany = function (d, ids, o) {
        let n = 0;
        ids.forEach(function (id) { if (lk.accept(d, id, Object.assign({}, o, { mode: "field", key: undefined, value: undefined, name: undefined })).ok) { n += 1; } });
        return n;
    };
    lk.reject = function (d, id) { const f = lk.find(d, id); if (!f || f.status !== "new") { return false; } f.status = "rejected"; return true; };
    lk.restore = function (d, id) { const f = lk.find(d, id); if (!f || f.status !== "rejected") { return false; } f.status = "new"; return true; };
    lk.rejectMany = function (d, ids) { let n = 0; ids.forEach(function (id) { if (lk.reject(d, id)) { n += 1; } }); return n; };
    lk.setKeepRaw = function (d, id, on) { const f = lk.find(d, id); if (f) { f.keepRaw = !!on; } };
    lk.edit = function (d, id, patch) {
        const f = lk.find(d, id);
        if (!f || f.status !== "new") { return false; }
        if (patch.value !== undefined && patch.value !== "") { f.value = patch.value; }
        if (patch.url !== undefined) { f.url = patch.url; }
        return true;
    };
    /* how much a finding can be trusted before a human checks it - by kind, deterministic: structured records (DNS, registrar, breach...)
       are high, a profile found by name is medium, a guess (nearby place, outgoing link, free text) is low */
    const CONF_LOW = ["nearby", "link", "description"];
    const CONF_MEDIUM = ["account", "profile", "email", "subdomain", "snapshot"];
    lk.confidence = function (f) {
        const kind = f && f.kind;
        return CONF_LOW.indexOf(kind) >= 0 ? "low" : CONF_MEDIUM.indexOf(kind) >= 0 ? "medium" : "high";
    };
    lk.short = function (hex) { return hex ? hex.slice(0, 8) + "…" + hex.slice(-6) : ""; };
    /* the findings as search documents (section "findings"; the labels of the kind and the tool are plain text) */
    lk.docs = function (d, href, lang) {
        return lk.store(d).map(function (f) {
            const tool = XN.net.get(f.tool);
            return { id: "finding:" + f.id, section: "findings", title: String(txt(f.value, lang)), tags: [f.kind, f.status], route: href, icon: "search", meta: tool ? tool.name : f.tool,
                fields: { alias: f.seed, body: (tool ? tool.name : f.tool) + " " + f.seedType + " " + f.seed + " " + f.url + " " + f.note } };
        });
    };
})();
