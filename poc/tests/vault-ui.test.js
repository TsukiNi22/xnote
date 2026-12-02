/* Vault screens in the DOM stub: notes (plain by default, hidden on request, edited in place), the entry layout and the form.
   node poc/tests/vault-ui.test.js */
"use strict";

const assert = require("assert");
const env = require("./boot.js")({ lang: "en" });
const XN = env.XN;

function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}
const vault = function () { return XN.vault; };
const key = function (el, type, k) { el.dispatchEvent({ type: type, key: k, code: k === " " ? "Space" : k, repeat: false, target: el, preventDefault: function () {}, stopPropagation: function () {} }); };

XN.util.copyText = function () {}; // the DOM stub has no text selection
XN.state.set({ mode: "vault" });
env.go("#/vault/entry/note-router");

check("notes are readable by default, in the main column", function () {
    assert.ok(env.text(env.one(".vault-entry-main", env.root)).indexOf("Default credentials: to change.") >= 0);
});
check("the entry page has a main and a side column", function () {
    assert.ok(env.all(".vault-entry-main .panel", env.root).length >= 3);
    assert.ok(env.all(".vault-entry-side .panel", env.root).length >= 3);
    assert.ok(env.text(env.one(".vault-entry-side", env.root)).indexOf("router-config-demo.bin") >= 0);
});
check("a hidden note is not on the page until it is revealed", function () {
    env.go("#/vault/entry/note-recovery");
    const e = vault().entry("note-recovery");
    assert.ok(e.noteHidden && e.notes === null && e.noteSealed);
    assert.ok(env.text().indexOf("Open the paper copy") < 0);
    const button = env.one(".vault-note-reveal", env.root);
    button.click();
    assert.ok(env.text().indexOf("Open the paper copy") >= 0, "click shows");
    button.click();
    assert.ok(env.text().indexOf("Open the paper copy") < 0, "click hides");
});
check("a hidden note: keyboard press keeps it, a second press hides it", function () {
    const button = env.one(".vault-note-reveal", env.root);
    key(button, "keydown", " ");
    assert.ok(env.text().indexOf("Open the paper copy") >= 0, "shown while the key is down");
    key(button, "keyup", " ");
    assert.ok(env.text().indexOf("Open the paper copy") >= 0, "short press keeps it");
    key(button, "keydown", "Enter");
    key(button, "keyup", "Enter");
    assert.ok(env.text().indexOf("Open the paper copy") < 0);
});
check("locking hides a revealed note", function () {
    env.one(".vault-note-reveal", env.root).click();
    vault().lock("manual");
    assert.ok(env.text(env.root).indexOf("Open the paper copy") < 0);
    vault().unlock();
    env.flush();
});
check("hold: released after the delay, the note is hidden again", function () {
    const button = env.one(".vault-note-reveal", env.root);
    const now = env.window.Date.now;
    let t = 1000;
    env.window.Date.now = function () { return t; };
    button.dispatchEvent({ type: "pointerdown", pointerId: 1, preventDefault: function () {} });
    assert.ok(env.text().indexOf("Open the paper copy") >= 0);
    t += 900;
    button.dispatchEvent({ type: "pointerup" });
    env.window.Date.now = now;
    assert.ok(env.text().indexOf("Open the paper copy") < 0);
});
check("editing a note keeps the password age and records the date, the author and the history", function () {
    env.go("#/vault/entry/acc-social");
    const e = vault().entry("acc-social");
    const before = e.updated;
    env.click("Edit", env.one(".vault-note-panel", env.root));
    const area = env.one(".vault-note-input", env.root);
    area.value = "Changed from the test";
    env.click("Save note", env.one(".vault-note-panel", env.root));
    assert.strictEqual(e.notes, "Changed from the test");
    assert.strictEqual(e.updated, XN.util.today());
    assert.strictEqual(e.secretUpdated, before);
    assert.strictEqual(vault().items().filter(function (i) { return i.id === e.id; })[0].updated, before);
    assert.strictEqual(e.history[e.history.length - 1].what, "note");
    assert.ok(e.updatedBy);
    assert.ok(env.text(env.root).indexOf("Changed from the test") >= 0);
});
check("hidden note can be toggled later, both ways", function () {
    const e = vault().entry("acc-social");
    vault().saveNote(e, { hidden: true });
    assert.ok(e.noteHidden && e.notes === null);
    assert.strictEqual(vault().noteText(e), "Changed from the test");
    vault().saveNote(e, { hidden: false });
    assert.ok(!e.noteHidden && !e.noteSealed && e.notes === "Changed from the test");
    assert.strictEqual(vault().saveNote(e, { text: "Changed from the test" }), false, "nothing changed");
});
check("an untouched demo note keeps both languages when hidden", function () {
    const e = vault().entry("acc-mail");
    vault().saveNote(e, { hidden: true });
    vault().saveNote(e, { hidden: false });
    assert.ok(e.notes.en && e.notes.fr);
});
check("new entry form: note and the hidden option", function () {
    env.go("#/vault/form/new");
    env.type(env.all("input", env.root).filter(function (i) { return i.getAttribute("type") === "text"; })[0], "Form test");
    env.one(".vault-note-input", env.root).value = "Secret words of the test";
    const box = env.all("input[type=checkbox]", env.root)[0];
    box.checked = true;
    env.click("Save", env.root);
    const e = XN.data.get("vault").entries.filter(function (x) { return x.title === "Form test"; })[0];
    assert.ok(e && e.noteHidden && e.notes === null);
    assert.strictEqual(vault().noteText(e), "Secret words of the test");
});
check("generator: modes, presets, history on copy, wiped on lock", function () {
    env.go("#/vault/generator");
    const value = function () { return env.one(".vault-gen-value", env.root).textContent; };
    assert.strictEqual(value().length, 20);
    const num = env.all("input[type=number]", env.root)[0];
    env.type(num, "40");
    assert.strictEqual(value().length, 40);
    env.click("Copy", env.root);
    assert.ok(env.text(env.root).indexOf("Password · ") >= 0, "history row");
    env.click("PIN (6)", env.root);
    assert.ok(/^[0-9]{6}$/.test(value()), value());
    env.click("Easy to say", env.root);
    assert.strictEqual(value().length, 16);
    env.click("Save as an entry", env.root);
    const input = env.one("input[type=password]", env.root);
    assert.strictEqual(input.value.length, 16, "handed to the new entry form");
    assert.strictEqual(vault().pendingPassword, null);
    env.click("Clear now", env.document.body); // the stub draws no icon for the "cleared" toast
    vault().lock("manual");
    vault().unlock();
    env.go("#/vault/generator");
    assert.ok(env.text(env.root).indexOf("Copied and replaced values show here.") >= 0, "history wiped");
});
check("export: the shared archive dialog, a sensitive base refuses clear formats", function () {
    env.go("#/vault/transfer");
    env.click("Export", env.one(".tabs", env.root));
    env.click("Export…", env.root);
    const dialog = env.one(".modal", env.document.body);
    assert.ok(env.text(dialog).indexOf("Vault data (") >= 0 && env.text(dialog).indexOf("Attachments") >= 0);
    env.click("Export", env.one(".modal-foot", dialog));
    assert.ok(env.text(dialog).indexOf("personal-vault-2026-12-02.zip") >= 0);
    env.click("Close", env.one(".modal-foot", dialog));
    assert.ok(env.text(env.root).indexOf("Export simulated.") >= 0);
});
check("export: a clear format in an archive without password asks twice", function () {
    XN.state.set({ level: "custom", custom: { encrypted: true, sensitive: false } });
    env.go("#/vault/home");
    env.go("#/vault/transfer");
    env.all("input[type=radio]", env.root)[2].dispatchEvent({ type: "change" });
    env.flush();
    env.click("Export in clear text", env.root);
    const dialog = env.all(".modal", env.document.body)[0];
    env.click("Export", env.one(".modal-foot", dialog));
    assert.ok(env.text(env.document.body).indexOf("Export in clear text?") >= 0, "first confirmation");
    assert.ok(env.text(dialog).indexOf("SHA-256") < 0, "not exported yet");
});
check("edits are signed with the default author of the app settings", function () {
    XN.state.set({ "author.default": "mira" });
    const e = vault().entry("note-router");
    assert.ok(vault().saveNote(e, { text: "Signed by the setting.", hidden: false, author: "" }));
    assert.strictEqual(e.updatedBy, "mira");
    XN.state.set({ "author.default": "Anonymous" });
});
check("the entry search is the shared matcher: it forgives a typo and keeps the chosen order", function () {
    const entries = vault().data().entries;
    const found = XN.search.filter(entries, "routre", { fields: ["title"], keepOrder: true });
    assert.ok(found.some(function (e) { return e.id === "note-router"; }));
    env.go("#/vault/totp");
    assert.ok(env.all(".vault-totp-grid .panel", env.root).length > 1);
});
check("the note form signs with the shared author field and the history says who edited", function () {
    env.go("#/vault/entry/note-router");
    env.one("#vaultNoteEdit", env.root).click();
    const input = env.one("[data-focus-key=\"author\"]", env.root);
    assert.ok(input, "shared author field");
    input.value = "noa";
    env.one(".vault-note-input", env.root).value = "Signed in the form.";
    env.one(".vault-note-input", env.root).parentNode.dispatchEvent({ type: "keydown", key: "Enter", ctrlKey: true, preventDefault: function () {}, stopPropagation: function () {} });
    assert.strictEqual(vault().entry("note-router").updatedBy, "noa");
    assert.ok(env.all(".edited-by", env.root).some(function (n) { return env.text(n).indexOf("noa") >= 0; }), "history");
});
