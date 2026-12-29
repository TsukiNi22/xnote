// Screenshots of every page of the demo at phone, desktop and wide sizes, and a layout report:
// node web/tests/firefox-shots.mjs <abs path of web/> <abs output folder>
// With a third path, the built app: no demo data, its first start and empty pages (phone and desktop), on a new empty folder.
// Own Firefox instance (headless, WebDriver BiDi) and own server or app, both ended by this script. Run on a CI runner.
import http from "node:http";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { spawn } from "node:child_process";

const ROOT = process.argv[2];
const OUT = process.argv[3];
const BIN = process.argv[4];
const HP = 18473, BP = 18474;
const MIME = { ".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".json": "application/json", ".svg": "image/svg+xml" };

const VIEWS = [
    { name: "phone-light-en", width: 390, height: 844, theme: "light", lang: "en" },
    { name: "phone-dark-fr", width: 390, height: 844, theme: "dark", lang: "fr" },
    { name: "desk-light-fr", width: 1280, height: 800, theme: "light", lang: "fr" },
    { name: "desk-dark-en", width: 1280, height: 800, theme: "dark", lang: "en" },
    { name: "wide-light-en", width: 2560, height: 1300, theme: "light", lang: "en" },
];

const ROUTES = [
    "app", "app/bases", "app/install", "app/setup", "app/demo/", "app/settings/", "app/settings/mcp/setup", "app/transfer/", "app/migration/",
    "notebook", "notebook/journal", "notebook/tasks", "notebook/calendar", "notebook/wiki", "notebook/snippets", "notebook/bookmarks",
    "notebook/media", "notebook/tables", "notebook/graph", "notebook/web",
    "profiler/entities", "profiler/graph", "profiler/timeline", "profiler/lookups", "profiler/text", "profiler/tools", "profiler/web", "profiler/answer", "profiler/export",
    "vault/home", "vault/entries", "vault/generator", "vault/totp", "vault/leaks", "vault/audit", "vault/security", "vault/transfer",
];

// What a page is checked for, run in the page
const REPORT = `
    const bad = [];
    const width = window.innerWidth;
    const doc = document.documentElement;
    if (doc.scrollWidth > width + 1) { bad.push("page scrolls sideways: " + doc.scrollWidth + " > " + width); }
    const clipped = (el) => { for (let p = el.parentElement; p; p = p.parentElement) { const o = getComputedStyle(p).overflowX; if (o === "auto" || o === "scroll" || o === "hidden" || o === "clip") { return true; } } return false; };
    const label = (el) => (el.tagName.toLowerCase() + "." + String(el.className && el.className.baseVal === undefined ? el.className : "").trim().split(/\\s+/).join(".") + " '" + (el.textContent || "").trim().slice(0, 30) + "'");
    const seen = new Set();
    document.querySelectorAll("body *").forEach((el) => {
        const r = el.getBoundingClientRect();
        const style = getComputedStyle(el);
        if (!r.width || !r.height || style.visibility === "hidden" || style.display === "none") { return; }
        if (r.right > width + 1 && r.left < width && !clipped(el) && style.position !== "fixed") { seen.add("out of the screen: " + label(el) + " right=" + Math.round(r.right)); }
        const control = el.matches("button, a[href], input:not([type=hidden]), select, textarea, [role=button]");
        if (!control) { return; }
        const name = (el.getAttribute("aria-label") || el.getAttribute("title") || el.textContent || el.getAttribute("placeholder") || "").trim();
        const labelled = el.id && document.querySelector('label[for="' + el.id + '"]') || el.closest("label") || el.getAttribute("aria-labelledby");
        if (!name && !labelled) { seen.add("control without a name: " + label(el) + " type=" + el.type + " key=" + el.getAttribute("data-fk") + " in " + el.parentElement.className); }
        if (width < 500 && r.right > 0 && r.left < width && (r.width < 24 || r.height < 24) && style.pointerEvents !== "none" && !(el.tagName === "A" && style.display === "inline")) { seen.add("small touch target " + Math.round(r.width) + "x" + Math.round(r.height) + ": " + label(el)); }
        if (el.scrollWidth > el.clientWidth + 2 && style.overflowX === "hidden" && style.textOverflow !== "ellipsis" && el.matches("button, a")) { seen.add("cut label: " + label(el)); }
    });
    const keys = (document.body.innerText.match(/(?<![\\w./@-])(nb|app|vault|prof|store|inst|web|ui)\\.[a-z_]+(\\.[a-z_]+)*(?![\\w@-])/g) || []).filter((k) => !/example/.test(k));
    keys.forEach((k) => seen.add("untranslated key: " + k));
    return bad.concat(Array.from(seen).slice(0, 80));
`;

const server = http.createServer((req, res) => {
    const url = new URL(req.url, "http://x");
    const file = path.join(ROOT, decodeURIComponent(url.pathname === "/" ? "/index.html" : url.pathname));
    if (!file.startsWith(ROOT) || !fs.existsSync(file) || fs.statSync(file).isDirectory()) { res.writeHead(404); res.end("no"); return; }
    res.writeHead(200, { "Content-Type": MIME[path.extname(file)] || "application/octet-stream", "Cache-Control": "no-store" });
    fs.createReadStream(file).pipe(res);
}).listen(HP, "127.0.0.1");

// The built app on a new empty folder: only this process is ever ended
const folder = BIN ? fs.mkdtempSync(path.join(os.tmpdir(), "xnote-empty-")) : null;
const app = BIN ? spawn(BIN, [folder, "--no-window", "--port", "0", "--web-dir", ROOT], { stdio: ["ignore", "pipe", "inherit"] }) : null;
const launch = BIN ? await new Promise((ok, no) => {
    let out = "";
    const timer = setTimeout(() => no(new Error("no launch address")), 30000);
    app.stdout.on("data", (d) => { out += d.toString(); const m = /(http:\/\/127\.0\.0\.1:\d+\/\S*)/.exec(out); if (m) { clearTimeout(timer); ok(m[1]); } });
}) : null;
const page = BIN ? new URL(launch).origin + "/?" : "http://127.0.0.1:" + HP + "/index.html?api=fake&";

const profile = fs.mkdtempSync(path.join(os.tmpdir(), "xnote-shots-"));
fs.writeFileSync(path.join(profile, "user.js"), 'user_pref("remote.active-protocols", 1);\nuser_pref("browser.shell.checkDefaultBrowser", false);\nuser_pref("datareporting.policy.dataSubmissionEnabled", false);\n');
const ff = spawn("firefox", ["--headless", "--no-remote", "--profile", profile, "--remote-debugging-port", String(BP), "about:blank"], { stdio: "ignore" });

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
async function connect() {
    for (let i = 0; i < 120; i += 1) {
        try { const ws = new WebSocket("ws://127.0.0.1:" + BP + "/session"); await new Promise((ok, no) => { ws.onopen = ok; ws.onerror = no; }); return ws; } catch (e) { await sleep(500); }
    }
    throw new Error("firefox did not open BiDi");
}

const ws = await connect();
let id = 0;
const pending = new Map();
let logs = [];
ws.onmessage = (m) => {
    const msg = JSON.parse(m.data);
    if (msg.id && pending.has(msg.id)) { const p = pending.get(msg.id); pending.delete(msg.id); msg.type === "error" ? p.no(new Error(msg.error + ": " + msg.message)) : p.ok(msg.result); }
    else if (msg.method === "log.entryAdded" && msg.params.level === "error") { logs.push(msg.params.text); }
};
const send = (method, params = {}) => new Promise((ok, no) => { id += 1; pending.set(id, { ok, no }); ws.send(JSON.stringify({ id, method, params })); });
await send("session.new", { capabilities: {} });
await send("session.subscribe", { events: ["log.entryAdded"] });
const context = (await send("browsingContext.getTree", {})).contexts[0].context;

async function js(body) {
    const r = await send("script.evaluate", { expression: "(async () => { try { return JSON.stringify(await (async () => {" + body + "})()); } catch (e) { return JSON.stringify({ error: String(e && e.stack || e) }); } })()", target: { context }, awaitPromise: true, resultOwnership: "none" });
    if (r.type === "exception") { throw new Error(JSON.stringify(r.exceptionDetails)); }
    return r.result.value === undefined ? null : JSON.parse(r.result.value);
}

const report = [];
async function shot(view, name) {
    await sleep(350);
    const found = await js(REPORT);
    const image = await send("browsingContext.captureScreenshot", { context, origin: "viewport" });
    fs.writeFileSync(path.join(OUT, view.name, name + ".png"), Buffer.from(image.data, "base64"));
    const errors = logs.splice(0);
    for (const line of [].concat(found && found.error ? [found.error] : found, errors.map((e) => "console: " + e))) { report.push(view.name + " " + name + " | " + String(line).slice(0, 200)); }
}

if (BIN) { await send("browsingContext.navigate", { context, url: launch, wait: "complete" }); } // the ticket becomes the cookie
for (const view of BIN ? VIEWS.filter((v) => v.name === "phone-light-en" || v.name === "desk-light-fr") : VIEWS) {
    fs.mkdirSync(path.join(OUT, view.name), { recursive: true });
    await send("browsingContext.setViewport", { context, viewport: { width: view.width, height: view.height } });
    await send("browsingContext.navigate", { context, url: "about:blank", wait: "complete" });
    logs = [];
    await send("browsingContext.navigate", { context, url: page + "lang=" + view.lang + "&theme=" + view.theme, wait: "complete" });
    await sleep(1500);
    for (const route of ROUTES) {
        await js("location.hash = '#/" + route + "'; return true;");
        await shot(view, route.replace(/\/$/, "").replace(/\//g, "-"));
    }
    if (BIN) { continue; }
    // Long texts and many items: the lists must keep their shape
    await js(`
        const nb = XN.data.get("notebook");
        const long = "Averyveryveryveryveryveryveryveryveryveryveryveryverylongwordwithoutanyspace and then a long sentence that goes on and on to see how the line wraps or is cut";
        ["pages", "tasks", "bookmarks", "snippets"].forEach((kind) => {
            const list = nb && nb[kind];
            if (!list || !list.length) { return; }
            const copy = JSON.parse(JSON.stringify(list[0]));
            copy.id = "long-" + kind; copy.title = long; copy.name = long; copy.text = long;
            list.unshift(copy);
        });
        return true;`);
    for (const route of ["notebook", "notebook/wiki", "notebook/tasks", "notebook/bookmarks", "notebook/snippets"]) {
        await js("location.hash = '#/app'; return true;");
        await sleep(100);
        await js("location.hash = '#/" + route + "'; return true;");
        await shot(view, "long-" + route.replace(/\//g, "-"));
    }
}

fs.writeFileSync(path.join(OUT, "report.txt"), report.join("\n") + "\n");
console.log(report.join("\n"));
console.log(report.length + " findings");
try { ff.kill("SIGTERM"); } catch (e) { /* ended */ }
server.close();
if (app) { app.kill("SIGTERM"); }
setTimeout(() => { fs.rmSync(profile, { recursive: true, force: true }); process.exit(0); }, 1000);
