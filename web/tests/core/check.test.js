/* xnote POC - static checks, no browser needed: node --test web/tests/core/check.test.js
   1. every JS file parses (syntax);
   2. every string file is loaded in a stub and EN / FR are compared (same keys, same {placeholders});
   3. every literal key used by XN.t("...") / titleKey / XN.tn("...") exists in EN and FR (dynamic prefixes: at least one key);
   4. every index.html script / stylesheet exists, and every file of js/ and css/ is referenced.
   Exit code 0 = ok, 1 = problems (listed). */
"use strict";

const fs = require("fs");
const path = require("path");
const vm = require("vm");

const ROOT = path.resolve(__dirname, "..", "..");
const problems = [];

function walk(dir, out) {
    fs.readdirSync(dir, { withFileTypes: true }).forEach(function (d) {
        const p = path.join(dir, d.name);
        if (d.isDirectory()) { walk(p, out); } else { out.push(p); }
    });
    return out;
}
const rel = function (p) { return path.relative(ROOT, p); };
const jsFiles = walk(path.join(ROOT, "js"), []).concat(walk(path.join(ROOT, "demo"), [])).filter(function (p) { return p.endsWith(".js"); }).sort();
const cssFiles = walk(path.join(ROOT, "css"), []).filter(function (p) { return p.endsWith(".css"); }).sort();

/* 1. syntax */
jsFiles.concat([path.join(ROOT, "tests", "check.test.js"), path.join(ROOT, "tests", "search.test.js")]).forEach(function (file) {
    try { new vm.Script(fs.readFileSync(file, "utf8"), { filename: file }); } catch (e) { problems.push("syntax " + rel(file) + ": " + e.message); }
});

/* 2. strings: run every file that registers strings inside a stub */
const dict = { en: {}, fr: {} };
const noop = function () { return noop; };
const makeStub = function () { return { i18n: { register: function (o) { ["en", "fr"].forEach(function (l) { Object.assign(dict[l], o[l] || {}); }); } }, data: { register: noop }, search: { register: noop }, modes: { register: noop }, views: { register: noop }, pocbar: { register: noop } }; };
jsFiles.forEach(function (file) {
    const src = fs.readFileSync(file, "utf8");
    if (src.indexOf("i18n.register") < 0 || file.endsWith("01-i18n.js")) { return; }
    const sandbox = { window: { XN: makeStub() }, console: console };
    try { vm.runInNewContext(src, sandbox, { filename: file }); } catch (e) { if (!/is not a function|Cannot read/.test(e.message)) { problems.push("load " + rel(file) + ": " + e.message); } }
});
const holders = function (s) { return (String(s).match(/\{[a-z_]+\}/g) || []).sort().join(","); };
Object.keys(dict.en).forEach(function (k) {
    if (!(k in dict.fr)) { problems.push("missing FR: " + k); } else if (holders(dict.en[k]) !== holders(dict.fr[k])) { problems.push("placeholders differ EN/FR: " + k); }
});
Object.keys(dict.fr).forEach(function (k) { if (!(k in dict.en)) { problems.push("missing EN: " + k); } });

/* 3. used keys */
const all = Object.keys(dict.en);
jsFiles.forEach(function (file) {
    const src = fs.readFileSync(file, "utf8");
    let m;
    const lit = /(?:XN\.tn?\(\s*|titleKey:\s*)"([a-z][a-z0-9_.-]*\.[a-zA-Z0-9_.-]*)"/g;
    while ((m = lit.exec(src))) {
        const key = m[1];
        if (/[._]$/.test(key)) { if (!all.some(function (k) { return k.indexOf(key) === 0; })) { problems.push("no key under prefix " + key + " (" + rel(file) + ")"); } } else if (!(key in dict.en)) { problems.push("unknown key " + key + " (" + rel(file) + ")"); }
    }
    const dyn = /XN\.tn?\(\s*"([a-z][a-z0-9_.]*[._])"\s*\+/g;
    while ((m = dyn.exec(src))) { if (!all.some(function (k) { return k.indexOf(m[1]) === 0; })) { problems.push("no key under prefix " + m[1] + " (" + rel(file) + ")"); } }
});

/* 4. index.html */
const html = fs.readFileSync(path.join(ROOT, "index.html"), "utf8");
const refs = [];
html.replace(/(?:src|href)="((?:js|css|demo)\/[^"]+)"/g, function (_, p) { refs.push(p); return _; });
refs.forEach(function (p) { if (!fs.existsSync(path.join(ROOT, p))) { problems.push("index.html references a missing file: " + p); } });
jsFiles.concat(cssFiles).forEach(function (file) { if (refs.indexOf(rel(file).split(path.sep).join("/")) < 0) { problems.push("not referenced by index.html: " + rel(file)); } });

if (problems.length) {
    process.stderr.write("check.test.js: " + problems.length + " problem(s)\n" + problems.map(function (p) { return "  - " + p; }).join("\n") + "\n");
    process.exit(1);
}
process.stdout.write("check.test.js ok: " + jsFiles.length + " js, " + cssFiles.length + " css, " + all.length + " strings (EN = FR)\n");
