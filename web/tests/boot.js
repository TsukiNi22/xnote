/* xnote POC - loads the whole POC (every script of index.html except the final boot) in a node vm with the tiny DOM of dom-stub.js,
   mounts the shell, and gives the tests the XN namespace, the document and a timer queue.
     const env = require("./boot.js")({ lang: "en" });   // env.XN, env.document, env.flush(), env.go(hash), env.all(sel), env.text()
   Timers (setTimeout) are queued, never real: env.flush() runs them in order (a countdown of seconds takes no time). */
"use strict";

const fs = require("fs");
const path = require("path");
const vm = require("vm");
const stub = require("./dom-stub.js");

const ROOT = path.resolve(__dirname, "..");

module.exports = function boot(opts) {
    opts = opts || {};
    const doc = stub.makeDocument();
    const appRoot = doc.createElement("div");
    appRoot.id = "app";
    doc.body.appendChild(appRoot);

    const queue = [];
    const winListeners = {};
    const store = {};
    const location = {
        _hash: "", search: opts.search || "",
        get hash() { return this._hash; },
        set hash(v) { const h = String(v).charAt(0) === "#" ? String(v) : "#" + v; if (h === this._hash) { return; } this._hash = h; fire("hashchange", { type: "hashchange" }); },
    };
    function fire(type, ev) { (winListeners[type] || []).slice().forEach(function (f) { f(ev); }); }

    const sandbox = {
        document: doc, location: location, console: console, Date: Date, Math: Math, JSON: JSON, Intl: Intl, Promise: Promise,
        URLSearchParams: URLSearchParams, Uint8Array: Uint8Array, Uint32Array: Uint32Array, ArrayBuffer: ArrayBuffer, TextEncoder: TextEncoder, TextDecoder: TextDecoder,
        Node: stub.Node, Element: stub.Element, Text: stub.Text,
        crypto: { getRandomValues: function (a) { for (let i = 0; i < a.length; i += 1) { a[i] = (i * 2654435761) >>> 0; } return a; } },
        navigator: { language: opts.lang || "en", languages: [opts.lang || "en"], clipboard: null },
        localStorage: { getItem: function (k) { return k in store ? store[k] : null; }, setItem: function (k, v) { store[k] = String(v); }, removeItem: function (k) { delete store[k]; } },
        history: { replaceState: function (st, ti, url) { const i = String(url || "").indexOf("#"); if (i >= 0) { location._hash = String(url).slice(i); } }, pushState: function () {} },
        matchMedia: function () { return { matches: false, addEventListener: function () {}, removeEventListener: function () {} }; },
        getComputedStyle: function () { return { getPropertyValue: function () { return ""; } }; },
        performance: { now: function () { return 0; } }, innerWidth: 1280, innerHeight: 800, scrollTo: function () {}, scrollX: 0, scrollY: 0,
        requestAnimationFrame: function (f) { queue.push(f); return queue.length; },
        setTimeout: function (f) { queue.push(f); return queue.length; }, clearTimeout: function () {}, setInterval: function () { return 0; }, clearInterval: function () {},
        addEventListener: function (type, fn) { (winListeners[type] = winListeners[type] || []).push(fn); },
        removeEventListener: function (type, fn) { winListeners[type] = (winListeners[type] || []).filter(function (f) { return f !== fn; }); },
        dispatchEvent: function (ev) { fire(ev.type, ev); },
        KeyboardEvent: function KeyboardEvent(type, init) { Object.assign(this, { type: type, key: "", bubbles: false }, init || {}); },
        Event: function Event(type, init) { Object.assign(this, { type: type }, init || {}); },
    };
    sandbox.KeyboardEvent.prototype.preventDefault = function () {};
    sandbox.KeyboardEvent.prototype.stopPropagation = function () {};
    sandbox.window = sandbox;
    sandbox.self = sandbox;
    sandbox.globalThis = sandbox;
    doc.addEventListener = function (type, fn) { stub.Element.prototype.addEventListener.call(doc, type, fn); };
    vm.createContext(sandbox);

    const html = fs.readFileSync(path.join(ROOT, "index.html"), "utf8");
    const scripts = (html.match(/<script src="([^"]+)"><\/script>/g) || []).map(function (s) { return /src="([^"]+)"/.exec(s)[1]; });
    scripts.filter(function (s) { return s !== "js/core/shell/14-app.js"; }).forEach(function (src) {
        vm.runInContext(fs.readFileSync(path.join(ROOT, src), "utf8"), sandbox, { filename: src });
    });

    const XN = sandbox.XN;
    if (opts.lang) { XN.state.set({ lang: opts.lang }); }
    XN.shell.mount(appRoot);
    XN.router.start();

    const env = {
        XN: XN, window: sandbox, document: doc, root: appRoot, location: location,
        /* run the queued timers in order (they may queue others) */
        flush: function () { let n = 0; while (queue.length && n < 2000) { n += 1; const f = queue.shift(); f(); } return n; },
        /* run only the next n queued timers */
        step: function (n) { for (let i = 0; i < n && queue.length; i += 1) { queue.shift()(); } },
        go: function (hash) { location.hash = hash; env.flush(); },
        all: function (sel, root) { return (root || doc).querySelectorAll(sel); },
        one: function (sel, root) { return (root || doc).querySelector(sel); },
        text: function (root) { return (root || doc.body).textContent; },
        /* click the first button / link of `root` whose text contains `label` */
        click: function (label, root) {
            const b = env.all("button, a", root).filter(function (x) { return x.textContent.indexOf(label) >= 0; })[0];
            if (!b) { throw new Error("no button \"" + label + "\""); }
            b.click();
            env.flush();
            return b;
        },
        type: function (el, value) { el.value = value; el.dispatchEvent({ type: "input", target: el }); },
    };
    return env;
};
