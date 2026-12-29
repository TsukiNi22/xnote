/* Bases and guard test (node, no dependency): node web/tests/app/bases.test.js
   The picker, the unlock (the passphrase bytes are zeroed), the create form, lock, panic (Esc x3), the heartbeat worker, the lost-server
   logic, the no-storage rule of a sensitive base and the CSP rules of the new files, against the fake backend of demo/fake-api.js. */
"use strict";

const assert = require("assert");
const fs = require("fs");
const path = require("path");
const vm = require("vm");
const boot = require("../boot.js");

const ROOT = path.resolve(__dirname, "..", "..");
const PASS = "correct horse example"; // the fake passphrase of the fake sealed bases
const OTTER = "b-0000000000a1"; // fake vault, level 1, 5 attempts
const BASALT = "b-0000000000a2"; // fake profiler, level 3 (sensitive), display name "Field notes", 3 attempts

let chain = Promise.resolve();
function check(name, fn) {
    chain = chain.then(fn).then(function () { console.log("ok   " + name); }, function (e) {
        process.exitCode = 1;
        console.error("FAIL " + name + ": " + (e && e.stack ? e.stack.split("\n").slice(0, 4).join(" | ") : e));
    });
}
function tick() { return new Promise(function (resolve) { setImmediate(resolve); }); }
function settle() { return tick().then(tick).then(tick); }
function rejected(p) { return p.then(function () { throw new Error("should have been refused"); }, function (e) { return e; }); }
function bytesOf(text) { return new TextEncoder().encode(text); }

/* the page of the fake server, with the navigation spies of the guard */
function page(opts) {
    const env = boot(opts);
    const XN = env.XN;
    const nav = { neutral: 0, reload: 0 };
    XN.guard.nav = { neutral: function () { nav.neutral += 1; }, reload: function () { nav.reload += 1; } };
    let now = 1000000;
    XN.guard.clock = function () { return now; };
    const t = { env: env, XN: XN, server: XN.fakeApi.server, nav: nav, advance: function (ms) { now += ms; }, writes: [] };
    const store = env.window.localStorage;
    const set = store.setItem;
    store.setItem = function (k, v) { t.writes.push(k); return set.call(store, k, v); };
    return t;
}
function unlockOtter(t) { return t.XN.bases.unlock({ id: OTTER }, bytesOf(PASS), {}).then(function (base) { t.XN.guard.activate(base); return base; }); }
function unlockBasalt(t) { return t.XN.bases.unlock({ id: BASALT }, bytesOf(PASS), {}).then(function (base) { t.XN.guard.activate(base); return base; }); }
function esc(t, repeat) { return t.XN.guard.press({ key: "Escape", repeat: !!repeat, preventDefault: function () {} }); }

/* ---------- secrets ---------- */
check("base64 of the passphrase bytes matches the RFC 4648 vectors, UTF-8 included", function () {
    const b = page().XN.bases;
    assert.strictEqual(b.b64(bytesOf("")), "");
    assert.strictEqual(b.b64(bytesOf("f")), "Zg==");
    assert.strictEqual(b.b64(bytesOf("fo")), "Zm8=");
    assert.strictEqual(b.b64(bytesOf("foo")), "Zm9v");
    assert.strictEqual(b.b64(bytesOf("foobar")), "Zm9vYmFy");
    assert.strictEqual(b.b64(bytesOf("é")), Buffer.from("é").toString("base64"));
    assert.ok(b.same(bytesOf("abc"), bytesOf("abc")));
    assert.ok(!b.same(bytesOf("abc"), bytesOf("abd")) && !b.same(bytesOf("abc"), bytesOf("ab")));
});

check("secretFrom reads a field into a Uint8Array and empties the field; zeroAll wipes the registry", function () {
    const t = page();
    const input = { value: PASS };
    const bytes = t.XN.bases.secretFrom(input);
    assert.ok(bytes instanceof Uint8Array);
    assert.strictEqual(input.value, "");
    assert.strictEqual(Buffer.from(bytes).toString(), PASS);
    assert.strictEqual(t.XN.guard.secretCount(), 1);
    t.XN.guard.zeroAll();
    assert.ok(bytes.every(function (x) { return x === 0; }));
    assert.strictEqual(t.XN.guard.secretCount(), 0);
});

/* ---------- fake routes and unlock ---------- */
check("GET /bases lists the bases with the contract fields, sorted by alias, locked ones without name or owner", function () {
    const t = page();
    return t.XN.bases.list().then(function (list) {
        const otter = list.filter(function (b) { return b.id === OTTER; })[0];
        const basalt = list.filter(function (b) { return b.id === BASALT; })[0];
        ["id", "alias", "displayName", "name", "mode", "kind", "level", "encrypted", "sensitive", "readOnly", "owner", "created", "locked", "open", "refused"].forEach(function (k) {
            assert.ok(k in otter, "field " + k);
        });
        assert.strictEqual(otter.locked, true);
        assert.strictEqual(otter.name, null);
        assert.strictEqual(otter.kind, "sealed");
        assert.strictEqual(basalt.level, 3);
        assert.strictEqual(t.XN.bases.label(basalt), "Field notes");
        assert.strictEqual(t.XN.bases.label(otter), "Otter");
        assert.deepStrictEqual(list.map(function (b) { return b.alias; }), list.map(function (b) { return b.alias; }).sort(function (a, b) { return a.localeCompare(b); }));
    });
});

