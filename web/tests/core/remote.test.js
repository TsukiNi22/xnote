/* XN.remote test (node, no dependency): node web/tests/core/remote.test.js
   The primitives of the server mode page against the vectors of draft-irtf-cfrg-cpace (B.1) and a frame of the server (xnote/server/Pake.cpp). */
"use strict";

const assert = require("assert");
const fs = require("fs");
const path = require("path");
const vm = require("vm");
const boot = require("../boot.js");

const WEB = path.join(__dirname, "..", "..");
const env = boot();
["vendor/noble/noble-curves.js", "vendor/noble/noble-ciphers.js"].forEach(function (src) {
    vm.runInContext(fs.readFileSync(path.join(WEB, src), "utf8"), env.window, { filename: src });
});
const crypto = env.XN.remote.crypto;

/* typed arrays of the page sandbox are compared as hex: their prototype is not the one of this file */
function hex(bytes) { return Array.from(bytes, function (b) { return b.toString(16).padStart(2, "0"); }).join(""); }
function unhex(text) { return env.window.Uint8Array ? new env.window.Uint8Array(Buffer.from(text, "hex")) : new Uint8Array(Buffer.from(text, "hex")); }
function utf8(text) { return unhex(Buffer.from(text).toString("hex")); }
function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { process.exitCode = 1; console.error("FAIL " + name + ": " + (e && e.message)); }
}

const sid = unhex("7e4b4791d6a8ef019b936c79fb7f2c57");
const ci = unhex("6f630b425f726573706f6e6465720b415f696e69746961746f72");
const yaScalar = unhex("21b4f4bd9e64ed355c3eb676a28ebedaf6d8f17bdc365995b319097153044080");
const ybScalar = unhex("848b0779ff415f0af4ea14df9dd1d3c29ac41d836c7808896c4eba19c51ac40a");

check("a page that is not served by another machine is not in server mode", function () {
    assert.strictEqual(env.XN.remote.active, false);
});

check("generator, shares, secret and key of the draft", function () {
    const g = crypto.generator(utf8("Password"), ci, sid);
    assert.strictEqual(hex(g), "64e8099e3ea682cfdc5cb665c057ebb514d06bf23ebc9f743b51b82242327074");
    const ya = crypto.share(yaScalar, g);
    const yb = crypto.share(ybScalar, g);
    assert.strictEqual(hex(ya), "1b02dad6dbd29a07b6d28c9e04cb2f184f0734350e32bb7e62ff9dbcfdb63d15");
    assert.strictEqual(hex(yb), "20cda5955f82c4931545bcbf40758ce1010d7db4db2a907013d79c7a8fcf957f");
    const k = crypto.secret(yaScalar, yb);
    assert.strictEqual(hex(k), "f97fdfcfff1c983ed6283856a401de3191ca919902b323c5f950c9703df7297a");
    assert.strictEqual(hex(crypto.key(sid, k, ya, utf8("ADa"), yb, utf8("ADb"))),
        "a051ee5ee2499d16da3f69f430218b8ea94a18a45b67f9e86495b382c33d14a5c38cecc0cc834f960e39e0d1bf7d76b9ef5d54eecc5e0f386c97ad12da8c3d5f");
});

check("HMAC-SHA-512 (RFC 4231, case 2)", function () {
    assert.strictEqual(hex(crypto.hmac(utf8("Jefe"), utf8("what do ya want for nothing?"))),
        "164b7a7bfcf819e2e395fbe73b56e0a387bd64222e831fd610270cd7ea2505549758bf75c05a994a6d034f65f8f0e6fdcaeab1a34d4a6b4b636e070a38bce737");
});

check("a sealed frame: the one the server test opens", function () {
    const key = unhex("07".repeat(32));
    const wire = crypto.seal(key, "xnote req\n1", utf8("fake frame for example.org"), unhex("09".repeat(24)));
    assert.strictEqual(hex(wire), "09".repeat(24) + "d81389ef5ccc0b039977285a0701278e5292daea2c04b38ed4ea66cb53b93f5ac554a47b074b68c77b94");
    assert.strictEqual(Buffer.from(crypto.open(key, "xnote req\n1", wire)).toString(), "fake frame for example.org");
    assert.throws(function () { crypto.open(key, "other", wire); });
});

check("the code as typed", function () {
    assert.strictEqual(crypto.normalize(" abcd-ol i"), "ABCD011");
});
