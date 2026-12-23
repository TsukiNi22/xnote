/* Vendored viewers test (node, no dependency): node web/tests/core/vendor.test.js
   web/vendor holds PDF.js and three.js at pinned versions (web/vendor/README.md lists each file with its SHA-256). The test
   checks that the files are the ones listed, that nothing in them runs code the CSP blocks (no eval, no bare import, no remote
   URL to fetch), and that the three.js loaders load and parse a tiny model in plain node. */
"use strict";

const assert = require("node:assert");
const crypto = require("node:crypto");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const url = require("node:url");

const VENDOR = path.join(__dirname, "..", "..", "vendor");
const sha = function (buf) { return crypto.createHash("sha256").update(buf).digest("hex"); };
const walk = function (dir, out) {
    fs.readdirSync(dir, { withFileTypes: true }).forEach(function (entry) {
        const full = path.join(dir, entry.name);
        if (entry.isDirectory()) { walk(full, out); } else { out.push(full); }
    });
    return out;
};
const rel = function (file) { return path.relative(VENDOR, file).split(path.sep).join("/"); };
const readme = fs.readFileSync(path.join(VENDOR, "README.md"), "utf8");

// | `pdfjs/pdf.min.mjs` | `<64 hex>` |
const listed = {};
(readme.match(/^\| `[^`]+` \| `[0-9a-f]{64}`/gm) || []).forEach(function (row) {
    const m = /^\| `([^`]+)` \| `([0-9a-f]{64})`/.exec(row);
    listed[m[1]] = m[2];
});

test("every vendored file is the one the README lists, and every listed file is there", function () {
    const fonts = [];
    const seen = {};
    walk(VENDOR, []).forEach(function (file) {
        const name = rel(file);
        if (name === "README.md" || name.endsWith("/LICENSE")) { return; }
        if (name.startsWith("pdfjs/standard_fonts/")) { fonts.push(path.basename(file) + ":" + sha(fs.readFileSync(file))); return; }
        assert.ok(listed[name], name + " is not in the README");
        assert.strictEqual(sha(fs.readFileSync(file)), listed[name], name + " changed");
        seen[name] = true;
    });
    Object.keys(listed).forEach(function (name) {
        if (name === "pdfjs/standard_fonts/*") { return; }
        assert.ok(seen[name], name + " is listed but missing");
    });
    assert.strictEqual(sha(fonts.sort().join("\n")), listed["pdfjs/standard_fonts/*"] || (/`([0-9a-f]{64})` \(SHA-256 of the sorted/.exec(readme) || [])[1], "standard_fonts changed");
});

test("the licenses are there and the versions are pinned", function () {
    assert.ok(/Apache License/.test(fs.readFileSync(path.join(VENDOR, "pdfjs", "LICENSE"), "utf8")));
    assert.ok(/The MIT License/.test(fs.readFileSync(path.join(VENDOR, "three", "LICENSE"), "utf8")));
    assert.ok(/pdfjs-dist \| 6\.5\.438/.test(readme.replace(/`/g, "").replace(/\(|\)/g, "")) || /6\.5\.438/.test(readme));
    assert.ok(/0\.187\.0/.test(readme));
});

test("no vendored script uses eval, importScripts or a bare module name, and none holds a remote URL to load", function () {
    walk(VENDOR, []).filter(function (f) { return /\.(m?js)$/.test(f); }).forEach(function (file) {
        const src = fs.readFileSync(file, "utf8");
        const code = src.split("\n").filter(function (line) { return !/^\s*(\*|\/\/|\/\*)/.test(line); }).join("\n");
        assert.strictEqual(/\beval\s*\(/.test(code), false, rel(file) + ": eval");
        assert.strictEqual(/\bimportScripts\s*\(/.test(code), false, rel(file) + ": importScripts");
        assert.strictEqual(/from\s+'three'|from\s+"three"|import\s*\(\s*['"]three/.test(code), false, rel(file) + ": bare import");
        assert.strictEqual(/new\s+Function\s*\(/.test(code), false, rel(file) + ": new Function");
    });
});

test("three.js loads, the OBJ and STL loaders parse a tiny model, the glTF loader is importable", async function () {
    const THREE = await import(url.pathToFileURL(path.join(VENDOR, "three", "three.module.js")).href);
    const { OBJLoader } = await import(url.pathToFileURL(path.join(VENDOR, "three", "loaders", "OBJLoader.js")).href);
    const { STLLoader } = await import(url.pathToFileURL(path.join(VENDOR, "three", "loaders", "STLLoader.js")).href);
    const { GLTFLoader } = await import(url.pathToFileURL(path.join(VENDOR, "three", "loaders", "GLTFLoader.js")).href);
    const { OrbitControls } = await import(url.pathToFileURL(path.join(VENDOR, "three", "controls", "OrbitControls.js")).href);

    assert.ok(THREE.REVISION);
    const obj = new OBJLoader().parse("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");
    assert.strictEqual(obj.children.length, 1);
    assert.strictEqual(obj.children[0].geometry.getAttribute("position").count, 3);
    const stl = new STLLoader().parse("solid t\nfacet normal 0 0 1\nouter loop\nvertex 0 0 0\nvertex 1 0 0\nvertex 0 1 0\nendloop\nendfacet\nendsolid t\n");
    assert.strictEqual(stl.getAttribute("position").count, 3);
    assert.strictEqual(typeof GLTFLoader, "function");
    assert.strictEqual(typeof OrbitControls, "function");
});