check("unlock sends the passphrase as base64 and zeroes the array, on success and on failure", function () {
    const t = page();
    const wrong = bytesOf("wrong passphrase example");
    return rejected(t.XN.bases.unlock({ id: OTTER }, wrong, {})).then(function (e) {
        assert.strictEqual(e.code, "install.wrong_passphrase");
        assert.ok(wrong.every(function (x) { return x === 0; }), "zeroed after a refusal");
        const good = bytesOf(PASS);
        return t.XN.bases.unlock({ id: OTTER }, good, { readOnly: true }).then(function (base) {
            assert.ok(good.every(function (x) { return x === 0; }), "zeroed after success");
            assert.strictEqual(base.locked, false);
            assert.strictEqual(base.readOnly, true);
            assert.strictEqual(base.open, true);
            assert.strictEqual(base.name, "Example vault");
            const sent = t.server.log.filter(function (l) { return /unlock$/.test(l.path); });
            assert.strictEqual(sent[sent.length - 1].body.passphrase, Buffer.from(PASS).toString("base64"));
        });
    });
});

check("an unlock that cannot even be sent still zeroes the array (network failure)", function () {
    const t = page();
    t.server.failNext(0, "net.unreachable", "down");
    const good = bytesOf(PASS);
    return rejected(t.XN.bases.unlock({ id: OTTER }, good, {})).then(function () { assert.ok(good.every(function (x) { return x === 0; })); });
});

check("wrong passphrase: the remaining count, then destroyed (410, gone from the list), busy, refused, already unlocked", function () {
    const t = page();
    const wrong = function () { return rejected(t.XN.bases.unlock({ id: BASALT }, bytesOf("nope"), {})); };
    return wrong().then(function (e) {
        assert.strictEqual(e.info.remaining, 2);
        assert.ok(/2 attempts left/.test(t.XN.bases.message(e)));
        return wrong();
    }).then(function (e) {
        assert.strictEqual(e.info.remaining, 1);
        assert.ok(/1 attempt left/.test(t.XN.bases.message(e)));
        return wrong();
    }).then(function (e) {
        assert.strictEqual(e.status, 410);
        assert.strictEqual(e.code, "install.base_destroyed");
        assert.ok(t.server.destroyed(BASALT));
        return rejected(t.XN.bases.unlock({ id: BASALT }, bytesOf(PASS), {}));
    }).then(function (e) {
        assert.strictEqual(e.status, 410);
        return t.XN.bases.list();
    }).then(function (list) {
        assert.ok(!list.some(function (b) { return b.id === BASALT; }));
        t.server.failNext(409, "install.unlock_busy", "busy");
        return rejected(t.XN.bases.unlock({ id: OTTER }, bytesOf(PASS), {}));
    }).then(function (e) {
        assert.ok(/Another unlock/.test(t.XN.bases.message(e)));
        return t.XN.bases.unlock({ id: OTTER }, bytesOf(PASS), {});
    }).then(function () { return rejected(t.XN.bases.unlock({ id: OTTER }, bytesOf(PASS), {})); }).then(function (e) {
        assert.strictEqual(e.code, "install.already_unlocked");
    });
});

check("max failures 0 gives no remaining count; the main role refuses a sealed base without reading the passphrase", function () {
    const t = page();
    const id = t.server.addSealed({ alias: "Quartz", mode: "vault", level: 1, pass: Buffer.from(PASS).toString("base64"), max: 0, name: "Example", owner: "" });
    return rejected(t.XN.bases.unlock({ id: id }, bytesOf("nope"), {})).then(function (e) {
        assert.strictEqual(e.info.remaining, null);
        assert.strictEqual(t.XN.bases.message(e), "Wrong passphrase.");
        t.server.role = "main";
        return rejected(t.XN.bases.unlock({ id: OTTER }, bytesOf(PASS), {}));
    }).then(function (e) {
        assert.strictEqual(e.code, "install.level_refused");
        return t.XN.bases.list();
    }).then(function (list) {
        assert.ok(list.filter(function (b) { return b.level > 0; }).every(function (b) { return b.refused === true; }));
    });
});

/* ---------- picker view ---------- */
check("the picker shows displayName ?? alias, the mode, the marks and the lock state of every base", function () {
    const t = page();
    t.env.go("#/app/bases");
    return settle().then(function () {
        const rows = t.env.all(".bases-row");
        assert.ok(rows.length >= 3, "notebook, otter, basalt");
        const text = t.env.text();
        assert.ok(text.indexOf("Otter") >= 0 && text.indexOf("Field notes") >= 0);
        assert.ok(text.indexOf("Basalt") < 0, "the alias is hidden by the display name");
        const otter = rows.filter(function (r) { return r.getAttribute("data-base") === OTTER; })[0];
        assert.ok(/locked/.test(otter.textContent) && /Vault/.test(otter.textContent) && /encrypted/.test(otter.textContent));
        const basalt = rows.filter(function (r) { return r.getAttribute("data-base") === BASALT; })[0];
        assert.ok(/sensitive/.test(basalt.textContent) && /name stored in clear text/.test(basalt.textContent));
    });
});

check("the main role sees the refused bases with their warning and no unlock button", function () {
    const t = page();
    t.server.role = "main";
    t.env.go("#/app/bases");
    return settle().then(function () {
        const otter = t.env.all(".bases-row").filter(function (r) { return r.getAttribute("data-base") === OTTER; })[0];
        assert.ok(otter.classList.contains("refused") || /refused/.test(otter.getAttribute("class")));
        assert.ok(/Not opened by this application/.test(otter.textContent));
        assert.strictEqual(t.env.all("button", otter).length, 0);
    });
});

check("unlock dialog: wrong passphrase shows the count and empties the field, the right one opens the base and arms the guard", function () {
    const t = page();
    t.env.go("#/app/bases");
    return settle().then(function () {
        const otter = t.env.all(".bases-row").filter(function (r) { return r.getAttribute("data-base") === OTTER; })[0];
        t.env.all("button", otter)[0].click();
        const input = t.env.one(".modal input[type=password]");
        assert.ok(input, "passphrase field");
        input.value = "wrong passphrase example";
        t.env.one(".modal .btn.primary").click();
        assert.strictEqual(input.value, "", "the field is emptied at once");
        return settle().then(function () {
            assert.ok(/4 attempts left/.test(t.env.text(t.env.one(".modal"))));
            assert.strictEqual(input.disabled, false);
            input.value = PASS;
            t.env.one(".modal .btn.primary").click();
            assert.strictEqual(input.value, "");
            return settle();
        });
    }).then(function () {
        assert.strictEqual(t.env.one(".modal"), null, "the dialog closed");
        assert.ok(t.XN.guard.armed());
        assert.strictEqual(t.XN.guard.current().id, OTTER);
        assert.ok(t.env.one(".guard-bar"), "the guard bar");
        assert.strictEqual(t.XN.guard.secretCount(), 0, "no secret left in the registry");
    });
});

