/* xnote - FAKE BACKEND of the JSON API, in memory: the same routes, envelopes, revisions and errors as the server
   (docs/dev/ARCHITECTURE.md, section 6: the contract), so the UI and its node tests run without the server (file:// page, ?api=fake, tests).
     const server = XN.fakeApi.create({ notebook: dataSet }, { e2e: {seal, open} });
     server.transport                          what XN.api.use() takes
     server.records(base, kind) / server.rev(base, kind, id)   what the "server" holds (tests)
     server.external(base, kind, id, data|null, author)        a change made elsewhere (MCP, another device): data null deletes it
     server.failNext(status, code, message)    the next request answers this error (tests)
     server.readOnly = true                    every write answers 403 base.read_only
     server.log                                [{method, path, ifMatch, body}] of the requests received
   The page uses it when it is not served over http(s), or with ?api=fake; served by the real server it talks to the real API. */
(function () {
    "use strict";

    const XN = window.XN;
    const ID_FIELD = { journal: "date" }; // Kinds whose key is a field of the record, not "id"
    const SET_KEY = { calendar: "events" }; // Same map as XN.store.SET_KEY: the kind "calendar" is the data set list "events"
    const API = "/api/v1";
    const ID_RE = /^[A-Za-z0-9._-]{1,128}$/; // Record ids
    const MAX_STREAMS = 3; // Open /events streams
    const HEARTBEAT_MS = 15000; // Between two heartbeat frames
    const fakeApi = (XN.fakeApi = Object.assign(XN.fakeApi || {}, { PASS: "correct horse example" })); // PASS: the fake passphrase of the fake sealed bases

    fakeApi.b64 = function (bytes) { // base64 of bytes, as the unlock and create bodies carry a passphrase
        const chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        let out = "";
        for (let i = 0; i < bytes.length; i += 3) {
            const n = (bytes[i] << 16) | ((i + 1 < bytes.length ? bytes[i + 1] : 0) << 8) | (i + 2 < bytes.length ? bytes[i + 2] : 0);
            out += chars[(n >> 18) & 63] + chars[(n >> 12) & 63] + (i + 1 < bytes.length ? chars[(n >> 6) & 63] : "=") + (i + 2 < bytes.length ? chars[n & 63] : "=");
        }
        return out;
    };
    function clone(value) { return JSON.parse(JSON.stringify(value)); }
    function reply(status, body) { return Promise.resolve({ status: status, body: body }); }
    function fail(status, code, message, info) { return reply(status, { error: { code: code, message: message, info: info === undefined ? null : info } }); }

    fakeApi.create = function (sets, opts) {
        opts = opts || {};
        const server = { log: [], readOnly: false, e2e: opts.e2e || null, role: opts.role || "owner", appRole: opts.appRole || (opts.role === "main" ? "main" : "launcher"), windowKind: opts.windowKind || null,
            revoked: false, beats: 0, autoJobs: true, binaries: { linux: true, windows: true }, launched: [], installed: [], found: [], failJob: null };
        const bases = {}; // id -> {info, kinds: {kind: [{id, rev, created, updated, data}]}}
        const listeners = [];
        let failure = null;
        let clock = 0;

        Object.keys(sets).forEach(function (mode) {
            const set = sets[mode];
            const kinds = {};
            const stamp = now();
            Object.keys(XN.store.KINDS).forEach(function (m) { if (m === mode) { XN.store.KINDS[m].forEach(function (kind) { kinds[kind] = []; }); } });
            Object.keys(kinds).forEach(function (kind) {
                kinds[kind] = (set[SET_KEY[kind] || kind] || []).map(function (rec) {
                    const data = clone(rec);
                    const id = ID_FIELD[kind] ? String(rec[ID_FIELD[kind]]) : String(data.id);
                    if (!ID_FIELD[kind]) { delete data.id; }
                    return { id: id, rev: 1, created: stamp, updated: stamp, data: data };
                });
            });
            /* M4: the rows of a table are their own records (kind "rows", id <table>.<row>), not a member of the table */
            if (mode === "notebook") {
                kinds.rows = [];
                (kinds.tables || []).forEach(function (t) {
                    (t.data.rows || (XN.demo && XN.demo.tableRows ? XN.demo.tableRows[t.id] : null) || []).forEach(function (r) { kinds.rows.push({ id: t.id + "." + r.id, rev: 1, created: stamp, updated: stamp, data: { table: t.id, cells: r.cells } }); });
                    delete t.data.rows;
                });
            }
            bases[mode] = { info: { id: mode, alias: mode, mode: mode, name: set.base ? set.base.name : mode, owner: set.base ? set.base.owner : "", created: set.base ? set.base.created : "", kind: "open", level: 0, encrypted: false, sensitive: false, displayName: null, readOnly: false, locked: false, open: true, refused: false }, kinds: kinds, changes: 0 };
        });

        function emit(base, kind, id, op, rev, author) {
            bases[base].changes += 1;
            listeners.slice().forEach(function (fn) { fn({ type: "change", data: { base: base, kind: kind, id: id, op: op, rev: rev, author: author || null } }); });
        }
        function find(base, kind, id) {
            const list = bases[base].kinds[kind];
            for (let i = 0; i < list.length; i += 1) { if (list[i].id === id) { return i; } }
            return -1;
        }
        function item(rec) { return clone(rec); }
        function now() { return new Date().toISOString(); }
        function mergePatch(target, patch) { // RFC 7386
            if (patch === null || typeof patch !== "object" || Array.isArray(patch)) { return clone(patch); }
            const out = target && typeof target === "object" && !Array.isArray(target) ? target : {};
            Object.keys(patch).forEach(function (k) {
                if (patch[k] === null) { delete out[k]; } else { out[k] = mergePatch(out[k], patch[k]); }
            });
            return out;
        }
        function bad(message) { return fail(400, "api.bad_request", message, { detail: message }); }

        /* ---------- Revisions (M4 4.D: history, revert, trash, purge): every write is kept, a delete is a revision too ---------- */
        function histOf(base, kind, id) {
            const all = bases[base].hist || (bases[base].hist = {});
            return all[kind + "/" + id] || (all[kind + "/" + id] = []);
        }
        /* the first revision of a record that the demo seeded (no write seen yet) */
        function seedHist(base, kind, rec) {
            const h = histOf(base, kind, rec.id);
            if (!h.length) { h.push({ rev: rec.rev, date: rec.created, author: null, ai: false, op: "create", data: clone(rec.data) }); }
            return h;
        }
        function record(base, kind, id, op, rev, author, data) {
            histOf(base, kind, id).push({ rev: rev, date: now(), author: author || null, ai: false, op: op, data: data === null ? null : clone(data) });
        }

        /* ---------- Bases, levels, lock and wipe (ARCHITECTURE section 6, M2): sealed fake bases, unlock, lock, panic, heartbeat ---------- */
        const THEME_NAMES = { animals: ["Otter", "Heron", "Lynx", "Marten"], objects: ["Lantern", "Compass", "Anvil", "Kettle"], plants: ["Fern", "Willow", "Sorrel", "Yarrow"], minerals: ["Basalt", "Quartz", "Garnet", "Jasper"] };
        const ALIAS_RE = /^[A-Za-z0-9 _()-]{1,48}$/;
        const PASS_RE = /^(?:[A-Za-z0-9+/]{4})*(?:[A-Za-z0-9+/]{2}==|[A-Za-z0-9+/]{3}=)?$/;
        const secrets = {}; // id -> {pass, duress, action, max, failures}: what only the "server" knows
        const destroyed = {};
        let counter = 0;
        function goodPass(text) { // base64 of 1..1024 bytes
            if (typeof text !== "string" || !text || !PASS_RE.test(text)) { return false; }
            const bytes = text.length / 4 * 3 - (text.slice(-2) === "==" ? 2 : text.slice(-1) === "=" ? 1 : 0);
            return bytes >= 1 && bytes <= 1024;
        }
        function levelOf(enc, sens) { return (enc ? 1 : 0) + (sens ? 2 : 0); }
        function isMain() { return server.appRole === "main" || server.role === "main"; }
        function refusedFor(info) { return isMain() && info.level > 0; }
        function listing() {
            return Object.keys(bases).map(function (id) { const info = clone(bases[id].info); info.refused = refusedFor(info); return info; })
                .sort(function (a, b) { return a.alias.localeCompare(b.alias); });
        }
        function uniqueAlias(theme) {
            const names = THEME_NAMES[theme] || THEME_NAMES[Object.keys(THEME_NAMES)[counter % 4]];
            const word = names[counter % names.length];
            const taken = Object.keys(bases).map(function (id) { return bases[id].info.alias; });
            let alias = word;
            for (let n = 2; taken.indexOf(alias) >= 0; n += 1) { alias = word + " (" + n + ")"; }
            return alias;
        }
        function makeSealed(spec) {
            const enc = spec.level === 1 || spec.level === 3;
            const id = spec.id || "b-" + ("000000000000" + (++counter).toString(16)).slice(-12);
            bases[id] = { info: { id: id, alias: spec.alias, displayName: spec.displayName || null, name: spec.locked === false ? spec.name : null, mode: spec.mode,
                kind: enc ? "sealed" : "open", level: spec.level, encrypted: enc, sensitive: spec.level >= 2, readOnly: false, owner: spec.locked === false ? spec.owner || "" : null,
                created: now(), locked: spec.locked !== false, open: spec.open === undefined ? spec.locked === false : spec.open, refused: false }, kinds: {}, changes: 0, name: spec.name, owner: spec.owner || "" };
            XN.store.KINDS[spec.mode] && XN.store.KINDS[spec.mode].forEach(function (kind) { bases[id].kinds[kind] = []; });
            if (enc) { secrets[id] = { pass: spec.pass, duress: spec.duress || null, action: spec.action || "decoy", max: spec.max === undefined ? 5 : spec.max, failures: spec.failures || 0 }; }
            return id;
        }
        function send(type, data) { listeners.slice().forEach(function (fn) { fn({ type: type, data: data }); }); }
        function lockOne(id) {
            const info = bases[id].info;
            info.locked = true;
            info.open = false;
            info.readOnly = false;
            info.name = null;
            info.owner = null;
        }
        function createBase(body) {
            const preset = body.preset;
            if (["notebook", "profiler", "vault"].indexOf(body.mode) < 0 || ["open", "restricted", "custom"].indexOf(preset) < 0) { return bad("mode or preset is not valid"); }
            const name = typeof body.name === "string" ? body.name.trim() : "";
            if (!name || new TextEncoder().encode(name).length > 128) { return bad("name is 1 to 128 bytes"); }
            let enc = preset === "restricted" || (preset === "custom" && body.encrypted === true);
            let sens = preset === "restricted" || (preset === "custom" && body.sensitive === true);
            const level = levelOf(enc, sens);
            if ((body.mode === "notebook" && level > 0) || (body.mode === "vault" && !enc)) { return fail(400, "install.invalid_level", "Level refused for this mode", { detail: body.mode + " " + level }); }
            if (isMain() && level > 0) { return fail(403, "install.level_refused", "The main application creates Open bases only"); }
            if (!enc && (body.alias !== undefined || body.theme !== undefined || body.displayName !== undefined || body.duress !== undefined || body.maxFailures !== undefined)) { return bad("sealed bases only"); }
            if (enc) {
                if (body.displayName !== undefined && (body.displayNameAck !== true || !ALIAS_RE.test(body.displayName))) { return fail(400, "install.invalid_alias", "display name refused", { detail: "displayName" }); }
                if (body.alias !== undefined && !ALIAS_RE.test(body.alias)) { return fail(400, "install.invalid_alias", "alias refused", { detail: "alias" }); }
                if (!goodPass(body.passphrase) || (body.duress && (!goodPass(body.duress.passphrase) || body.duress.passphrase === body.passphrase))) { return fail(400, "install.invalid_passphrase", "passphrase refused"); }
                if (body.maxFailures !== undefined && !(Number.isInteger(body.maxFailures) && body.maxFailures >= 0 && body.maxFailures <= 50)) { return bad("maxFailures is 0 to 50"); }
            }
            Object.keys(bases).forEach(function (id) { if (bases[id].info.open) { bases[id].info.open = false; } });
            const alias = enc ? (body.alias || uniqueAlias(body.theme)) : name;
            const id = makeSealed({ alias: alias, displayName: body.displayName, name: name, owner: body.owner, mode: body.mode, level: level, locked: false,
                pass: body.passphrase, duress: body.duress && body.duress.passphrase, action: body.duress && body.duress.action, max: body.maxFailures });
            return reply(201, { data: clone(bases[id].info), rev: 0 });
        }
        function unlockBase(id, body) {
            const entry = bases[id];
            if (destroyed[id]) { return fail(410, "install.base_destroyed", "The base was destroyed"); }
            if (!entry) { return fail(404, "api.base_not_found", "Unknown base " + id); }
            if (!secrets[id]) { return fail(409, "install.not_sealed", "The base is not encrypted"); }
            if (refusedFor(entry.info)) { return fail(403, "install.level_refused", "The main application opens Open bases only"); }
            if (!entry.info.locked) { return fail(409, "install.already_unlocked", "Already unlocked"); }
            if (!body || !goodPass(body.passphrase)) { return fail(400, "install.invalid_passphrase", "passphrase refused"); }
            const secret = secrets[id];
            const duress = secret.duress !== null && body.passphrase === secret.duress;
            if (body.passphrase !== secret.pass && !duress) {
                secret.failures += 1;
                if (secret.max > 0 && secret.failures >= secret.max) { delete bases[id]; delete secrets[id]; destroyed[id] = true; return fail(410, "install.base_destroyed", "The base was destroyed"); }
                return fail(403, "install.wrong_passphrase", "Wrong passphrase", { remaining: secret.max > 0 ? secret.max - secret.failures : null });
            }
            secret.failures = 0;
            Object.keys(bases).forEach(function (other) { bases[other].info.open = false; });
            const info = entry.info;
            if (duress && secret.action === "wipe") { info.name = "Untitled"; entry.kinds = {}; } else { info.name = entry.name; }
            info.owner = entry.owner;
            info.locked = false;
            info.open = true;
            info.readOnly = !!(body && body.readOnly);
            return reply(200, { data: clone(info), rev: 0 });
        }
        /* POST /bases/{b}/open: an Open base (level 0 or 2) of the picker, no passphrase; read-only when asked */
        function openBase(id, body) {
            const entry = bases[id];
            if (destroyed[id]) { return fail(410, "install.base_destroyed", "The base was destroyed"); }
            if (!entry) { return fail(404, "api.base_not_found", "Unknown base " + id); }
            if (secrets[id]) { return fail(409, "install.sealed", "The base is encrypted: unlock it with its passphrase"); }
            if (refusedFor(entry.info)) { return fail(403, "install.level_refused", "The main application opens Open bases only"); }
            if (entry.info.open) { return fail(409, "install.already_unlocked", "Already open"); }
            if (body && body.passphrase !== undefined) { return bad("an Open base has no passphrase"); }
            Object.keys(bases).forEach(function (other) { bases[other].info.open = false; });
            entry.info.open = true;
            entry.info.readOnly = !!(body && body.readOnly);
            return reply(200, { data: clone(entry.info), rev: 0 });
        }

        /* ---------- Install, roles and settings (ARCHITECTURE section 6, "Install, roles and settings (M3 contract)") ---------- */
        const jobs = {};
        let jobCounter = 0;
        function folderOf(path) { return String(path).replace(/\/+$/, "") || "/"; }
        function basesAt(path) { return server.installed.filter(function (i) { return i.target === folderOf(path); }).length + (path === "/home/demo/Documents/xnote" ? 1 : 0); }
        function targetsList() {
            return { folders: [{ path: "/home/demo/xnote", bases: basesAt("/home/demo/xnote"), exists: false, writable: true }, { path: "/home/demo/Documents/xnote", bases: basesAt("/home/demo/Documents/xnote"), exists: true, writable: true },
                { path: "/srv/readonly/xnote", bases: 0, exists: true, writable: false }],
            removable: (server.removable || [{ label: "KEY-DEMO", device: "/dev/sdb1", path: "/run/media/demo/KEY-DEMO", fs: "exfat", freeBytes: 15900000000, totalBytes: 16000000000, writable: true, bases: 0 }]), default: "/home/demo/xnote" };
        }
        function installBody(body) { /* -> {target, enc, sens, level} | a failed reply */
            const t = body.target;
            if (!t || typeof t.path !== "string" || t.path.charAt(0) !== "/" || t.path.indexOf("..") >= 0 || t.path === "/" || ["folder", "removable"].indexOf(t.kind) < 0) { return fail(400, "install.invalid_target", "Invalid target"); }
            const allowed = targetsList();
            if (t.kind === "removable" && !allowed.removable.some(function (r) { return t.path === r.path || t.path.indexOf(r.path + "/") === 0; })) { return fail(400, "install.invalid_target", "Not a removable drive"); }
            if (allowed.folders.some(function (f) { return f.path === t.path && !f.writable; })) { return fail(400, "install.invalid_target", "Not writable", { detail: "not writable" }); }
            const os = body.os === undefined ? (server.binaries.linux && server.binaries.windows ? "both" : server.binaries.linux ? "linux" : "windows") : body.os;
            if (["linux", "windows", "both"].indexOf(os) < 0) { return bad("os is linux, windows or both"); }
            const missing = (os !== "windows" && !server.binaries.linux) ? "linux" : (os !== "linux" && !server.binaries.windows) ? "windows" : "";
            if (missing) { return fail(409, "install.binary_missing", "Binary missing", { detail: missing }); }
            if (["notebook", "profiler", "vault"].indexOf(body.mode) < 0 || ["open", "restricted", "custom"].indexOf(body.preset) < 0) { return bad("mode or preset is not valid"); }
            const name = typeof body.name === "string" ? body.name.trim() : "";
            if (!name || new TextEncoder().encode(name).length > 128) { return bad("name is 1 to 128 bytes"); }
            const enc = body.preset === "restricted" || (body.preset === "custom" && body.encrypted === true);
            const sens = body.preset === "restricted" || (body.preset === "custom" && body.sensitive === true);
            const level = levelOf(enc, sens);
            if ((body.mode === "notebook" && level > 0) || (body.mode === "vault" && !enc)) { return fail(400, "install.invalid_level", "Level refused for this mode"); }
            if (!enc && (body.alias !== undefined || body.theme !== undefined || body.displayName !== undefined || body.duress !== undefined || body.maxFailures !== undefined)) { return bad("sealed bases only"); }
            if (enc) {
                if (body.displayName !== undefined && (body.displayNameAck !== true || !ALIAS_RE.test(body.displayName))) { return fail(400, "install.invalid_alias", "display name refused", { detail: "displayName" }); }
                if (body.alias !== undefined && !ALIAS_RE.test(body.alias)) { return fail(400, "install.invalid_alias", "alias refused", { detail: "alias" }); }
                if (body.maxFailures !== undefined && !(Number.isInteger(body.maxFailures) && body.maxFailures >= 0 && body.maxFailures <= 50)) { return fail(400, "storage.invalid_spec", "maxFailures is 0 to 50"); }
            }
            return { target: folderOf(t.path), os: os, enc: enc, sens: sens, level: level };
        }
        function installRoutes(req, parts) {
            if (parts[0] === "install" && parts.length === 1 && req.method === "GET") {
                const free = Object.keys(bases).length;
                return reply(200, { data: { appRole: server.appRole, wizard: server.appRole === "main", folder: "/home/demo/.local/share/xnote/bases", portable: false, bases: free, binaries: clone(server.binaries) }, rev: 0 });
            }
            if (parts[0] === "jobs" && parts.length === 2 && req.method === "GET") { return jobs[parts[1]] ? reply(200, { data: clone(jobs[parts[1]].view), rev: 0 }) : fail(404, "server.not_found", "Unknown job"); }
            if (parts[0] === "jobs" && parts.length === 3 && parts[2] === "launch" && req.method === "POST") {
                if (!isMain()) { return fail(403, "install.role_refused", "The main application only"); }
                const job = jobs[parts[1]];
                if (!job) { return fail(404, "server.not_found", "Unknown job"); }
                if (job.view.kind !== "install" || job.view.state !== "done") { return fail(409, "install.launch_refused", "Nothing to launch"); }
                server.launched.push(job.view.result.launch);
                return reply(202, { data: { launched: true }, rev: 0 });
            }
            if (parts[0] !== "install") { return fail(405, "server.method_not_allowed", req.method + " is not allowed here"); }
            if (!isMain()) { return fail(403, "install.role_refused", "The main application only"); }
            if (parts[1] === "targets" && parts.length === 2 && req.method === "GET") { return reply(200, { data: targetsList(), rev: 0 }); }
            if (parts[1] === "check" && parts.length === 2 && req.method === "POST") {
                const body = req.body || {};
                if (body.passphrase !== undefined || (body.duress && body.duress.passphrase !== undefined)) { return bad("check takes no secret"); }
                const ok = installBody(body);
                if (!ok.target) { return ok; }
                const warnings = [];
                const there = basesAt(ok.target);
                if (there) { warnings.push({ code: "exists", detail: String(there) }); }
                if (server.installed.some(function (i) { return i.target === ok.target; })) { warnings.push({ code: "binaries_kept", detail: "" }); }
                if (server.slow) { warnings.push({ code: "removable_slow", detail: "" }); }
                return reply(200, { data: { ok: true, target: ok.target, warnings: warnings }, rev: 0 });
            }
            if (parts.length === 1 && req.method === "POST") { return startInstall(req.body || {}); }
            return fail(404, "server.not_found", "Unknown route " + req.method + " " + parts.join("/"));
        }
        function startInstall(body) {
            const ok = installBody(body);
            if (!ok.target) { return ok; }
            if (ok.enc && (!goodPass(body.passphrase) || (body.duress && (!goodPass(body.duress.passphrase) || body.duress.passphrase === body.passphrase)))) { return fail(400, "install.invalid_passphrase", "passphrase refused"); }
            if (!ok.enc && body.passphrase !== undefined) { return bad("an Open base has no passphrase"); }
            if (Object.keys(jobs).some(function (id) { return jobs[id].view.state === "running"; })) { return fail(409, "install.busy", "An install is running"); }
            jobCounter += 1;
            const id = "j" + jobCounter;
            const stages = ["folder"].concat(ok.os !== "windows" ? ["linux"] : [], ok.os !== "linux" ? ["windows"] : [], ["base"], ok.enc ? ["key"] : [], ["sync"]);
            const view = { id: id, kind: "install", state: "running", progress: 0, stage: stages[0], result: null, error: null };
            jobs[id] = { view: view, stages: stages, at: 0, spec: { ok: ok, body: body } };
            send("job", { id: id, kind: "install", state: "running", progress: 0, stage: stages[0] });
            if (server.autoJobs) { const tick = function () { if (stepJob(id) && jobs[id].view.state === "running") { const timer = setTimeout(tick, 350); if (timer && timer.unref) { timer.unref(); } } }; const first = setTimeout(tick, 350); if (first && first.unref) { first.unref(); } }
            return reply(202, { data: { job: id, kind: "install" }, rev: 0 });
        }
        /* one stage of the job done; true when the job ran on */
        function stepJob(id) {
            const job = jobs[id];
            if (!job || job.view.state !== "running") { return false; }
            const view = job.view;
            const fault = server.failJob && server.failJob.stage === view.stage ? server.failJob : null;
            if (fault) {
                server.failJob = null;
                view.state = "failed";
                view.error = { code: fault.code || "install.io", message: "Install failed", info: { stage: view.stage } };
                send("job", { id: id, kind: "install", state: "failed", progress: view.progress, stage: view.stage });
                return true;
            }
            job.at += 1;
            if (job.at >= job.stages.length) {
                const ok = job.spec.ok;
                const body = job.spec.body;
                const launch = ok.target + (ok.os === "windows" ? "/xnote.exe" : "/xnote");
                server.installed.push({ target: ok.target, alias: body.alias || uniqueAlias(body.theme), mode: body.mode, level: ok.level, name: body.name, maxFailures: body.maxFailures });
                view.state = "done";
                view.progress = 100;
                view.result = { target: ok.target, binaries: job.stages.filter(function (s) { return s === "linux" || s === "windows"; }).map(function (s) { return { os: s, path: ok.target + (s === "linux" ? "/xnote" : "/xnote.exe"), skipped: false }; }),
                    base: { alias: body.alias || "Otter", displayName: body.displayName || null, mode: body.mode, level: ok.level, folder: "bases/b-" + id }, launch: launch };
                send("job", { id: id, kind: "install", state: "done", progress: 100, stage: view.stage });
                return true;
            }
            view.stage = job.stages[job.at];
            view.progress = Math.round(job.at / job.stages.length * 100);
            send("job", { id: id, kind: "install", state: "running", progress: view.progress, stage: view.stage });
            return true;
        }
        /* POST /bases/scan: the bases the "disk" holds join the catalog (a sealed one comes locked, and refused in the main role) */
        function scanBases(body) {
            if (!isMain()) { return fail(403, "install.role_refused", "The main application only"); }
            if (body.path !== undefined && (typeof body.path !== "string" || body.path.charAt(0) !== "/")) { return fail(400, "install.invalid_target", "Invalid folder"); }
            server.found.filter(function (f) { return !f.joined && (body.path === undefined || f.path === body.path); }).forEach(function (f) {
                f.joined = true;
                f.id = makeSealed({ alias: f.alias, mode: f.mode, level: f.level, pass: f.pass || "", name: f.name, owner: f.owner, locked: f.level === 0 ? false : true, open: false, max: 5 });
            });
            const wanted = server.found.filter(function (f) { return f.id && (body.path === undefined || f.path === body.path); }).map(function (f) { return f.id; });
            const list = wanted.filter(function (id) { return bases[id]; }).map(function (id) { const info = clone(bases[id].info); info.refused = refusedFor(info); info.folder = "bases/" + id; return info; });
            list.sort(function (a, b) { return a.alias.localeCompare(b.alias); });
            return reply(200, { data: list, rev: 0, next: null });
        }
        function settingsOf(id) {
            const entry = bases[id];
            const secret = secrets[id];
            let reason = null;
            if (isMain()) { reason = "main_role"; } else if (!secret) { reason = "not_sealed"; } else if (entry.info.locked) { reason = "base_locked"; } else if (entry.info.readOnly) { reason = "read_only"; }
            return { alias: entry.info.alias, displayName: entry.info.displayName, maxFailures: secret ? secret.max : 0, editable: reason === null, lockReason: reason };
        }
        function getSettings(id) {
            if (destroyed[id]) { return fail(410, "install.base_destroyed", "The base was destroyed"); }
            if (!bases[id]) { return fail(404, "api.base_not_found", "Unknown base " + id); }
            return reply(200, { data: settingsOf(id), rev: 0 });
        }
        function putSettings(id, body) {
            if (destroyed[id]) { return fail(410, "install.base_destroyed", "The base was destroyed"); }
            if (!bases[id]) { return fail(404, "api.base_not_found", "Unknown base " + id); }
            const state = settingsOf(id);
            if (state.lockReason === "main_role") { return fail(403, "install.settings_locked", "Settings are locked"); }
            if (state.lockReason === "base_locked") { return fail(423, "api.base_locked", "The base is locked"); }
            if (state.lockReason === "read_only") { return fail(403, "storage.read_only", "The base is open read-only"); }
            if (state.lockReason === "not_sealed") { return fail(409, "install.not_sealed", "The base is not encrypted"); }
            if (body.alias !== undefined) {
                if (typeof body.alias !== "string" || !ALIAS_RE.test(body.alias)) { return fail(400, "install.invalid_alias", "alias refused", { detail: "alias" }); }
                if (Object.keys(bases).some(function (other) { return other !== id && bases[other].info.alias === body.alias; })) { return fail(409, "install.alias_taken", "alias taken"); }
            }
            if (body.displayName !== undefined && body.displayName !== null && (typeof body.displayName !== "string" || body.displayNameAck !== true || !ALIAS_RE.test(body.displayName))) { return fail(400, "install.invalid_alias", "display name refused", { detail: "displayName" }); }
            if (body.maxFailures !== undefined && !(Number.isInteger(body.maxFailures) && body.maxFailures >= 0 && body.maxFailures <= 50)) { return fail(400, "storage.invalid_spec", "maxFailures is 0 to 50"); }
            if (body.alias !== undefined) { bases[id].info.alias = body.alias; }
            if (body.displayName !== undefined) { bases[id].info.displayName = body.displayName; }
            if (body.maxFailures !== undefined) { secrets[id].max = body.maxFailures; }
            return reply(200, { data: settingsOf(id), rev: 0 });
        }

        function baseRoutes(req, parts) {
            if (parts[0] === "heartbeat" && parts.length === 1 && req.method === "POST") { server.beats += 1; return reply(200, { data: { ttl: 20 }, rev: 0 }); }
            if (parts[0] === "panic" && parts.length === 1 && req.method === "POST") {
                let wiped = 0;
                Object.keys(bases).forEach(function (id) { if (secrets[id] || bases[id].info.sensitive) { if (!bases[id].info.locked) { wiped += 1; } if (secrets[id]) { lockOne(id); } } });
                send("wipe", {});
                server.revoked = true;
                return reply(200, { data: { wiped: wiped }, rev: 0 });
            }
            if (parts[0] === "bases" && parts.length === 1 && req.method === "GET") { return reply(200, { data: listing(), rev: 0, next: null }); }
            if (parts[0] === "bases" && parts.length === 1 && req.method === "POST") { return createBase(req.body || {}); }
            if (parts[0] === "bases" && parts.length === 2 && parts[1] === "scan" && req.method === "POST") { return scanBases(req.body || {}); }
            if (parts[0] === "bases" && parts.length === 3 && parts[2] === "settings" && (req.method === "GET" || req.method === "PUT")) { return req.method === "GET" ? getSettings(parts[1]) : putSettings(parts[1], req.body || {}); }
            if (parts[0] === "bases" && parts.length === 3 && req.method === "POST" && parts[2] === "unlock") { return unlockBase(parts[1], req.body); }
            if (parts[0] === "bases" && parts.length === 3 && req.method === "POST" && parts[2] === "open") { return openBase(parts[1], req.body); }
            if (parts[0] === "bases" && parts.length === 3 && req.method === "POST" && parts[2] === "lock") {
                const id = parts[1];
                if (destroyed[id]) { return fail(410, "install.base_destroyed", "The base was destroyed"); }
                if (!bases[id]) { return fail(404, "api.base_not_found", "Unknown base " + id); }
                if (!secrets[id]) { return fail(409, "install.not_sealed", "The base is not encrypted"); }
                if (!bases[id].info.locked) { lockOne(id); send("lock", { base: id }); }
                return reply(200, { data: clone(bases[id].info), rev: 0 });
            }
            return fail(405, "server.method_not_allowed", req.method + " is not allowed here");
        }

        /* ---------- Routes ---------- */
        function route(req) {
            const url = req.path.indexOf(API) === 0 ? req.path.slice(API.length) : req.path;
            const cut = url.indexOf("?");
            const parts = (cut >= 0 ? url.slice(0, cut) : url).split("/").filter(Boolean).map(decodeURIComponent);
            const query = {};
            const all = {}; // every value of a repeated parameter (filter=, sort=, sum=)
            if (cut >= 0) {
                url.slice(cut + 1).split("&").forEach(function (kv) {
                    const at = kv.indexOf("=");
                    const k = decodeURIComponent(at < 0 ? kv : kv.slice(0, at));
                    const v = at < 0 ? "" : decodeURIComponent(kv.slice(at + 1).replace(/\+/g, " "));
                    query[k] = v;
                    (all[k] = all[k] || []).push(v);
                });
            }
            Object.defineProperty(query, "_all", { value: all, enumerable: false });
            const write = req.method !== "GET";
            if (["GET", "POST", "PUT", "PATCH", "DELETE"].indexOf(req.method) < 0) { return fail(405, "server.method_not_allowed", req.method + " is not allowed"); }
            if (server.revoked) { return fail(401, "server.unauthorized", "The session was revoked"); }
            if (parts[0] === "session" && parts.length === 1) { return reply(200, { data: { role: server.role, version: "demo", lang: XN.state.get("lang"), route: "", readOnly: server.readOnly, launchBase: server.launchBase || null, appRole: server.appRole, window: server.windowKind ? { kind: server.windowKind, name: "demo-" + server.windowKind } : undefined }, rev: 0 }); }
            if (parts[0] === "install" || parts[0] === "jobs") { return installRoutes(req, parts); }
            if (parts[0] === "bases" || parts[0] === "heartbeat" || parts[0] === "panic") { return baseRoutes(req, parts); }
            if (parts[0] === "search" && server.m5) { return server.m5.global(req, parts, query); }
            if (parts[0] !== "b" || !parts[1] || !parts[2]) { return fail(404, "server.not_found", "Unknown route " + req.method + " " + url); }
            const base = parts[1];
            const kind = parts[2];
            if (!bases[base]) { return fail(404, "api.base_not_found", "Unknown base " + base); }
            if (bases[base].info.locked) { return fail(423, "api.base_locked", "The base is locked"); }
            if (!/^[a-z0-9_]{1,32}$/.test(kind)) { return fail(400, "storage.invalid_kind", "Invalid kind", { detail: kind }); }
            if (kind === "events") { return fail(404, "server.not_found", "/b/{b}/events is the change stream, not a record list"); }
            if (server.m5) { const found = server.m5.base(req, parts, query); if (found) { return found; } }
            if (server.m4) { const out = server.m4(req, parts, query); if (out) { return out; } }
            if (parts.length > 4) { return fail(404, "server.not_found", "Unknown route " + req.method + " " + url); }
            if (kind === "settings" || kind === "blobs" || kind === "trash" || kind === "purge" || kind === "graph") { return fail(400, "storage.invalid_kind", "Reserved kind", { detail: kind }); }
            if (!bases[base].kinds[kind]) { bases[base].kinds[kind] = []; }
            if (write && server.readOnly) { return fail(403, "storage.read_only", "The base is open read-only"); }
            const list = bases[base].kinds[kind];
            const author = (req.body && req.body.author) || query.author;
            if (parts.length === 3 && req.method === "GET") { return listRoute(base, list, query); }
            if (parts.length === 3 && req.method === "POST") { return createRoute(base, kind, list, req.body, author); }
            if (parts.length === 3) { return fail(405, "server.method_not_allowed", req.method + " is not allowed here"); }
            if (!ID_RE.test(parts[3]) || parts[3][0] === ".") { return fail(400, "storage.invalid_id", "Invalid id", { detail: parts[3] }); }
            const i = find(base, kind, parts[3]);
            if (i < 0) { return fail(404, "storage.not_found", "No " + kind + " record " + parts[3]); }
            if (req.method === "GET") { return reply(200, { data: item(list[i]), rev: list[i].rev }); }
            if (req.method === "POST") { return fail(405, "server.method_not_allowed", "POST is not allowed here"); }
            const raw = req.headers["If-Match"];
            if (raw === undefined) { return fail(428, "api.precondition_required", "If-Match is required"); }
            const match = /^"?(\d+)"?$/.exec(String(raw));
            if (!match) { return bad("If-Match is not a revision"); }
            if (String(list[i].rev) !== match[1]) { return fail(409, "storage.conflict", "The record changed since revision " + match[1], { rev: list[i].rev }); }
            seedHist(base, kind, list[i]);
            if (req.method === "DELETE") {
                const gone = list.splice(i, 1)[0];
                record(base, kind, parts[3], "delete", gone.rev + 1, author, null);
                emit(base, kind, parts[3], "delete", gone.rev + 1, author);
                return reply(200, { data: null, rev: bases[base].changes });
            }
            if (!req.body || typeof req.body.data !== "object" || req.body.data === null || Array.isArray(req.body.data)) { return bad("data is required"); }
            list[i].data = req.method === "PUT" ? clone(req.body.data) : mergePatch(list[i].data, req.body.data);
            list[i].rev += 1;
            list[i].updated = now();
            record(base, kind, parts[3], "update", list[i].rev, author, list[i].data);
            emit(base, kind, parts[3], "update", list[i].rev, author);
            return reply(200, { data: item(list[i]), rev: list[i].rev });
        }
        function listRoute(base, list, query) {
            const from = query.cursor ? Number(query.cursor) : 0;
            if (!Number.isInteger(from) || from < 0) { return bad("Invalid cursor"); }
            let limit = query.limit === undefined ? 100 : Number(query.limit);
            if (!Number.isInteger(limit) || limit < 0) { return bad("Invalid limit"); }
            if (limit === 0 || limit > 1000) { limit = 1000; }
            const fields = query.fields ? query.fields.split(",") : null;
            const page = list.slice(from, from + limit).map(function (rec) {
                const out = item(rec);
                if (fields) { Object.keys(out.data).forEach(function (k) { if (fields.indexOf(k) < 0) { delete out.data[k]; } }); }
                return out;
            });
            return reply(200, { data: page, rev: bases[base].changes, next: from + limit < list.length ? String(from + limit) : null });
        }
        function createRoute(base, kind, list, body, author) {
            if (!body || typeof body.data !== "object" || body.data === null || Array.isArray(body.data)) { return bad("data is required"); }
            const natural = ID_FIELD[kind];
            let id = body.id ? String(body.id) : (natural ? String(body.data[natural] || "") : "");
            if (id && (!ID_RE.test(id) || id[0] === ".")) { return fail(400, "storage.invalid_id", "Invalid id", { detail: id }); }
            if (!id) { clock += 1; id = "r" + clock; }
            if (find(base, kind, id) >= 0) { return fail(409, "storage.conflict", "The " + kind + " record " + id + " exists"); }
            const stamp = now();
            const rec = { id: id, rev: 1, created: stamp, updated: stamp, data: clone(body.data) };
            const old = histOf(base, kind, id);
            rec.rev = old.length ? old[old.length - 1].rev + 1 : 1;
            list.push(rec);
            record(base, kind, id, "create", rec.rev, author, rec.data);
            emit(base, kind, id, "create", rec.rev, author);
            return reply(201, { data: item(rec), rev: rec.rev });
        }

        /* ---------- Transport ---------- */
        function handle(req) {
            let body = req.body;
            const wrapped = server.e2e && body && typeof body.e2e === "string";
            return Promise.resolve().then(function () {
                if (wrapped) { return server.e2e.open(body.e2e).then(function (text) { body = JSON.parse(text); }); }
                return null;
            }).then(function () {
                server.log.push({ method: req.method, path: req.path, ifMatch: req.headers["If-Match"], body: body === undefined ? undefined : clone(body) });
                if (failure) { const f = failure; failure = null; return fail(f.status, f.code, f.message); }
                return route({ method: req.method, path: req.path, headers: req.headers, body: body });
            }).then(function (res) {
                if (!server.e2e) { return res; }
                return server.e2e.seal(JSON.stringify(res.body)).then(function (sealed) { return { status: res.status, body: { e2e: sealed } }; });
            });
        }
        server.transport = {
            name: "fake",
            request: handle,
            events: function (onEvent) {
                if (listeners.length >= MAX_STREAMS) {
                    server.log.push({ method: "GET", path: API + "/events", status: 503, code: "server.too_many_streams" });
                    return function () {};
                }
                listeners.push(onEvent);
                const beat = setInterval(function () { onEvent({ type: "heartbeat", data: {} }); }, HEARTBEAT_MS);
                if (beat && typeof beat.unref === "function") { beat.unref(); }
                return function () { clearInterval(beat); const i = listeners.indexOf(onEvent); if (i >= 0) { listeners.splice(i, 1); } };
            },
        };

        /* ---------- Helpers of the tests ---------- */
        server.addSealed = function (spec) { return makeSealed(spec); }; // {alias, displayName?, mode, level (1..3), pass (base64), duress?, action?, max?, failures?, name, owner?}
        server.stepJob = function (id) { return stepJob(id || "j" + jobCounter); }; // one stage of the install job (autoJobs off)
        server.job = function (id) { return jobs[id] ? clone(jobs[id].view) : null; };
        server.addFound = function (spec) { server.found.push(Object.assign({ path: "/home/demo/xnote", level: 0, owner: "", joined: false, id: null }, spec)); }; // a base the next scan finds: {alias, mode, level, name, path?}
        server.send = send; // an event of the stream: send("lock", {base}), send("heartbeat", {})
        server.base = function (id) { return bases[id] ? clone(bases[id].info) : null; };
        server.destroyed = function (id) { return !!destroyed[id]; };
        server.failures = function (id) { return secrets[id] ? secrets[id].failures : 0; };
        server.records = function (base, kind) { return clone(bases[base].kinds[kind]); };
        server.rev = function (base, kind, id) { const i = find(base, kind, String(id)); return i < 0 ? 0 : bases[base].kinds[kind][i].rev; };
        server.failNext = function (status, code, message) { failure = { status: status, code: code || "api.error", message: message || "Failure injected" }; };
        server.external = function (base, kind, id, data, author) {
            const list = bases[base].kinds[kind];
            const i = find(base, kind, String(id));
            if (data === null) { if (i >= 0) { list.splice(i, 1); emit(base, kind, String(id), "delete", 0, author); } return; }
            if (i < 0) { list.push({ id: String(id), rev: 1, created: now(), updated: now(), data: clone(data) }); emit(base, kind, String(id), "create", 1, author); return; }
            list[i].data = clone(data);
            list[i].rev += 1;
            emit(base, kind, String(id), "update", list[i].rev, author);
        };
        if (typeof fakeApi.m5 === "function") { server.m5 = fakeApi.m5({ bases: bases, reply: reply, fail: fail, bad: bad }); }
        if (typeof fakeApi.m4 === "function") {
            server.m4 = fakeApi.m4({ server: server, bases: bases, find: find, emit: emit, item: item, now: now, clone: clone, reply: reply, fail: fail, bad: bad, mergePatch: mergePatch, histOf: histOf, seedHist: seedHist, record: record,
                nextId: function () { clock += 1; return "r" + clock; }, readOnly: function () { return server.readOnly; }, send: send });
            server.transport.upload = server.m4.upload;
        }
        return server;
    };

    /* ---------- Which backend the page uses ---------- */
    const search = location.search || "";
    const forced = /[?&]api=(fake|real)(&|#|$)/.exec(search);
    const served = typeof fetch === "function" && /^https?:$/.test(location.protocol || "");
    fakeApi.active = forced ? forced[1] === "fake" : !served;
    if (fakeApi.active) {
        const sets = {};
        XN.store.modes().forEach(function (mode) { if (XN.demo.get(mode)) { sets[mode] = XN.demo.get(mode); } });
        const asked = /[?&]approle=(main|launcher|serve)(&|#|$)/.exec(search);
        /* the rows of the demo tables become records of the fake server (kind "rows"); the data set the views read keeps the tables only */
        XN.demo.tableRows = {};
        ((sets.notebook || {}).tables || []).forEach(function (tb) { XN.demo.tableRows[tb.id] = tb.rows || []; });
        fakeApi.server = fakeApi.create(sets, asked ? { appRole: asked[1] } : {});
        ((sets.notebook || {}).tables || []).forEach(function (tb) { delete tb.rows; });
        XN.api.use(fakeApi.server.transport);
        /* fake sealed bases of the demo (a fake passphrase: "correct horse example") */
        const fakePass = fakeApi.b64(new TextEncoder().encode(fakeApi.PASS));
        fakeApi.server.addSealed({ id: "b-0000000000a1", alias: "Otter", mode: "vault", level: 1, pass: fakePass, max: 5, name: "Example vault", owner: "Ines Calder" });
        fakeApi.server.addSealed({ id: "b-0000000000a2", alias: "Basalt", displayName: "Field notes", mode: "profiler", level: 3, pass: fakePass, max: 3, name: "Example case", owner: "Ines Calder" });
        fakeApi.server.addFound({ alias: "Harbour Notes", mode: "notebook", level: 0, name: "Harbour Notes", path: "/home/demo/xnote" });
        fakeApi.server.addFound({ alias: "Heron", mode: "profiler", level: 3, name: "Case Blue Heron", path: "/home/demo/xnote" });
        Object.keys(sets).forEach(function (mode) { XN.store.attach(mode, sets[mode], { base: mode }); });
    } else {
        XN.api.use(XN.api.fetchTransport());
        XN.store.live();
    }
})();
