/* xnote POC - application screens: the scenarios panel (Phase 3). One button per situation of SPEC.md "POC scope": USB key
   unplugged, server lost, sensitive base found by the main app, duress passphrase, N failures, incoming MCP call, panic key,
   screen lock, idle. A scenario sets up its own context (opens the right base, sets the right protection) and then only calls the
   hooks of XN.app (11-overlays.js, 02-parts.js): no logic is duplicated here. Reachable from the POC toolbar ("Scenarios") and by
   the URL #/app/demo/<scenario>. "Restore demo" (app.restoreDemo) puts everything back. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;
    const session = app.session;

    /* ---------- POC note: what the person watching the demo is told (outside of the simulated app: it stays over a wipe) ---------- */
    let note = null;
    app.pocNote = function (text) {
        if (note) { note.remove(); note = null; }
        document.body.classList.toggle("has-poc-note", !!text);
        if (!text) { return; }
        note = h("div.poc-note", { role: "status" },
            h("span.poc-note-tag", "POC"), h("span.poc-note-text", text),
            h("button.btn.sm", { type: "button", onclick: function () { app.restoreDemo(); XN.ui.toast(XN.t("app.sc.restored")); } }, XN.icon("refresh"), XN.t("app.sc.restore")),
            h("button.icon-btn", { type: "button", "aria-label": XN.t("ui.close"), onclick: function () { app.pocNote(null); } }, XN.icon("close")));
        document.body.appendChild(note);
    };

    /* ---------- Context helpers ---------- */
    function base(id) { return app.findBase(id); }
    /* back to a neutral place before a scenario: no overlay, no modal, no heartbeat, the previous note gone */
    function clean() {
        if (app.closeOverlay) { app.closeOverlay(); }
        document.querySelectorAll(".modal-back").forEach(function (m) { m.remove(); });
        app.heartbeatStop();
        app.pocNote(null);
    }
    /* the base is opened and shown (its home) */
    function enter(id) {
        const b = base(id);
        delete session.destroyed[b.id];
        app.openBase(b);
        return b;
    }
    /* the main app, no base open: the picker */
    function mainApp() {
        session.unlockedId = null;
        XN.router.go(XN.router.href("app.picker"));
    }
    function later(fn, ms) { setTimeout(fn, ms === undefined ? 400 : ms); }
    function tell(id) { app.pocNote(XN.t("app.sc." + id + ".end")); }
    function mcpSet(b, mode) {
        const mcp = app.settingsOf(b).mcp;
        mcp.enabled = true;
        mcp.mode = mode;
        return mcp;
    }
    /* an AI call on a base in a given MCP mode, then the screen that shows it */
    function aiCall(id, baseId, mode, call, then) {
        const b = enter(baseId);
        mcpSet(b, mode);
        later(function () {
            app.mcpIncoming(call, b);
            tell(id);
            later(function () { if (then) { then(b); } }, 900);
        });
    }
    function logOf(b) { XN.router.go(XN.router.href("app.settings", "mcp", "log", b.id)); }

    /* ---------- The scenarios: id, group, icon, run() ---------- */
    app.SCENARIOS = [
        { id: "usb", group: "protect", icon: "usb", run: function () {
            const b = enter("usb-secret"); app.settingsOf(b).prot.usb = true;
            later(function () { app.usbUnplugged(b); tell("usb"); });
        } },
        { id: "usb-open", group: "protect", icon: "usb", run: function () {
            const b = enter("field-journal");
            later(function () { app.usbUnplugged(b); tell("usb-open"); });
        } },
        { id: "server-lost", group: "protect", icon: "globe", run: function () {
            const b = enter("blue-heron"); app.settingsOf(b).prot.serverLost = true;
            later(function () { app.serverLost(b); tell("server-lost"); });
        } },
        { id: "server-back", group: "protect", icon: "refresh", run: function () {
            const b = enter("blue-heron"); app.settingsOf(b).prot.serverLost = true;
            later(function () {
                const hb = app.serverLost(b);
                tell("server-back");
                later(function () { if (hb && app.heartbeat() === hb) { app.serverBack(); } }, hb ? hb.every * 2 + 500 : 0);
            });
        } },
        { id: "lock", group: "protect", icon: "lock", run: function () {
            const b = enter("blue-heron"); app.settingsOf(b).prot.screenLock = true;
            later(function () { app.screenLocked(b); tell("lock"); });
        } },
        { id: "idle", group: "protect", icon: "clock", run: function () {
            const b = enter("blue-heron"); app.settingsOf(b).prot.idle = true;
            later(function () { app.idleTimeout(b); tell("idle"); });
        } },
        { id: "panic", group: "protect", icon: "panic", run: function () {
            const b = enter("blue-heron"); app.settingsOf(b).prot.panic = true;
            later(function () {
                /* the real key path: Esc three times in a row */
                if (typeof KeyboardEvent !== "undefined") {
                    for (let i = 0; i < 3; i += 1) { window.dispatchEvent(new KeyboardEvent("keydown", { key: "Escape", bubbles: true })); }
                } else { app.panic(); }
                tell("panic");
            });
        } },
        { id: "duress", group: "pass", icon: "shield", run: function () {
            const b = base("blue-heron"); const prot = app.settingsOf(b).prot; prot.duress = true; prot.duressAction = "decoy";
            mainApp(); app.askPassphrase(b); app.pocNote(XN.t("app.sc.duress.start"));
        } },
        { id: "duress-wipe", group: "pass", icon: "shield", run: function () {
            const b = base("blue-heron"); const prot = app.settingsOf(b).prot; prot.duress = true; prot.duressAction = "wipe";
            mainApp(); app.askPassphrase(b); app.pocNote(XN.t("app.sc.duress-wipe.start"));
        } },
        { id: "self-destruct", group: "pass", icon: "alert", run: function () {
            const b = base("grey-lantern"); delete session.destroyed[b.id]; session.failures[b.id] = 2;
            mainApp(); app.askPassphrase(b); app.pocNote(XN.t("app.sc.self-destruct.start"));
        } },
        { id: "self-destruct-fast", group: "pass", icon: "alert", run: function () {
            const b = base("grey-lantern"); delete session.destroyed[b.id]; session.failures[b.id] = 4;
            mainApp(); app.askPassphrase(b); app.pocNote(XN.t("app.sc.self-destruct-fast.start"));
        } },
        { id: "countdown", group: "pass", icon: "clock", run: function () {
            const b = base("grey-lantern"); delete session.destroyed[b.id]; session.failures[b.id] = 0;
            mainApp(); app.countdown(b); app.pocNote(XN.t("app.sc.countdown.start"));
        } },
        { id: "sensitive-found", group: "main", icon: "search", run: function () {
            mainApp();
            XN.ui.toast(XN.t("app.sc.scan", { path: app.install("marlowe").path }));
            later(function () { app.sensitiveFound(base("blue-heron")); tell("sensitive-found"); }, 600);
        } },
        { id: "lookup-sensitive", group: "net", icon: "search", run: function () {
            enter("blue-heron");
            XN.net.reset();
            later(function () { XN.router.go(XN.router.href("profiler.lookups")); tell("lookup-sensitive"); });
        } },
        { id: "mcp-read", group: "ai", icon: "bolt", run: function () {
            aiCall("mcp-read", "harbour-notes", "propose", { tool: "read_page", args: "Sensor calibration" }, logOf);
        } },
        { id: "mcp-propose", group: "ai", icon: "bolt", run: function () {
            aiCall("mcp-propose", "harbour-notes", "full-propose", { tool: "propose_edit", args: "Sensor calibration" }, function () { app.showInbox(); });
        } },
        { id: "mcp-full", group: "ai", icon: "bolt", run: function () {
            aiCall("mcp-full", "harbour-notes", "full", { tool: "write_page", args: "Sensor calibration" }, logOf);
        } },
        { id: "mcp-append", group: "ai", icon: "bolt", run: function () {
            aiCall("mcp-append", "harbour-notes", "append", { tool: "append_note", args: "Journal" }, logOf);
        } },
        { id: "mcp-sensitive", group: "ai", icon: "fingerprint", run: function () {
            aiCall("mcp-sensitive", "blue-heron", "full-propose", { tool: "read_page", args: "Entity: Harbour contact" }, logOf);
        } },
    ];
    app.GROUPS = ["protect", "pass", "main", "net", "ai"];
    app.hasScenario = function (id) { return app.SCENARIOS.some(function (s) { return s.id === id; }); };
    app.runScenario = function (id) {
        const sc = app.SCENARIOS.filter(function (s) { return s.id === id; })[0];
        if (!sc) { return false; }
        clean();
        app.lastScenario = id;
        sc.run();
        return true;
    };

    /* ---------- The panel (drawer over the POC toolbar) ---------- */
    let panel = null;
    function closePanel() { if (panel) { panel.remove(); panel = null; } }
    app.scenarioPanel = function (open) {
        const want = open === undefined ? !panel : open;
        closePanel();
        if (!want) { return null; }
        const item = function (sc) {
            return h("button.sc-item", { type: "button", onclick: function () { closePanel(); app.runScenario(sc.id); } },
                h("span.sc-icon", XN.icon(sc.icon)),
                h("span.sc-body", h("b", XN.t("app.sc." + sc.id + ".title")), h("span.sc-text", XN.t("app.sc." + sc.id + ".text"))));
        };
        panel = h("div.poc-panel", { role: "dialog", "aria-label": XN.t("app.sc.title") },
            h("div.poc-panel-head", h("b", XN.t("app.sc.title")), h("span.grow"),
                h("button.icon-btn", { type: "button", "aria-label": XN.t("ui.close"), onclick: closePanel }, XN.icon("close"))),
            h("p.muted.xs.poc-panel-lead", XN.t("app.sc.lead")),
            h("div.poc-panel-body", app.GROUPS.map(function (g) {
                return h("section.sc-group", h("h3", XN.t("app.sc.group." + g)), app.SCENARIOS.filter(function (s) { return s.group === g; }).map(item));
            })),
            h("div.poc-panel-foot", h("button.btn.primary", { type: "button", onclick: function () { app.restoreDemo(); closePanel(); XN.ui.toast(XN.t("app.sc.restored")); } }, XN.icon("refresh"), XN.t("app.sc.restore"))));
        document.body.appendChild(panel);
        return panel;
    };
    document.addEventListener("keydown", function (ev) { if (ev.key === "Escape" && panel) { closePanel(); } });
    /* the shell only redraws its chrome, the view and the toolbar: an open panel is redrawn in the new language */
    /* "pref:lang" fires before the shell applies the language (shell.applyPrefs listens to "pref"): set it first so the panel reads the new one */
    XN.bus.on("pref:lang", function () { if (panel) { XN.i18n.set(XN.state.get("lang")); app.scenarioPanel(true); } });

    XN.pocbar.add({
        id: "scenarios", order: 62,
        build: function () {
            return app.pocButton("wand", XN.t("app.sc.menu"), function () { app.scenarioPanel(); }, { "aria-haspopup": "dialog", "aria-expanded": panel ? "true" : "false" });
        },
    });
})();
