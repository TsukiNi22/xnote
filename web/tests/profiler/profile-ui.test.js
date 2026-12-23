/* Profiler screens test (node, tiny DOM): node web/tests/profiler/profile-ui.test.js
   The person selector in the top bar and its keyboard; the screens of round 3 render without an error. */
"use strict";

const assert = require("assert");
const boot = require("../boot.js");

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
check("the profile tab of a person shows its sections, secrets masked", function () {
    env.go(XN.router.href("profiler.entity", "elena-voss", "profile"));
    assert.strictEqual(viewError(), "");
    assert.strictEqual(env.all(".pr-profile > .panel").length, XN.profiler.profile.SECTIONS.length);
    assert.ok(env.text(env.one(".pr-profile")).indexOf("not-real") < 0, "a secret is on screen");
    assert.ok(env.all(".pr-photo").length === 3);
});
check("hiding a section and saving an item through the drawer", function () {
    const d = XN.data.get("profiler");
    const p = XN.profiler.profile.of(d, "elena-voss");
    XN.profiler.profile.toggle(p, "passwords");
    env.go(XN.router.href("profiler.entity", "elena-voss"));
    env.go(XN.router.href("profiler.entity", "elena-voss", "profile"));
    assert.ok(!env.one("#pf-passwords"));
    XN.profiler.profile.toggle(p, "passwords");
    let saved = null;
    XN.profiler.formDrawer({ title: "t", fields: [{ key: "label", label: "L", required: true }], values: {}, onSave: function (v, stamp) { saved = [v.label, stamp.author]; } });
    env.click("Save", env.one(".drawer"));
    assert.strictEqual(saved, null);
    env.one(".drawer .pr-form input").value = "x";
    env.click("Save", env.one(".drawer"));
    assert.strictEqual(saved[0], "x");
    assert.ok(saved[1].length > 0);
    assert.ok(!env.one(".drawer"));
});
check("a value missing in the interface language is shown with the not translated tag", function () {
    XN.state.set({ lang: "fr" });
    XN.i18n.lang = "fr";
    env.go(XN.router.href("profiler.entity", "elena-voss", "profile"));
    env.flush();
    const tags = env.all("#pf-custom .lang-tag");
    assert.strictEqual(tags.length, 1, "custom: " + tags.length);
    assert.ok(env.one("#pf-custom").textContent.indexOf("Break gris") >= 0);
    XN.state.set({ lang: "en" });
    XN.i18n.lang = "en";
    env.go(XN.router.href("profiler.entities"));
    env.go(XN.router.href("profiler.entity", "elena-voss", "profile"));
    assert.strictEqual(env.all("#pf-custom .lang-tag").length, 0);
});
check("a multilingual field is saved per language, empty as an empty string", function () {
    let saved = null;
    const fields = [{ key: "value", label: "V", type: "ml", required: true }, { key: "note", label: "N", type: "ml" }];
    XN.profiler.formDrawer({ title: "t", fields: fields, values: { value: { en: "a", fr: "b" } }, onSave: function (v) { saved = v; } });
    env.click("Save", env.one(".drawer"));
    assert.strictEqual(JSON.stringify(saved.value), '{"en":"a","fr":"b"}');
    assert.strictEqual(saved.note, "");
});