check("unlock dialog: read-only opens the base read-only and the bar says so; a destroyed base closes the way in", function () {
    const t = page();
    const dialog = t.XN.bases.unlockDialog({ id: OTTER, alias: "Otter", mode: "vault", level: 1 }, { onDone: function (b) { t.XN.guard.activate(b); } });
    dialog.readOnly.checked = true;
    dialog.input.value = PASS;
    dialog.submit();
    return settle().then(function () {
        assert.strictEqual(t.XN.guard.current().readOnly, true);
        assert.ok(/read-only/.test(t.env.text(t.env.one(".guard-bar"))));
        const gone = [];
        const d2 = t.XN.bases.unlockDialog({ id: BASALT, alias: "Basalt", mode: "profiler", level: 3 }, { onGone: function (b) { gone.push(b.id); } });
        const tryWrong = function () { d2.input.value = "nope"; d2.submit(); return settle(); };
        return tryWrong().then(tryWrong).then(tryWrong).then(function () {
            assert.deepStrictEqual(gone, [BASALT]);
            assert.ok(/destroyed/.test(d2.message()));
            assert.strictEqual(d2.input.disabled, true);
        });
    });
});

/* ---------- create ---------- */
check("create: the rules by mode (notebook Open only, vault encrypted, profiler any) and the checks of the form", function () {
    const b = page().XN.bases;
    const plain = function (v) { return JSON.parse(JSON.stringify(v)); };
    assert.deepStrictEqual(plain(b.rules("notebook").presets), ["open"]);
    assert.deepStrictEqual(plain(b.rules("vault").presets), ["restricted", "custom"]);
    assert.deepStrictEqual(plain(b.rules("profiler").presets), ["open", "restricted", "custom"]);
    assert.deepStrictEqual(plain(b.rules("profiler", "main").presets), ["open"]);
    assert.strictEqual(b.flags({ mode: "profiler", preset: "custom", encrypted: false, sensitive: true }).level, 2);
    assert.strictEqual(b.flags({ mode: "vault", preset: "custom", encrypted: false, sensitive: false }).encrypted, true);
    assert.strictEqual(b.flags({ mode: "profiler", preset: "restricted" }).level, 3);
    const base = { mode: "profiler", preset: "restricted", name: "Example case", maxFailures: 5, passphrase: bytesOf("a"), confirm: bytesOf("a") };
    assert.deepStrictEqual(plain(b.validate(base)), {});
    assert.strictEqual(b.validate(Object.assign({}, base, { confirm: bytesOf("b") })).confirm, "pass_mismatch");
    assert.strictEqual(b.validate(Object.assign({}, base, { passphrase: bytesOf(""), confirm: bytesOf("") })).passphrase, "pass_empty");
    assert.strictEqual(b.validate(Object.assign({}, base, { duress: bytesOf("a") })).duress, "duress_same");
    assert.strictEqual(b.validate(Object.assign({}, base, { displayName: "Field notes" })).displayNameAck, "ack");
    assert.strictEqual(b.validate(Object.assign({}, base, { alias: "bad/alias" })).alias, "alias");
    assert.strictEqual(b.validate(Object.assign({}, base, { maxFailures: 51 })).maxFailures, "max");
    assert.strictEqual(b.validate(Object.assign({}, base, { name: "  " })).name, "name");
    assert.strictEqual(b.validate({ mode: "notebook", preset: "restricted", name: "x" }).preset, "level");
});

check("create sends the body of the contract (theme, display name + ack, duress, max failures) and zeroes every secret", function () {
    const t = page();
    const pass = bytesOf("fresh example phrase");
    const confirm = bytesOf("fresh example phrase");
    const duress = bytesOf("other example phrase");
    return t.XN.bases.create({ mode: "profiler", preset: "restricted", name: "Example case", owner: "Ines Calder", theme: "minerals", displayName: "Field notes", displayNameAck: true,
        passphrase: pass, confirm: confirm, duress: duress, duressAction: "wipe", maxFailures: 7 }).then(function (base) {
        [pass, confirm, duress].forEach(function (a) { assert.ok(a.every(function (x) { return x === 0; })); });
        const sent = t.server.log.filter(function (l) { return l.method === "POST" && /\/bases$/.test(l.path); }).pop().body;
        assert.deepStrictEqual(Object.keys(sent).sort(), ["displayName", "displayNameAck", "duress", "maxFailures", "mode", "name", "owner", "passphrase", "preset", "theme"]);
        assert.strictEqual(sent.passphrase, Buffer.from("fresh example phrase").toString("base64"));
        assert.deepStrictEqual(sent.duress, { passphrase: Buffer.from("other example phrase").toString("base64"), action: "wipe" });
        assert.strictEqual(base.locked, false);
        assert.strictEqual(base.open, true);
        assert.strictEqual(base.level, 3);
        assert.strictEqual(base.displayName, "Field notes");
        assert.strictEqual(base.name, "Example case");
    });
});

