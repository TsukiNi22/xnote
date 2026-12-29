/* xnote - XN.guard: what the page does to protect a base that is not Open (ARCHITECTURE section 6, "Bases, levels, lock and wipe").
     XN.guard.activate(base)     the base is open in this window: show the guard bar; a sensitive one starts the heartbeat, the
                                 event watch and the no-storage rule
     XN.guard.lock()             the Lock button: POST /bases/{b}/lock, then the page drops its state and reloads on the picker
     XN.guard.panic()            POST /panic, drop the state, go to /neutral (Esc x3 within 1.2 s does it)
     XN.guard.dropState(reason)  zero the secrets, forget the store and the data sets, clear the DOM, stop every timer and stream
     XN.guard.onEvent(ev)        lock {base} -> picker, wipe {} -> neutral, anything else only proves the server is there
     XN.guard.check()            the server is lost after 35 s without any event on /events (called every second)
     XN.guard.lost(why)          wipe the page state and show the lost screen; it never reconnects by itself
     XN.guard.secret(bytes) / forget(bytes) / zeroAll()   the registry of the Uint8Array secrets of the page
   Sensitive base: no localStorage, sessionStorage, IndexedDB, Cache API or service worker (XN.noStorage turns the writes of the
   core off), secrets only in Uint8Array zeroed after use, the heartbeat comes from a Web Worker (heartbeat-worker.js). */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const PANIC_PRESSES = 3; // Esc presses
    const PANIC_WINDOW = 1200; // ms for those presses
    const EVENTS_LOST = 35000; // ms without any event on /events: the server is lost
    const WATCH_EVERY = 1000; // ms between two checks of the events
    const WORKER_FILE = "heartbeat-worker.js";
    const guard = (XN.guard = { PANIC_PRESSES: PANIC_PRESSES, PANIC_WINDOW: PANIC_WINDOW, EVENTS_LOST: EVENTS_LOST });
    const secrets = [];
    let current = null; // the base open in this window (as the server described it)
    let closeEvents = null;
    let watch = null;
    let lastEvent = 0;
    let worker = null;
    let beater = null; // the main-thread fallback of the worker
    let presses = [];
    let bar = null;
    let ended = null; // "lock" | "wipe" | "lost" | "panic": the page already dropped its state

    guard.clock = function () { return Date.now(); }; // replaced by the tests
    /* where the page goes: replaced by the tests (a node vm has no navigation) */
    guard.nav = {
        neutral: function () { if (typeof location.replace === "function") { location.replace("/neutral"); } },
        reload: function () { if (typeof location.reload === "function") { location.reload(); } },
    };
    guard.makeWorker = function () { return typeof window.Worker === "function" ? new window.Worker(WORKER_FILE) : null; }; // replaced by the tests

    guard.current = function () { return current; };
    guard.ended = function () { return ended; };
    /* true while a base that is not Open is the one of this window: the panic key and the bar are armed */
    guard.armed = function () { return !!current && (Number(current.level) || 0) > 0 && !ended; };
    guard.sensitive = function () { return !!current && !!current.sensitive && !ended; };

    /* ---------- Secrets ---------- */
    guard.secret = function (bytes) { if (bytes && secrets.indexOf(bytes) < 0) { secrets.push(bytes); } return bytes; };
    guard.forget = function (bytes) { const i = secrets.indexOf(bytes); if (i >= 0) { secrets.splice(i, 1); } };
    guard.zeroAll = function () { secrets.splice(0).forEach(function (bytes) { bytes.fill(0); }); };
    guard.secretCount = function () { return secrets.length; };

    /* ---------- Heartbeat: a dedicated worker, a timer of the page when no worker can be made ---------- */
    function onBeatMessage(msg) {
        if (msg && msg.type === "lost") { guard.lost("heartbeat"); }
    }
    guard.startHeartbeat = function () {
        guard.stopHeartbeat();
        const start = { cmd: "start", url: XN.api.BASE + "/heartbeat" };
        let made = null;
        try { made = guard.makeWorker(); } catch (e) { made = null; }
        if (made) {
            worker = made;
            worker.onmessage = function (ev) { onBeatMessage(ev && ev.data); };
            worker.onerror = function () { guard.stopHeartbeat(); guard.lost("heartbeat"); };
            worker.postMessage(start);
            return "worker";
        }
        /* no worker (file://): the same logic on the timers of the page, which a hidden tab may throttle */
        if (window.XNHeartbeat) {
            beater = window.XNHeartbeat.create({
                fetch: function (url, init) { return XN.api.transport() && XN.api.transport().request ? XN.api.transport().request({ method: "POST", path: url, headers: {}, body: undefined }).then(function (res) { return { ok: res.status >= 200 && res.status < 300 }; }) : window.fetch(url, init); },
                setInterval: function (f, ms) { return window.setInterval(f, ms); }, clearInterval: function (t) { window.clearInterval(t); },
                setTimeout: function (f, ms) { return window.setTimeout(f, ms); }, clearTimeout: function (t) { window.clearTimeout(t); },
                post: onBeatMessage,
            });
            beater.start(start);
            return "page";
        }
        return "none";
    };
    guard.stopHeartbeat = function () {
        if (worker) { try { worker.postMessage({ cmd: "stop" }); worker.terminate(); } catch (e) { /* gone */ } worker = null; }
        if (beater) { beater.stop(); beater = null; }
    };
    guard.heartbeatKind = function () { return worker ? "worker" : beater ? "page" : "none"; };

    /* ---------- Events: lock, wipe, and the 35 s watch ---------- */
    guard.onEvent = function (ev) {
        if (!ev || ended || ev.type === "link") { return; } // the cut itself is no sign of life
        lastEvent = guard.clock();
        if (ev.type === "wipe") { guard.wipe(); }
        else if (ev.type === "lock" && current && ev.data && ev.data.base === current.id) { guard.afterLock(); }
    };
    guard.check = function () {
        if (!guard.sensitive()) { return false; }
        if (guard.clock() - lastEvent > EVENTS_LOST) { guard.lost("events"); return true; }
        return false;
    };
    guard.startEvents = function () {
        guard.stopEvents();
        lastEvent = guard.clock();
        closeEvents = XN.api.events(guard.onEvent);
        watch = window.setInterval(guard.check, WATCH_EVERY);
    };
    guard.stopEvents = function () {
        if (closeEvents) { closeEvents(); closeEvents = null; }
        if (watch !== null) { window.clearInterval(watch); watch = null; }
    };

    /* ---------- Dropping the state of the page ---------- */
    guard.dropState = function (reason) {
        guard.stopHeartbeat();
        guard.stopEvents();
        guard.zeroAll();
        ended = reason;
        XN.bus.emit("vault:lock", { reason: reason });
        XN.store.modes().forEach(function (mode) { XN.store.forget(mode); });
        XN.modes.list().forEach(function (mode) { XN.data.register(mode.id, null); });
        if (XN.search && XN.search.invalidate) { XN.search.invalidate(); }
        if (XN.palette && XN.palette.close) { XN.palette.close(); }
        document.querySelectorAll(".modal-back, .menu, .toasts, .xs-pop").forEach(function (n) { n.remove(); });
        const root = document.getElementById("app");
        if (root) { XN.clear(root); }
        if (bar) { bar.remove(); bar = null; }
        document.title = "";
        current = null;
    };
    guard.wipe = function () { if (ended) { return; } guard.dropState("wipe"); guard.nav.neutral(); };
    /* the base was locked (by the route, idle, the guard, another page): back to the picker on a fresh page */
    guard.afterLock = function () {
        if (ended) { return; }
        guard.dropState("lock");
        if (typeof history !== "undefined") { history.replaceState(null, "", "#/app/bases"); } // no route change: nothing draws again before the reload
        guard.nav.reload();
    };
    guard.lost = function (why) {
        if (ended === "lost") { return; }
        guard.dropState("lost");
        const screen = h("div.guard-lost", { role: "alertdialog", "aria-modal": "true", "aria-labelledby": "guardLostTitle" },
            h("div.guard-lost-box",
                h("div.guard-lost-icon", XN.icon("globe")),
                h("h1#guardLostTitle", XN.t("guard.lost.title")),
                h("p", XN.t("guard.lost.text")),
                h("ul.guard-lost-list", h("li", XN.icon("check"), XN.t("guard.lost.ram")), h("li", XN.icon("check"), XN.t("guard.lost.page"))),
                h("p.muted.small", XN.t("guard.lost.relaunch"))));
        screen.setAttribute("data-why", why || "");
        document.body.appendChild(screen);
    };

    /* ---------- Lock, panic ---------- */
    guard.lock = function () {
        const base = current;
        if (!base || !(Number(base.level) > 0)) { return Promise.resolve(null); }
        return XN.bases.lock(base).then(function () { guard.afterLock(); }, function (err) {
            /* the last save failed: the base is locked anyway (500 storage.io) */
            if (err && err.code === "storage.io") { XN.ui.toast(XN.bases.message(err, base), "warn"); guard.afterLock(); return null; }
            XN.ui.toast(XN.bases.message(err, base), "warn");
            return null;
        });
    };
    guard.panic = function () {
        const sent = XN.api.post("/panic", undefined).catch(function () { return null; });
        guard.dropState("panic");
        guard.nav.neutral();
        return sent;
    };
    /* one Esc press: true when it was the PANIC_PRESSES-th within PANIC_WINDOW (auto-repeat of a held key does not count) */
    guard.press = function (ev) {
        if (!ev || ev.key !== "Escape" || ev.repeat || !guard.armed()) { return false; }
        const now = guard.clock();
        presses = presses.filter(function (t) { return now - t < PANIC_WINDOW; }).concat(now);
        if (presses.length < PANIC_PRESSES) { return false; }
        presses = [];
        if (ev.preventDefault) { ev.preventDefault(); }
        guard.panic();
        return true;
    };
    window.addEventListener("keydown", function (ev) { guard.press(ev); }, true);

    /* ---------- The guard bar: what is open, how, and the Lock button ---------- */
    function drawBar() {
        if (bar) { bar.remove(); bar = null; }
        if (!guard.armed()) { return; }
        const marks = XN.bases.marks(current);
        bar = h("div.guard-bar", { role: "region", "aria-label": XN.t("guard.bar") },
            XN.icon(marks.sensitive ? "shield" : "lock"),
            h("b.guard-name", XN.bases.label(current)),
            marks.sensitive ? h("span.tag.warn", XN.t("guard.sensitive")) : null,
            current.readOnly ? h("span.tag.guard-ro", XN.icon("eye"), XN.t("guard.readonly")) : null,
            h("span.muted.xs.guard-hint", XN.t("guard.panic_hint")),
            h("button.btn.sm", { type: "button", title: XN.t("guard.lock_hint"), onclick: function () { guard.lock(); } }, XN.icon("lock"), XN.t("guard.lock")));
        document.body.appendChild(bar);
    }
    guard.bar = function () { return bar; };

    /* ---------- A base is open in this window ---------- */
    guard.activate = function (base) {
        ended = null;
        current = base;
        presses = [];
        const level = Number(base.level) || 0;
        if (base.sensitive) { XN.noStorage = true; }
        if (level > 0) { guard.startEvents(); }
        if (base.sensitive) { guard.startHeartbeat(); }
        const encrypted = (level & 1) === 1;
        const sensitive = (level & 2) === 2;
        const preset = level === 0 ? "open" : level === 3 ? "restricted" : "custom";
        const def = XN.modes.get(base.mode);
        if (def) { XN.state.set({ mode: base.mode, level: def.levels.indexOf(preset) >= 0 ? preset : def.defaultLevel, custom: { encrypted: encrypted, sensitive: sensitive } }); }
        drawBar();
        XN.bus.emit("guard:active", { base: base });
        if (XN.store.KINDS[base.mode]) { XN.store.forget(base.mode); }
        XN.router.go(XN.router.href(base.mode + "." + (def ? def.defaultView : "home")));
    };

    /* ---------- Boot: the window of a real server starts on the picker when no base is open ---------- */
    /* true when the server decides the first screen (a real server, or the fake one asked with ?bases=1) */
    guard.needsBoot = function () {
        return !(XN.fakeApi && XN.fakeApi.active && !/[?&]bases=1(&|#|$)/.test(location.search || ""));
    };
    /* -> Promise<the open base | null>; no base open: the hash is the screen of the role before the router starts (a mode view has no data to draw) */
    guard.boot = function () {
        if (!guard.needsBoot()) { return Promise.resolve(null); }
        return XN.bases.list().then(function (list) {
            const open = list.filter(function (b) { return b.open && !b.locked; })[0];
            if (open || /^#\/app\//.test(location.hash || "")) { return open || null; }
            /* no base open: the screen of the role (main: wizard and discovery, else the picker) */
            return XN.install.loadSession().then(function () { location.hash = XN.router.href(XN.install.homeView()); return null; });
        }, function () { return null; });
    };
})();
