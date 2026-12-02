/* Profiler screens test (node, tiny DOM): node poc/tests/profile-ui.test.js
   The person selector in the top bar and its keyboard; the screens of round 3 render without an error. */
"use strict";

const assert = require("assert");
const boot = require("./boot.js");

const env = boot({ lang: "en" });
const XN = env.XN;

function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}
function key(el, name) { el.dispatchEvent({ type: "keydown", key: name, target: el, preventDefault: function () {}, stopPropagation: function () {} }); }
function viewError() { const pre = env.one(".content-inner .callout.warn pre"); return pre ? pre.textContent : ""; }

check("the person selector is in the top bar, with name and kind", function () {
    env.go(XN.router.href("profiler.entities"));
    const who = env.one(".topbar .pr-who");
    assert.ok(who, "no selector");
    assert.ok(who.textContent.indexOf("Elena Voss") >= 0 && who.textContent.indexOf("Operations director") >= 0, who.textContent);
});
check("previous / next step through the people", function () {
    const before = XN.profiler.person().id;
    env.one("[data-who='next']").click();
    env.flush();
    assert.notStrictEqual(XN.profiler.person().id, before);
    env.one("[data-who='prev']").click();
    env.flush();
    assert.strictEqual(XN.profiler.person().id, before);
});
check("the list filters, moves with the arrows, Home / End, and Enter picks", function () {
    env.one(".pr-who-main").click();
    const input = env.one(".pr-who-input");
    assert.ok(input, "no search field");
    assert.strictEqual(env.all(".pr-who-list li[role='option']").length, XN.profiler.people().length);
    key(input, "End");
    key(input, "Home");
    assert.strictEqual(env.one(".pr-who-list li.kb-active").getAttribute("data-person"), XN.profiler.people()[0].id);
    env.type(input, "brandt");
    assert.strictEqual(env.all(".pr-who-list li[role='option']").length, 1);
    key(input, "Enter");
    env.flush();
    assert.strictEqual(XN.profiler.person().id, "tomas-brandt");
    assert.ok(!env.one(".pr-who-pop"), "popover still open");
    XN.profiler.switchTo("elena-voss");
});
check("Esc closes the list without changing the person", function () {
    env.one(".pr-who-main").click();
    key(env.one(".pr-who-input"), "Escape");
    assert.ok(!env.one(".pr-who-pop"));
    assert.strictEqual(XN.profiler.person().id, "elena-voss");
});
check("leaving the Profiler empties the slot", function () {
    env.go(XN.router.href("vault.entries"));
    assert.ok(!env.one(".topbar .pr-who"));
    env.go(XN.router.href("profiler.home"));
    assert.ok(env.one(".topbar .pr-who"));
    assert.strictEqual(viewError(), "");
});