check("create: a generated alias takes the counter on a duplicate, the server refuses what the rules refuse", function () {
    const t = page();
    const make = function (mode, preset, extra) {
        return t.XN.bases.create(Object.assign({ mode: mode, preset: preset, name: "Example", theme: "animals", passphrase: bytesOf("x"), confirm: bytesOf("x"), maxFailures: 5 }, extra || {}));
    };
    return make("profiler", "restricted").then(function (a) {
        return make("profiler", "restricted").then(function (b) { assert.notStrictEqual(a.alias, b.alias); assert.notStrictEqual(a.alias, "Otter"); return t.server.base(a.id); });
    }).then(function () {
        return t.XN.api.post("/bases", { mode: "notebook", preset: "restricted", name: "x", passphrase: "eA==" });
    }).then(function () { throw new Error("refused expected"); }, function (e) {
        assert.strictEqual(e.code, "install.invalid_level");
        return rejected(t.XN.api.post("/bases", { mode: "vault", preset: "custom", encrypted: false, name: "x" }));
    }).then(function (e) {
        assert.strictEqual(e.code, "install.invalid_level");
        return rejected(t.XN.api.post("/bases", { mode: "profiler", preset: "open", name: "x", alias: "Otter" }));
    }).then(function (e) {
        assert.strictEqual(e.code, "api.bad_request");
        return rejected(t.XN.api.post("/bases", { mode: "profiler", preset: "restricted", name: "x", passphrase: "eA==", displayName: "Field notes" }));
    }).then(function (e) {
        assert.strictEqual(e.code, "install.invalid_alias");
        return rejected(t.XN.api.post("/bases", { mode: "profiler", preset: "restricted", name: "x" }));
    }).then(function (e) {
        assert.strictEqual(e.code, "install.invalid_passphrase");
        t.server.role = "main";
        return rejected(t.XN.api.post("/bases", { mode: "profiler", preset: "restricted", name: "x", passphrase: "eA==" }));
    }).then(function (e) { assert.strictEqual(e.code, "install.level_refused"); });
});

check("create form: a passphrase mismatch is shown and nothing is sent; a valid form creates the base and opens it", function () {
    const t = page();
    t.env.go("#/app/newbase");
    const before = t.server.log.length;
    const fill = function (label, value) {
        const f = t.env.all(".bases-new label.field").filter(function (l) { return l.textContent.indexOf(label) === 0; })[0];
        assert.ok(f, "field " + label);
        const input = t.env.one("input", f);
        input.value = value;
        input.dispatchEvent({ type: "input", target: input });
        return input;
    };
    fill("Name", "Example case");
    const pass = fill("Passphrase", "example one");
    const conf = fill("Confirm the passphrase", "example two");
    t.env.one(".bases-new .btn.primary").click();
    assert.strictEqual(pass.value, "");
    assert.strictEqual(conf.value, "");
    assert.ok(/two passphrases differ/.test(t.env.text(t.env.one(".bases-new"))));
    assert.strictEqual(t.server.log.slice(before).filter(function (l) { return l.method === "POST" && /\/bases$/.test(l.path); }).length, 0);
    fill("Passphrase", "example one");
    fill("Confirm the passphrase", "example one");
    t.env.one(".bases-new .btn.primary").click();
    return settle().then(function () {
        assert.ok(t.XN.guard.armed());
        assert.strictEqual(t.XN.guard.current().mode, "profiler");
        assert.strictEqual(t.XN.guard.secretCount(), 0);
        assert.ok(t.env.one(".guard-bar"));
    });
});

check("create form: a Notebook allows Open only, a Vault never Open", function () {
    const t = page();
    t.env.go("#/app/newbase");
    const chip = function (label) { return t.env.all(".bases-new .chip").filter(function (c) { return c.textContent === label; })[0]; };
    chip("Notebook").click();
    assert.ok(chip("Restricted").disabled && chip("Custom").disabled && !chip("Open").disabled);
    assert.ok(/always Open/.test(t.env.text(t.env.one(".bases-new"))));
    assert.strictEqual(t.env.all(".bases-new input[type=password]").length, 0, "no passphrase for an Open base");
    chip("Vault").click();
    assert.ok(chip("Open").disabled);
    assert.strictEqual(t.env.all(".bases-new input[type=password]").length, 2);
});

/* ---------- lock, panic, events ---------- */
check("Lock: POST /bases/{b}/lock, the page drops its state and goes back to the picker", function () {
    const t = page();
    return unlockOtter(t).then(function () {
        assert.ok(t.env.one(".guard-bar"));
        return t.XN.guard.lock();
    }).then(function () {
        assert.strictEqual(t.server.base(OTTER).locked, true);
        assert.strictEqual(t.server.base(OTTER).name, null);
        assert.strictEqual(t.XN.guard.ended(), "lock");
        assert.strictEqual(t.XN.guard.current(), null);
        assert.strictEqual(t.nav.reload, 1);
        assert.strictEqual(t.env.location.hash, "#/app/bases");
        assert.strictEqual(t.env.one(".guard-bar"), null);
        assert.strictEqual(t.env.root.childNodes.length, 0, "the DOM of the base is gone");
    });
});

check("the SSE lock event of this base drops the page; a lock of another base does not", function () {
    const t = page();
    return unlockOtter(t).then(function () {
        t.XN.guard.onEvent({ type: "lock", data: { base: "b-other" } });
        assert.ok(t.XN.guard.armed());
        t.server.send("lock", { base: OTTER });
        assert.strictEqual(t.XN.guard.ended(), "lock");
        assert.strictEqual(t.nav.reload, 1);
    });
});

check("the SSE wipe event drops all state and goes to /neutral", function () {
    const t = page();
    let seen = null;
    return unlockOtter(t).then(function () {
        t.XN.bus.on("vault:lock", function (ev) { seen = ev.reason; });
        t.XN.bases.secretFrom({ value: "example" });
        assert.strictEqual(t.XN.guard.secretCount(), 1);
        t.server.send("wipe", {});
        assert.strictEqual(t.XN.guard.ended(), "wipe");
        assert.strictEqual(t.nav.neutral, 1);
        assert.strictEqual(seen, "wipe");
        assert.strictEqual(t.XN.guard.secretCount(), 0);
        assert.strictEqual(t.env.root.childNodes.length, 0);
        assert.strictEqual(t.env.document.title, "");
        assert.strictEqual(t.XN.store.ready("notebook"), false);
    });
});

