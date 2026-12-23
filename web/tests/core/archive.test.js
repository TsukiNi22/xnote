/* Shared archive export dialog (js/core/ui/06c-archive.js): the zip writer, the estimates and the dialog in the DOM stub.
   node web/tests/core/archive.test.js */
"use strict";

const assert = require("assert");
const env = require("../boot.js")({ lang: "en" });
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

/* ---------- data formats and the plain file ---------- */
const KINDS = [{ id: "csv", label: "CSV", ext: "csv", real: true, warn: "Readable by anyone." }, { id: "box", label: "Box", ext: "box", encrypted: true }];
function openKinds(extra) {
    return open(Object.assign({ formats: KINDS, items: function (kind) {
        return [{ id: "data", label: "Data " + kind, required: true, clear: kind === "csv", path: "data." + kind, data: function (k) { return "title\n" + k + "\n"; } },
            { id: "more", label: "More", checked: false, data: "x" }];
    } }, extra || {}));
}
const radio = function (dlg, name, value) { return env.all("input[type=radio]", dlg.el).filter(function (r) { return r.getAttribute("name") === name && r.value === value; })[0]; };
const pick = function (dlg, name, value) { const r = radio(dlg, name, value); r.dispatchEvent({ type: "change", target: r }); };
const tick = function (dlg, index, on) { const b = env.all("input[type=checkbox]", dlg.el)[index]; b.checked = on; b.dispatchEvent({ type: "change", target: b }); };

check("plain file: names, sizes and types", function () {
    assert.strictEqual(A.outName("vault", "file", false, "csv"), "vault.csv");
    assert.strictEqual(A.outName("vault.csv", "file", true, "csv"), "vault.csv.enc");
    assert.strictEqual(A.estimate(1000, 3, "file", 9), 1000);
    assert.strictEqual(["a.csv", "a.json", "a.md", "a.html", "a.zip", "a.kdbx"].map(function (n) { return A.mime(n); }).join(), "text/csv,application/json,text/markdown,text/html,application/zip,application/octet-stream");
    assert.strictEqual(A.FORMATS.map(function (f) { return f.id; }).join(), "zip,7z,tar.gz,tar.zst");
});
check("data formats: a real format is downloaded as one plain file", function () {
    const blobs = [];
    /* the test vm has no Blob nor URL: record what the download builds */
    env.window.Blob = function Blob(parts, o) { this.size = parts[0].length; this.type = o.type; };
    env.window.URL = { createObjectURL: function (blob) { blobs.push(blob); return "blob:demo"; }, revokeObjectURL: function () {} };
    {
        const dlg = openKinds({ format: "file" });
        assert.ok(env.text(dlg.el).indexOf("Readable by anyone.") >= 0 && env.text(dlg.el).indexOf("Simulated") >= 0);
        assert.ok(env.text(dlg.el).indexOf("the file is not encrypted") >= 0);
        exportButton(dlg).click();
        const r = dlg.result();
        assert.ok(r.name === "demo.csv" && r.container === "file" && r.dataFormat === "csv" && r.downloadable && r.readable && !r.fallback && r.level === 0, JSON.stringify(r));
        env.click("Download .csv", dlg.el);
        assert.strictEqual(blobs.length, 1);
        assert.strictEqual(blobs[0].type, "text/csv");
        assert.strictEqual(blobs[0].size, "title\ncsv\n".length);
        dlg.close();
    }
});
check("data formats: changing the format rebuilds the list, a simulated one is not downloaded", function () {
    const dlg = openKinds({ format: "file" });
    tick(dlg, 1, true);
    pick(dlg, "arc-data", "box");
    assert.ok(env.text(dlg.el).indexOf("Data box") >= 0);
    assert.ok(env.all("input[type=checkbox]", dlg.el)[1].checked, "the checked state is kept");
    tick(dlg, 1, false);
    assert.ok(env.text(dlg.el).indexOf("encryption of its own format") >= 0);
    exportButton(dlg).click();
    assert.ok(dlg.result().name === "demo.box" && !dlg.result().downloadable);
    assert.ok(env.text(dlg.el).indexOf("Download") < 0);
    dlg.close();
});
check("plain file: several checked items fall back to a zip", function () {
    const dlg = openKinds({ format: "file" });
    const note = env.one(".arc-fallback", dlg.el);
    const plain = radio(dlg, "arc-format", "file");
    assert.ok(note.hidden && !plain.parentNode.hidden);
    tick(dlg, 1, true);
    assert.ok(!note.hidden && plain.parentNode.hidden, "plain file is not offered for two items");
    assert.ok(radio(dlg, "arc-format", "zip").checked);
    tick(dlg, 1, false);
    assert.ok(note.hidden && !plain.parentNode.hidden && plain.checked, "back to one item: the choice returns");
    tick(dlg, 1, true);
    exportButton(dlg).click();
    const r = dlg.result();
    assert.ok(r.name === "demo.zip" && r.container === "zip" && r.format === "zip" && r.fallback && r.downloadable, JSON.stringify(r));
    dlg.close();
});
check("plain file: encrypted is simulated, and a sensitive base needs the password", function () {
    const dlg = openKinds({ format: "file", sensitive: true });
    assert.ok(exportButton(dlg).disabled);
    env.type(input(dlg, "Password"), "Demo-Only-Arch1ve!pass");
    env.type(input(dlg, "Repeat the password"), "Demo-Only-Arch1ve!pass");
    exportButton(dlg).click();
    const r = dlg.result();
    assert.ok(r.name === "demo.csv.enc" && r.encrypted && !r.readable && !r.downloadable, JSON.stringify(r));
    dlg.close();
});
check("older callers: a list of strings stays the container list", function () {
    const dlg = open({ formats: ["zip", "7z"] });
    assert.strictEqual(env.all("input[type=radio]", dlg.el).map(function (r) { return r.value; }).join(), "zip,7z");
    dlg.close();
    const all = open({});
    assert.ok(radio(all, "arc-format", "file"), "plain file offered by default");
    assert.ok(env.text(all.el).indexOf("Data format") < 0);
    all.close();
});
check("a chosen format locks the dialog: one read-only line, no format radios", function () {
    const dlg = openKinds({ dataFormat: "csv" });
    const names = function (d) { return env.all("input[type=radio]", d.el).map(function (r) { return r.getAttribute("name"); }); };
    assert.strictEqual(names(dlg).indexOf("arc-data"), -1);
    const line = env.one(".arc-locked", dlg.el);
    assert.strictEqual(line.getAttribute("data-format"), "csv");
    assert.ok(env.text(line).indexOf("Format:") >= 0 && env.text(line).indexOf("CSV") >= 0 && env.text(line).indexOf("Readable") >= 0);
    assert.ok(env.text(dlg.el).indexOf("Readable by anyone.") >= 0, "the warning stays");
    exportButton(dlg).click();
    assert.strictEqual(dlg.result().dataFormat, "csv");
    dlg.close();
    const only = openKinds({ formats: [KINDS[1]] });
    assert.ok(names(only).indexOf("arc-data") < 0 && env.one(".arc-locked", only.el), "a single format is not a choice");
    assert.ok(env.one(".arc-kind-warn", only.el).hidden);
    only.close();
    const free = openKinds({ dataFormat: "unknown" });
    assert.ok(names(free).indexOf("arc-data") >= 0 && !env.one(".arc-locked", free.el), "nothing chosen: the list");
    free.close();
});
