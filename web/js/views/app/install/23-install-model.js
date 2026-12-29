/* xnote - XN.install: the install wizard, the discovery of the main app and the settings of a base through the real API
   (ARCHITECTURE section 6, "Install, roles and settings (M3 contract)").
     XN.install.loadSession() -> Promise<{appRole, windowed}>   GET /session once: the role of the app and the window kind
     XN.install.info() / targets()                      GET /install, GET /install/targets
     XN.install.check(form) -> Promise<{ok, target, warnings}>   POST /install/check (never a secret)
     XN.install.run(form) -> Promise<{job}>             POST /install, the secrets of the form are zeroed whatever happens
     XN.install.job(id), launch(id), watch(id, onJob)   GET /jobs/{j}, POST /jobs/{j}/launch, the job events (SSE) + a poll as a safety net
     XN.install.scan(path|null) -> Promise<[base]>      POST /bases/scan
     XN.install.settings.get(base) / put(base, patch)   GET, PUT /bases/{b}/settings
     XN.install.fresh(info) / steps(form) / problem(form, id) / passText(text) / body(form) / message(err)   the pure rules of the wizard
   A passphrase of the wizard lives in a Uint8Array (form.pass, form.duress), registered in XN.guard and zeroed after use, never in
   a string: the fields of the page are read with XN.bases.secretFrom. */