check("panic: Esc three times within the window calls POST /panic and goes to /neutral", function () {
    const t = page();
    return unlockOtter(t).then(function () {
        assert.strictEqual(esc(t), false);
        t.advance(300);
        assert.strictEqual(esc(t), false);
        t.advance(300);
        assert.strictEqual(esc(t), true);
        return settle();
    }).then(function () {
        assert.strictEqual(t.nav.neutral, 1);
        assert.strictEqual(t.XN.guard.ended(), "panic");
        assert.ok(t.server.log.some(function (l) { return l.method === "POST" && /\/panic$/.test(l.path); }));
        assert.strictEqual(t.server.revoked, true);
        assert.strictEqual(t.server.base(OTTER).locked, true);
        return rejected(t.XN.api.get("/bases"));
    }).then(function (e) { assert.strictEqual(e.status, 401); });
});

check("panic: slow presses, a held key and an unarmed page do nothing", function () {
    const t = page();
    assert.strictEqual(esc(t), false, "not armed: Open session");
    t.advance(10);
    assert.strictEqual(esc(t), false);
    t.advance(10);
    assert.strictEqual(esc(t), false);
    return unlockOtter(t).then(function () {
        esc(t); t.advance(700); esc(t); t.advance(700); // the first press is out of the window
        assert.strictEqual(esc(t), false);
        t.advance(100);
        assert.strictEqual(esc(t), true, "three within 1.2 s: the window slides");
        return settle();
    }).then(function () { return unlockOtterAgain(t); }).then(function () {
        esc(t, true); esc(t, true); esc(t, true);
        assert.strictEqual(t.XN.guard.armed(), true, "auto-repeat does not count");
        assert.strictEqual(t.XN.guard.press({ key: "a" }), false);
    });
});
function unlockOtterAgain(t) {
    t.server.revoked = false;
    return t.XN.api.post("/bases/" + OTTER + "/lock", {}).then(function () { return t.XN.bases.unlock({ id: OTTER }, bytesOf(PASS), {}); }).then(function (base) { t.XN.guard.activate(base); });
}

check("the window keydown listener drives the panic key (capture phase on window)", function () {
    const t = page();
    return unlockOtter(t).then(function () {
        for (let i = 0; i < 3; i += 1) { t.env.window.dispatchEvent({ type: "keydown", key: "Escape", repeat: false, preventDefault: function () {} }); }
        assert.strictEqual(t.nav.neutral, 1);
    });
});

/* ---------- heartbeat, lost server ---------- */
function fakeWorker() {
    const w = { posted: [], terminated: false, postMessage: function (m) { w.posted.push(m); }, terminate: function () { w.terminated = true; } };
    return w;
}

check("a sensitive base starts the heartbeat in a dedicated worker with the heartbeat URL, and stops it with the page state", function () {
    const t = page();
    const w = fakeWorker();
    t.XN.guard.makeWorker = function () { return w; };
    return unlockBasalt(t).then(function () {
        assert.strictEqual(t.XN.guard.heartbeatKind(), "worker");
        assert.deepStrictEqual(JSON.parse(JSON.stringify(w.posted[0])), { cmd: "start", url: "/api/v1/heartbeat" });
        assert.strictEqual(t.XN.noStorage, true);
        t.XN.guard.dropState("lock");
        assert.ok(w.terminated);
        assert.deepStrictEqual(JSON.parse(JSON.stringify(w.posted[w.posted.length - 1])), { cmd: "stop" });
    });
});

check("an encrypted-only base has no heartbeat; an Open base neither", function () {
    const t = page();
    const w = fakeWorker();
    t.XN.guard.makeWorker = function () { return w; };
    return unlockOtter(t).then(function () {
        assert.strictEqual(t.XN.guard.heartbeatKind(), "none");
        assert.strictEqual(w.posted.length, 0);
        assert.strictEqual(t.XN.guard.sensitive(), false);
    });
});

check("the worker says lost: the page drops its state, shows the lost screen and never reconnects", function () {
    const t = page();
    const w = fakeWorker();
    t.XN.guard.makeWorker = function () { return w; };
    return unlockBasalt(t).then(function () {
        w.onmessage({ data: { type: "beat", ok: true, fails: 0 } });
        assert.strictEqual(t.XN.guard.ended(), null);
        w.onmessage({ data: { type: "beat", ok: false, fails: 1 } });
        assert.strictEqual(t.XN.guard.ended(), null);
        w.onmessage({ data: { type: "lost" } });
        assert.strictEqual(t.XN.guard.ended(), "lost");
        assert.ok(t.env.one(".guard-lost"));
        assert.ok(/Connection to xnote lost/.test(t.env.text(t.env.one(".guard-lost"))));
        assert.strictEqual(t.env.root.childNodes.length, 0);
        assert.strictEqual(t.nav.neutral, 0, "no navigation: the lost screen stays");
        assert.strictEqual(t.env.all(".guard-lost button, .guard-lost a").length, 0, "no reconnect button");
        const calls = t.server.log.length;
        t.XN.guard.startEvents; // eslint-disable-line no-unused-expressions
        t.advance(60000);
        t.XN.guard.check();
        assert.strictEqual(t.server.log.length, calls, "nothing is sent after the loss");
    });
});

check("no event on /events for 35 s declares the server lost (any event, even a heartbeat, resets the watch)", function () {
    const t = page();
    return unlockBasalt(t).then(function () {
        t.advance(34000);
        assert.strictEqual(t.XN.guard.check(), false);
        t.XN.guard.onEvent({ type: "heartbeat", data: {} });
        t.advance(34000);
        assert.strictEqual(t.XN.guard.check(), false, "reset by the heartbeat event");
        t.advance(1500);
        assert.strictEqual(t.XN.guard.check(), true);
        assert.strictEqual(t.XN.guard.ended(), "lost");
        assert.ok(t.env.one(".guard-lost"));
    });
});

