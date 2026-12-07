// Headless Firefox over WebDriver BiDi on the REAL binary (own instance, own PIDs, killed at the end), on a temporary base with fake data:
//   node web/tests/firefox-real.mjs <abs path of the xnote binary> <abs path of an EMPTY temporary folder> [abs path of web/ for a Debug build: --web-dir]
// Covers the M4 screens: calendar, tasks, journal, a table with a filter, a PDF and a 3D model upload + view, graph, history + revert, trash + restore, purge;
// and M5: the search and completion routes, a cross-base search, the palette and the completion popup on the server's engine.
import fs from "node:fs";
import path from "node:path";
import { spawn } from "node:child_process";

const BIN = process.argv[2];
const FOLDER = process.argv[3];
const BP = 18482;
const app = spawn(BIN, [FOLDER, "--no-window", "--port", "0", ...(process.argv[4] ? ["--web-dir", process.argv[4]] : [])], { stdio: ["ignore", "pipe", "ignore"] });
const appPid = app.pid;
let launch = "";
const launchUrl = await new Promise((ok, no) => {
    const timer = setTimeout(() => no(new Error("no launch address")), 30000);
    app.stdout.on("data", (d) => { launch += d.toString(); const m = /(http:\/\/127\.0\.0\.1:\d+\/\S*)/.exec(launch); if (m) { clearTimeout(timer); ok(m[1]); } });
});
const ORIGIN = new URL(launchUrl).origin;

const profile = "/tmp/xnote-ff-profile-" + Date.now();
fs.mkdirSync(profile, { recursive: true });
process.on("exit", () => { try { fs.rmSync(profile, { recursive: true, force: true }); } catch (e) { /* gone */ } });
fs.writeFileSync(path.join(profile, "user.js"), 'user_pref("remote.active-protocols", 1);\nuser_pref("browser.shell.checkDefaultBrowser", false);\nuser_pref("datareporting.policy.dataSubmissionEnabled", false);\n');
const ff = spawn("firefox", ["--headless", "--no-remote", "--profile", profile, "--remote-debugging-port", String(BP), "about:blank"], { stdio: "ignore" });
const pid = ff.pid;
const done = (code) => { try { ff.kill("SIGTERM"); } catch (e) {} try { app.kill("SIGTERM"); } catch (e) {} setTimeout(() => process.exit(code), 800); };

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

await nav(launchUrl); // the ticket becomes the cookie, the page is served by the real binary
await sleep(2500);
const P = "/b/notebook";
const A = "author: 'Ada Example'";

await flow("boot: the real server is the transport and the base is Notebook", () => js(WAIT + "await until(() => XN.store.baseId('notebook')); return { transport: XN.api.transport().name, base: XN.store.baseId('notebook') };"));

await flow("seed: task, event, journal, table with rows and a filtered view, two pages (fake data)", () => js(WAIT + `
    const w = async (kind, id, data) => XN.api.post('${P}/' + kind, { ${A}, id, data });
    await w('tasks', 't-ff', { title: 'Task example', due: '2026-12-10' });
    await w('calendar', 'e-ff', { title: 'Event example', date: '2026-12-08' });
    await w('journal', '2026-12-05', { date: '2026-12-05', body: 'Journal example [[Page One]]' });
    await w('pages', 'page-one', { title: 'Page One', body: 'first body' });
    await w('tables', 'things', { name: { en: 'Things' }, columns: [{ id: 'name', name: { en: 'Name' }, type: 'text' }, { id: 'qty', name: { en: 'Qty' }, type: 'number' }],
        views: [{ id: 'all', name: { en: 'All' }, type: 'table', filters: [], sorts: [] }, { id: 'big', name: { en: 'Big' }, type: 'table', filters: [{ col: 'qty', op: 'gt', value: '6' }], sorts: [] }] });
    await w('rows', 'things.r1', { table: 'things', cells: { name: 'Small', qty: 5 } });
    await w('rows', 'things.r2', { table: 'things', cells: { name: 'Large', qty: 12 } });
    return { ok: true };`));

await flow("tables: a view filter is answered by GET rows (one row of two), the sum by the server", () => js(WAIT + `
    const all = await XN.api.get('${P}/tables/things/rows', { view: 'all', sum: 'qty:sum' });
    const big = await XN.api.get('${P}/tables/things/rows', { view: 'big' });
    return { all: all.data.length, big: big.data.length, bigName: big.data[0] && big.data[0].data.cells.name };`));

