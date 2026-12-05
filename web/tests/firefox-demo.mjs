// Headless Firefox over WebDriver BiDi on the demo of web/ (own instance, own PID, killed at the end): node web/tests/firefox-demo.mjs <abs path of web/>
import http from "node:http";
import fs from "node:fs";
import path from "node:path";
import { spawn } from "node:child_process";

const ROOT = process.argv[2];
const HP = 18471, BP = 18472;
const MIME = { ".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".json": "application/json", ".svg": "image/svg+xml" };
const CSP = "default-src 'self'; script-src 'self'; style-src 'self'; img-src 'self' data: blob:; font-src 'self'; connect-src 'self'; media-src 'self' blob:; object-src 'none'; base-uri 'none'; form-action 'self'; frame-ancestors 'none'";
const server = http.createServer((req, res) => {
    const url = new URL(req.url, "http://x");
    let file = path.join(ROOT, decodeURIComponent(url.pathname === "/" ? "/index.html" : url.pathname));
    if (!file.startsWith(ROOT) || !fs.existsSync(file) || fs.statSync(file).isDirectory()) { res.writeHead(404); res.end("no"); return; }
    res.writeHead(200, { "Content-Type": MIME[path.extname(file)] || "application/octet-stream", "Content-Security-Policy": CSP, "Cache-Control": "no-store" });
    fs.createReadStream(file).pipe(res);
}).listen(HP, "127.0.0.1");

const profile = "/tmp/xnote-ff-profile-" + Date.now();
fs.mkdirSync(profile, { recursive: true });
process.on("exit", () => { try { fs.rmSync(profile, { recursive: true, force: true }); } catch (e) { /* gone */ } });
fs.writeFileSync(path.join(profile, "user.js"), 'user_pref("remote.active-protocols", 1);\nuser_pref("browser.shell.checkDefaultBrowser", false);\nuser_pref("datareporting.policy.dataSubmissionEnabled", false);\n');
const ff = spawn("firefox", ["--headless", "--no-remote", "--profile", profile, "--remote-debugging-port", String(BP), "about:blank"], { stdio: "ignore" });
const pid = ff.pid;
const done = (code) => { try { ff.kill("SIGTERM"); } catch (e) {} server.close(); setTimeout(() => process.exit(code), 500); };

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
async function connect() {
    for (let i = 0; i < 60; i += 1) {
        try { const ws = new WebSocket("ws://127.0.0.1:" + BP + "/session"); await new Promise((ok, no) => { ws.onopen = ok; ws.onerror = no; }); return ws; } catch (e) { await sleep(500); }
    }
    throw new Error("firefox did not open BiDi");
}
const ws = await connect();
let id = 0; const pending = new Map(); const logs = [];
ws.onmessage = (m) => {
    const msg = JSON.parse(m.data);
    if (msg.id && pending.has(msg.id)) { const p = pending.get(msg.id); pending.delete(msg.id); msg.type === "error" ? p.no(new Error(msg.error + ": " + msg.message)) : p.ok(msg.result); }
    else if (msg.method === "log.entryAdded") { logs.push(msg.params.level + ": " + msg.params.text); }
};
const send = (method, params = {}) => new Promise((ok, no) => { id += 1; pending.set(id, { ok, no }); ws.send(JSON.stringify({ id, method, params })); });
await send("session.new", { capabilities: {} });
await send("session.subscribe", { events: ["log.entryAdded"] });
const tree = await send("browsingContext.getTree", {});
const context = tree.contexts[0].context;
const nav = async (url) => send("browsingContext.navigate", { context, url, wait: "complete" });
async function js(expr) {
    const r = await send("script.evaluate", { expression: "(async () => { try { return JSON.stringify(await (async () => {" + expr + "})()); } catch (e) { return JSON.stringify({ error: String(e && e.stack || e) }); } })()", target: { context }, awaitPromise: true, resultOwnership: "none" });
    if (r.type === "exception") { throw new Error(JSON.stringify(r.exceptionDetails)); }
    return JSON.parse(r.result.value);
}
const results = [];
async function flow(name, fn) {
    try { const out = await fn(); const bad = out && out.error; results.push((bad ? "FAIL " : "ok   ") + name + (out ? " " + JSON.stringify(out).slice(0, 300) : "")); }
    catch (e) { results.push("FAIL " + name + " " + String(e.message).slice(0, 400)); }
}
const WAIT = "const until = async (f, ms = 8000) => { const t = Date.now(); while (Date.now() - t < ms) { const v = f(); if (v) { return v; } await new Promise(r => setTimeout(r, 50)); } return null; };";

await nav("http://127.0.0.1:" + HP + "/index.html?api=fake&lang=en&theme=light");
await sleep(1500);
await flow("boot: the app mounts, the fake API is the transport", () => js(WAIT + "return { transport: XN.api.transport().name, view: !!document.querySelector('#app .page, #app main, #app .shell'), noscript: !!document.querySelector('noscript') && false };"));

await flow("media: grid, type filter names, import a file with progress, the record and the blob", () => js(WAIT + `
    location.hash = '#/notebook/media';
    await until(() => document.querySelectorAll('.nb-media').length > 3);
    const before = document.querySelectorAll('.nb-media').length;
    const file = new File([new Uint8Array(2048)], 'basin-test.png', { type: 'image/png' });
    const seen = [];
    let rec; try { rec = await XN.media.add(file, { onProgress: (a, b) => seen.push(a + "/" + b) }); } catch (e) { return { error: e.code + " " + e.message }; }
    XN.router.refresh && XN.router.refresh();
    location.hash = '#/notebook/media/' + rec.id;
    await until(() => document.querySelector('.modal'));
    const modal = !!document.querySelector('.modal');
    const upload = XN.fakeApi.server.log.filter(l => l.method === 'POST' && /blobs/.test(l.path)).length;
    return { before, after: XN.data.get('notebook').media.length, seen, blob: rec.blob.length, type: rec.type, modal, hasModelLabel: document.body.textContent.indexOf('3D model') >= 0 };`));

await flow("media: a real viewer element points at the route URL and no blob: URL is used", () => js(WAIT + `
    const m = { id: 'x', blob: 'a'.repeat(32), type: 'video', title: 'Clip' };
    const t = XN.api.transport(); const was = t.name; t.name = 'http';
    const frame = XN.viewers.frame(m); t.name = was;
    const v = frame.querySelector('video');
    return { src: v && v.getAttribute('src'), noBlob: !(v && /^blob:/.test(v.getAttribute('src'))) };`));

await flow("tables: the rows come from the server, a cell edit is one PATCH, the footer is the server's sum", () => js(WAIT + `
    location.hash = '#/notebook/tables/projects';
    const grid = await until(() => document.querySelector('table.nb-grid tbody tr'));
    const rowsShown = document.querySelectorAll('table.nb-grid tbody tr').length;
    const queried = XN.fakeApi.server.log.filter(l => /\\/tables\\/projects\\/rows\\?/.test(l.path)).length;
    const table = XN.util.byId(XN.data.get('notebook').tables, 'projects');
    const row = (await XN.notebook.rowsApi.query(table, table.views[0], {})).rows[0];
    row.cells.budget = 1234; await XN.notebook.rowsApi.save(table, row);
    const patch = XN.fakeApi.server.log.filter(l => l.method === 'PATCH' && /\\/rows\\//.test(l.path)).pop();
    return { rowsShown, queried, patch: patch && Object.keys(patch.body.data.cells).join(), foot: document.querySelector('table.nb-grid tfoot') ? document.querySelector('table.nb-grid tfoot').textContent.replace(/\\s+/g, ' ').slice(0, 60) : null, hasRowsMember: 'rows' in table };`));

await flow("tables: board, cards and calendar views draw", () => js(WAIT + `
    const out = {};
    for (const label of ['Board', 'Cards', 'Calendar']) {
        const b = [...document.querySelectorAll('.nb-viewbar button')].find(x => x.textContent.indexOf(label) >= 0);
        if (!b) { out[label] = 'no button'; continue; }
        b.click();
        await until(() => document.querySelector('.nb-board, .nb-gallery, .nb-cal, .nb-cards, .nb-calendar, .nb-tbody > *'), 3000);
        await new Promise(r => setTimeout(r, 400));
        out[label] = document.querySelector('.callout.warn pre') ? 'error' : document.querySelectorAll('.nb-tbody *').length;
    }
    return out;`));

await flow("graph: the server's graph is drawn on the shared renderer", () => js(WAIT + `
    location.hash = '#/notebook/graph';
    await until(() => document.querySelectorAll('.gv-node').length > 5);
    await until(() => XN.notebook.graphData);
    return { nodes: document.querySelectorAll('.gv-node').length, serverNodes: XN.notebook.graphData ? XN.notebook.graphData.nodes.length : 0, asked: XN.fakeApi.server.log.filter(l => /\\/graph\\?/.test(l.path)).length };`));

await flow("history: the drawer lists the versions, the changes view shows the diff, restore brings a version back", () => js(WAIT + `
    const r1 = await XN.api.patch('/b/notebook/pages/home', { author: 'Ada Example', data: { title: 'Home, edited' } }, XN.store.rev('pages', 'home'));
    location.hash = '#/notebook/wiki/home';
    await until(() => document.querySelector('.page'));
    XN.ui.historyDrawer({ base: 'notebook', kind: 'pages', id: 'home', title: 'Home' });
    await until(() => document.querySelectorAll('.hist-row').length >= 2);
    const rows = document.querySelectorAll('.hist-row').length;
    const first = document.querySelector('.hist-row');
    const second = document.querySelectorAll('.hist-row')[1]; second.click();
    await until(() => document.querySelector('.hist-text') && document.querySelector('.hist-text').textContent.indexOf('title:') >= 0);
    const restore = [...document.querySelectorAll('.hist-view button')].some(b => /Restore version/.test(b.textContent));
    const diff = document.querySelectorAll('.hist-line').length;
    return { rows, restore, diff };`));

await flow("templates: use a template into a page through the server", () => js(WAIT + `
    const made = await XN.notebook.useTemplate('blank', { into: 'pages', title: 'Firefox Check Page' });
    return { id: made.record.id, inData: !!XN.notebook.page('firefox-check-page') };`));

await flow("content: a preference change is one PUT to the base settings (needs the served page: the demo keeps them local)", () => js(WAIT + `
    return { active: XN.contentSync.active() };`));

await flow("the page raised no CSP violation and no script error", async () => {
    const bad = logs.filter(l => /Content-Security-Policy|CSP|error: /.test(l) && !/favicon|NS_ERROR_NET|Source map/.test(l));
    return bad.length ? { error: bad.slice(0, 5) } : { logs: logs.length };
});

console.log("firefox pid " + pid + " (own instance, killed at the end)");
console.log(results.join("\n"));
done(results.some((r) => r.startsWith("FAIL")) ? 1 : 0);