check("an encrypted-only base has no 35 s watch (no sensitive data to protect that way)", function () {
    const t = page();
    return unlockOtter(t).then(function () {
        t.advance(120000);
        assert.strictEqual(t.XN.guard.check(), false);
        assert.strictEqual(t.XN.guard.ended(), null);
    });
});

check("without a Worker the page beats on its own timers with the same logic", function () {
    const t = page();
    t.XN.guard.makeWorker = function () { return null; };
    return unlockBasalt(t).then(function () {
        assert.strictEqual(t.XN.guard.heartbeatKind(), "page");
        return settle();
    }).then(function () {
        assert.ok(t.server.beats >= 1, "the first beat is immediate");
        assert.ok(t.server.log.some(function (l) { return l.method === "POST" && /\/heartbeat$/.test(l.path); }));
        t.XN.guard.stopHeartbeat();
        assert.strictEqual(t.XN.guard.heartbeatKind(), "none");
    });
});

/* ---------- the worker file ---------- */
function workerEnv() {
    const timers = []; // {f, ms, id, off}
    const posted = [];
    let answer = function () { return Promise.resolve({ ok: true }); };
    const calls = [];
    const scope = { postMessage: function (m) { posted.push(m); } };
    class WorkerGlobalScope {}
    const self = Object.assign(new WorkerGlobalScope(), scope, {
        WorkerGlobalScope: WorkerGlobalScope, Promise: Promise, Error: Error,
        fetch: function (url, init) { calls.push({ url: url, init: init }); return answer(url, init); },
        setInterval: function (f, ms) { timers.push({ f: f, ms: ms, off: false }); return timers.length; },
        clearInterval: function (id) { if (timers[id - 1]) { timers[id - 1].off = true; } },
        setTimeout: function () { return 0; }, clearTimeout: function () {},
    });
    const sandbox = vm.createContext(self);
    sandbox.self = self;
    vm.runInContext(fs.readFileSync(path.join(ROOT, "heartbeat-worker.js"), "utf8"), sandbox, { filename: "heartbeat-worker.js" });
    return { self: self, timers: timers, posted: posted, calls: calls, setAnswer: function (f) { answer = f; },
        send: function (data) { self.onmessage({ data: data }); }, tickTimers: function () { timers.filter(function (x) { return !x.off; }).forEach(function (x) { x.f(); }); } };
}

check("heartbeat worker: POST every 5 s, same-origin credentials, no body; reports each beat", function () {
    const w = workerEnv();
    assert.strictEqual(typeof w.self.onmessage, "function");
    w.send({ cmd: "start", url: "/api/v1/heartbeat" });
    assert.strictEqual(w.timers[0].ms, 5000);
    return settle().then(function () {
        assert.strictEqual(w.calls[0].url, "/api/v1/heartbeat");
        assert.strictEqual(w.calls[0].init.method, "POST");
        assert.strictEqual(w.calls[0].init.credentials, "same-origin");
        assert.strictEqual(w.calls[0].init.body, undefined);
        assert.deepStrictEqual(JSON.parse(JSON.stringify(w.posted[0])), { type: "beat", ok: true, fails: 0 });
        w.tickTimers();
        return settle();
    }).then(function () { assert.strictEqual(w.calls.length, 2); });
});

check("heartbeat worker: lost after 2 failed beats in a row (network error or non-2xx), a success resets the count, stop stops", function () {
    const w = workerEnv();
    let n = 0;
    w.setAnswer(function () { n += 1; return n === 1 ? Promise.resolve({ ok: false, status: 503 }) : n === 2 ? Promise.resolve({ ok: true }) : n === 3 ? Promise.reject(new Error("net")) : Promise.resolve({ ok: false }); });
    w.send({ cmd: "start", url: "/api/v1/heartbeat" });
    return settle().then(function () {
        assert.deepStrictEqual(JSON.parse(JSON.stringify(w.posted[0])), { type: "beat", ok: false, fails: 1 });
        w.tickTimers();
        return settle();
    }).then(function () {
        assert.deepStrictEqual(JSON.parse(JSON.stringify(w.posted[1])), { type: "beat", ok: true, fails: 0 });
        w.tickTimers();
        return settle();
    }).then(function () {
        assert.deepStrictEqual(JSON.parse(JSON.stringify(w.posted[2])), { type: "beat", ok: false, fails: 1 });
        assert.ok(!w.posted.some(function (m) { return m.type === "lost"; }));
        w.tickTimers();
        return settle();
    }).then(function () {
        assert.deepStrictEqual(JSON.parse(JSON.stringify(w.posted[3])), { type: "beat", ok: false, fails: 2 });
        assert.deepStrictEqual(JSON.parse(JSON.stringify(w.posted[4])), { type: "lost" });
        assert.ok(w.timers.every(function (x) { return x.off; }), "the worker stopped its timer");
        const sent = w.calls.length;
        w.tickTimers();
        return settle().then(function () { assert.strictEqual(w.calls.length, sent); });
    });
});

check("heartbeat worker: stop message ends the beats; XNHeartbeat is also available to the page", function () {
    const w = workerEnv();
    w.send({ cmd: "start", url: "/x" });
    w.send({ cmd: "stop" });
    assert.ok(w.timers.every(function (x) { return x.off; }));
    assert.strictEqual(w.self.XNHeartbeat.INTERVAL, 5000);
    assert.strictEqual(w.self.XNHeartbeat.MAX_FAILS, 2);
});