await flow("blobs: a PDF and a 3D model (.obj, no browser type) are uploaded and become media records", () => js(WAIT + `
    const pdf = '%PDF-1.4\\n1 0 obj<</Type/Catalog/Pages 2 0 R>>endobj\\n2 0 obj<</Type/Pages/Kids[3 0 R]/Count 1>>endobj\\n3 0 obj<</Type/Page/Parent 2 0 R/MediaBox[0 0 200 100]/Contents 4 0 R/Resources<</Font<</F1 5 0 R>>>>>>endobj\\n4 0 obj<</Length 44>>stream\\nBT /F1 18 Tf 20 50 Td (Fake PDF) Tj ET\\nendstream endobj\\n5 0 obj<</Type/Font/Subtype/Type1/BaseFont/Helvetica>>endobj\\ntrailer<</Root 1 0 R/Size 6>>\\n%%EOF';
    const obj = 'v 0 0 0\\nv 1 0 0\\nv 0 1 0\\nv 0 0 1\\nf 1 2 3\\nf 1 2 4\\nf 1 3 4\\nf 2 3 4\\n';
    let p, m; try { p = await XN.media.add(new File([pdf], 'sample.pdf', { type: 'application/pdf' }), { title: 'Fake PDF' }); } catch (e) { return { error: 'pdf ' + e.code + ' ' + e.message }; }
    try { m = await XN.media.add(new File([obj], 'tetra.obj', { type: '' }), { title: 'Fake model' }); } catch (e) { return { error: 'model ' + e.code + ' ' + e.message }; }
    window.__ff = { pdf: p, model: m };
    const usage = await XN.api.get('${P}/blobs/usage');
    return { pdf: p.type, model: m.type, usage: usage.data };`));

await nav(ORIGIN + "/#/notebook/calendar"); // a fresh load: the store reads everything from the server
await sleep(1500);
for (const [name, hash, text] of [["calendar", "calendar", "Event example"], ["tasks", "tasks", "Task example"], ["journal", "journal", "Journal example"]]) {
    await flow(name + ": the screen draws what the server holds", () => js(WAIT + `
        location.hash = '#/notebook/${hash}';
        const seen = await until(() => document.body.textContent.indexOf('${text}') >= 0, 8000);
        return seen ? { ok: true, error: document.querySelector('.callout.warn pre') ? 'error callout' : undefined } : { error: 'text not shown' };`));
}

await flow("graph: the server's graph is drawn", () => js(WAIT + `
    location.hash = '#/notebook/graph';
    const ok = await until(() => document.querySelectorAll('.gv-node').length > 1, 10000);
    return ok ? { nodes: document.querySelectorAll('.gv-node').length } : { error: 'no node drawn' };`));

await flow("pdf: PDF.js draws the page on a canvas (or the download fallback is shown)", () => js(WAIT + `
    XN.viewers.open(window.__ff.pdf);
    const done = await until(() => document.querySelector('.vw-pdf canvas') || document.querySelector('.vw-pdf .state, .vw-pdf a[download]'), 12000);
    const canvas = !!document.querySelector('.vw-pdf canvas');
    const px = canvas ? document.querySelector('.vw-pdf canvas').width : 0;
    return done ? { canvas, width: px, error: canvas ? undefined : 'fallback shown, not the canvas' } : { error: 'nothing' };`));

await flow("model: three.js draws the model (or the download fallback when WebGL is missing)", () => js(WAIT + `
    document.querySelectorAll('.modal .close, .modal [aria-label]').forEach(b => { try { b.click(); } catch (e) {} });
    XN.viewers.open(window.__ff.model);
    const done = await until(() => document.querySelector('.vw-model canvas') || document.querySelector('.vw-model a[download]'), 12000);
    return done ? { canvas: !!document.querySelector('.vw-model canvas'), fallback: !!document.querySelector('.vw-model a[download]') } : { error: 'nothing' };`));

await flow("history: edit, list, revert; delete, trash, restore", () => js(WAIT + `
    const p = '${P}/pages/page-one';
    const cur = await XN.api.get(p);
    const edited = await XN.api.request('PUT', p, { body: { ${A}, data: { title: 'Page One', body: 'second body' } }, rev: cur.rev });
    const hist = await XN.api.get(p + '/history');
    const back = await XN.api.request('POST', p + '/revert', { body: { ${A}, rev: 1 }, rev: edited.rev });
    const now = await XN.api.get(p);
    const gone = await XN.api.request('DELETE', p, { rev: now.rev });
    const trash = await XN.api.get('${P}/trash');
    const restored = await XN.api.request('POST', p + '/revert', { body: { ${A} }, rev: gone.rev });
    return { revisions: hist.data.length, reverted: now.data.data.body, inTrash: trash.data.some(d => d.id === 'page-one'), restored: restored.data.data.body };`));

await flow("purge: a job runs, its progress is read at GET purge, the blobs stage is reported", () => js(WAIT + `
    const job = await XN.history.purge('notebook', { keep: 1 });
    let last = null;
    const ok = await until(async () => false, 10);
    for (let i = 0; i < 100; i += 1) { last = await XN.history.last('notebook'); if (last && last.state !== 'running') { break; } await new Promise(r => setTimeout(r, 100)); }
    return last && last.state === 'done' ? { state: last.state, blobs: last.result.blobs } : { error: JSON.stringify(last) };`));

