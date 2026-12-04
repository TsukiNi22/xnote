/* xnote POC - keyboard navigation core (behaviour only; the focus look is in css/base.css). One delegated listener, no per-view code:
     - roving focus in lists, table rows, side navigations, the sidebar, tabs, segmented controls and menus: arrows, Home / End,
       PageUp / PageDown, type-ahead; the group is ONE tab stop once entered (the actions of the focused row stay reachable);
     - Enter and Space activate;
     - menus take the focus, Esc / Tab close them and give it back;
     - dialogs (aria-modal) trap Tab and Shift+Tab; Esc closes the one on top;
     - PageUp / PageDown scroll the main pane when nothing else uses them;
     - the focus survives a redraw of the same screen.
   API: XN.ui.roving(container, {items: "selector", axis: "v" | "h" | "both", typeahead, page, wrap}) for a custom widget,
        XN.ui.keepFocus(fn) around a rebuild of your own. A handler that calls preventDefault() is never overridden. */
(function () {
    "use strict";

    const XN = window.XN;
    const ui = XN.ui;
    const PAGE = 8;
    const FOCUSABLE = "a[href], button, input, select, textarea, summary, [tabindex]";
    const GROUPS = [
        { root: ".menu", items: "button", axis: "v", wrap: true },
        { root: "[role=tablist]", items: "[role=tab]", axis: "h", wrap: true },
        { root: ".seg", items: "button", axis: "h", wrap: true },
        { root: "ul.list", items: ".row", axis: "v" },
        { root: "table.dt", items: "tbody tr[tabindex]", axis: "v" },
        { root: "nav.snav", items: ".snav-item", axis: "v" },
        { root: ".sidebar-scroll", items: ".nav-item, .nav-title", axis: "v" },
    ];
    let typed = "";
    let typedAt = 0;
    let openMenu = null; // {el, anchor}

    function all(root, selector) { return Array.prototype.slice.call(root.querySelectorAll(selector)); }
    function shown(el) {
        for (let n = el; n && n.nodeType === 1; n = n.parentNode) { if (n.hidden) { return false; } }
        return el.offsetParent !== null || el.offsetParent === undefined || el.getClientRects === undefined || el.getClientRects().length > 0;
    }
    function usable(el) { return !el.disabled && !el.hasAttribute("disabled") && shown(el); }
    function focusables(root) {
        return all(root, FOCUSABLE).filter(function (el) { return usable(el) && el.getAttribute("tabindex") !== "-1"; });
    }
    function typing(el) {
        if (!el || !el.tagName) { return false; }
        if (el.isContentEditable || el.tagName === "TEXTAREA" || el.tagName === "SELECT") { return true; }
        return el.tagName === "INPUT" && !/^(checkbox|radio|button|submit|reset)$/.test(el.getAttribute("type") || "");
    }
    function focus(el) { if (el && el.focus) { try { el.focus(); } catch (e) { /* ignore */ } } }

    /* the roving group of a focused element: {root, items, def, at} */
    function groupOf(target) {
        if (!target || !target.closest) { return null; }
        for (let n = target; n && n.nodeType === 1; n = n.parentNode) {
            const def = n.__roving || GROUPS.filter(function (g) { return n.matches(g.root); })[0];
            if (!def) { continue; }
            const items = all(n, def.items).filter(usable);
            let at = items.indexOf(target);
            if (at < 0) { at = items.findIndex(function (it) { return it.contains(target) || (it.parentNode && it.parentNode.contains(target) && it.parentNode !== n); }); }
            return at < 0 ? null : { root: n, items: items, def: def, at: at, onItem: items[at] === target };
        }
        return null;
    }
    /* one tab stop: the focused item (and its own row actions) */
    function settle(group) {
        group.items.forEach(function (item, i) {
            item.setAttribute("tabindex", i === group.at ? "0" : "-1");
            const holder = item.tagName === "TR" ? item : item.parentNode;
            if (!holder || holder === group.root) { return; }
            all(holder, ".ra button, .ra a").forEach(function (b) { b.setAttribute("tabindex", i === group.at ? "0" : "-1"); });
        });
    }
    document.addEventListener("focusin", function (ev) {
        const group = groupOf(ev.target);
        if (group) { settle(group); }
    });

    function move(group, to) {
        const n = group.items.length;
        const at = group.def.wrap ? (to + n) % n : Math.max(0, Math.min(n - 1, to));
        group.at = at;
        settle(group);
        focus(group.items[at]);
    }
    function typeahead(group, key) {
        const now = Date.now();
        typed = now - typedAt > 600 ? key : typed + key;
        typedAt = now;
        const want = XN.search.normalize(typed);
        if (!want) { return false; }
        const n = group.items.length;
        const same = typed.split("").every(function (c) { return c === typed[0]; }); // "a a a" cycles through the a's
        const start = typed.length === 1 || same ? group.at + 1 : group.at;
        for (let i = 0; i < n; i += 1) {
            const at = (start + i) % n;
            const label = XN.search.normalize(group.items[at].getAttribute("data-label") || group.items[at].textContent);
            if (label.indexOf(same ? want.charAt(0) : want) === 0) { move(group, at); return true; }
        }
        return false;
    }
    function inGroup(ev, group) {
        if (ev.ctrlKey || ev.metaKey || ev.altKey) { return false; }
        const axis = group.def.axis || "v";
        const back = (axis !== "h" && ev.key === "ArrowUp") || (axis !== "v" && ev.key === "ArrowLeft");
        const ahead = (axis !== "h" && ev.key === "ArrowDown") || (axis !== "v" && ev.key === "ArrowRight");
        if (back || ahead) { move(group, group.at + (ahead ? 1 : -1)); return true; }
        if (ev.key === "Home") { move(group, 0); return true; }
        if (ev.key === "End") { move(group, group.items.length - 1); return true; }
        if (axis !== "h" && (ev.key === "PageUp" || ev.key === "PageDown")) {
            const step = group.def.page || PAGE;
            move(group, Math.max(0, Math.min(group.items.length - 1, group.at + (ev.key === "PageDown" ? step : -step))));
            return true;
        }
        const item = group.items[group.at];
        if (ev.key === " " && group.onItem && item.tagName === "A") { item.click(); return true; }
        if (group.def.typeahead !== false && group.onItem && ev.key.length === 1 && !/[\s/?[\]]/.test(ev.key)) { return typeahead(group, ev.key); }
        return false;
    }

    /* ---------- Overlays ---------- */
    function topDialog() {
        const list = all(document.body, "[aria-modal=true]").filter(function (d) { return shown(d); });
        return list[list.length - 1] || null;
    }
    function trap(ev) {
        const box = topDialog();
        if (!box) { return false; }
        const list = focusables(box);
        if (!list.length) { return true; }
        const at = list.indexOf(document.activeElement);
        if (at < 0) { focus(list[ev.shiftKey ? list.length - 1 : 0]); return true; }
        if (ev.shiftKey && at === 0) { focus(list[list.length - 1]); return true; }
        if (!ev.shiftKey && at === list.length - 1) { focus(list[0]); return true; }
        return false;
    }
    function closeMenu() {
        if (!openMenu) { return; }
        const m = openMenu;
        openMenu = null;
        m.el.remove();
        focus(m.anchor);
    }

    /* ---------- PageUp / PageDown on the main pane ---------- */
    function scrollable(el) {
        if (!el || el.scrollHeight <= el.clientHeight + 1) { return false; }
        const style = window.getComputedStyle ? window.getComputedStyle(el) : null;
        return !!style && /(auto|scroll)/.test(String(style.overflowY));
    }
    function pageScroll(ev) {
        for (let n = ev.target; n && n.nodeType === 1 && n !== document.body && n !== document.documentElement; n = n.parentNode) {
            if (scrollable(n)) { return false; } // the browser scrolls it
        }
        const doc = document.documentElement;
        if (doc.scrollHeight > doc.clientHeight + 1) { return false; } // the page itself scrolls: native
        const main = document.getElementById("main");
        const pane = main && (scrollable(main) ? main : all(main, "*").filter(scrollable).sort(function (a, b) { return b.clientHeight - a.clientHeight; })[0]);
        if (!pane) { return false; }
        pane.scrollTop += (ev.key === "PageDown" ? 1 : -1) * Math.max(40, pane.clientHeight - 40);
        return true;
    }

    document.addEventListener("keydown", function (ev) {
        if (ev.defaultPrevented) { return; }
        if (openMenu && openMenu.el.isConnected === false) { openMenu = null; }
        if (ev.key === "Tab") {
            if (openMenu) { closeMenu(); return; }
            if (trap(ev)) { ev.preventDefault(); }
            return;
        }
        if (ev.key === "Escape") {
            if (openMenu) { closeMenu(); ev.preventDefault(); return; }
            const side = document.getElementById("sidebar");
            if (side && side.classList.contains("open")) {
                side.classList.remove("open");
                focus(document.querySelector(".menu-btn"));
                ev.preventDefault();
            }
            return;
        }
        if (typing(ev.target)) { return; }
        const group = groupOf(ev.target);
        if (group && inGroup(ev, group)) { ev.preventDefault(); return; }
        if ((ev.key === "PageUp" || ev.key === "PageDown") && !ev.ctrlKey && !ev.altKey && pageScroll(ev)) { ev.preventDefault(); }
    });

    ui.roving = function (container, opts) {
        container.__roving = Object.assign({ items: "[data-roving-item]", axis: "v" }, opts || {});
        return container;
    };

    /* a menu takes the focus; choosing, Esc or Tab give it back to the button that opened it */
    const baseMenu = ui.menu;
    ui.menu = function (anchor, items) {
        /* the focus goes back BEFORE the action runs: what the action opens (a dialog, a field) keeps it */
        const menu = baseMenu(anchor, items.map(function (it) {
            return it === "-" ? it : Object.assign({}, it, { onClick: function () { openMenu = null; focus(anchor); it.onClick(); } });
        }));
        openMenu = { el: menu, anchor: anchor };
        focus(menu.querySelector("button"));
        return menu;
    };
    const baseDrawer = ui.drawer;
    ui.drawer = function (opts) {
        const api = baseDrawer(opts);
        if (api.el && !api.el.contains(document.activeElement)) { focus(focusables(api.el)[0]); }
        return api;
    };

    /* ---------- Focus kept across a redraw ---------- */
    const ZONES = [".content-inner", ".topbar", ".sidebar", ".pocbar", ".statusbar"];
    function describe(el) {
        if (!el || el === document.body || !el.closest) { return null; }
        const zone = ZONES.filter(function (z) { return el.closest(z); })[0];
        if (!zone) { return null; }
        const root = el.closest(zone);
        const label = el.getAttribute("data-focus-key") || el.getAttribute("aria-label") || el.textContent.trim().slice(0, 60);
        const twins = all(root, el.tagName.toLowerCase()).filter(function (x) { return (x.getAttribute("data-focus-key") || x.getAttribute("aria-label") || x.textContent.trim().slice(0, 60)) === label; });
        return { zone: zone, tag: el.tagName.toLowerCase(), id: el.id, label: label, nth: twins.indexOf(el), index: all(root, FOCUSABLE).indexOf(el), caret: typeof el.selectionStart === "number" ? el.selectionStart : null };
    }
    function restore(mark) {
        const active = document.activeElement;
        if (active && active !== document.body && active.isConnected !== false && document.body.contains(active)) { return; }
        const root = document.querySelector(mark.zone);
        if (!root) { return; }
        let el = mark.id ? document.getElementById(mark.id) : null;
        if (!el) {
            const twins = all(root, mark.tag).filter(function (x) { return (x.getAttribute("data-focus-key") || x.getAttribute("aria-label") || x.textContent.trim().slice(0, 60)) === mark.label; });
            el = twins[Math.max(0, mark.nth)] || all(root, FOCUSABLE)[mark.index] || null;
        }
        if (!el) { return; }
        try { el.focus({ preventScroll: true }); } catch (e) { focus(el); }
        if (mark.caret !== null && el.setSelectionRange) { try { el.setSelectionRange(mark.caret, mark.caret); } catch (e) { /* type without caret */ } }
    }
    ui.keepFocus = function (fn) {
        const mark = describe(document.activeElement);
        const out = fn();
        if (mark) { restore(mark); }
        return out;
    };
})();