/* ---------- no browser storage on a sensitive base ---------- */
check("sensitive base: no write to localStorage after the unlock (theme, mode, level changes do not persist); an Open session still saves", function () {
    const t = page();
    t.XN.state.set({ theme: t.XN.state.get("theme") === "dark" ? "light" : "dark" });
    assert.ok(t.writes.length >= 1, "an Open session saves its preferences");
    return unlockBasalt(t).then(function () {
        t.writes.length = 0;
        t.XN.state.set({ theme: t.XN.state.get("theme") === "dark" ? "light" : "dark", lang: "fr" });
        t.XN.state.set({ sideRail: true });
        t.env.go("#/app/bases");
        assert.deepStrictEqual(t.writes, []);
        assert.strictEqual(t.XN.noStorage, true);
    });
});

check("an encrypted-only base keeps the browser storage rules of an Open one (the rule is for sensitive bases)", function () {
    const t = page();
    return unlockOtter(t).then(function () { assert.ok(!t.XN.noStorage); });
});

check("no source uses IndexedDB, the Cache API, a service worker, Web SQL or storage events; only the heartbeat worker is a Worker", function () {
    const files = [];
    (function walk(dir) {
        fs.readdirSync(dir, { withFileTypes: true }).forEach(function (e) {
            const full = path.join(dir, e.name);
            if (e.isDirectory()) { if (e.name !== "tests" && e.name !== "styles") { walk(full); } } else if (e.name.endsWith(".js")) { files.push(full); }
        });
    })(ROOT);
    files.forEach(function (file) {
        const src = fs.readFileSync(file, "utf8").replace(/\/\*[\s\S]*?\*\/|\/\/.*$/gm, "");
        const name = path.relative(ROOT, file);
        assert.ok(!/\bindexedDB\b|\bcaches\.(open|match|keys)|serviceWorker|openDatabase|\bSharedWorker\b|BroadcastChannel/.test(src), name + ": a forbidden browser store");
        if (name !== path.join("js", "views", "app", "bases", "20-guard.js")) { assert.ok(!/new\s+(window\.)?Worker\s*\(/.test(src), name + ": a Worker"); }
    });
    const guardSrc = fs.readFileSync(path.join(ROOT, "js/views/app/bases/20-guard.js"), "utf8");
    assert.ok(/new window\.Worker\(WORKER_FILE\)/.test(guardSrc) && /WORKER_FILE = "heartbeat-worker\.js"/.test(guardSrc));
    ["localStorage", "sessionStorage"].forEach(function (store) {
        ["bases/20-guard.js", "bases/19-bases-model.js", "bases/21-bases-picker.js", "bases/22-bases-create.js"].forEach(function (f) {
            assert.ok(fs.readFileSync(path.join(ROOT, "js/views/app", f), "utf8").replace(/\/\*[\s\S]*?\*\/|\/\/.*$/gm, "").indexOf(store) < 0, f + " uses " + store);
        });
    });
});

/* ---------- CSP ---------- */
check("CSP: the worker is a same-origin file listed as a script, with no eval, no importScripts, no inline code", function () {
    const html = fs.readFileSync(path.join(ROOT, "index.html"), "utf8");
    assert.ok(html.indexOf('<script src="heartbeat-worker.js"></script>') >= 0);
    assert.ok(html.indexOf('href="css/guard.css"') >= 0);
    assert.ok(!/<script(?![^>]*\bsrc=)[^>]*>/i.test(html));
    const src = fs.readFileSync(path.join(ROOT, "heartbeat-worker.js"), "utf8").replace(/\/\*[\s\S]*?\*\/|\/\/.*$/gm, "");
    assert.ok(!/\beval\s*\(|new\s+Function\s*\(|importScripts|Blob|createObjectURL|data:/.test(src));
    const worker = fs.readFileSync(path.join(ROOT, "js/views/app/bases/20-guard.js"), "utf8");
    assert.ok(!/URL\.createObjectURL|new Blob|data:text\/javascript/.test(worker), "the worker is never built from a blob or a data URL");
    ["css/guard.css"].forEach(function (f) { assert.ok(!/@import|url\(\s*["']?https?:/.test(fs.readFileSync(path.join(ROOT, f), "utf8"))); });
});

check("the new strings exist in English and French and the screens render in French", function () {
    const t = page({ lang: "fr" });
    t.env.go("#/app/bases");
    return settle().then(function () {
        const text = t.env.text();
        assert.ok(text.indexOf("Vos bases") >= 0);
        assert.ok(text.indexOf("⟦") < 0, "no missing string");
        t.env.go("#/app/newbase");
        assert.ok(t.env.text().indexOf("⟦") < 0);
    });
});

/* ---------- open: an Open base from the picker ---------- */
check("open sends readOnly to POST /bases/{b}/open and the fake server opens the Open base", function () {
    const t = page();
    return t.XN.bases.unlock({ id: OTTER }, bytesOf(PASS), {}).then(function () { // another base takes the window: notebook is not open any more
        assert.strictEqual(t.server.base("notebook").open, false);
        return t.XN.bases.open({ id: "notebook" }, { readOnly: true });
    }).then(function (base) {
        assert.strictEqual(base.id, "notebook");
        assert.strictEqual(base.open, true);
        assert.strictEqual(base.readOnly, true);
        const sent = t.server.log.filter(function (l) { return /notebook\/open$/.test(l.path); });
        assert.strictEqual(sent.length, 1);
        assert.strictEqual(sent[0].body.readOnly, true);
        return rejected(t.XN.bases.open({ id: "notebook" }, {}));
    }).then(function (e) {
        assert.strictEqual(e.code, "install.already_unlocked");
    });
});

check("open refuses an encrypted base with install.sealed, a refused one for the main role, an unknown one", function () {
    const t = page();
    return rejected(t.XN.bases.open({ id: OTTER }, {})).then(function (e) {
        assert.strictEqual(e.code, "install.sealed");
        assert.ok(/encrypted/.test(t.XN.bases.message(e)));
        t.server.role = "main";
        return rejected(t.XN.bases.open({ id: "nothing" }, {}));
    }).then(function (e) {
        assert.strictEqual(e.code, "api.base_not_found");
    });
});

check("the picker opens an Open base through the server, then works on it; a read-only button is there", function () {
    const t = page();
    return t.XN.bases.unlock({ id: OTTER }, bytesOf(PASS), {}).then(function () {
        t.env.go("#/app/bases");
        return settle();
    }).then(function () {
        const row = t.env.all(".bases-row").filter(function (r) { return r.getAttribute("data-base") === "notebook"; })[0];
        const buttons = t.env.all("button", row);
        assert.strictEqual(buttons.length, 2);
        assert.ok(/read-only/i.test(buttons[0].textContent));
        buttons[1].click();
        return settle();
    }).then(function () {
        assert.ok(t.server.log.some(function (l) { return /notebook\/open$/.test(l.path); }));
        assert.strictEqual(t.XN.guard.current().id, "notebook");
        assert.strictEqual(t.server.base("notebook").open, true);
    });
});

/* ---------- boot on a real server ---------- */
check("boot: the demo needs nothing from the server, a real server asks what is open", function () {
    assert.strictEqual(page().XN.guard.needsBoot(), false);
    assert.strictEqual(page({ search: "?bases=1" }).XN.guard.needsBoot(), true);
});

check("boot: no base open starts on the picker before the router runs, an open base is returned and the hash stays", function () {
    const t = page({ search: "?bases=1" });
    t.env.location._hash = "";
    return t.XN.guard.boot().then(function (open) {
        assert.strictEqual(open.id, "notebook"); // the Open base given on the command line is open from the start
        assert.strictEqual(t.env.location.hash, "");
        return t.XN.bases.unlock({ id: OTTER }, bytesOf(PASS), {});
    }).then(function () { return t.XN.bases.lock({ id: OTTER }); }).then(function () {
        t.env.location._hash = "";
        return t.XN.guard.boot();
    }).then(function (open) {
        assert.strictEqual(open, null);
        assert.strictEqual(t.env.location.hash, "#/app/bases");
        t.env.location._hash = "#/app/newbase"; // already on a screen of the application: left alone
        return t.XN.guard.boot();
    }).then(function () {
        assert.strictEqual(t.env.location.hash, "#/app/newbase");
    });
});

/* ---------- found in a real browser (Firefox) ---------- */
check("no screen assigns .control on a field: HTMLLabelElement.control is read-only and throws in strict mode (use .input)", function () {
    const dir = path.join(ROOT, "js");
    const files = [];
    (function walk(d) { fs.readdirSync(d, { withFileTypes: true }).forEach(function (e) { if (e.isDirectory()) { walk(path.join(d, e.name)); } else if (/\.js$/.test(e.name)) { files.push(path.join(d, e.name)); } }); })(dir);
    const bad = files.filter(function (f) { return /\b(f|el|field|fields\[[^\]]+\])\.control\s*=[^=]/.test(fs.readFileSync(f, "utf8")); });
    assert.deepStrictEqual(bad, []);
});

/* ---------- the base of the command line ---------- */
check("a locked base given on the command line is selected in the picker and its passphrase is asked, once", function () {
    const t = page();
    t.server.launchBase = OTTER;
    t.env.go("#/app/bases");
    return settle().then(function () {
        const row = t.env.all(".bases-row").filter(function (r) { return r.getAttribute("data-base") === OTTER; })[0];
        assert.ok(/selected/.test(row.getAttribute("class")));
        const input = t.env.one(".modal input[type=password]");
        assert.ok(input, "the unlock dialog is open");
        t.env.all(".modal-foot button")[0].click(); // cancel
        t.env.go("#/app/bases"); // drawn again: not asked a second time
        return settle();
    }).then(function () {
        assert.strictEqual(t.env.one(".modal input[type=password]"), null);
    });
});

check("without a base on the command line the picker asks nothing by itself", function () {
    const t = page();
    t.env.go("#/app/bases");
    return settle().then(function () {
        assert.strictEqual(t.env.one(".modal input[type=password]"), null);
        assert.strictEqual(t.env.all(".bases-row.selected").length, 0);
    });
});

/* ---------- the application entries of a real server ---------- */
check("real server: the application screens and the base switcher are its own ones", function () {
    const t = page({ search: "?bases=1" });
    const at = function (hash, view) {
        t.env.go(hash);
        return settle().then(function () { t.env.flush(); return settle(); }).then(function () { assert.strictEqual(t.XN.router.current.viewId, view, hash); });
    };
    assert.strictEqual(t.XN.app.live(), true);
    assert.strictEqual(t.XN.views.get("app.picker").nav, false);
    return at("#/app/picker", "app.bases")
        .then(function () { return at("#/app/migration", "app.transfer"); })
        .then(function () { return t.XN.bases.unlock({ id: OTTER }, bytesOf(PASS), {}); })
        .then(function (base) {
            t.XN.guard.activate(base);
            t.XN.shell.baseMenu(t.env.document.body);
            return settle();
        }).then(function () {
            t.env.click("Lock now");
            return settle();
        }).then(function () {
            assert.strictEqual(t.server.base(OTTER).locked, true);
        });
});

check("real server: a set the demo filled directly is empty until its base is loaded", function () {
    const t = page();
    t.XN.data.register("vault", { base: { name: "Personal Vault" }, entries: [{ id: "x" }], folders: [{ id: "f" }], typeIcon: { login: "key" } });
    t.XN.store.isLive = true;
    t.XN.store.emptyDemo();
    const set = t.XN.data.get("vault");
    assert.strictEqual(set.base.name, "");
    assert.strictEqual(set.entries.length + set.folders.length, 0);
    assert.strictEqual(set.typeIcon.login, "key");
});

chain.then(function () { /* all done */ });
