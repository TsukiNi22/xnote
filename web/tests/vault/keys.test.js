/* Vault key material (js/views/vault/lib/00a-keys.js) with the WebCrypto of node: encoders, entropy mixing, hashes and chains,
   SSH keys (checked against ssh-keygen when it is installed).  node web/tests/vault/keys.test.js */
"use strict";

const assert = require("assert");
const fs = require("fs");
const os = require("os");
const path = require("path");
const run = require("child_process").spawnSync;
const web = require("crypto").webcrypto;
const K = require("../../js/views/vault/lib/00a-keys.js");

const bytes = function (text) { return new TextEncoder().encode(text); };
const tests = [];
function check(name, fn) { tests.push([name, fn]); }

check("base64, base32 and hex follow RFC 4648", function () {
    assert.strictEqual(K.base64(bytes("foobar")), "Zm9vYmFy");
    assert.strictEqual(K.base64(bytes("fo")), "Zm8=");
    assert.strictEqual(K.base64(bytes("fo"), true), "Zm8");
    assert.strictEqual(K.base32(bytes("foobar")), "MZXW6YTBOI======");
    assert.strictEqual(K.hex(new Uint8Array([0, 15, 255])), "000fff");
    const data = K.random(97, web);
    assert.deepStrictEqual(Array.from(K.fromBase64(K.base64(data))), Array.from(data));
});

check("SHA-2 is the real one, the others are flagged as simulated", async function () {
    const abc = await K.digest("sha256", bytes("abc"), web);
    assert.strictEqual(K.hex(abc.bytes), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    assert.strictEqual(abc.simulated, false);
    for (const info of K.HASHES) {
        const r = await K.digest(info.id, bytes("abc"), web);
        assert.strictEqual(r.bytes.length, info.size, info.id);
        assert.strictEqual(r.simulated, !info.subtle, info.id);
    }
});

check("a chain feeds the raw digest on, and is simulated when one step is", async function () {
    const chain = await K.chain(["sha512", "sha256"], bytes("abc"), web);
    const first = await K.digest("sha512", bytes("abc"), web);
    const second = await K.digest("sha256", first.bytes, web);
    assert.strictEqual(K.hex(chain.bytes), K.hex(second.bytes));
    assert.strictEqual(chain.simulated, false);
    assert.strictEqual((await K.chain(["sha3-512", "blake2b", "sha256"], bytes("abc"), web)).simulated, true);
});

check("mixing keeps the CSPRNG: asked size, two draws differ even with the same extra bytes", async function () {
    const extra = bytes("same timings");
    const a = await K.mix(20000, extra, web);
    const b = await K.mix(20000, extra, web);
    assert.ok(a.mixed && b.mixed);
    assert.strictEqual(a.bytes.length, 20000);
    assert.notStrictEqual(K.hex(a.bytes), K.hex(b.bytes));
    const plain = await K.mix(16, extra, { getRandomValues: web.getRandomValues.bind(web) });
    assert.strictEqual(plain.mixed, false);
});

check("the pool integers stay in range and fall back when the pool is used up", function () {
    const draw = K.poolInt(new Uint8Array([0, 0, 0, 7, 255, 255, 255, 255, 0, 0, 0, 12]), function () { return 3; });
    assert.strictEqual(draw(10), 7);
    assert.strictEqual(draw(10), 2, "a value above the unbiased limit is skipped");
    assert.strictEqual(draw(10), 3);
});

check("without WebCrypto key generation is simulated and says so", async function () {
    const m = await K.sshGenerate("ed25519", { getRandomValues: web.getRandomValues.bind(web) });
    assert.strictEqual(m.simulated, true);
    assert.ok(K.sshPublicLine(m, "demo@example.org").indexOf("ssh-ed25519 AAAA") === 0);
    assert.ok(K.sshPrivateText(m, "x").indexOf("simulated placeholder") > 0);
});

const keygen = run("ssh-keygen", ["-?"]).error === undefined;
K.SSH.forEach(function (info) {
    check("SSH " + info.name + ": public line, OpenSSH private key and SHA256 fingerprint" + (keygen ? " (checked by ssh-keygen)" : ""), async function () {
        const m = await K.sshGenerate(info.id, web);
        assert.strictEqual(m.simulated, false);
        const line = K.sshPublicLine(m, "demo@laptop.example");
        const secret = K.sshPrivateText(m, "demo@laptop.example");
        const print = await K.sshFingerprint(m, web);
        assert.ok(line.indexOf(info.wire + " AAAA") === 0 && / demo@laptop\.example$/.test(line));
        assert.ok(/^SHA256:[A-Za-z0-9+/]{43}$/.test(print), print);
        assert.ok(secret.indexOf("-----BEGIN OPENSSH PRIVATE KEY-----\n") === 0);
        if (keygen) {
            const dir = fs.mkdtempSync(path.join(os.tmpdir(), "xn-keys-"));
            const file = path.join(dir, "key");
            try {
                fs.writeFileSync(file, secret, { mode: 0o600 });
                const out = run("ssh-keygen", ["-y", "-f", file, "-P", ""], { encoding: "utf8" });
                assert.strictEqual(out.status, 0, out.stderr);
                assert.strictEqual(out.stdout.trim().split(" ").slice(0, 2).join(" "), line.split(" ").slice(0, 2).join(" "));
                fs.writeFileSync(file + ".pub", line + "\n");
                const listed = run("ssh-keygen", ["-l", "-f", file + ".pub"], { encoding: "utf8" });
                assert.ok(listed.stdout.indexOf(print) >= 0, listed.stdout + listed.stderr);
            } finally { fs.rmSync(dir, { recursive: true, force: true }); }
        }
        K.sshWipe(m);
        assert.ok(m.pub.every(function (b) { return b === 0; }));
    });
});

(async function () {
    for (const [name, fn] of tests) {
        try { await fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
    }
})();