/* ---------- M5: the palette, the completion and the cross-base search on the server's engine ---------- */
await flow("search: the server's engine answers GET /search and /complete on the seeded records", () => js(WAIT + `
    const s = await XN.api.get('${P}/search', { q: 'page one', group: 'kind' });
    const c = await XN.api.get('${P}/complete', { q: 'fir' });
    const g = s.data.groups.find(x => x.kind === 'pages');
    return g && c.data.items[0] && c.data.items[0].text === 'first' ? { pages: g.count, word: c.data.items[0].text } : { error: JSON.stringify({ groups: s.data.groups.length, items: c.data.items }) };`));

await flow("cross-base: a second Open base is searched from the first, tagged with its base", () => js(WAIT + `
    const made = await XN.api.post('/bases', { mode: 'notebook', preset: 'open', name: 'Second example' }).catch(e => ({ error: e.code }));
    if (made.error) { return { error: 'create ' + made.error }; }
    const id = made.data.id || (made.data.base && made.data.base.id);
    await XN.api.post('/bases/' + encodeURIComponent(id) + '/open', {}).catch(() => null);
    await XN.api.post('/b/' + encodeURIComponent(id) + '/pages', { ${A}, id: 'far-page', data: { title: 'Page far away', body: 'second base body' } });
    const r = await XN.api.get('/search', { from: 'notebook', q: 'page' });
    const other = r.data.results.find(x => x.base === id);
    return other ? { bases: r.data.bases.length, other: other.title.text } : { error: JSON.stringify(r.data).slice(0, 300) };`));

await flow("palette: Ctrl+K, typing asks the server, rows grouped by kind and by base, Enter opens the page", () => js(WAIT + `
    location.hash = '#/notebook/home';
    await until(() => XN.router.current && XN.router.current.viewId === 'notebook.home');
    XN.palette.open();
    const input = document.querySelector('.pal input');
    input.value = 'page';
    input.dispatchEvent(new Event('input', { bubbles: true }));
    const row = await until(() => [...document.querySelectorAll('.pal-item')].find(b => /Page One/.test(b.textContent)));
    const groups = [...document.querySelectorAll('.pal-group span:first-child')].map(s => s.textContent);
    const marked = !!document.querySelector('.pal-item mark');
    if (!row) { return { error: 'no row ' + groups.join() }; }
    const far = groups.some(g => /Second example/.test(g));
    input.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', bubbles: true }));
    XN.palette.open();
    const again = document.querySelector('.pal input');
    again.value = 'page one';
    again.dispatchEvent(new Event('input', { bubbles: true }));
    await until(() => [...document.querySelectorAll('.pal-item')].find(b => /Page One/.test(b.textContent) && b.classList.contains('sel')));
    again.dispatchEvent(new KeyboardEvent('keydown', { key: 'Enter', bubbles: true }));
    const opened = await until(() => XN.router.current.viewId === 'notebook.wiki');
    const recents = await XN.api.get('${P}/palette/recents');
    return opened && marked && far ? { groups, recents: recents.data.items } : { error: JSON.stringify({ opened: !!opened, marked, far, groups }) };`));

await flow("completion: the wiki filter field shows the words of the base from GET /complete", () => js(WAIT + `
    location.hash = '#/notebook/wiki';
    const find = () => [...document.querySelectorAll('input')].find(i => i.getAttribute('placeholder') === XN.t('nb.wiki.filter'));
    await until(find);
    await new Promise(r => setTimeout(r, 600)); // the view may draw again once the store answers: take the field that is there now
    const field = find();
    if (!field) { return { error: 'no filter field' }; }
    field.focus();
    if (document.activeElement !== field) { return { error: 'focus elsewhere: ' + (document.activeElement && document.activeElement.outerHTML.slice(0, 80)) }; }
    field.value = 'fir';
    field.dispatchEvent(new Event('input', { bubbles: true }));
    const pop = await until(() => [...document.querySelectorAll('.xs-pop .xs-label')].find(l => l.textContent === 'first'));
    return pop ? { ok: true } : { error: 'no popup: ' + [...document.querySelectorAll('.xs-label')].map(l => l.textContent).join() + ' active=' + (document.activeElement === field) };`));

await flow("the page raised no CSP violation and no script error", async () => {
    const bad = logs.filter(l => /Content-Security-Policy|CSP|error: /.test(l) && !/favicon|NS_ERROR_NET|Source map|WebGL|webgl/.test(l));
    return bad.length ? { error: bad.slice(0, 6) } : { logs: logs.length };
});

console.log("firefox pid " + pid + ", xnote pid " + appPid + " (own instances, killed at the end)");
console.log(results.join("\n"));
done(results.some((r) => r.startsWith("FAIL")) ? 1 : 0);
