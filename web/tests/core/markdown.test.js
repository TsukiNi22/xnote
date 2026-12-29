/* Markdown renderer test (node, no dependency): node web/tests/core/markdown.test.js
   Autolinks, table alignment and escapes, long code tokens, nested and task lists, footnotes, unsafe link schemes. */
"use strict";

const assert = require("assert");
const fs = require("fs");
const path = require("path");
const vm = require("vm");

const ROOT = path.join(__dirname, "..", "..", "js", "core");
const win = {
    XN: {}, addEventListener: function () {}, document: {},
};
win.window = win;
const context = vm.createContext(win);
["base/00-ns.js", "ui/07-highlight.js", "ui/08-markdown.js"].forEach(function (f) {
    vm.runInContext(fs.readFileSync(path.join(ROOT, f), "utf8"), context, { filename: f });
});
const md = win.XN.md;

function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}
function has(html, piece) { assert.ok(html.indexOf(piece) >= 0, "missing " + piece + " in " + html); }
function hasNot(html, piece) { assert.ok(html.indexOf(piece) < 0, "unexpected " + piece + " in " + html); }

check("autolinks: URL and address in angle brackets", function () {
    const out = md.render("see <https://courier.example.org/a_b_c?x=1&y=2> or <desk@example.org>");
    has(out, "href='https://courier.example.org/a_b_c?x=1&amp;y=2'");
    has(out, ">https://courier.example.org/a_b_c?x=1&amp;y=2</a>");
    has(out, "href='mailto:desk@example.org'");
    hasNot(out, "&lt;https");
    hasNot(out, "<em>");
});
check("autolinks stay literal inside inline code", function () {
    const out = md.render("`<https://example.org>`");
    has(out, "<code>&lt;https://example.org&gt;</code>");
    hasNot(out, "<a ");
});
check("unsafe link schemes are not turned into links", function () {
    const out = md.render("[x](javascript:alert) [y](data:text/html,z)");
    hasNot(out, "<a ");
});
check("tables: alignment, escaped pipe, pipe inside code, mono cell with a long token", function () {
    const out = md.render("| a | b | c |\n|:---|:--:|---:|\n| x \\| y | `p|q` | `0123456789abcdef0123456789abcdef` |");
    has(out, "<th scope='col' class='md-left'>a</th>");
    has(out, "class='mono md-center'><code>p|q</code>");
    has(out, ">x | y</td>");
    has(out, "<td class='mono md-right'><code class='long'>");
});
check("a short code token is not marked long", function () {
    has(md.render("| h |\n|---|\n| `cf59341485…` |"), "<td class='mono'><code>cf59341485…</code></td>");
});
check("nested lists, continuation lines, task lists and dollar signs", function () {
    const out = md.render("- [x] done\n- one\n  more $& text\n  1. sub\n- two");
    has(out, "<li class='task'><input type='checkbox' disabled checked aria-label='done'> done</li>");
    has(out, "<li>one more $&amp; text<ol><li>sub</li></ol></li>");
    has(out, "<li>two</li></ul>");
});
check("footnotes: numbered by first use, definitions moved to the end", function () {
    const out = md.render("A[^b] and B[^a], again[^b].\n\n[^a]: second\n[^b]: first\n  continued\n\nlast");
    has(out, "data-fn='h-fn-b'>1</a>");
    has(out, "data-fn='h-fn-a'>2</a>");
    has(out, "<li id='h-fn-b' tabindex='-1'>first continued</li><li id='h-fn-a' tabindex='-1'>second</li>");
    has(out, "<p>last</p>");
});
check("a footnote mark without a definition stays as typed", function () {
    has(md.render("A[^nope]"), "A[^nope]");
});
check("strip keeps the address of an autolink", function () {
    assert.strictEqual(md.strip("see <https://example.org/x>"), "see https://example.org/x");
});