(function () {
    "use strict";

    const XN = window.XN;
    const api = XN.api;
    const bases = XN.bases;
    const MAX_FAILURES = 50; // server limit of maxFailures
    const MIN_PASS = 8; // characters the wizard asks for (the server accepts 1 to 1024 bytes)
    const POLL_MS = 1500; // the job poll, a safety net behind the SSE events
    const STEPS = ["target", "os", "mode", "level", "name", "pass", "duress", "failures", "summary"];
    const SEALED_ONLY = ["pass", "duress", "failures"]; // the steps an Open base never shows
    const install = (XN.install = { STEPS: STEPS, STAGES: ["folder", "linux", "windows", "base", "key", "sync"], MIN_PASS: MIN_PASS, MAX_FAILURES: MAX_FAILURES, appRole: null, windowed: false, backend: null });

    /* ---------- The session: the role of the app and the kind of window ---------- */
    /* "webview" and "app" are windows of their own (no tab, no address bar); "browser" and anything unknown is a tab of a browser */
    install.windowKind = function (data) {
        const w = data && (data.window || data.backend);
        const kind = typeof w === "string" ? w : w && typeof w.kind === "string" ? w.kind : "";
        if (["webview", "app", "chromium", "chromium-app", "edge", "edge-app"].indexOf(kind) >= 0) { return kind; }
        if (kind) { return "browser"; }
        /* the session does not say: a window without location bar or menu bar is an app window */
        return window.locationbar && window.locationbar.visible === false && window.menubar && window.menubar.visible === false ? "app" : "browser";
    };
    install.loadSession = function () {
        if (install.session) { return install.session; }
        install.session = bases.loadRole().then(function () {
            const data = bases.session || {};
            install.appRole = ["main", "launcher", "serve"].indexOf(data.appRole) >= 0 ? data.appRole : null;
            install.backend = install.windowKind(data);
            install.windowed = install.backend !== "browser";
            XN.bus.emit("install:session", { appRole: install.appRole, windowed: install.windowed });
            return { appRole: install.appRole, windowed: install.windowed, session: data };
        });
        return install.session;
    };
    /* where a real window starts: the main app has the home (wizard and discovery), the others the picker */
    install.homeView = function () { return install.appRole === "main" ? "app.start" : "app.bases"; };

    /* ---------- Reading ---------- */
    install.info = function () { return api.get("/install").then(function (res) { return res.data; }); };
    install.targets = function () { return api.get("/install/targets").then(function (res) { return res.data; }); };

    /* ---------- The form of the wizard ---------- */
    /* what GET /install says decides the first OS: "both" when both payloads exist, else the one that does, else "" (nothing to copy) */
    install.defaultOs = function (info) {
        const bin = (info && info.binaries) || {};
        if (bin.linux && bin.windows) { return "both"; }
        return bin.linux ? "linux" : bin.windows ? "windows" : "";
    };
    install.osAllowed = function (info, os) {
        const bin = (info && info.binaries) || {};
        return os === "both" ? !!(bin.linux && bin.windows) : !!bin[os];
    };
    install.fresh = function (info, targets) {
        return {
            target: { kind: "folder", path: (targets && targets.default) || "" }, os: install.defaultOs(info), mode: "profiler", preset: "restricted", encrypted: true, sensitive: true,
            name: "", owner: "", alias: "", theme: "", displayName: "", displayNameAck: false, pass: null, duressOn: false, duress: null, duressAction: "decoy", maxFailures: 5,
            overwriteBinaries: false, live: { pass: "pass_short", duress: "pass_short", passDirty: false, duressDirty: false },
        };
    };
    /* {encrypted, sensitive, level} of the form: the rules of the mode (a notebook is Open, a vault is encrypted, a profiler is free) */
    install.flags = function (form) { return bases.flags(form, "owner"); };
    install.rules = function (mode) { return bases.rules(mode, "owner"); };
    /* a mode or a preset change keeps the form inside the rules of the mode */
    install.fit = function (form) {
        const allowed = install.rules(form.mode).presets;
        if (allowed.indexOf(form.preset) < 0) { form.preset = allowed[0]; }
        if (form.preset === "restricted") { form.encrypted = true; form.sensitive = true; }
        if (form.preset === "open") { form.encrypted = false; form.sensitive = false; }
        if (form.mode === "vault" && form.preset === "custom") { form.encrypted = true; }
        if (form.mode === "notebook") { form.encrypted = false; form.sensitive = false; }
        if (!install.flags(form).encrypted) { install.dropSecrets(form); }
        return form;
    };
    /* the steps of this form: an Open base skips the passphrase, the duress and the failures */
    install.steps = function (form) {
        return install.flags(form).encrypted ? STEPS.slice() : STEPS.filter(function (id) { return SEALED_ONLY.indexOf(id) < 0; });
    };
    install.dropSecrets = function (form) {
        ["pass", "duress"].forEach(function (key) {
            if (form[key]) { bases.zero(form[key]); if (XN.guard) { XN.guard.forget(form[key]); } }
            form[key] = null;
        });
    };
    /* the text of a passphrase field (it is a string for this call only): the key of the reason it is refused, else null */
    install.passText = function (text) {
        if (new TextEncoder().encode(text).length > bases.MAX_PASS) { return "pass_long"; }
        if (text.length < MIN_PASS) { return "pass_short"; }
        return XN.app && XN.app.strength && XN.app.strength(text).score < 2 ? "pass_weak" : null;
    };

    /* null when the step can go on, else the key of the reason (the end of inst.err.<key>) */
    install.problem = function (form, id, checked) {
        const flags = install.flags(form);
        if (id === "target") {
            if (!String(form.target.path || "").trim()) { return "target"; }
            return checked && checked.error ? checked.error : null;
        }
        if (id === "os") { return form.os && install.osAllowed(checked && checked.info, form.os) ? null : "os"; }
        if (id === "mode") { return null; }
        if (id === "level") { return install.rules(form.mode).presets.indexOf(form.preset) >= 0 ? null : "level"; }
        if (id === "name") {
            const name = new TextEncoder().encode(String(form.name || "").trim()).length;
            if (name < 1 || name > 128) { return "name"; }
            if (new TextEncoder().encode(String(form.owner || "")).length > 128) { return "owner"; }
            if (flags.encrypted) {
                if (form.alias && !/^[A-Za-z0-9 _()-]{1,48}$/.test(form.alias)) { return "alias"; }
                if (form.displayName && !/^[A-Za-z0-9 _()-]{1,48}$/.test(form.displayName)) { return "display"; }
                if (form.displayName && !form.displayNameAck) { return "ack"; }
            }
            return null;
        }
        if (id === "pass") { return form.live && form.live.passDirty ? form.live.pass : form.pass && form.pass.length ? null : (form.live && form.live.pass) || "pass_empty"; }
        if (id === "duress") {
            if (!form.duressOn) { return null; }
            if (form.live && form.live.duressDirty) { return form.live.duress; }
            if (form.duress && form.duress.length) { return bases.same(form.duress, form.pass) ? "duress_same" : null; }
            return (form.live && form.live.duress) || "pass_empty";
        }
        if (id === "failures") { return Number.isInteger(Number(form.maxFailures)) && form.maxFailures !== "" && form.maxFailures >= 0 && form.maxFailures <= MAX_FAILURES ? null : "max"; }
        return null;
    };

    /* ---------- Bodies ---------- */
    /* POST /install/check and POST /install share this body; the secrets are added to the second one only */
    /* provisional: the name is not typed yet (the check at the end of the target step): a valid stand-in goes, the summary checks the real one */
    install.body = function (form, provisional) {
        const flags = install.flags(form);
        const body = { target: { kind: form.target.kind === "removable" ? "removable" : "folder", path: String(form.target.path).trim() }, os: form.os, overwriteBinaries: !!form.overwriteBinaries,
            mode: form.mode, preset: form.preset, name: String(form.name).trim() || (provisional ? "xnote" : "") };
        if (form.preset === "custom") { body.encrypted = flags.encrypted; body.sensitive = flags.sensitive; }
        if (form.owner) { body.owner = form.owner; }
        if (flags.encrypted) {
            body.maxFailures = Number(form.maxFailures);
            if (form.alias) { body.alias = form.alias; } else if (form.theme) { body.theme = form.theme; }
            if (form.displayName) { body.displayName = form.displayName; body.displayNameAck = true; }
            if (form.duressOn) { body.duress = { action: form.duressAction === "wipe" ? "wipe" : "decoy" }; }
        }
        return body;
    };
    install.check = function (form, provisional) {
        return api.post("/install/check", install.body(form, provisional)).then(function (res) { return res.data; });
    };
    /* the secrets go to the body and are zeroed at once, the form must be filled in again when the call fails */
    install.run = function (form) {
        let body = null;
        try {
            body = install.body(form);
            if (install.flags(form).encrypted) {
                if (!form.pass || !form.pass.length) { throw api.Error(400, "inst.client", "passphrase missing"); }
                body.passphrase = bases.b64(form.pass);
                if (form.duressOn) {
                    if (!form.duress || !form.duress.length) { throw api.Error(400, "inst.client", "duress passphrase missing"); }
                    body.duress.passphrase = bases.b64(form.duress);
                }
            }
        } catch (e) { install.dropSecrets(form); return Promise.reject(e); }
        install.dropSecrets(form);
        return api.post("/install", body).then(function (res) { body = null; return res.data; }, function (err) { body = null; throw err; });
    };

    /* ---------- The job: events of the stream, the poll behind them ---------- */
    install.job = function (id) { return api.get("/jobs/" + encodeURIComponent(id)).then(function (res) { return res.data; }); };
    install.launch = function (id) { return api.post("/jobs/" + encodeURIComponent(id) + "/launch", {}).then(function (res) { return res.data; }); };
    /* onJob(job) gets {id, state, progress, stage[, result, error]} until the state is done or failed (then the full GET /jobs/{j}); -> stop() */
    install.watch = function (id, onJob) {
        let stopped = false;
        let ending = false;
        let closeEvents = null;
        let timer = null;
        function stop() {
            stopped = true;
            if (closeEvents) { closeEvents(); closeEvents = null; }
            if (timer !== null) { window.clearInterval(timer); timer = null; }
        }
        function finish() {
            if (ending) { return; }
            ending = true;
            install.job(id).then(function (job) { if (!stopped) { stop(); onJob(job); } }, function (err) { if (!stopped) { stop(); onJob({ id: id, state: "failed", progress: 0, stage: "", result: null, error: { code: err.code || "net.unreachable", message: err.message, info: err.info || null } }); } });
        }
        function deliver(job) {
            if (stopped || !job) { return; }
            if (job.state === "running") { onJob(job); } else { finish(); }
        }
        // A job the app no longer knows (it restarted) ends as failed; any other error is asked again at the next tick
        function ask() { install.job(id).then(deliver, function (err) { if (err && err.status === 404) { finish(); } }); }
        closeEvents = api.events(function (ev) { if (ev.type === "job" && ev.data && ev.data.id === id) { deliver(ev.data); } });
        timer = window.setInterval(function () { if (!stopped && !ending) { ask(); } }, POLL_MS);
        ask();
        return stop;
    };

    /* ---------- Discovery ---------- */
    install.scan = function (path) {
        return api.post("/bases/scan", path ? { path: path } : {}).then(function (res) { return res.data || []; });
    };

    /* ---------- Settings of a base ---------- */
    const settings = (install.settings = {});
    settings.get = function (base) { return api.get("/bases/" + encodeURIComponent(base.id) + "/settings").then(function (res) { return res.data; }); };
    /* patch: {alias?, displayName?: text | null, displayNameAck?, maxFailures?} */
    settings.put = function (base, patch) { return api.put("/bases/" + encodeURIComponent(base.id) + "/settings", patch).then(function (res) { return res.data; }); };
    settings.validate = function (draft) {
        const bad = {};
        if (draft.alias !== undefined && !/^[A-Za-z0-9 _()-]{1,48}$/.test(draft.alias)) { bad.alias = "alias"; }
        if (draft.displayName && !/^[A-Za-z0-9 _()-]{1,48}$/.test(draft.displayName)) { bad.displayName = "display"; }
        if (draft.displayName && !draft.displayNameAck) { bad.displayNameAck = "ack"; }
        if (draft.maxFailures !== undefined && !(Number.isInteger(draft.maxFailures) && draft.maxFailures >= 0 && draft.maxFailures <= MAX_FAILURES)) { bad.maxFailures = "max"; }
        return bad;
    };

    /* ---------- The text of a refused call ---------- */
    install.message = function (err, base) {
        const code = err && err.code ? err.code : "";
        const known = { "install.role_refused": "role", "install.invalid_target": "target", "install.busy": "busy", "install.binary_missing": "binary", "install.launch_refused": "launch",
            "install.settings_locked": "settings_locked", "install.alias_taken": "alias_taken", "install.io": "io", "api.base_locked": "base_locked", "storage.read_only": "read_only",
            "install.not_sealed": "not_sealed", "install.base_destroyed": "destroyed", "install.invalid_alias": "alias", "install.invalid_level": "level", "install.invalid_passphrase": "pass_bad",
            "storage.invalid_spec": "spec", "crypto.out_of_memory": "memory", "net.unreachable": "net", "api.timeout": "timeout" }[code];
        if (known) { return XN.t("inst.err." + known, { name: base ? bases.label(base) : "", detail: err && err.info && err.info.detail ? String(err.info.detail) : "" }); }
        return bases.message(err, base);
    };
})();
