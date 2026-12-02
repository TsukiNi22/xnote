/* xnote POC - application screens: full-page overlays and the hooks of the scenarios panel (Phase 3).
   Wipe screens (USB unplugged, server lost, screen lock, idle, panic, duress, self-destruct), the neutral page after the
   panic key (Esc x3), the "sensitive base found" warning, the N-failures countdown, incoming MCP calls, the inbox,
   the "App screens" entry of the POC toolbar and the data-xn-app attribute of the shell. Namespace: XN.app. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;
    const session = app.session;
    let overlay = null;

    /* ---------- Overlay plumbing ---------- */
    function hideApp(on) {
        const root = document.getElementById("app");
        if (root) { if (on) { root.setAttribute("hidden", ""); } else { root.removeAttribute("hidden"); } }
        document.body.classList.toggle("app-wiped", on);
    }
    function closeOverlay() {
        if (overlay) { overlay.remove(); overlay = null; }
        hideApp(false);
    }
    app.closeOverlay = closeOverlay;
    function showOverlay(node) {
        document.querySelectorAll(".modal-back, .menu").forEach(function (m) { m.remove(); });
        XN.palette.close();
        if (overlay) { overlay.remove(); }
        overlay = node;
        document.body.appendChild(node);
        hideApp(true);
        const focus = node.querySelector("button");
        if (focus) { focus.focus(); }
    }

    /* ---------- Wipe screen: what the page shows once everything was wiped (simulated) ---------- */
    const REASON_ICON = { usb: "usb", server: "globe", lock: "lock", idle: "clock", panic: "panic", duress: "shield", destruct: "alert" };
    app.wipe = function (reason, base) {
        session.unlockedId = null;
        const target = base || app.currentBase();
        showOverlay(h("div.app-wipe", { role: "alertdialog", "aria-modal": "true", "aria-labelledby": "appWipeTitle" },
            h("div.app-wipe-box",
                h("div.app-wipe-icon", XN.icon(REASON_ICON[reason] || "alert")),
                h("h1#appWipeTitle", XN.t("app.wipe." + reason + ".title")),
                h("p", XN.t("app.wipe." + reason + ".text", { name: app.label(target) })),
                h("ul.app-wipe-list",
                    h("li", XN.icon("check"), XN.t("app.wipe.ram")),
                    h("li", XN.icon("check"), XN.t("app.wipe.page")),
                    reason === "destruct" ? h("li", XN.icon("check"), XN.t("app.wipe.destroyed")) : null),
                h("p.muted.xs", XN.t("app.wipe.simulated")),
                h("button.btn.primary", { type: "button", onclick: function () { closeOverlay(); XN.router.go(XN.router.href("app.picker")); } }, XN.icon("refresh"), reason === "destruct" ? XN.t("app.wipe.back") : XN.t("app.wipe.reconnect")))));
    };
    app.usbUnplugged = function () { app.wipe("usb"); };
    app.serverLost = function () { app.wipe("server"); };
    app.screenLocked = function () { app.wipe("lock"); };

    /* ---------- Neutral page after the panic key (looks like an ordinary missing page, no xnote hint) ---------- */
    app.panic = function () {
        session.unlockedId = null;
        showOverlay(h("div.app-neutral", { role: "document" },
            h("h1", "404 Not Found"),
            h("p", XN.t("app.neutral.text")),
            h("hr"),
            h("address", "Apache/2.4.58 (Fedora) Server at localhost Port 80"),
            h("button.app-neutral-back", { type: "button", title: XN.t("app.neutral.back"), onclick: function () { closeOverlay(); XN.router.go(XN.router.href("app.picker")); } }, XN.t("app.neutral.back"))));
    };
    /* panic key: Esc pressed 3 times within 1.2 s, when the protection is on for the current base */
    (function panicKey() {
        let presses = [];
        window.addEventListener("keydown", function (ev) {
            if (ev.key !== "Escape" || overlay) { return; }
            const now = Date.now();
            presses = presses.filter(function (t) { return now - t < 1200; }).concat(now);
            if (presses.length >= 3) {
                presses = [];
                if (app.settingsOf(app.currentBase()).prot.panic) { app.panic(); }
            }
        }, true);
    })();

    /* ---------- A sensitive / encrypted base found by the main app: refused with a warning ---------- */
    app.sensitiveFound = function (base) {
        const flags = app.baseFlags(base);
        const why = flags.sensitive ? "sensitive" : "encrypted";
        XN.ui.modal({
            title: XN.t("app.found." + why + ".title"), width: 520,
            body: h("div.stack-l",
                h("div.cluster", XN.icon("lock"), h("b", app.label(base)), app.clearMark(), XN.ui.levelBadge(base.level)),
                h("div.callout.warn", h("p", XN.t("app.found." + why + ".text"))),
                h("p.small", XN.t("app.found.what")),
                h("pre", h("code", (app.installOf(base) ? app.installOf(base).path : "/home/demo/xnote") + "/" + base.folder + "/"))),
            actions: [{ label: XN.t("ui.close"), primary: true }],
        });
    };

    /* ---------- N-failures countdown: wrong passphrases follow one another until the base destroys itself ---------- */
    app.countdown = function (base, opts) {
        opts = opts || {};
        const target = base || app.install().bases.filter(function (b) { return app.isEncrypted(b); })[0];
        const max = opts.max || app.settingsOf(target).prot.maxFailures;
        let used = 0;
        const dots = h("div.app-attempts");
        const line = h("p.app-pass-msg.warn", { role: "status", "aria-live": "polite" });
        let alive = true;
        function draw() {
            XN.clear(dots);
            for (let i = 0; i < max; i += 1) { dots.appendChild(h("i", { class: i < used ? "used" : "" })); }
            line.textContent = used ? app.tn("app.pass.wrong", max - used) : XN.t("app.countdown.start");
        }
        const api = XN.ui.modal({
            title: XN.t("app.countdown.title", { name: app.label(target) }), width: 460, onClose: function () { alive = false; },
            body: h("div.stack-l", h("p", XN.t("app.countdown.text", { max: max })), dots, line),
            actions: [{ label: XN.t("ui.cancel") }],
        });
        draw();
        (function tick() {
            setTimeout(function () {
                if (!alive) { return; }
                used += 1;
                session.failures[target.id] = used;
                draw();
                if (used >= max) { alive = false; setTimeout(function () { api.close(); app.selfDestruct(target); }, 700); } else { tick(); }
            }, 900);
        })();
    };

    /* ---------- Incoming MCP call: logged, answered by the mode, a proposal goes to the inbox ---------- */
    app.mcpIncoming = function (call) {
        const base = app.currentBase();
        const mcp = app.settingsOf(base).mcp;
        if (!mcp.enabled) { XN.ui.toast(XN.t("app.mcp.call_off"), "warn"); return null; }
        const entry = Object.assign({ tool: "propose_edit", args: "Sensor calibration", mode: mcp.mode }, call || {});
        const verdict = app.mcpDecide(entry.tool, mcp.mode);
        entry.id = XN.util.uid("c");
        entry.mode = mcp.mode;
        entry.at = XN.util.today() + " " + XN.util.pad2(new Date().getHours()) + ":" + XN.util.pad2(new Date().getMinutes());
        entry.result = verdict.result;
        entry.note = XN.t("app.mcp.note." + verdict.note);
        if (verdict.result === "inbox") {
            const prop = { id: XN.util.uid("p"), at: entry.at, author: mcp.author, kind: entry.tool === "propose_page" ? "create" : "edit", target: entry.args, status: "pending",
                before: entry.tool === "propose_page" ? "" : "# " + entry.args + "\n\nFirst line.\nSecond line.\n",
                after: (entry.tool === "propose_page" ? "" : "# " + entry.args + "\n\nFirst line.\nSecond line, rewritten by the AI.\n") + (entry.tool === "propose_page" ? "# " + entry.args + "\n\n- [ ] New item\n" : "Third line added.\n") };
            mcp.inbox.unshift(prop);
            entry.note = XN.t("app.mcp.note.proposal") + " " + prop.id;
        }
        mcp.log.unshift(entry);
        XN.ui.toast(XN.t("app.mcp.call_toast", { tool: entry.tool, result: XN.t("app.mcp.result." + verdict.result) }), verdict.result === "refused" ? "warn" : null);
        XN.bus.emit("data", { mode: "app" });
        const route = XN.router.current;
        if (route && route.viewId === "app.settings") { XN.shell.renderView(); }
        return entry;
    };
    app.showInbox = function () { XN.router.go(XN.router.href("app.settings", "mcp", "inbox")); };

    /* ---------- POC toolbar entry: jump to the application screens ---------- */
    XN.pocbar.add({
        id: "app-screens", order: 60,
        build: function () {
            const btn = h("button.btn.sm", { type: "button", "aria-haspopup": "menu", onclick: function () {
                const menu = XN.ui.menu(btn, [
                    { label: XN.t("app.nav.launch"), icon: "home", onClick: function () { XN.router.go(XN.router.href("app.launch")); } },
                    { label: XN.t("app.nav.install"), icon: "plus", onClick: function () { XN.router.go(XN.router.href("app.install")); } },
                    { label: XN.t("app.nav.bases"), icon: "database", onClick: function () { XN.router.go(XN.router.href("app.picker")); } },
                    { label: XN.t("app.nav.settings"), icon: "settings", onClick: function () { session.settingsBaseId = null; XN.router.go(XN.router.href("app.settings")); } },
                    { label: XN.t("app.nav.migration"), icon: "refresh", onClick: function () { XN.router.go(XN.router.href("app.migration")); } },
                ]);
                menu.style.top = Math.max(8, btn.getBoundingClientRect().top + window.scrollY - menu.offsetHeight - 6) + "px";
            } }, XN.icon("settings"), XN.t("app.pocbar"));
            return btn;
        },
    });

    /* the shell hides the base / mode / search of the top bar on the screens of the main app (no base opened there) */
    function markRoute() {
        const root = document.getElementById("app");
        const route = XN.router.current;
        if (!root || !route) { return; }
        if (route.mode === "app") { root.setAttribute("data-xn-app", route.name); } else { root.removeAttribute("data-xn-app"); }
    }
    XN.bus.on("route", markRoute);
})();
