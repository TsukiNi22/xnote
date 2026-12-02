/* xnote POC - application screens: the --tty preview. A "TTY" switch in the POC toolbar (or ?tty=1) covers the app with a terminal
   screen drawn by 14-tty-model.js from the same objects as the GUI, in the ROUNDED style of the xsuite TTY (a canvas of character cells:
   rounded boxes with the label in the border, tables, bars, sparklines, pictures, animations, 3D; 15a-tty-blocks.js draws the blocks, the
   engine is styles/tty-*.js). The text frame of the model stays as the screen-reader / no-canvas version (pre.tty-screen). The simulated overlays (wipe, passphrase,
   dialogs) keep running underneath and are driven by the keys of the terminal (Enter, Esc, digits...), so a scenario of the panel
   can be followed in the terminal. The POC toolbar and the scenarios panel stay on top (style, language, mode, scenarios). */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;
    const tty = app.tty;

    const SIZES = [{ cols: 80, rows: 24 }, { cols: 100, rows: 30 }];
    const st = { on: false, search: null, sel: 0, typed: "", help: false, demo: false, last: "", timer: 0 };
    let root = null;
    let screen = null; // pre.tty-screen: the text of the frame (the visible screen when there is no canvas, a hidden mirror otherwise)
    let stage = null; // div.tty-stage: holds the canvas
    let bar = null;
    let mounted = null; // the engine Screen on show
    const T = XN.tty;

    /* a real canvas is needed for the rich view; the tests (and a browser without canvas) get the text frame */
    function canCanvas() {
        try { const c = document.createElement("canvas"); return !!(T && T.mount && c.getContext && c.getContext("2d")); } catch (e) { return false; }
    }

    /* ---------- Reading the GUI dialogs that run underneath ---------- */
    const BLOCK = { P: 1, LI: 1, DIV: 1, H1: 1, H2: 1, H3: 1, UL: 1, OL: 1, BUTTON: 1, LABEL: 1 };
    function textOf(node, out) {
        if (node.nodeType === 3) { out.push(node.data); return; }
        node.childNodes.forEach(function (c) { textOf(c, out); });
        if (BLOCK[node.tagName]) { out.push("\n"); }
    }
    function dialogInfo() {
        const modal = document.querySelector(".modal");
        if (!modal || app.passPrompt() || app.counting()) { return null; }
        const title = modal.querySelector("h2");
        const parts = [];
        textOf(modal.querySelector(".modal-body") || modal, parts);
        const buttons = modal.querySelectorAll(".modal-foot button").map(function (b) { return b.textContent.trim(); });
        return { title: title ? title.textContent : "", text: parts.join("").split("\n").map(function (l) { return l.trim(); }).filter(Boolean).join("\n"), buttons: buttons };
    }
    function click(sel) { const b = document.querySelector(sel); if (b) { b.click(); } return !!b; }

    /* ---------- Drawing ---------- */
    function lineNode(text) {
        const kids = [];
        text.split(/(\[[^\]]{1,16}\]|!![^│]*)/).forEach(function (part) {
            if (!part) { return; }
            if (/^\[[^\]]{1,16}\]$/.test(part) && !/^\[[ x]\]$/.test(part)) { kids.push(h("span.tty-key", part)); } else if (/^!!/.test(part)) { kids.push(h("span.tty-warn", part)); } else { kids.push(part); }
        });
        return h("div.tty-line", kids.length ? kids : " ");
    }
    function ctx() { return { search: st.search, sel: st.sel, typed: st.typed.length, dialog: dialogInfo(), demo: st.demo }; }
    /* the keys that a click on a chip sends back to the terminal */
    const KEYNAME = { Esc: "Escape", "↑↓": "ArrowDown", Enter: "Enter", Tab: "Tab", F1: "F1" };
    function sendKey(label) {
        const k = KEYNAME[label] || label;
        onKey({ key: k, ctrlKey: false, metaKey: false, altKey: false, target: null, preventDefault: function () {}, stopPropagation: function () {} });
        render();
    }
    function canDemo() { return st.search === null && !app.passPrompt() && !app.counting() && !dialogInfo() && !app.shown(); }
    function drawCanvas(view) {
        const dark = XN.state.get("theme") === "dark";
        const pal = T.palette(dark ? "dark" : "light", "rounded");
        const list = [{ k: "title", text: view.title || XN.t("tty.title"), sub: view.info || "" }].concat(tty.blocksOf(view),
            [{ k: "keys", hints: (view.keys || []).concat(canDemo() && !st.demo ? ["[d] " + XN.t("tty.k.demo")] : []), onKey: sendKey }]);
        if (mounted) { T.unmount(mounted); mounted = null; }
        const built = app.ttyBlocks.compose(list, { cols: tty.cols, pal: pal });
        const canvas = h("canvas.tty-canvas", { role: "img", "aria-label": (view.title || XN.t("tty.title")) + (view.info ? " - " + view.info : "") });
        XN.clear(stage);
        stage.appendChild(canvas);
        stage.style.background = pal.bg;
        root.style.setProperty("--tty-bg", pal.bg);
        mounted = T.mount(canvas, built.grid, pal, {});
        mounted.links = built.doc.links;
        built.doc.regions.forEach(function (reg) { mounted.addLive(reg); });
        if (!T.motion.on) { mounted.drawAll(); }
    }
    function render() {
        if (!st.on || !screen) { return; }
        const cur = tty.current(ctx());
        const view = st.help ? Object.assign({}, cur, { body: [XN.t("tty.help")].concat([""], cur.body), blocks: [{ k: "callout", kind: "info", title: XN.t("tty.k.help"), text: XN.t("tty.help") }].concat(tty.blocksOf(cur)) }) : cur;
        const text = tty.frame(view);
        if (text === st.last) { return; }
        st.last = text;
        XN.clear(screen);
        text.split("\n").forEach(function (l) { screen.appendChild(lineNode(l)); });
        screen.setAttribute("aria-label", cur.title || XN.t("tty.title"));
        screen.classList.toggle("bare", !!cur.bare);
        root.classList.toggle("bare", !!cur.bare);
        /* the rich canvas, except for the neutral page (it must look like nothing of xnote) and when there is no canvas */
        const rich = canCanvas() && !cur.bare;
        root.classList.toggle("rich", rich);
        if (rich) { drawCanvas(view); } else if (mounted) { T.unmount(mounted); mounted = null; XN.clear(stage); }
    }
    function drawBar() {
        XN.clear(bar);
        bar.appendChild(h("span.tty-name", XN.icon("terminal"), " " + XN.t("tty.title")));
        bar.appendChild(h("span.grow"));
        bar.appendChild(h("span.muted.xs", XN.t("tty.size")));
        SIZES.forEach(function (s) {
            bar.appendChild(h("button.btn.sm" + (tty.cols === s.cols ? ".primary" : ""), { type: "button", "aria-pressed": tty.cols === s.cols ? "true" : "false", onclick: function () { tty.setSize(s.cols, s.rows); st.last = ""; drawBar(); render(); } }, s.cols + "×" + s.rows));
        });
        bar.appendChild(h("button.btn.sm", { type: "button", "aria-label": XN.t("tty.leave"), title: XN.t("tty.leave"), onclick: function () { app.ttyOn(false); } }, XN.icon("close")));
    }

    /* ---------- Switch ---------- */
    function build() {
        bar = h("div.tty-bar");
        screen = h("pre.tty-screen", { role: "region", tabindex: "0" });
        stage = h("div.tty-stage");
        if (window.innerWidth < 700) { tty.setSize(80, 24); }
        root = h("div.tty", { "data-size": tty.cols + "x" + tty.rows }, bar, h("div.tty-scroll", stage, screen));
        document.body.appendChild(root);
    }
    app.ttyOn = function (on) {
        const want = on === undefined ? !st.on : !!on;
        if (want === st.on) { return st.on; }
        st.on = want;
        document.body.classList.toggle("tty-on", want);
        if (want) {
            if (!root) { build(); }
            root.hidden = false;
            st.search = null; st.typed = ""; st.help = false; st.demo = false; st.last = "";
            drawBar(); render();
            st.timer = setInterval(render, 250);
        } else {
            if (root) { root.hidden = true; }
            if (mounted) { T.unmount(mounted); mounted = null; if (stage) { XN.clear(stage); } st.last = ""; }
            clearInterval(st.timer);
        }
        XN.bus.emit("pocbar");
        return st.on;
    };
    app.ttyActive = function () { return st.on; };
    app.ttyRender = render;
    XN.bus.on("route", function () { st.demo = false; render(); });
    XN.bus.on("pref", function () { st.last = ""; render(); });
    XN.bus.on("data", render);

    /* ---------- Keys ---------- */
    function printable(ev) { return ev.key && ev.key.length === 1 && !ev.ctrlKey && !ev.metaKey && !ev.altKey; }
    function mode() { return XN.state.get("mode"); }
    function visiblePicker() { return (XN.router.current || {}).viewId === "app.picker" && !app.shown() && !app.passPrompt() && !document.querySelector(".modal"); }
    function leave(ev) { ev.preventDefault(); ev.stopPropagation(); }
    function onKey(ev) {
        if (!st.on) { return; }
        const tg = ev.target;
        if (tg && tg.closest && tg.closest(".pocbar, .poc-panel, .poc-note, .tty-bar")) { return; }
        const k = ev.key;
        const shown = app.shown();
        /* the simulated overlays first: the same buttons as the GUI */
        /* Enter only: the Esc presses of the panic key itself must not leave the neutral page */
        if (shown && shown.kind === "neutral") { if (k === "Enter") { if (click(".app-neutral-back")) { leave(ev); } } return; }
        if (shown && shown.kind === "wipe") {
            if (k === "Enter") { if (click(".app-wipe .btn.primary")) { leave(ev); } } else if (k === "b") { const all = document.querySelectorAll(".app-wipe .btn"); if (all.length > 1 && !all[1].classList.contains("primary")) { all[1].click(); leave(ev); } }
            return;
        }
        const pass = app.passPrompt();
        if (pass) {
            if (k === "Enter") {
                const input = document.querySelector(".modal input");
                if (input) { input.value = st.typed; st.typed = ""; input.dispatchEvent({ type: "keydown", key: "Enter", preventDefault: function () {}, target: input }); }
                leave(ev); render();
            } else if (k === "Backspace") { st.typed = st.typed.slice(0, -1); leave(ev); render(); } else if (printable(ev)) { st.typed += k; leave(ev); render(); } else if (k === "Escape") { st.typed = ""; }
            return;
        }
        st.typed = "";
        if (app.counting() || document.querySelector(".modal")) {
            if (k === "Enter") { const foot = document.querySelectorAll(".modal-foot button"); const p = foot.filter(function (b) { return b.classList.contains("primary"); })[0] || foot[foot.length - 1]; if (p) { p.click(); leave(ev); render(); } }
            return;
        }
        if (st.help) { st.help = false; st.last = ""; render(); if (k !== "Escape") { leave(ev); return; } }
        if (st.demo && (k === "Escape" || k === "d")) { st.demo = false; st.last = ""; leave(ev); render(); return; }
        if (st.search !== null) {
            if (k === "Escape") { st.search = null; leave(ev); render(); } else if (k === "Backspace") { st.search = st.search.slice(0, -1); leave(ev); render(); } else if (k === "Enter") {
                const found = st.search.trim() ? tty.searchResults(st.search) : null;
                const first = found && found.groups.length ? found.groups[0].items[0] : null;
                st.search = null;
                if (first && first.route) { XN.router.go(first.route); }
                leave(ev); render();
            } else if (printable(ev)) { st.search += k; leave(ev); render(); } else if (k === "Tab") { leave(ev); }
            return;
        }
        if (k === "F1" || k === "?") { st.help = true; st.last = ""; leave(ev); render(); return; }
        if (k === "/" || (k === "k" && ev.ctrlKey)) { st.search = ""; leave(ev); render(); return; }
        if (k === "d" && st.search === null) { st.demo = !st.demo; st.last = ""; leave(ev); render(); return; }
        if (k === "q") { app.ttyOn(false); leave(ev); return; }
        if (k === "b") { XN.router.go(XN.router.href("app.picker")); leave(ev); return; }
        if (k === "s") { XN.router.go(XN.router.href("app.settings", "general", "-", app.currentBase().id)); leave(ev); return; }
        if (k === "n") { XN.router.go(XN.router.href("app.settings", "sources", "-", app.currentBase().id)); leave(ev); return; }
        if (k === "l" && mode() === "profiler") { XN.router.go(XN.router.href("profiler.lookups")); leave(ev); return; }
        if (k === "w" && (mode() === "profiler" || mode() === "notebook")) { XN.router.go(XN.router.href(mode() + ".web")); leave(ev); return; }
        if (k === "h") { XN.router.go(XN.router.href(mode() + ".home")); leave(ev); return; }
        if (visiblePicker()) {
            const list = app.install().bases.filter(function (b) { return !app.session.destroyed[b.id]; });
            if (k === "ArrowDown") { st.sel = Math.min(list.length - 1, st.sel + 1); leave(ev); render(); } else if (k === "ArrowUp") { st.sel = Math.max(0, st.sel - 1); leave(ev); render(); } else if (/^[1-9]$/.test(k)) { st.sel = Math.min(list.length - 1, Number(k) - 1); leave(ev); render(); } else if (k === "Enter" && list[st.sel]) { app.requestOpen(list[st.sel]); leave(ev); render(); } else if (k === "r") { app.restoreDemo(); leave(ev); render(); }
        }
    }
    window.addEventListener("keydown", onKey, true);

    /* ---------- POC toolbar button + ?tty=1 ---------- */
    XN.pocbar.add({
        id: "tty", order: 63,
        build: function () {
            return app.pocButton("terminal", XN.t("tty.menu"), function () { app.ttyOn(); }, { "aria-pressed": st.on ? "true" : "false", title: XN.t("tty.menu_title") });
        },
    });
    if (/[?&]tty=(1|demo)\b/.test(location.search || "")) {
        let auto = true;
        XN.bus.on("route", function () { if (auto) { auto = false; app.ttyOn(true); if (/[?&]tty=demo\b/.test(location.search || "")) { st.demo = true; st.last = ""; render(); } } });
    }
})();
