/* xnote POC - a tiny DOM for the node tests (no dependency): enough of Node / Element / document for XN.h, the overlays, the modals,
   the router and the shell to run, so that the scenarios and the TTY screens can be tested without a browser.
   It is NOT a browser: no layout (sizes are 0), no CSS, events bubble but do not capture. */
"use strict";

class Node {
    constructor() { this.childNodes = []; this.parentNode = null; }
    get firstChild() { return this.childNodes[0] || null; }
    get lastChild() { return this.childNodes[this.childNodes.length - 1] || null; }
    get children() { return this.childNodes.filter(function (c) { return c.nodeType === 1; }); }
    get firstElementChild() { return this.children[0] || null; }
    get lastElementChild() { const k = this.children; return k[k.length - 1] || null; }
    appendChild(child) {
        if (child.parentNode) { child.parentNode.removeChild(child); }
        child.parentNode = this;
        this.childNodes.push(child);
        return child;
    }
    insertBefore(child, ref) {
        if (!ref) { return this.appendChild(child); }
        if (child.parentNode) { child.parentNode.removeChild(child); }
        child.parentNode = this;
        this.childNodes.splice(this.childNodes.indexOf(ref), 0, child);
        return child;
    }
    removeChild(child) {
        const at = this.childNodes.indexOf(child);
        if (at >= 0) { this.childNodes.splice(at, 1); child.parentNode = null; }
        return child;
    }
    remove() { if (this.parentNode) { this.parentNode.removeChild(this); } }
    replaceWith(node) {
        const p = this.parentNode;
        if (!p) { return; }
        if (node.parentNode) { node.parentNode.removeChild(node); }
        p.childNodes[p.childNodes.indexOf(this)] = node;
        node.parentNode = p;
        this.parentNode = null;
    }
    after(node) { if (this.parentNode) { this.parentNode.insertBefore(node, this.parentNode.childNodes[this.parentNode.childNodes.indexOf(this) + 1] || null); } }
    contains(node) { for (let n = node; n; n = n.parentNode) { if (n === this) { return true; } } return false; }
    get textContent() { return this.childNodes.map(function (c) { return c.textContent; }).join(""); }
    set textContent(v) { this.childNodes.slice().forEach(function (c) { c.parentNode = null; }); this.childNodes = []; if (v !== "" && v !== null && v !== undefined) { this.appendChild(new Text(String(v))); } }
}

class Text extends Node {
    constructor(data) { super(); this.nodeType = 3; this.data = data; }
    get textContent() { return this.data; }
    set textContent(v) { this.data = String(v); }
}

/* ---- minimal selectors: "tag.class#id[attr][attr=value]", descendant (space) and child (>) combinators, comma lists ---- */
function parseCompound(src) {
    const out = { tag: null, id: null, classes: [], attrs: [] };
    const re = /^([a-z0-9*-]+)|#([\w-]+)|\.([\w-]+)|\[([\w:-]+)(?:([~^$*]?=)(?:"([^"]*)"|'([^']*)'|([^\]]*)))?\]|:not\(([^)]*)\)/gi;
    let m;
    while ((m = re.exec(src))) {
        if (m[1]) { out.tag = m[1].toUpperCase(); } else if (m[2]) { out.id = m[2]; } else if (m[3]) { out.classes.push(m[3]); }
        else if (m[4]) { out.attrs.push({ name: m[4], op: m[5] || null, value: m[6] !== undefined ? m[6] : m[7] !== undefined ? m[7] : m[8] }); }
    }
    return out;
}
function matchCompound(el, c) {
    if (el.nodeType !== 1) { return false; }
    if (c.tag && c.tag !== "*" && el.tagName !== c.tag) { return false; }
    if (c.id && el.id !== c.id) { return false; }
    const cls = (el.getAttribute("class") || "").split(/\s+/);
    for (let i = 0; i < c.classes.length; i += 1) { if (cls.indexOf(c.classes[i]) < 0) { return false; } }
    for (let j = 0; j < c.attrs.length; j += 1) {
        const a = c.attrs[j];
        const v = el.getAttribute(a.name);
        if (v === null) { return false; }
        if (a.op === "=" && v !== a.value) { return false; }
        if (a.op === "^=" && v.indexOf(a.value) !== 0) { return false; }
        if (a.op === "*=" && v.indexOf(a.value) < 0) { return false; }
    }
    return true;
}
function matches(el, selector) {
    return selector.split(",").some(function (part) {
        const tokens = part.trim().replace(/\s*>\s*/g, " > ").split(/\s+/);
        function walk(node, at) {
            const tok = tokens[at];
            if (!matchCompound(node, parseCompound(tok))) { return false; }
            if (at === 0) { return true; }
            const comb = tokens[at - 1] === ">" ? ">" : " ";
            const prev = comb === ">" ? at - 2 : at - 1;
            if (comb === ">") { return !!node.parentNode && walk(node.parentNode, prev); }
            for (let p = node.parentNode; p; p = p.parentNode) { if (walk(p, prev)) { return true; } }
            return false;
        }
        return walk(el, tokens.length - 1);
    });
}

