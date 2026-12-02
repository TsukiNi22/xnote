/* Shared archive export dialog (js/core/06c-archive.js): the zip writer, the estimates and the dialog in the DOM stub.
   node poc/tests/archive.test.js */
"use strict";

const assert = require("assert");
const env = require("./boot.js")({ lang: "en" });
const XN = env.XN;
const A = XN.archive;

function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}
function open(extra) {
    return XN.ui.archiveExport(Object.assign({ fileName: "demo", sensitive: false, items: [{ id: "a", label: "Alpha", size: 4000 }, { id: "b", label: "Beta", data: "hello", clear: true }] }, extra || {}));
}
const input = function (dlg, label) { return env.all("input", dlg.el).filter(function (i) { return i.getAttribute("aria-label") === label; })[0]; };
const exportButton = function (dlg) { return env.all("button", dlg.el).filter(function (b) { return b.textContent === "Export"; })[0]; };

check("crc32: the reference value", function () {
    assert.strictEqual(A.crc32(new TextEncoder().encode("123456789")), 0xcbf43926);
});
check("zip: signatures, entry count, stored content", function () {
    const z = A.zip([{ path: "a.txt", data: A.bytes("abc") }, { path: "dir/b.txt", data: A.bytes("") }]);
    const view = Buffer.from(z);
    assert.strictEqual(view.readUInt32LE(0), 0x04034b50);
    assert.strictEqual(view.readUInt32LE(view.length - 22), 0x06054b50);
    assert.strictEqual(view.readUInt16LE(view.length - 22 + 10), 2);
    assert.strictEqual(view.readUInt32LE(view.readUInt32LE(view.length - 22 + 16)), 0x02014b50);
    assert.ok(view.includes("abc") && view.includes("dir/b.txt"));
});
check("names and estimates", function () {
    assert.strictEqual(A.outName("a/b:c", "zip", false), "a-b-c.zip");
    assert.strictEqual(A.outName("x.tar.gz", "tar.gz", true), "x.tar.gz.enc");
    assert.strictEqual(A.outName("  ", "7z", true), "export.7z");
    assert.strictEqual(A.estimate(1000, 0, "zip", 0), 1000);
    assert.ok(A.estimate(1000, 0, "7z", 9) < A.estimate(1000, 0, "zip", 9));
    assert.ok(A.estimate(1000, 0, "zip", 9) < A.estimate(1000, 0, "zip", 1));
});
check("dialog: no password = unencrypted, downloadable zip, summary", function () {
    let done = null;
    const dlg = open({ onDone: function (r) { done = r; } });
    assert.ok(env.text(dlg.el).indexOf("not encrypted") >= 0);
    exportButton(dlg).click();
    assert.ok(done && done.cipher === null && done.downloadable && done.name === "demo.zip", JSON.stringify(done));
    assert.strictEqual(done.size, 4005);
    assert.deepStrictEqual(dlg.result(), done);
    assert.ok(env.text(dlg.el).indexOf("Download .zip") >= 0);
    dlg.close();
});
check("dialog: a password means AES-256 and must be repeated", function () {
    let done = null;
    const dlg = open({ onDone: function (r) { done = r; } });
    const pw = input(dlg, "Password");
    env.type(pw, "Demo-Only-Arch1ve!pass");
    assert.ok(exportButton(dlg).disabled, "mismatch blocks");
    env.type(input(dlg, "Repeat the password"), "Demo-Only-Arch1ve!pass");
    assert.ok(!exportButton(dlg).disabled);
    exportButton(dlg).click();
    assert.ok(done.encrypted && done.cipher === "AES-256" && !done.downloadable);
    assert.strictEqual(pw.value, "", "password wiped");
    dlg.close();
});
check("dialog: a sensitive base needs a password for readable items", function () {
    const dlg = open({ sensitive: true });
    assert.ok(exportButton(dlg).disabled);
    const beta = env.all("input[type=checkbox]", dlg.el)[1];
    beta.checked = false;
    beta.dispatchEvent({ type: "change", target: beta });
    assert.ok(!exportButton(dlg).disabled, "without the readable item");
    dlg.close();
});
check("dialog: the confirm guard runs before the export", function () {
    let go = null;
    const dlg = open({ confirm: function (r, proceed) { go = proceed; } });
    exportButton(dlg).click();
    assert.strictEqual(dlg.result(), null);
    go();
    assert.strictEqual(dlg.result().count, 2);
    dlg.close();
});
