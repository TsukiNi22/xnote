/* xnote POC - scroll preservation, for every view without per-view code (the shell calls it around each render):
     - drawing the same view again keeps the page and every inner scroll container;
     - history Back / Forward and a reload restore what the entry had (sessionStorage);
     - only a navigation to another view (or a link inside a text, .md or [data-scroll-top], to another page) starts at the top.
   A container is found again by data-scroll-key, id, or its place in the tree: give data-scroll-key to one that moves around.
   XN.scroll.keep(selector, fn) keeps the positions under `selector` while fn() rebuilds it. */
(function () {
    "use strict";

    const XN = window.XN;
    const KEY = "xnote-poc-scroll";
    const MAX = 40; // history entries remembered
    let saved = {};
    let pending = null; // "back" | "top" | null: what the last route change asks for
    let entry = "";
    let rendered = { view: "", entry: "", hash: "" };
    let textLink = false;
    let count = 0;
    try { saved = JSON.parse(window.sessionStorage.getItem(KEY) || "{}"); } catch (e) { /* no storage: this load only */ }

    function appRoot() { return document.getElementById("app"); }
    function signature(el) { return el.tagName.toLowerCase() + "." + (el.getAttribute("class") || "").split(" ")[0]; }
    function pathOf(el, root) {
        const parts = [];
        for (let n = el; n && n !== root; n = n.parentNode) {
            if (n.getAttribute("data-scroll-key")) { parts.unshift("@" + n.getAttribute("data-scroll-key")); break; }
            if (n.id) { parts.unshift("#" + n.id); break; }
            const sig = signature(n);
            const twins = Array.prototype.filter.call(n.parentNode.children, function (x) { return signature(x) === sig; });
            parts.unshift(sig + ":" + twins.indexOf(n));
        }
        return parts.join("/");
    }
    function findPath(path, root) {
        let node = root;
        const parts = path.split("/");
        for (let i = 0; i < parts.length && node; i += 1) {
            const p = parts[i];
            if (p.charAt(0) === "@") { node = node.querySelector("[data-scroll-key=\"" + p.slice(1) + "\"]"); }
            else if (p.charAt(0) === "#") { node = document.getElementById(p.slice(1)); }
            else {
                const at = p.lastIndexOf(":");
                node = Array.prototype.filter.call(node.children, function (x) { return signature(x) === p.slice(0, at); })[Number(p.slice(at + 1))] || null;
            }
        }
        return node;
    }
    function snapshot(root) {
        const out = { win: [window.scrollX || 0, window.scrollY || 0], els: {} };
        if (!root) { return out; }
        [root].concat(Array.prototype.slice.call(root.querySelectorAll("*"))).forEach(function (el) {
            if (el !== root && (el.scrollTop || el.scrollLeft)) { out.els[pathOf(el, root)] = [el.scrollLeft || 0, el.scrollTop || 0]; }
        });
        return out;
    }
    function applyEls(els, root) {
        Object.keys(els).forEach(function (path) {
            const el = findPath(path, root);
            if (el) { el.scrollLeft = els[path][0]; el.scrollTop = els[path][1]; }
        });
    }
    function apply(pos) {
        const root = appRoot();
        if (pos && root) { applyEls(pos.els, root); }
        window.scrollTo(pos ? pos.win[0] : 0, pos ? pos.win[1] : 0);
    }
    function store() {
        const keys = Object.keys(saved);
        keys.slice(0, Math.max(0, keys.length - MAX)).forEach(function (k) { delete saved[k]; });
        if (XN.noStorage) { return; }
        try { window.sessionStorage.setItem(KEY, JSON.stringify(saved)); } catch (e) { /* ignore */ }
    }
    function leave() {
        if (rendered.entry) { delete saved[rendered.entry]; saved[rendered.entry] = snapshot(appRoot()); }
    }

    /* registered at load: runs before the shell renders the new route, while the old screen is still there */
    XN.bus.on("route", function (ev) {
        leave();
        const state = window.history.state;
        const known = state && state.xn;
        if (known) {
            pending = known !== rendered.entry ? "back" : null;
            entry = known;
        } else {
            count += 1;
            entry = Date.now().toString(36) + "-" + count;
            try { window.history.replaceState({ xn: entry }, ""); } catch (e) { /* file:// may refuse: Back starts at the top */ }
            pending = textLink && ev.route.hash !== rendered.hash ? "top" : null;
        }
        textLink = false;
        rendered.entry = "";
    });
    document.addEventListener("click", function (ev) {
        const link = ev.target && ev.target.closest ? ev.target.closest("a") : null;
        textLink = !!link && !!link.closest(".md, [data-scroll-top]");
    }, true);
    if (window.addEventListener) { window.addEventListener("pagehide", function () { leave(); store(); }); }
    try { window.history.scrollRestoration = "manual"; } catch (e) { /* ignore */ }

    XN.scroll = {
        snapshot: function () { return snapshot(appRoot()); },
        /* the shell: draw() rebuilds the screen of `viewId` */
        around: function (viewId, draw) {
            const same = rendered.view === viewId;
            const here = same ? snapshot(appRoot()) : null;
            draw();
            let pos = same ? here : null;
            if (pending === "back") { pos = saved[entry] || pos; }
            else if (pending === "top" && here) { pos = { win: [0, 0], els: here.els }; }
            pending = null;
            rendered = { view: viewId, entry: entry, hash: XN.router.current ? XN.router.current.hash : "" };
            apply(pos);
            const moved = !!pos && !!(pos.win[0] || pos.win[1] || Object.keys(pos.els).length);
            if (moved && window.requestAnimationFrame) { window.requestAnimationFrame(function () { apply(pos); }); } // views that fill late
        },
        keep: function (selector, fn) {
            const node = document.querySelector(selector);
            const top = node ? node.scrollTop : 0;
            const out = fn();
            const next = document.querySelector(selector);
            if (next && top) { next.scrollTop = top; }
            return out;
        },
    };
})();
