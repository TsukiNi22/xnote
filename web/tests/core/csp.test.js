/* CSP test (node, no dependency): node web/tests/core/csp.test.js
   The server sends a strict Content-Security-Policy (ARCHITECTURE section 8.8): no inline script, no inline style, no
   event handler attribute, no eval. This test reads the pages and the sources and fails on anything the CSP would block. */
"use strict";

const assert = require("node:assert");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");

const ROOT = path.join(__dirname, "..", "..");

const walk = function (dir, ext, out) {
    fs.readdirSync(dir, { withFileTypes: true }).forEach(function (entry) {
        const full = path.join(dir, entry.name);
        if (entry.isDirectory()) { walk(full, ext, out); }
        else if (entry.name.endsWith(ext)) { out.push(full); }
    });
    return out;
};
const rel = function (file) { return path.relative(ROOT, file); };

const pages = [path.join(ROOT, "index.html"), path.join(ROOT, "styles.html")].concat(walk(path.join(ROOT, "styles"), ".html", []));
const scripts = walk(path.join(ROOT, "js"), ".js", []).concat(walk(path.join(ROOT, "demo"), ".js", []));

test("the pages have no inline script, style element, style attribute or event handler", function () {
    pages.forEach(function (file) {
        const html = fs.readFileSync(file, "utf8");
        const inlineScript = html.match(/<script(?![^>]*\bsrc=)[^>]*>/gi) || [];
        assert.deepStrictEqual(inlineScript, [], rel(file) + ": inline <script>");
        assert.strictEqual(/<style[\s>]/i.test(html), false, rel(file) + ": <style> element");
        assert.strictEqual(/\sstyle\s*=/i.test(html), false, rel(file) + ": style attribute");
        assert.strictEqual(/\son[a-z]+\s*=/i.test(html), false, rel(file) + ": on* attribute");
        assert.strictEqual(/javascript:/i.test(html), false, rel(file) + ": javascript: URL");
    });
});

test("the sources build no inline style, no eval and no inline handler", function () {
    scripts.forEach(function (file) {
        const src = fs.readFileSync(file, "utf8");
        const name = rel(file);
        assert.strictEqual(/\beval\s*\(/.test(src), false, name + ": eval");
        assert.strictEqual(/new\s+Function\s*\(/.test(src), false, name + ": new Function");
        assert.strictEqual(/setAttribute\(\s*["']style["']/.test(src), false, name + ": setAttribute style");
        assert.strictEqual(/setAttribute\(\s*["']on[a-z]+["']/.test(src), false, name + ": setAttribute on*");
        assert.strictEqual(/(["'`])[^"'`\n]*<[a-z][^>"'`\n]*\sstyle\s*=/i.test(src), false, name + ": style attribute in an HTML string");
        assert.strictEqual(/(["'`])[^"'`\n]*<[a-z][^>"'`\n]*\son[a-z]+\s*=/i.test(src), false, name + ": handler attribute in an HTML string");
        assert.strictEqual(/javascript:/i.test(src.replace(/\/\*[\s\S]*?\*\/|\/\/.*$/gm, "")), false, name + ": javascript: URL");
    });
});

test("style-src 'self': no style attribute is ever written as text (style objects go through the CSSOM)", function () {
    scripts.forEach(function (file) {
        const src = fs.readFileSync(file, "utf8").replace(/\/\*[\s\S]*?\*\/|\/\/.*$/gm, "");
        const name = rel(file);
        assert.strictEqual(/\.style\.cssText/.test(src), false, name + ": style.cssText");
        assert.strictEqual(/\.style\s*=[^=]/.test(src), false, name + ": style = text");
        assert.strictEqual(/\bstyle\s*:\s*["'`]/.test(src), false, name + ": h() style given as a string (use an object)");
        assert.strictEqual(/createElement\(\s*["'`]style/i.test(src), false, name + ": <style> element");
        assert.strictEqual(/\bsetAttribute(NS)?\([^)]*["']style["']/.test(src), false, name + ": setAttribute style");
        assert.strictEqual(/\.(innerHTML|outerHTML)\s*\+?=[^;\n]*\sstyle\s*=/i.test(src), false, name + ": style attribute in innerHTML");
        assert.strictEqual(/insertAdjacentHTML\([^)]*\sstyle\s*=/i.test(src), false, name + ": style attribute in insertAdjacentHTML");
    });
});
