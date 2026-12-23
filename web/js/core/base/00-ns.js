/* xnote POC - namespace, DOM helpers, utilities, event bus, error banner.
   Every script of the POC is a classic <script> that attaches to the single global `XN`. */
(function () {
    "use strict";

    const XN = (window.XN = window.XN || {});
    XN.version = "poc-1";

    /* ---------- Error banner (a JS error must never stay invisible in a mockup) ---------- */
    function showError(message) {
        try {
            let box = document.getElementById("xnError");
            if (!box && document.body) {
                box = document.createElement("div");
                box.id = "xnError";
                box.className = "xn-error";
                box.setAttribute("role", "alert");
                document.body.appendChild(box);
            }
            if (box) { box.textContent = String(message).slice(0, 600); }
        } catch (e) { /* nothing more to do */ }
    }
    window.addEventListener("error", function (ev) {
        showError("JS error: " + ev.message + " (" + String(ev.filename || "").split("/").pop() + ":" + ev.lineno + ")");
    });
    window.addEventListener("unhandledrejection", function (ev) { showError("Promise error: " + ev.reason); });

    /* ---------- Event bus ---------- */
    const listeners = {};
    XN.bus = {
        on: function (name, fn) {
            (listeners[name] = listeners[name] || []).push(fn);
            return function () { XN.bus.off(name, fn); };
        },
        off: function (name, fn) {
            listeners[name] = (listeners[name] || []).filter(function (f) { return f !== fn; });
        },
        emit: function (name, payload) {
            (listeners[name] || []).slice().forEach(function (fn) {
                try { fn(payload); } catch (e) { showError("Listener '" + name + "': " + e.message); console.error(e); }
            });
        },
    };

    /* ---------- DOM helper: h("div.card#id", {class, style, onclick, data-x}, ...children) ---------- */
    const SVG_NS = "http://www.w3.org/2000/svg";
    function build(el, attrs, kids) {
        if (attrs && typeof attrs === "object" && !(attrs instanceof Node) && !Array.isArray(attrs)) {
            Object.keys(attrs).forEach(function (key) {
                const val = attrs[key];
                if (val === null || val === undefined || val === false) { return; }
                if (key === "class") { el.setAttribute("class", (el.getAttribute("class") || "") + " " + val); }
                else if (key === "style" && typeof val === "object") {
                    Object.keys(val).forEach(function (prop) { if (prop.slice(0, 2) === "--") { el.style.setProperty(prop, val[prop]); } else { el.style[prop] = val[prop]; } });
                }
                else if (key.slice(0, 2) === "on" && typeof val === "function") { el.addEventListener(key.slice(2), val); }
                else if (key === "value" && "value" in el) { el.value = val; }
                else if (key === "checked" || key === "disabled" || key === "selected") { el[key] = !!val; if (val) { el.setAttribute(key, ""); } }
                else if (val === true) { el.setAttribute(key, ""); }
                else { el.setAttribute(key, String(val)); }
            });
        } else if (attrs !== null && attrs !== undefined) {
            kids.unshift(attrs);
        }
        append(el, kids);
        return el;
    }
    function append(el, kids) {
        kids.forEach(function (kid) {
            if (kid === null || kid === undefined || kid === false) { return; }
            if (Array.isArray(kid)) { append(el, kid); }
            else if (kid instanceof Node) { el.appendChild(kid); }
            else { el.appendChild(document.createTextNode(String(kid))); }
        });
    }
    XN.h = function (spec) {
        const kids = Array.prototype.slice.call(arguments, 1);
        const match = /^([a-z0-9]*)((?:[.#][\w-]+)*)$/i.exec(spec);
        const el = document.createElement(match && match[1] ? match[1] : "div");
        (match ? match[2].match(/[.#][\w-]+/g) || [] : []).forEach(function (part) {
            if (part[0] === "#") { el.id = part.slice(1); }
            else { el.setAttribute("class", ((el.getAttribute("class") || "") + " " + part.slice(1)).trim()); }
        });
        return build(el, kids.shift(), kids);
    };
    XN.s = function (tag) {
        const kids = Array.prototype.slice.call(arguments, 1);
        return build(document.createElementNS(SVG_NS, tag), kids.shift(), kids);
    };
    XN.clear = function (node) {
        while (node.firstChild) { node.removeChild(node.firstChild); }
        return node;
    };
    XN.html = function (markup) {
        const tpl = document.createElement("template");
        tpl.innerHTML = markup;
        return tpl.content;
    };

    /* ---------- Utilities ---------- */
    const DEMO_TODAY = "2026-12-02"; // fixed "today" of the fake data (calendar, tasks, journal)
    const util = (XN.util = {});
    util.today = function () { return DEMO_TODAY; };
    util.esc = function (text) {
        return String(text).replace(/[&<>"']/g, function (c) {
            return { "&": "&amp;", "<": "&lt;", ">": "&gt;", "\"": "&quot;", "'": "&#39;" }[c];
        });
    };
    util.pad2 = function (n) { return (n < 10 ? "0" : "") + n; };
    util.parseISO = function (iso) {
        const p = String(iso).split("-").map(Number);
        return new Date(p[0], (p[1] || 1) - 1, p[2] || 1);
    };
    util.iso = function (date) { return date.getFullYear() + "-" + util.pad2(date.getMonth() + 1) + "-" + util.pad2(date.getDate()); };
    util.addDays = function (iso, n) { const d = util.parseISO(iso); d.setDate(d.getDate() + n); return util.iso(d); };
    util.diffDays = function (a, b) { return Math.round((util.parseISO(a) - util.parseISO(b)) / 86400000); };
    util.clamp = function (v, lo, hi) { return Math.max(lo, Math.min(hi, v)); };
    util.debounce = function (fn, ms) {
        let timer = 0;
        return function () {
            const args = arguments;
            clearTimeout(timer);
            timer = setTimeout(function () { fn.apply(null, args); }, ms);
        };
    };
    util.uid = (function () { let n = 0; return function (prefix) { n += 1; return (prefix || "id") + "-" + n + "-" + Math.floor(Math.random() * 1e4); }; })();
    util.slug = function (text) {
        return String(text).normalize("NFD").replace(/[̀-ͯ]/g, "").toLowerCase().replace(/[^a-z0-9]+/g, "-").replace(/^-+|-+$/g, "");
    };
    util.hash = function (text) { // FNV-1a, 32 bit
        let h = 2166136261;
        for (let i = 0; i < text.length; i += 1) { h ^= text.charCodeAt(i); h = Math.imul(h, 16777619); }
        return h >>> 0;
    };
    util.rng = function (seed) { // mulberry32: deterministic PRNG for placeholders
        let a = (typeof seed === "string" ? util.hash(seed) : seed) >>> 0;
        return function () {
            a = (a + 0x6D2B79F5) >>> 0;
            let t = a;
            t = Math.imul(t ^ (t >>> 15), t | 1);
            t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
            return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
        };
    };
    util.groupBy = function (list, keyFn) {
        const out = {};
        list.forEach(function (item) { const k = keyFn(item); (out[k] = out[k] || []).push(item); });
        return out;
    };
    util.byId = function (list, id) {
        for (let i = 0; i < list.length; i += 1) { if (list[i].id === id) { return list[i]; } }
        return null;
    };
    util.fmtSize = function (bytes) {
        if (bytes < 1024) { return bytes + " B"; }
        if (bytes < 1048576) { return (bytes / 1024).toFixed(0) + " KB"; }
        return (bytes / 1048576).toFixed(1) + " MB";
    };
    util.fmtTime = function (sec) { return Math.floor(sec / 60) + ":" + util.pad2(Math.floor(sec % 60)); };
    util.copyText = function (text) {
        function fallback() {
            const ta = document.createElement("textarea");
            ta.value = text;
            ta.style.position = "fixed";
            ta.style.opacity = "0";
            document.body.appendChild(ta);
            ta.select();
            try { document.execCommand("copy"); } catch (e) { /* ignore */ }
            document.body.removeChild(ta);
        }
        try {
            if (navigator.clipboard && navigator.clipboard.writeText) { navigator.clipboard.writeText(text).catch(fallback); } else { fallback(); }
        } catch (e) { fallback(); }
    };
    /* run `fn` every animation frame while `node` is connected; stops by itself afterwards */
    util.whileConnected = function (node, fn) {
        let alive = true;
        function tick(now) {
            if (!alive) { return; }
            if (!node.isConnected && node.__seen) { alive = false; return; }
            if (node.isConnected) { node.__seen = true; }
            fn(now);
            requestAnimationFrame(tick);
        }
        requestAnimationFrame(tick);
        return function () { alive = false; };
    };
    util.cssVar = function (name) { return getComputedStyle(document.documentElement).getPropertyValue(name).trim(); };
})();
