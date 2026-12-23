/* xnote POC - application screens: model. Pure rules (levels, alias generator, passphrase strength, migration matrix,
   line diff) that tests/app/app.test.js runs under node, plus the in-memory session (current install / base, which base is
   unlocked, per-base settings). Namespace: XN.app. Everything is simulated, nothing is stored anywhere. */
(function () {
    "use strict";

    const root = typeof window !== "undefined" ? window : global;
    const XN = (root.XN = root.XN || {});
    const app = (XN.app = XN.app || {});

    /* ---------- Levels (SPEC: Notebook = Open only, Vault = encrypted at least, Profiler = any, default Restricted) ---------- */
    app.MODES = ["profiler", "notebook", "vault"];
    app.LEVELS = ["open", "restricted", "custom"];
    const ALLOWED = { profiler: ["open", "restricted", "custom"], notebook: ["open"], vault: ["restricted", "custom"] };
    const DEFAULT_LEVEL = { profiler: "restricted", notebook: "open", vault: "restricted" };

    app.allowedLevels = function (mode) { return (ALLOWED[mode] || ALLOWED.profiler).slice(); };
    app.defaultLevel = function (mode) { return DEFAULT_LEVEL[mode] || "open"; };
    app.levelAllowed = function (mode, level) { return app.allowedLevels(mode).indexOf(level) >= 0; };
    /* the two switches of Custom: {encrypted: {forced, value}, sensitive: {forced, value}} */
    app.customRules = function (mode) {
        if (mode === "vault") { return { encrypted: { forced: true, value: true }, sensitive: { forced: false, value: null } }; }
        if (mode === "notebook") { return { encrypted: { forced: true, value: false }, sensitive: { forced: true, value: false } }; }
        return { encrypted: { forced: false, value: null }, sensitive: { forced: false, value: null } };
    };
    app.normalizeCustom = function (mode, custom) {
        const rules = app.customRules(mode);
        const src = custom || {};
        return {
            encrypted: rules.encrypted.forced ? rules.encrypted.value : !!src.encrypted,
            sensitive: rules.sensitive.forced ? rules.sensitive.value : !!src.sensitive,
        };
    };
    app.flagsOf = function (mode, level, custom) {
        if (level === "open") { return { encrypted: false, sensitive: false }; }
        if (level === "restricted") { return { encrypted: true, sensitive: true }; }
        return app.normalizeCustom(mode, custom);
    };
    app.baseFlags = function (base) { return app.flagsOf(base.mode, base.level, base.custom); };
    /* a mode change may leave the level out of the allowed list: returns a valid level */
    app.fixLevel = function (mode, level) { return app.levelAllowed(mode, level) ? level : app.defaultLevel(mode); };

    /* ---------- Alias generator (themes; duplicates become "Otter", "Otter (2)") ---------- */
    app.ALIAS_THEMES = ["animals", "objects", "plants", "minerals"];
    const WORDS = {
        animals: {
            en: ["Otter", "Heron", "Badger", "Falcon", "Lynx", "Marten", "Puffin", "Gecko", "Ibex", "Newt", "Osprey", "Panda", "Quail", "Raven", "Stoat", "Tapir", "Vole", "Walrus", "Yak", "Zebra"],
            fr: ["Loutre", "Héron", "Blaireau", "Faucon", "Lynx", "Martre", "Macareux", "Gecko", "Bouquetin", "Triton", "Balbuzard", "Panda", "Caille", "Corbeau", "Hermine", "Tapir", "Campagnol", "Morse", "Yack", "Zèbre"],
        },
        objects: {
            en: ["Lantern", "Compass", "Anvil", "Kettle", "Ladder", "Barrel", "Candle", "Hammer", "Mirror", "Needle", "Pulley", "Quill", "Ribbon", "Saddle", "Thimble", "Umbrella", "Violin", "Wrench", "Spindle", "Bucket"],
            fr: ["Lanterne", "Boussole", "Enclume", "Bouilloire", "Échelle", "Tonneau", "Bougie", "Marteau", "Miroir", "Aiguille", "Poulie", "Plume", "Ruban", "Selle", "Dé", "Parapluie", "Violon", "Clé", "Fuseau", "Seau"],
        },
        plants: {
            en: ["Fern", "Maple", "Willow", "Clover", "Birch", "Cedar", "Daisy", "Elder", "Fennel", "Ginger", "Hazel", "Iris", "Juniper", "Lotus", "Moss", "Nettle", "Olive", "Poppy", "Sage", "Thistle"],
            fr: ["Fougère", "Érable", "Saule", "Trèfle", "Bouleau", "Cèdre", "Pâquerette", "Sureau", "Fenouil", "Gingembre", "Noisetier", "Iris", "Genévrier", "Lotus", "Mousse", "Ortie", "Olivier", "Coquelicot", "Sauge", "Chardon"],
        },
        minerals: {
            en: ["Quartz", "Granite", "Basalt", "Opal", "Jade", "Garnet", "Topaz", "Onyx", "Pyrite", "Agate", "Beryl", "Cobalt", "Flint", "Gypsum", "Jasper", "Marble", "Obsidian", "Slate", "Talc", "Zircon"],
            fr: ["Quartz", "Granit", "Basalte", "Opale", "Jade", "Grenat", "Topaze", "Onyx", "Pyrite", "Agate", "Béryl", "Cobalt", "Silex", "Gypse", "Jaspe", "Marbre", "Obsidienne", "Ardoise", "Talc", "Zircon"],
        },
    };
    app.aliasWords = function (theme, lang) { return (WORDS[theme] || WORDS.animals)[lang === "fr" ? "fr" : "en"].slice(); };
    /* name -> name, or "name (2)", "name (3)"... when `taken` (array of labels, any case) already holds it */
    app.uniqueLabel = function (name, taken) {
        const used = taken.map(function (t) { return String(t).toLowerCase(); });
        if (used.indexOf(name.toLowerCase()) < 0) { return name; }
        let n = 2;
        while (used.indexOf((name + " (" + n + ")").toLowerCase()) >= 0) { n += 1; }
        return name + " (" + n + ")";
    };
    /* rnd: function returning [0, 1) (XN.util.rng); avoids the words already taken before falling back to numbering */
    app.generateAlias = function (theme, taken, rnd, lang) {
        const words = app.aliasWords(theme, lang);
        const used = (taken || []).map(function (t) { return String(t).toLowerCase(); });
        const free = words.filter(function (w) { return used.indexOf(w.toLowerCase()) < 0; });
        const pool = free.length ? free : words;
        const word = pool[Math.floor((rnd ? rnd() : Math.random()) * pool.length) % pool.length];
        return app.uniqueLabel(word, taken || []);
    };
    /* label of each base in the picker: custom display name, else alias, else the real (open) name; duplicates numbered in order */
    app.baseLabels = function (bases) {
        const out = {};
        const seen = [];
        bases.forEach(function (b) {
            const flags = app.baseFlags(b);
            const raw = flags.encrypted ? (b.display || b.alias || "?") : b.name;
            const label = app.uniqueLabel(raw, seen);
            seen.push(label);
            out[b.id] = label;
        });
        return out;
    };

    /* ---------- Passphrase strength (estimate, not a guarantee) ---------- */
    const COMMON = ["password", "passw0rd", "azerty", "qwerty", "letmein", "welcome", "admin", "xnote", "soleil", "motdepasse", "123456", "iloveyou", "secret"];
    const SEQ = /(0123|1234|2345|3456|4567|5678|6789|abcd|bcde|cdef|qwer|wert|erty|azer|zert|erty)/i;
    app.strength = function (pass) {
        const s = String(pass || "");
        const out = { score: 0, bits: 0, length: s.length, classes: 0 };
        if (!s) { return out; }
        let pool = 0;
        if (/[a-z]/.test(s)) { pool += 26; out.classes += 1; }
        if (/[A-Z]/.test(s)) { pool += 26; out.classes += 1; }
        if (/[0-9]/.test(s)) { pool += 10; out.classes += 1; }
        if (/[^a-zA-Z0-9]/.test(s)) { pool += 33; out.classes += 1; }
        const uniq = new Set(s.toLowerCase().split("")).size;
        let bits = (uniq + (s.length - uniq) * 0.25) * Math.log2(Math.max(pool, 2));
        if (SEQ.test(s)) { bits -= 14; }
        const low = s.toLowerCase();
        COMMON.forEach(function (w) { if (low.indexOf(w) >= 0) { bits -= 24; } });
        out.bits = Math.max(0, Math.round(bits));
        out.score = out.bits < 28 ? 0 : out.bits < 40 ? 1 : out.bits < 60 ? 2 : out.bits < 80 ? 3 : 4;
        if (s.length < 8) { out.score = Math.min(out.score, 1); }
        return out;
    };

    /* ---------- Migration matrix (main app only): from mode x to mode ---------- */
    /* kind: "same" (diagonal, not a mode change) | "possible" | "impossible" (reasonKey explains why).
       The key of a warning is looked up in the strings as "app.mig.w.<key>". */
    const PAIRS = {
        "profiler>notebook": { warnings: ["flatten", "relations_links", "reliability_lost", "history_dropped"], forcedLevel: "open", lossy: true },
        "notebook>profiler": { warnings: ["pages_documents", "links_relations"], levels: ["open", "restricted", "custom"], lossy: false },
        "vault>notebook": { warnings: ["decrypt", "secrets_clear", "history_dropped"], forcedLevel: "open", lossy: true, decrypt: true },
        "profiler>vault": { impossible: "profiler_vault" },
        "notebook>vault": { impossible: "notebook_vault" },
        "vault>profiler": { impossible: "vault_profiler" },
    };
    app.migrationKind = function (from, to) {
        if (from === to) { return "same"; }
        return PAIRS[from + ">" + to].impossible ? "impossible" : "possible";
    };
    /* plan for a base (flags from its level) moved from `from` to `to`; `target` = chosen level of the result (when several), `targetCustom` = its two switches */
    app.migrationPlan = function (from, to, base, target, targetCustom) {
        const kind = app.migrationKind(from, to);
        const flags = app.flagsOf(from, base.level, base.custom);
        const plan = { from: from, to: to, kind: kind, blocked: null, warnings: [], reasonKey: null, levels: [], level: null, decrypt: false, encrypt: false, passphrase: false, confirmations: 1, lossy: false };
        if (kind === "same") { return plan; }
        const pair = PAIRS[from + ">" + to];
        if (pair.impossible) { plan.reasonKey = "app.mig.no." + pair.impossible; return plan; }
        plan.warnings = pair.warnings.slice();
        plan.lossy = !!pair.lossy;
        plan.levels = pair.forcedLevel ? [pair.forcedLevel] : app.allowedLevels(to);
        plan.level = target && plan.levels.indexOf(target) >= 0 ? target : plan.levels[0];
        const out = app.flagsOf(to, plan.level, targetCustom || { encrypted: true, sensitive: false });
        if (flags.sensitive) { plan.blocked = "sensitive"; }
        plan.passphrase = flags.encrypted;
        plan.decrypt = flags.encrypted && !out.encrypted;
        plan.encrypt = !flags.encrypted && out.encrypted;
        if (plan.decrypt) { plan.confirmations = 2; if (plan.warnings.indexOf("decrypt") < 0) { plan.warnings.unshift("decrypt"); } }
        if (plan.encrypt) { plan.warnings.push("encrypt_new"); }
        return plan;
    };
    app.migrationMatrix = function () {
        return app.MODES.map(function (from) { return app.MODES.map(function (to) { return { from: from, to: to, kind: app.migrationKind(from, to) }; }); });
    };

    /* ---------- Line diff (LCS), for the MCP inbox: [{t: "=" | "+" | "-", text}] ---------- */
    app.diffLines = function (before, after) {
        const a = before === "" ? [] : String(before).replace(/\n$/, "").split("\n");
        const b = after === "" ? [] : String(after).replace(/\n$/, "").split("\n");
        const m = a.length;
        const n = b.length;
        const dp = [];
        for (let i = 0; i <= m; i += 1) { dp.push(new Array(n + 1).fill(0)); }
        for (let i = m - 1; i >= 0; i -= 1) {
            for (let j = n - 1; j >= 0; j -= 1) { dp[i][j] = a[i] === b[j] ? dp[i + 1][j + 1] + 1 : Math.max(dp[i + 1][j], dp[i][j + 1]); }
        }
        const out = [];
        let i = 0;
        let j = 0;
        while (i < m && j < n) {
            if (a[i] === b[j]) { out.push({ t: "=", text: a[i] }); i += 1; j += 1; }
            else if (dp[i + 1][j] >= dp[i][j + 1]) { out.push({ t: "-", text: a[i] }); i += 1; }
            else { out.push({ t: "+", text: b[j] }); j += 1; }
        }
        while (i < m) { out.push({ t: "-", text: a[i] }); i += 1; }
        while (j < n) { out.push({ t: "+", text: b[j] }); j += 1; }
        return out;
    };

    /* ---------- MCP modes (SPEC table) ---------- */
    app.MCP_MODES = [
        { id: "read", reads: true, writes: "no", warn: null },
        { id: "append", reads: false, writes: "direct", warn: "duplicates" },
        { id: "propose", reads: false, writes: "inbox", warn: null },
        { id: "full-propose", reads: true, writes: "inbox", warn: null },
        { id: "full", reads: true, writes: "direct", warn: "overwrite" },
    ];
    app.mcpMode = function (id) { return app.MCP_MODES.filter(function (m) { return m.id === id; })[0] || app.MCP_MODES[0]; };
    /* tool of an AI call -> kind; what a mode answers: ok (done), inbox (proposal stored), refused (as if the endpoint did not exist) */
    app.MCP_TOOLS = { search: "read", read_page: "read", list_tags: "read", append_note: "append", write_page: "write", propose_edit: "propose", propose_page: "propose" };
    app.mcpDecide = function (tool, modeId) {
        const mode = app.mcpMode(modeId);
        const kind = app.MCP_TOOLS[tool];
        if (!kind) { return { result: "refused", note: "unknown" }; }
        if (kind === "read") { return mode.reads ? { result: "ok", note: "read" } : { result: "refused", note: "not_found" }; }
        if (kind === "propose") { return mode.writes === "inbox" ? { result: "inbox", note: "proposal" } : { result: "refused", note: "not_found" }; }
        if (kind === "append") { return mode.id === "append" || mode.id === "full" ? { result: "ok", note: "append" } : { result: "refused", note: mode.id === "read" ? "read_only" : "not_found" }; }
        return mode.id === "full" ? { result: "ok", note: "write" } : { result: "refused", note: mode.id === "read" ? "read_only" : "not_found" };
    };
    app.authorTag = function (author) { return (String(author || "").trim() || "anonymous") + " · ai"; };

    /* ---------- Base lists (picker, launch): keyboard moves, type-ahead, groups ---------- */
    /* index after a key in a list of `count` rows: arrows, Home / End, PageUp / PageDown; -1 = not a move key */
    app.listMove = function (key, at, count, page) {
        if (!count) { return -1; }
        const step = { ArrowUp: -1, ArrowDown: 1, PageUp: -(page || 5), PageDown: page || 5 }[key];
        if (step !== undefined) { return Math.max(0, Math.min(count - 1, (at < 0 ? (step > 0 ? -1 : count) : at) + step)); }
        return key === "Home" ? 0 : key === "End" ? count - 1 : -1;
    };
    function plain(s) { return String(s || "").normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase(); }
    /* type-ahead: the next label starting with `buffer` (the current row first when the buffer grows; one letter typed again moves on) */
    app.typeAhead = function (labels, at, buffer) {
        const raw = plain(buffer);
        if (!raw || !labels.length) { return -1; }
        const same = raw.split("").every(function (c) { return c === raw[0]; });
        const q = same ? raw[0] : raw;
        const from = at < 0 ? 0 : (q.length === 1 ? at + 1 : at);
        for (let i = 0; i < labels.length; i += 1) {
            const n = (from + i) % labels.length;
            if (plain(labels[n]).indexOf(q) === 0) { return n; }
        }
        return -1;
    };
    /* [{id, items}] : pinned, then the last opened ones (`recent` of them), then the others; empty groups dropped */
    app.groupBases = function (bases, pinned, recent) {
        const max = recent === undefined ? 2 : recent;
        const isPinned = function (b) { return !!(pinned && pinned[b.id] !== undefined ? pinned[b.id] : b.pinned); };
        const byDate = function (a, b) { return String(b.opened).localeCompare(String(a.opened)); };
        const top = bases.filter(isPinned);
        const rest = bases.filter(function (b) { return !isPinned(b); });
        const last = rest.slice().sort(byDate).slice(0, max);
        const others = rest.filter(function (b) { return last.indexOf(b) < 0; });
        return [{ id: "pinned", items: top }, { id: "recent", items: last }, { id: "others", items: others }].filter(function (g) { return g.items.length; });
    };

    /* ---------- Import of an archive: format detection and what each entry becomes ---------- */
    const MAGIC = [["zip", [0x50, 0x4b, 0x03, 0x04]], ["7z", [0x37, 0x7a, 0xbc, 0xaf, 0x27, 0x1c]], ["tar.gz", [0x1f, 0x8b]], ["tar.zst", [0x28, 0xb5, 0x2f, 0xfd]],
        ["tar.xz", [0xfd, 0x37, 0x7a, 0x58, 0x5a, 0x00]], ["tar.bz2", [0x42, 0x5a, 0x68]], ["tar", [0x75, 0x73, 0x74, 0x61, 0x72], 257]];
    const EXTS = [["zip", ".zip"], ["7z", ".7z"], ["tar.gz", ".tar.gz"], ["tar.gz", ".tgz"], ["tar.zst", ".tar.zst"], ["tar.zst", ".tzst"], ["tar.xz", ".tar.xz"], ["tar.bz2", ".tar.bz2"], ["tar", ".tar"]];
    /* name and (optional) first bytes -> {format | null, encrypted: true | false | null (cannot be told)}.
       The bytes win over the name; ".enc" marks an encrypted tar, whose bytes say nothing */
    app.detectArchive = function (name, head) {
        let low = String(name || "").toLowerCase();
        const sealed = low.endsWith(".enc");
        if (sealed) { low = low.slice(0, -4); }
        const bytes = !sealed && head ? head : [];
        const magic = MAGIC.filter(function (m) { return m[1].every(function (b, i) { return bytes[(m[2] || 0) + i] === b; }); })[0];
        const ext = EXTS.filter(function (e) { return low.endsWith(e[1]); })[0];
        const format = magic ? magic[0] : ext ? ext[0] : null;
        if (!format) { return { format: null, encrypted: false }; }
        if (sealed) { return { format: format, encrypted: true }; }
        /* bit 0 of the general purpose flags of a zip entry */
        if (format === "zip") { return { format: format, encrypted: magic && bytes.length > 6 ? (bytes[6] & 1) === 1 : null }; }
        return { format: format, encrypted: format === "7z" ? null : false };
    };
    /* entries: [{id, name, exists, renameable}] ; picked / choice: {id: bool} / {id: "keep" | "replace" | "rename"} ; taken: names in use.
       -> [{id, name, action: "add" | "keep" | "replace" | "rename" | "skip", newName}] ; keeping what is there is the default */
    app.importPlan = function (entries, picked, choice, taken) {
        const used = (taken || []).slice();
        return entries.map(function (e) {
            if (!picked[e.id]) { return { id: e.id, name: e.name, action: "skip", newName: null }; }
            let action = e.exists ? choice[e.id] || "keep" : "add";
            if (action === "rename" && !e.renameable) { action = "keep"; }
            const newName = action === "rename" ? app.uniqueLabel(e.name, used.concat(e.name)) : null;
            if (newName) { used.push(newName); }
            return { id: e.id, name: e.name, action: action, newName: newName };
        });
    };

    /* ---------- Content languages (settings): what a reader gets for a missing translation ---------- */
    app.CONTENT_LANGS = [{ id: "en", name: "English" }, { id: "fr", name: "Français" }, { id: "de", name: "Deutsch" }, { id: "es", name: "Español" }, { id: "it", name: "Italiano" }];
    app.FALLBACKS = ["default", "any", "hide"];
    /* a valid list (known ids, in catalogue order) that always holds the default language */
    app.contentLangs = function (langs, defaultLang) {
        const wanted = (Array.isArray(langs) ? langs : ["en", "fr"]).concat(defaultLang || []);
        return app.CONTENT_LANGS.map(function (l) { return l.id; }).filter(function (id) { return wanted.indexOf(id) >= 0; });
    };

    if (typeof module !== "undefined" && module.exports) { module.exports = app; }
    if (typeof window === "undefined" || !XN.data || !XN.state) { return; }

    /* ---------- Session (browser only): installs, current base, unlocked base, per-base settings ---------- */
    const session = (app.session = { installId: "marlowe", baseId: null, unlockedId: undefined, failures: {}, destroyed: {}, removed: {}, pinned: {}, readOnly: null });
    app.data = function () { return XN.data.get("app"); };
    app.installs = function () { return app.data().installs; };
    app.install = function (id) { return XN.util.byId(app.installs(), id || session.installId) || app.installs()[0]; };
    app.findBase = function (baseId) {
        const installs = app.installs();
        for (let i = 0; i < installs.length; i += 1) {
            const b = XN.util.byId(installs[i].bases, baseId);
            if (b) { return b; }
        }
        return null;
    };
    app.installOf = function (base) {
        return app.installs().filter(function (inst) { return inst.bases.indexOf(base) >= 0; })[0] || null;
    };
    /* the base the POC toolbar (mode + level) currently points to */
    app.currentBase = function () {
        const mode = XN.state.get("mode");
        const level = XN.state.get("level");
        const flags = XN.state.flags();
        const bases = app.install().bases;
        const chosen = session.baseId ? app.findBase(session.baseId) : null;
        if (chosen && chosen.mode === mode && chosen.level === level) { return chosen; }
        const match = bases.filter(function (b) {
            const f = app.baseFlags(b);
            return b.mode === mode && b.level === level && f.encrypted === flags.encrypted && f.sensitive === flags.sensitive;
        })[0] || bases.filter(function (b) { return b.mode === mode && b.level === level; })[0] || bases.filter(function (b) { return b.mode === mode; })[0] || bases[0];
        return match;
    };
    app.isEncrypted = function (base) { return app.baseFlags(base).encrypted; };
    app.isUnlocked = function (base) {
        if (!app.isEncrypted(base)) { return true; }
        return session.unlockedId === base.id;
    };
    app.labels = function (install) { return app.baseLabels((install || app.install()).bases); };
    app.label = function (base) { const inst = app.installOf(base); return inst ? app.baseLabels(inst.bases)[base.id] : base.name; };

    /* settings of one base (server, MCP, protections), created on first use */
    const store = {};
    app.settingsOf = function (base) {
        if (!store[base.id]) {
            const flags = app.baseFlags(base);
            const calm = !flags.sensitive;
            store[base.id] = {
                server: { mode: calm ? "lan" : "off", port: "auto", host: "", code: "", devices: calm ? app.data().devices.map(function (d) { return Object.assign({}, d); }) : [] },
                mcp: { enabled: false, port: "auto", portValue: 7421, mode: "read", author: "Tsukini", log: app.data().mcp.log.map(function (c) { return Object.assign({}, c); }), inbox: app.data().mcp.inbox.map(function (p) { return Object.assign({}, p); }), history: [] },
                prot: { panic: flags.sensitive, usb: flags.sensitive, serverLost: flags.sensitive, screenLock: flags.sensitive, idle: flags.sensitive, idleMin: 10, duress: false, duressAction: "decoy", maxFailures: base.maxFailures || 5 },
            };
        }
        return store[base.id];
    };
    /* demo reset: settings back to their defaults, bases created by a migration or an install removed */
    const demoBases = {};
    app.installs().forEach(function (inst) { demoBases[inst.id] = inst.bases.map(function (b) { return b.id; }); });
    app.resetSettings = function () {
        Object.keys(store).forEach(function (k) { delete store[k]; });
        app.data().installs = app.installs().filter(function (inst) { return !!demoBases[inst.id]; });
        app.installs().forEach(function (inst) {
            if (demoBases[inst.id]) { inst.bases = inst.bases.filter(function (b) { return demoBases[inst.id].indexOf(b.id) >= 0; }); }
        });
    };
    app.pendingProposals = function (base) { return app.settingsOf(base || app.currentBase()).mcp.inbox.filter(function (p) { return p.status === "pending"; }).length; };

    /* a toolbar change (mode / level / custom) moves the demo to another base: it is opened (unlocked) */
    XN.bus.on("pref", function (ev) {
        if (ev.changed.indexOf("mode") >= 0 || ev.changed.indexOf("level") >= 0 || ev.changed.indexOf("custom") >= 0) {
            const base = app.currentBase();
            session.baseId = base.id;
            session.unlockedId = app.isEncrypted(base) ? base.id : null;
        }
    });
    session.baseId = app.currentBase().id;
    session.unlockedId = app.isEncrypted(app.currentBase()) ? session.baseId : null;
})();