class Element extends Node {
    constructor(tag, ns) {
        super();
        this.nodeType = 1;
        this.tagName = String(tag).toUpperCase();
        this.namespaceURI = ns || null;
        this.attrs = {};
        this.id = "";
        this.value = "";
        this.listeners = {};
        this.style = { setProperty: function (k, v) { this[k] = v; }, removeProperty: function (k) { delete this[k]; }, getPropertyValue: function (k) { return this[k] || ""; } };
        this.dataset = {};
        this.scrollTop = 0;
        this.hidden = false;
    }
    setAttribute(k, v) { this.attrs[k] = String(v); if (k === "id") { this.id = String(v); } }
    getAttribute(k) { if (k === "id") { return this.id || (k in this.attrs ? this.attrs[k] : null); } return k in this.attrs ? this.attrs[k] : null; }
    hasAttribute(k) { return this.getAttribute(k) !== null; }
    removeAttribute(k) { delete this.attrs[k]; if (k === "id") { this.id = ""; } }
    get className() { return this.attrs.class || ""; }
    set className(v) { this.attrs.class = String(v); }
    get classList() {
        const el = this;
        const list = function () { return (el.attrs.class || "").split(/\s+/).filter(Boolean); };
        return {
            add: function (c) { if (list().indexOf(c) < 0) { el.attrs.class = list().concat(c).join(" "); } },
            remove: function (c) { el.attrs.class = list().filter(function (x) { return x !== c; }).join(" "); },
            contains: function (c) { return list().indexOf(c) >= 0; },
            toggle: function (c, force) { const on = force === undefined ? list().indexOf(c) < 0 : !!force; if (on) { this.add(c); } else { this.remove(c); } return on; },
        };
    }
    addEventListener(type, fn) { (this.listeners[type] = this.listeners[type] || []).push(fn); }
    removeEventListener(type, fn) { this.listeners[type] = (this.listeners[type] || []).filter(function (f) { return f !== fn; }); }
    dispatchEvent(ev) {
        ev.target = ev.target || this;
        for (let n = this; n; n = n.parentNode) {
            ev.currentTarget = n;
            (n.listeners && n.listeners[ev.type] || []).slice().forEach(function (f) { f.call(n, ev); });
            if (ev.cancelBubble) { break; }
        }
        return true;
    }
    click() { if (this.disabled) { return; } this.dispatchEvent({ type: "click", target: this, preventDefault: function () {}, stopPropagation: function () { this.cancelBubble = true; } }); }
    focus() { this.ownerDocument.activeElement = this; }
    blur() {}
    scrollIntoView() {}
    getBoundingClientRect() { return { top: 0, left: 0, right: 0, bottom: 0, width: 0, height: 0 }; }
    get offsetHeight() { return 0; }
    get offsetWidth() { return 0; }
    get scrollHeight() { return 0; }
    get clientHeight() { return 0; }
    matches(sel) { return matches(this, sel); }
    closest(sel) { for (let n = this; n && n.nodeType === 1; n = n.parentNode) { if (matches(n, sel)) { return n; } } return null; }
    querySelectorAll(sel) {
        const out = [];
        (function walk(node) { node.childNodes.forEach(function (c) { if (c.nodeType === 1) { if (matches(c, sel)) { out.push(c); } walk(c); } }); })(this);
        return out;
    }
    querySelector(sel) { return this.querySelectorAll(sel)[0] || null; }
    set innerHTML(html) { this.textContent = ""; this._html = String(html); }
    get innerHTML() { return this._html || ""; }
    set outerHTML(html) { const el = new Element("svg"); el.ownerDocument = this.ownerDocument; el._html = String(html); this.replaceWith(el); }
    get ownerDocument() { return this._doc; }
    set ownerDocument(d) { this._doc = d; }
}

function makeDocument() {
    const doc = new Element("#document");
    doc.ownerDocument = doc;
    doc.createElement = function (tag) { const e = new Element(tag); e.ownerDocument = doc; return e; };
    doc.createElementNS = function (ns, tag) { const e = new Element(tag, ns); e.ownerDocument = doc; return e; };
    doc.createTextNode = function (t) { return new Text(String(t)); };
    doc.documentElement = doc.createElement("html");
    doc.body = doc.createElement("body");
    doc.documentElement.appendChild(doc.body);
    doc.appendChild(doc.documentElement);
    doc.getElementById = function (id) { return doc.documentElement.querySelector("#" + id); };
    doc.readyState = "complete";
    doc.title = "";
    doc.activeElement = doc.body;
    return doc;
}

module.exports = { Node: Node, Text: Text, Element: Element, makeDocument: makeDocument, matches: matches };
