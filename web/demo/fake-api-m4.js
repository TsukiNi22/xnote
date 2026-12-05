/* xnote - FAKE BACKEND of the JSON API, M4 part: the routes of docs/dev/api/M4-4A.md (Notebook kinds), M4-4B.md (blobs), M4-4C.md (tables)
   and M4-4D.md (graph, history, revert, trash, purge), in memory, so the demo and the node tests run every Notebook view.
   fake-api.js calls XN.fakeApi.m4(env) once per fake server; the handler it gets answers a request or returns null (the generic record routes).
     handler(req, parts, query) -> Promise<{status, body}> | null     parts = ["b", base, kind, ...]
   The rules are the contracts' (limits, codes, shapes); nothing here is shared with the real server. */
(function () {
    "use strict";

    const XN = window.XN;
    const fakeApi = XN.fakeApi || (XN.fakeApi = {});
    const DAY_RE = /^\d{4}-\d{2}-\d{2}$/;
    const TIME_RE = /^([01]\d|2[0-3]):[0-5]\d$/;
    const NOTEBOOK_KINDS = ["pages", "journal", "tasks", "calendar", "bookmarks", "snippets"]; // The order of the backlinks
    const LINK_RE = /\[\[([^\]|#]+)(?:#[^\]|]*)?(?:\|[^\]]*)?\]\]/g;
    const MEDIA_RE = /\(media:([A-Za-z0-9._-]+)\)/g;
    const MIME = { image: "image/png", gif: "image/gif", video: "video/mp4", audio: "audio/mpeg", pdf: "application/pdf", model: "model/gltf-binary" };
    const TASK_STATES = ["open", "overdue", "today", "week", "later", "someday", "done"];
    const CAL_KINDS = ["meeting", "deadline", "personal", "travel", "focus"];
    const DEFAULT_CONTENT = { content: { langs: ["en", "fr"], defaultLang: "en", fallback: "default", untranslatedTags: true }, author: { name: "Anonymous", lang: "en" } };

    /* ---------- Dates and text ---------- */
    function isDay(text) {
        if (!DAY_RE.test(text)) { return false; }
        const d = new Date(text + "T00:00:00Z");
        return !isNaN(d.getTime()) && d.toISOString().slice(0, 10) === text;
    }
    function addDays(day, n) { const d = new Date(day + "T00:00:00Z"); d.setUTCDate(d.getUTCDate() + n); return d.toISOString().slice(0, 10); }
    function localDay() { const d = new Date(); return d.getFullYear() + "-" + String(d.getMonth() + 1).padStart(2, "0") + "-" + String(d.getDate()).padStart(2, "0"); }
    function isoWeek(day) {
        const d = new Date(day + "T00:00:00Z");
        const dow = (d.getUTCDay() + 6) % 7;
        d.setUTCDate(d.getUTCDate() - dow + 3);
        const first = new Date(Date.UTC(d.getUTCFullYear(), 0, 4));
        const week = 1 + Math.round(((d - first) / 86400000 - 3 + ((first.getUTCDay() + 6) % 7)) / 7);
        return d.getUTCFullYear() + "-W" + String(week).padStart(2, "0");
    }
    function fold(text) { return String(text).normalize("NFD").replace(/[̀-ͯ]/g, "").toLowerCase(); }
    function slug(text) { return fold(text).replace(/[^a-z0-9]+/g, "-").replace(/^-+|-+$/g, "") || "page"; }
    function lines(text) { return !/[\u0000-\u001f\u007f]/.test(text); }
    /* a universal string or a language object: the text of one language, else the first */
    function pick(value, lang) {
        if (value === null || value === undefined) { return ""; }
        if (typeof value === "string") { return value; }
        if (value[lang] !== undefined) { return String(value[lang]); }
        const keys = Object.keys(value);
        return keys.length ? String(value[keys[0]]) : "";
    }
    function bytes(text) { return new TextEncoder().encode(String(text)).length; }
    function numCompare(a, b) { return a < b ? -1 : a > b ? 1 : 0; }
    function natural(a, b) { return fold(a).localeCompare(fold(b), "en", { numeric: true }); }

    fakeApi.m4 = function (env) {
        const bases = env.bases;
        const clone = env.clone;
        const reply = env.reply;
        const fail = env.fail;
        const bad = env.bad;
        const blobs = {}; // base -> id -> {id, size, mime, type, created}
        const purges = {}; // base -> the last purge job
        let blobCounter = 0;

        function invalid(detail) { return fail(400, "notebook.invalid", "Invalid record", { detail: detail }); }
        function limit(detail) { return fail(400, "notebook.limit", "Over a limit", { detail: detail }); }
        function live(base, kind) { return bases[base].kinds[kind] || (bases[base].kinds[kind] = []); }
        function get(base, kind, id) { const list = live(base, kind); const i = env.find(base, kind, id); return i < 0 ? null : list[i]; }
        function rev(base) { return bases[base].changes; }
        function notebook(base) { return bases[base].info.mode === "notebook"; }
        function writer(req) { return (req.body && req.body.author) || null; }
        /* a record written by the fake server itself (templates, bulk table writes, revert): the history and the change event as any write */
        function put(base, kind, id, data, author, op) {
            const list = live(base, kind);
            const at = env.find(base, kind, id);
            const stamp = env.now();
            if (at < 0) {
                const old = env.histOf(base, kind, id);
                const rec = { id: id, rev: old.length ? old[old.length - 1].rev + 1 : 1, created: stamp, updated: stamp, data: clone(data) };
                list.push(rec);
                env.record(base, kind, id, op || "create", rec.rev, author, rec.data);
                env.emit(base, kind, id, op || "create", rec.rev, author);
                return rec;
            }
            const rec = list[at];
            env.seedHist(base, kind, rec);
            rec.data = clone(data);
            rec.rev += 1;
            rec.updated = stamp;
            env.record(base, kind, id, op || "update", rec.rev, author, rec.data);
            env.emit(base, kind, id, op || "update", rec.rev, author);
            return rec;
        }
        function ifMatch(req) {
            const raw = req.headers["If-Match"];
            if (raw === undefined) { return fail(428, "api.precondition_required", "If-Match is required"); }
            const m = /^"?(\d+)"?$/.exec(String(raw));
            return m ? Number(m[1]) : bad("If-Match is not a revision");
        }

        /* ---------- Validators (4.A section 2): normalise the data of a write, or answer the 400 ---------- */
        function tagsOf(list) {
            if (!Array.isArray(list)) { return null; }
            const seen = {};
            const out = [];
            list.forEach(function (t) { const v = String(t).trim().replace(/^#+/, ""); if (v && !seen[v]) { seen[v] = true; out.push(v); } });
            return out.length > 64 ? undefined : out;
        }
        function checkDate(data, name, required) {
            if (data[name] === undefined || data[name] === null || data[name] === "") { delete data[name]; return required ? name + ": required" : null; }
            return typeof data[name] === "string" && isDay(data[name]) ? null : name + ": must be a date YYYY-MM-DD";
        }
        function checkTime(data, name) {
            if (data[name] === undefined || data[name] === null || data[name] === "") { delete data[name]; return null; }
            return typeof data[name] === "string" && TIME_RE.test(data[name]) ? null : name + ": must be a time HH:MM";
        }
        function line(data, name, max, required) {
            if (data[name] === undefined || data[name] === null || data[name] === "") { delete data[name]; return required ? name + ": required" : null; }
            if (typeof data[name] !== "string") { return name + ": must be a string"; }
            data[name] = data[name].trim();
            if (!lines(data[name])) { return name + ": must be one line"; }
            return bytes(data[name]) > max ? "limit:" + name : null;
        }
        function text(data, name, max) {
            if (data[name] === undefined || data[name] === null || data[name] === "") { delete data[name]; return null; }
            if (typeof data[name] !== "string") { return name + ": must be a string"; }
            return bytes(data[name]) > max ? "limit:" + name : null;
        }
        function tagsRule(data) {
            if (data.tags === undefined) { return null; }
            const t = tagsOf(data.tags);
            if (t === null) { return "tags: must be a list"; }
            if (t === undefined) { return "limit:tags"; }
            data.tags = t;
            return null;
        }
        function languages(data) {
            if (data.lang !== undefined && !/^[a-z]{2,3}$/.test(String(data.lang))) { return "lang: 2 or 3 lower case letters"; }
            if (data.tr !== undefined && (typeof data.tr !== "object" || data.tr === null || Object.keys(data.tr).length > 15)) { return "tr: at most 15 languages"; }
            return null;
        }
        function firstError(list) { for (let i = 0; i < list.length; i += 1) { if (list[i]) { return list[i]; } } return null; }
        function answerError(err) { return err.indexOf("limit:") === 0 ? limit(err.slice(6)) : invalid(err); }

        /* returns an error answer, or null once data is normalised in place */
        function normalise(base, kind, id, data, req, patch) {
            let err = null;
            if (kind === "journal") {
                err = firstError([checkDate(data, "date", !patch), text(data, "body", 262144), tagsRule(data), languages(data),
                    data.mood !== undefined && !(Number.isInteger(data.mood) && data.mood >= 0 && data.mood <= 5) ? "mood: 0 to 5" : null]);
                if (!err && id && data.date !== undefined && data.date !== id) { err = "date: must equal the id"; }
            } else if (kind === "tasks") {
                err = firstError([line(data, "title", 500, !patch), checkDate(data, "due", false), tagsRule(data), text(data, "note", 65536), languages(data),
                    data.priority !== undefined && !(Number.isInteger(data.priority) && data.priority >= 1 && data.priority <= 3) ? "priority: 1 to 3" : null]);
                if (!err) {
                    if (!patch && data.priority === undefined) { data.priority = 2; }
                    if (data.done === true && !data.doneAt) { data.doneAt = localDay(); }
                    if (data.done === false) { delete data.doneAt; }
                }
            } else if (kind === "calendar") {
                err = firstError([line(data, "title", 200, !patch), checkDate(data, "date", !patch), checkDate(data, "end", false), checkTime(data, "time"), checkTime(data, "endTime"), tagsRule(data), text(data, "note", 65536), languages(data),
                    data.kind !== undefined && CAL_KINDS.indexOf(data.kind) < 0 ? "kind: one of " + CAL_KINDS.join(", ") : null,
                    data.end && data.date && data.end < data.date ? "end: not before date" : null,
                    data.endTime && !data.time ? "endTime: needs time" : null,
                    data.endTime && data.time && (!data.end || data.end === data.date) && data.endTime <= data.time ? "endTime: after time" : null]);
                if (!err && data.kind === undefined && !patch) { data.kind = "meeting"; }
                delete data.allDay;
            } else if (kind === "bookmarks") {
                err = firstError([line(data, "url", 2048, !patch), line(data, "title", 200, false), text(data, "notes", 65536), tagsRule(data), checkDate(data, "saved", false), languages(data)]);
                if (!err && data.url !== undefined) {
                    const m = /^https?:\/\/([^/?#:@]+)(?::\d+)?(?:[/?#]|$)/i.exec(data.url);
                    if (!m) { err = "url: http or https with a host"; } else { data.site = m[1].toLowerCase().replace(/^www\./, ""); }
                }
                if (!err) {
                    if (!patch && !data.saved) { data.saved = localDay(); }
                    if (!data.title && data.site) { data.title = data.site; }
                    data.preview = null;
                }
            } else if (kind === "snippets") {
                err = firstError([line(data, "title", 200, !patch), text(data, "code", 524288), text(data, "desc", 4096), tagsRule(data), languages(data),
                    data.syntax !== undefined && !/^[a-z0-9+#._-]{1,32}$/.test(String(data.syntax)) ? "syntax: lower case [a-z0-9+#._-]{1,32}" : null]);
                if (!err && !patch) { if (data.code === undefined) { data.code = ""; } if (!data.syntax) { data.syntax = "text"; } }
            } else if (kind === "templates") {
                err = firstError([data.name === undefined && !patch ? "name: required" : null, data.body === undefined && !patch ? "body: required" : null,
                    data.kinds !== undefined && !(Array.isArray(data.kinds) && data.kinds.every(function (k) { return k === "pages" || k === "journal"; })) ? "kinds: pages, journal" : null]);
                if (!err && !patch && !data.kinds) { data.kinds = ["pages"]; }
            } else if (kind === "media") {
                err = firstError([data.blob === undefined && !patch ? "blob: required" : null, data.title === undefined && !patch ? "title: required" : null,
                    data.type !== undefined && !MIME[data.type] ? "type: image, gif, video, audio, pdf or model" : null]);
                if (err) { return invalid(err); }
                if (data.blob !== undefined) {
                    const b = (blobs[base] || {})[data.blob];
                    if (!b) { return fail(404, "storage.blob_not_found", "No such blob", null); }
                    if (data.type && data.type !== b.type && !(b.type === "video" && data.type === "audio")) { return invalid("type: does not fit the stored " + b.type); }
                }
                return null;
            } else if (kind === "rows" || kind === "tables") {
                return null; // the tables rules are in tableWrite
            } else if (kind === "settings") {
                return fail(400, "notebook.unknown_kind", "Reserved kind", { detail: kind });
            }
            return err ? answerError(err) : null;
        }

        /* ---------- Edges and backlinks (4.A section 5) ---------- */
        function titleOf(kind, rec) { return kind === "journal" ? rec.data.date : pick(rec.data.title || rec.data.name, "en"); }
        function pageKey(base, target) {
            const t = String(target).trim();
            const pages = live(base, "pages");
            for (let i = 0; i < pages.length; i += 1) { if (pages[i].id === t || fold(pages[i].data.title || "") === fold(t)) { return pages[i].id; } }
            return slug(t);
        }
        function textsOf(kind, data) {
            const members = { pages: ["body"], journal: ["body"], tasks: ["note", "page"], calendar: ["note"], bookmarks: ["notes"], snippets: ["desc"] }[kind] || [];
            const out = [];
            members.forEach(function (m) {
                if (typeof data[m] === "string") { out.push(m === "page" ? "[[" + data[m] + "]]" : data[m]); }
                Object.keys(data.tr || {}).forEach(function (l) { if (data.tr[l] && typeof data.tr[l][m] === "string") { out.push(data.tr[l][m]); } });
            });
            return out;
        }
        function linksOf(base, kind, rec) {
            const out = [];
            textsOf(kind, rec.data).forEach(function (txt) { txt.replace(LINK_RE, function (all, target) { out.push({ edge: "link", to: "pages:" + pageKey(base, target) }); return all; }); });
            if (kind === "pages" && rec.data.template) { out.push({ edge: "template", to: "templates:" + rec.data.template }); }
            if (kind === "journal") {
                (rec.data.tasks || []).forEach(function (id) { out.push({ edge: "mention", to: "tasks:" + id }); });
                (rec.data.events || []).forEach(function (id) { out.push({ edge: "mention", to: "calendar:" + id }); });
            }
            return out;
        }
        function backlinks(base, kind, id) {
            const out = [];
            NOTEBOOK_KINDS.forEach(function (k) {
                live(base, k).forEach(function (rec) {
                    linksOf(base, k, rec).forEach(function (e) {
                        if (e.to === kind + ":" + id) {
                            out.push({ kind: k, id: rec.id, edge: e.edge, title: titleOf(k, rec), date: k === "journal" ? rec.data.date : k === "calendar" ? rec.data.date || null : k === "tasks" ? rec.data.due || null : null });
                        }
                    });
                });
            });
            out.sort(function (a, b) {
                const ka = NOTEBOOK_KINDS.indexOf(a.kind);
                const kb = NOTEBOOK_KINDS.indexOf(b.kind);
                if (ka !== kb) { return ka - kb; }
                return a.kind === "journal" ? (a.date < b.date ? 1 : -1) : natural(a.title, b.title);
            });
            return out.slice(0, 2000);
        }

        /* ---------- Journal, tasks, calendar (4.A section 3) ---------- */
        function listShape(base, rows, query) {
            const from = query.cursor ? Number(query.cursor) : 0;
            let n = query.limit === undefined ? 100 : Number(query.limit);
            if (!Number.isInteger(from) || from < 0 || !Number.isInteger(n) || n < 0) { return bad("Invalid cursor or limit"); }
            if (n === 0 || n > 1000) { n = 1000; }
            const fields = query.fields ? query.fields.split(",") : null;
            const page = rows.slice(from, from + n).map(function (rec) {
                const out = clone(rec);
                if (fields) { Object.keys(out.data).forEach(function (k) { if (fields.indexOf(k) < 0) { delete out.data[k]; } }); }
                return out;
            });
            return reply(200, { data: page, rev: rev(base), next: from + n < rows.length ? String(from + n) : null, total: rows.length });
        }
        function calendarRange(base, query) {
            if (!isDay(query.from || "") || !isDay(query.to || "") || query.to < query.from) { return bad("from and to are both needed and in order"); }
            if ((new Date(query.to) - new Date(query.from)) / 86400000 > 365) { return limit("range: 366 days at most"); }
            const show = query.show ? query.show.split(",") : ["events", "tasks", "journal"];
            const out = { from: query.from, to: query.to, events: [], tasks: [], journal: [], truncated: false };
            if (show.indexOf("events") >= 0) {
                out.events = live(base, "calendar").filter(function (r) { return r.data.date <= query.to && (r.data.end || r.data.date) >= query.from; }).map(clone);
                out.events.sort(function (a, b) { return numCompare(a.data.date, b.data.date) || numCompare(a.data.time || "", b.data.time || "") || natural(a.data.title, b.data.title); });
            }
            if (show.indexOf("tasks") >= 0) {
                out.tasks = live(base, "tasks").filter(function (r) { return r.data.due && r.data.due >= query.from && r.data.due <= query.to; }).map(clone);
                out.tasks.sort(function (a, b) { return numCompare(a.data.due, b.data.due) || numCompare(a.data.priority || 2, b.data.priority || 2) || natural(a.data.title, b.data.title); });
            }
            if (show.indexOf("journal") >= 0) {
                out.journal = live(base, "journal").filter(function (r) { return r.data.date >= query.from && r.data.date <= query.to; }).map(function (r) {
                    const c = clone(r);
                    c.data = { date: r.data.date, mood: r.data.mood, tags: r.data.tags, tasks: r.data.tasks, events: r.data.events };
                    return c;
                });
                out.journal.sort(function (a, b) { return numCompare(a.data.date, b.data.date); });
            }
            return reply(200, { data: out, rev: rev(base) });
        }
        function taskFilter(base, query) {
            const today = query.today || localDay();
            if (!isDay(today)) { return bad("today: not a date"); }
            const states = query.state ? query.state.split(",") : null;
            if (states && states.some(function (s) { return TASK_STATES.indexOf(s) < 0; })) { return bad("state: unknown"); }
            if (query.sort && ["due", "priority", "title", "created"].indexOf(query.sort) < 0) { return bad("sort: unknown"); }
            if ((query.from && !isDay(query.from)) || (query.to && !isDay(query.to))) { return bad("from / to: not a date"); }
            const week = addDays(today, 7);
            const tests = {
                open: function (d) { return !d.done; }, overdue: function (d) { return !d.done && d.due && d.due < today; }, today: function (d) { return !d.done && d.due === today; },
                week: function (d) { return !d.done && d.due && d.due > today && d.due <= week; }, later: function (d) { return !d.done && d.due && d.due > week; },
                someday: function (d) { return !d.done && !d.due; }, done: function (d) { return !!d.done; },
            };
            let rows = live(base, "tasks").filter(function (r) {
                const d = r.data;
                if (states && !states.some(function (s) { return tests[s](d); })) { return false; }
                if (query.tag && (d.tags || []).map(fold).indexOf(fold(query.tag)) < 0) { return false; }
                if (query.page && fold(String(d.page || "")) !== fold(query.page) && pageKey(base, d.page || "") !== query.page) { return false; }
                if (query.from && !(d.due && d.due >= query.from)) { return false; }
                if (query.to && !(d.due && d.due <= query.to)) { return false; }
                return true;
            });
            const by = query.sort || "due";
            rows = rows.slice().sort(function (a, b) {
                const x = a.data;
                const y = b.data;
                if (by === "title") { return natural(x.title, y.title); }
                if (by === "created") { return numCompare(a.created, b.created); }
                const due = !x.due && !y.due ? 0 : !x.due ? 1 : !y.due ? -1 : numCompare(x.due, y.due);
                if (by === "priority") { return numCompare(x.priority || 2, y.priority || 2) || due || natural(x.title, y.title); }
                return due || numCompare(x.priority || 2, y.priority || 2) || natural(x.title, y.title);
            });
            return listShape(base, rows, query);
        }
        function journalFilter(base, query) {
            if ((query.from && !isDay(query.from)) || (query.to && !isDay(query.to))) { return bad("from / to: not a date"); }
            if (query.mood !== undefined && !/^[0-5]$/.test(query.mood)) { return bad("mood: 0 to 5"); }
            if (query.order && ["asc", "desc"].indexOf(query.order) < 0) { return bad("order: asc or desc"); }
            const rows = live(base, "journal").filter(function (r) {
                const d = r.data;
                return (!query.from || d.date >= query.from) && (!query.to || d.date <= query.to) && (!query.tag || (d.tags || []).map(fold).indexOf(fold(query.tag)) >= 0) && (query.mood === undefined || (d.mood || 0) === Number(query.mood));
            }).sort(function (a, b) { return query.order === "asc" ? numCompare(a.data.date, b.data.date) : numCompare(b.data.date, a.data.date); });
            return listShape(base, rows, query);
        }

        /* ---------- Templates (4.A section 2 and 3) ---------- */
        function variables(body, vars) {
            return body.replace(/\{\{\s*([a-z]+)\s*\}\}/g, function (all, name) { return vars[name] === undefined ? all : vars[name]; });
        }
        function useTemplate(req, base, id) {
            const body = req.body || {};
            const rec = get(base, "templates", id) || (id === "blank" ? { data: { name: { en: "Blank page", fr: "Page vierge" }, body: "# {{title}}\n\n", kinds: ["pages"] } } : null);
            if (!rec) { return fail(404, "storage.not_found", "No template " + id); }
            const kinds = rec.data.kinds || ["pages"];
            const into = body.into || kinds[0];
            if (kinds.indexOf(into) < 0) { return invalid("into: the template does not create " + into); }
            const lang = body.lang || "en";
            const day = body.date || localDay();
            if (!isDay(day)) { return invalid("date: must be a date YYYY-MM-DD"); }
            const tpl = pick(rec.data.body, lang);
            const text = variables(tpl, { title: into === "journal" ? body.title || day : body.title || "", date: day, time: body.time || "09:00", week: isoWeek(day), author: body.author || "" });
            if (bytes(text) > (into === "pages" ? 1048576 : 262144)) { return limit("body"); }
            if (into === "pages") {
                if (!body.title) { return invalid("title: required"); }
                let pid = body.id || slug(body.title);
                if (body.id && get(base, "pages", pid)) { return fail(409, "storage.conflict", "The page exists", { rev: get(base, "pages", pid).rev }); }
                if (!body.id) { let n = 2; const first = pid; while (get(base, "pages", pid)) { pid = first + "-" + n; n += 1; } }
                const data = Object.assign({ title: body.title, body: text, lang: lang, template: id, authors: body.author ? [body.author] : [], folder: "Inbox" }, clone(body.data || {}));
                if (body.dryRun) { return reply(200, { data: { kind: "pages", id: pid, data: data }, rev: rev(base) }); }
                if (env.readOnly()) { return fail(403, "storage.read_only", "The base is open read-only"); }
                const made = put(base, "pages", pid, data, body.author, "create");
                return reply(201, { data: clone(made), rev: made.rev });
            }
            const old = get(base, "journal", day);
            if (body.dryRun) { return reply(200, { data: { kind: "journal", id: day, data: Object.assign({ date: day, body: text, lang: lang }, clone(body.data || {})) }, rev: rev(base) }); }
            if (env.readOnly()) { return fail(403, "storage.read_only", "The base is open read-only"); }
            if (!old) { const made = put(base, "journal", day, Object.assign({ date: day, body: text, lang: lang }, clone(body.data || {})), body.author, "create"); return reply(201, { data: clone(made), rev: made.rev }); }
            const given = ifMatch(req);
            if (typeof given !== "number") { return fail(409, "storage.conflict", "The entry exists", { rev: old.rev }); }
            if (given !== old.rev) { return fail(409, "storage.conflict", "The record changed", { rev: old.rev }); }
            const data = clone(old.data);
            data.body = (data.body ? data.body + "\n\n" : "") + text;
            if (body.data && body.data.tags) { data.tags = Array.from(new Set((data.tags || []).concat(body.data.tags))); }
            const made = put(base, "journal", day, data, body.author, "update");
            return reply(200, { data: clone(made), rev: made.rev });
        }

        /* ---------- Content settings (4.A section 4) ---------- */
        function contentGet(base) {
            const rec = get(base, "settings", "content");
            const data = rec ? rec.data : clone(DEFAULT_CONTENT);
            const names = {};
            names[data.author.name] = true;
            live(base, "pages").forEach(function (p) { (p.data.authors || []).forEach(function (n) { names[n] = true; }); });
            return reply(200, { data: { content: data.content, author: data.author, known: Object.keys(names).sort().slice(0, 64) }, rev: rec ? rec.rev : 0 });
        }
        function contentPut(req, base) {
            if (env.readOnly()) { return fail(403, "storage.read_only", "The base is open read-only"); }
            const given = ifMatch(req);
            if (typeof given !== "number") { return given; }
            const old = get(base, "settings", "content");
            if (given !== (old ? old.rev : 0)) { return fail(409, "storage.conflict", "The settings changed", { rev: old ? old.rev : 0 }); }
            const next = old ? clone(old.data) : clone(DEFAULT_CONTENT);
            const patch = (req.body && req.body.data) || {};
            const c = patch.content || {};
            if (c.langs !== undefined) {
                if (!Array.isArray(c.langs) || !c.langs.length || c.langs.length > 16 || c.langs.some(function (l) { return !/^[a-z]{2,3}$/.test(l); }) || new Set(c.langs).size !== c.langs.length) { return invalid("langs: 1 to 16 distinct codes"); }
                next.content.langs = c.langs;
            }
            if (c.defaultLang !== undefined) { next.content.defaultLang = c.defaultLang; }
            if (next.content.langs.indexOf(next.content.defaultLang) < 0) { return invalid("defaultLang: must be in langs"); }
            next.content.langs = [next.content.defaultLang].concat(next.content.langs.filter(function (l) { return l !== next.content.defaultLang; }));
            if (c.fallback !== undefined) { if (["default", "any", "hide"].indexOf(c.fallback) < 0) { return invalid("fallback: default, any or hide"); } next.content.fallback = c.fallback; }
            if (c.untranslatedTags !== undefined) { next.content.untranslatedTags = !!c.untranslatedTags; }
            const a = patch.author || {};
            if (a.name !== undefined) { next.author.name = String(a.name).trim() || "Anonymous"; }
            if (a.lang !== undefined) { next.author.lang = a.lang; }
            if (next.content.langs.indexOf(next.author.lang) < 0) { next.author.lang = next.content.defaultLang; }
            put(base, "settings", "content", next, writer(req));
            return contentGet(base);
        }

        /* ---------- Blobs (4.B) ---------- */
        function sniff(file) {
            const mime = file.type || "";
            const family = mime.split("/")[0];
            const type = mime === "image/gif" ? "gif" : family === "image" && mime !== "image/svg+xml" ? "image" : family === "video" ? "video" : family === "audio" ? "audio" : mime === "application/pdf" ? "pdf" : /^model\//.test(mime) || /\.(glb|gltf|obj|stl)$/i.test(file.name || "") ? "model" : null;
            return type;
        }
        function upload(req) {
            const m = /^\/api\/v1\/b\/([^/]+)\/blobs/.exec(req.path);
            const base = m && m[1];
            if (!base || !bases[base]) { return Promise.resolve({ status: 404, body: { error: { code: "api.base_not_found", message: "Unknown base", info: null } } }); }
            if (bases[base].info.locked) { return Promise.resolve({ status: 423, body: { error: { code: "api.base_locked", message: "The base is locked", info: null } } }); }
            const file = req.file;
            const out = function (status, body) { return Promise.resolve({ status: status, body: body }); };
            const err = function (status, code, message) { return out(status, { error: { code: code, message: message, info: null } }); };
            if (env.readOnly()) { return err(403, "storage.read_only", "The base is open read-only"); }
            if (!file || typeof file.size !== "number") { return err(400, "api.bad_request", "No file"); }
            if (file.size > 4 * 1024 * 1024 * 1024) { return err(413, "storage.blob_too_large", "Over 4 GiB"); }
            const type = sniff(file);
            if (!type) { return err(415, "storage.blob_mime", "This type of file is refused"); }
            const table = blobs[base] || (blobs[base] = {});
            const key = (file.name || "") + ":" + file.size + ":" + file.type;
            const same = Object.keys(table).filter(function (id) { return table[id].key === key; })[0];
            if (req.onProgress) { req.onProgress(file.size, file.size); }
            if (same) { return out(200, { data: { id: same, size: file.size, mime: file.type, type: type, reused: true }, rev: rev(base) }); }
            blobCounter += 1;
            const id = ("00000000000000000000000000000000" + (blobCounter * 7919).toString(16)).slice(-32);
            table[id] = { id: id, size: file.size, mime: file.type, type: type, created: env.now(), key: key };
            return out(201, { data: { id: id, size: file.size, mime: file.type, type: type, reused: false }, rev: rev(base) });
        }
        function blobRoute(req, parts, base) {
            const table = blobs[base] || (blobs[base] = {});
            const id = parts[3];
            if (req.method === "POST") { return bad("A file is sent with the upload of the transport"); }
            if (req.method === "GET" && id === "usage" && parts.length === 4) { /* the one route that tells the duress: only the unlocked real region */
                const used = Object.keys(table).map(function (k) { return table[k]; });
                return reply(200, { data: { count: used.length, bytes: used.reduce(function (sum, b) { return sum + b.size; }, 0), duress: !!bases[base].duress }, rev: rev(base) });
            }
            if (!/^[0-9a-f]{32}$/.test(id || "") || !table[id]) { return fail(404, "storage.blob_not_found", "No such blob"); }
            if (req.method === "GET" && parts[4] === "info") { const b = table[id]; return reply(200, { data: { id: b.id, size: b.size, mime: b.mime, type: b.type, created: b.created }, rev: rev(base) }); }
            if (req.method === "GET") { return reply(200, { data: { demo: true }, rev: rev(base) }); }
            if (req.method === "DELETE") {
                if (env.readOnly()) { return fail(403, "storage.read_only", "The base is open read-only"); }
                const user = live(base, "media").filter(function (r) { return r.data.blob === id || r.data.poster === id; })[0];
                if (user) { return fail(409, "storage.blob_in_use", "A record uses the blob", { kind: "media", id: user.id }); }
                delete table[id];
                return reply(200, { data: null, rev: rev(base) });
            }
            return fail(405, "server.method_not_allowed", req.method + " is not allowed here");
        }

        /* ---------- Graph (4.D section 1) ---------- */
        function graph(base, query) {
            if (bases[base].info.mode === "vault") { return fail(404, "graph.unsupported", "A Vault base has no graph"); }
            const nodes = {};
            const edges = [];
            const weight = {};
            const addEdge = function (from, to, kind, weak) { edges.push({ from: from, to: to, kind: kind, weak: !!weak, label: null, count: null }); weight[from] = (weight[from] || 0) + 1; weight[to] = (weight[to] || 0) + 1; };
            const node = function (id, category, kind, ref, label, layer, info) { if (!nodes[id]) { nodes[id] = { id: id, category: category, kind: kind, ref: ref, label: label, layer: layer, weight: 0, count: null, info: info || null }; } return nodes[id]; };
            const label = function (rec, fallback) {
                const tr = rec.data.tr || {};
                const langs = Object.keys(tr).filter(function (l) { return tr[l] && tr[l].title; });
                if (!langs.length) { return rec.data.title || fallback; }
                const out = {};
                out[rec.data.lang || "en"] = rec.data.title || fallback;
                langs.forEach(function (l) { out[l] = tr[l].title; });
                return out;
            };
            const linked = {};
            const pages = live(base, "pages");
            const missing = {};
            const edgesOf = [];
            pages.concat([]).forEach(function (p) { linksOf(base, "pages", p).forEach(function (e) { if (e.edge === "link") { edgesOf.push({ from: "pages:" + p.id, to: e.to }); } }); });
            live(base, "journal").forEach(function (j) { linksOf(base, "journal", j).forEach(function (e) { if (e.edge === "link") { edgesOf.push({ from: "journal:" + j.id, to: e.to }); } }); });
            edgesOf.forEach(function (e) { linked[e.from] = true; linked[e.to] = true; });
            pages.forEach(function (p) {
                const first = String((p.data.cover || "")) || null;
                node("pages:" + p.id, linked["pages:" + p.id] ? "page" : "orphan", "pages", { kind: "pages", id: p.id }, label(p, p.id), 0, { cover: first });
            });
            live(base, "journal").forEach(function (j) { if (linked["journal:" + j.id]) { node("journal:" + j.id, "journal", "journal", { kind: "journal", id: j.id }, j.data.date, 0, { date: j.data.date }); } });
            edgesOf.forEach(function (e) {
                if (!nodes[e.to]) { missing[e.to] = true; node(e.to, "missing", "pages", { kind: "pages", id: e.to.slice(6) }, e.to.slice(6), 0); }
                addEdge(e.from, e.to, "link", false);
            });
            pages.forEach(function (p) {
                if (p.data.folder) { node("section:" + p.data.folder, "section", "section", null, p.data.folder, 1); addEdge("pages:" + p.id, "section:" + p.data.folder, "section", true); }
                (p.data.tags || []).forEach(function (tag) { node("tag:" + tag, "tag", "tag", null, tag, 2); addEdge("pages:" + p.id, "tag:" + tag, "tag", true); });
                const bodies = [p.data.body || ""].concat(Object.keys(p.data.tr || {}).map(function (l) { return (p.data.tr[l] || {}).body || ""; }));
                bodies.forEach(function (b) {
                    b.replace(MEDIA_RE, function (all, mid) {
                        const m = get(base, "media", mid);
                        node("media:" + mid, "media", "media", { kind: "media", id: mid }, m ? m.data.title : mid, 2, { type: m ? m.data.type : null });
                        if (!edges.some(function (x) { return x.from === "pages:" + p.id && x.to === "media:" + mid; })) { addEdge("pages:" + p.id, "media:" + mid, "embed", true); }
                        return all;
                    });
                });
            });
            Object.keys(nodes).forEach(function (id) { nodes[id].weight = weight[id] || 0; });
            const order = ["page", "orphan", "missing", "journal", "section", "tag", "media"];
            let list = Object.keys(nodes).map(function (id) { return nodes[id]; });
            const total = { nodes: list.length, edges: edges.length };
            const present = {};
            list.forEach(function (n) { present[n.category] = (present[n.category] || 0) + 1; });
            const keep = query.categories ? query.categories.split(",") : null;
            if (keep) { list = list.filter(function (n) { return keep.indexOf(n.category) >= 0; }); }
            if (query.around) {
                const start = nodes[query.around];
                if (!start || (keep && keep.indexOf(start.category) < 0)) { return fail(404, "graph.node_not_found", "No such node", { id: query.around }); }
                const depth = Math.min(3, Math.max(1, Number(query.depth) || 1));
                const near = {};
                near[start.id] = 0;
                for (let d = 1; d <= depth; d += 1) {
                    edges.forEach(function (e) {
                        if (near[e.from] === d - 1 && near[e.to] === undefined) { near[e.to] = d; }
                        if (near[e.to] === d - 1 && near[e.from] === undefined) { near[e.from] = d; }
                    });
                }
                list = list.filter(function (n) { return near[n.id] !== undefined; });
            }
            const shown = {};
            list.forEach(function (n) { shown[n.category] = (shown[n.category] || 0) + 1; });
            let out = list;
            let outEdges = edges.filter(function (e) { return out.some(function (n) { return n.id === e.from; }) && out.some(function (n) { return n.id === e.to; }); });
            if (query.view === "categories") {
                const open = query.open ? query.open.split(",") : [];
                const catOf = function (id) { const n = nodes[id]; return open.indexOf(n.category) >= 0 ? id : "category:" + n.category; };
                const cats = {};
                out = out.filter(function (n) { return open.indexOf(n.category) >= 0; });
                list.forEach(function (n) { if (open.indexOf(n.category) < 0) { cats[n.category] = cats[n.category] || { id: "category:" + n.category, category: n.category, kind: "category", ref: null, label: null, layer: n.layer, weight: 0, count: 0, info: null }; cats[n.category].count += 1; cats[n.category].weight += n.weight; } });
                out = out.concat(Object.keys(cats).map(function (c) { return cats[c]; }));
                const merged = {};
                outEdges.forEach(function (e) {
                    const f = catOf(e.from);
                    const t = catOf(e.to);
                    if (f === t && f.indexOf("category:") === 0) { return; }
                    const key = f + ">" + t + ">" + e.kind;
                    if (!merged[key]) { merged[key] = { from: f, to: t, kind: e.kind, weak: e.weak, label: null, count: 0 }; }
                    merged[key].count += 1;
                });
                outEdges = Object.keys(merged).map(function (k) { return merged[k]; });
            }
            const max = Math.min(5000, Math.max(1, Number(query.limit) || 2000));
            let truncated = false;
            if (out.length > max) {
                out = out.slice().sort(function (a, b) { return (b.id === query.around ? 1 : 0) - (a.id === query.around ? 1 : 0) || b.weight - a.weight || order.indexOf(a.category) - order.indexOf(b.category) || natural(a.id, b.id); }).slice(0, max);
                outEdges = outEdges.filter(function (e) { return out.some(function (n) { return n.id === e.from; }) && out.some(function (n) { return n.id === e.to; }); });
                truncated = true;
            }
            const cats = order.filter(function (c) { return present[c]; }).map(function (c) { return { category: c, layer: c === "section" ? 1 : c === "tag" || c === "media" ? 2 : 0, count: present[c], shown: shown[c] || 0 }; });
            return reply(200, { data: { mode: bases[base].info.mode, view: query.view === "categories" ? "categories" : "nodes", nodes: clone(out), edges: outEdges, categories: cats, truncated: truncated, total: total }, rev: rev(base) });
        }

        /* ---------- History, revert, trash, purge (4.D sections 2 to 4) ---------- */
        function labelOfSnapshot(data) { return data ? data.title || data.name || data.date || null : null; }
        function historyRoute(req, base, kind, id, parts, query) {
            const keyHist = (bases[base].hist || {})[kind + "/" + id];
            const cur = get(base, kind, id);
            if (cur) { env.seedHist(base, kind, cur); }
            const hist = (bases[base].hist || {})[kind + "/" + id];
            if (!hist || !hist.length) { return fail(404, "storage.not_found", "No record " + kind + "/" + id); }
            if (parts[4] === "history" && parts.length === 5 && req.method === "GET") {
                let from = query.cursor ? Number(query.cursor) : 0;
                let n = Math.min(1000, Number(query.limit) || 100);
                const all = hist.slice().reverse().map(function (r) { return { rev: r.rev, date: r.date, author: r.author, ai: r.ai, op: r.op }; });
                return reply(200, { data: all.slice(from, from + n), rev: rev(base), next: from + n < all.length ? String(from + n) : null });
            }
            if (parts[4] === "history" && parts.length === 6 && req.method === "GET") {
                const r = hist.filter(function (x) { return String(x.rev) === parts[5]; })[0];
                if (!r) { return fail(404, "storage.revision_not_found", "No such revision"); }
                return reply(200, { data: { rev: r.rev, date: r.date, author: r.author, ai: r.ai, op: r.op, data: clone(r.data) }, rev: cur ? cur.rev : hist[hist.length - 1].rev });
            }
            if (parts[4] === "revert" && req.method === "POST") {
                if (env.readOnly()) { return fail(403, "storage.read_only", "The base is open read-only"); }
                const given = ifMatch(req);
                if (typeof given !== "number") { return given; }
                const now = cur ? cur.rev : hist[hist.length - 1].rev;
                if (given !== now) { return fail(409, "storage.conflict", "The record changed", { rev: now }); }
                const want = req.body && req.body.rev;
                let target;
                if (want === undefined || want === null) { target = hist.slice().reverse().filter(function (r) { return r.op !== "delete"; })[0]; }
                else { target = hist.filter(function (r) { return r.rev === want; })[0]; }
                if (!target) { return fail(404, "storage.revision_not_found", "No such revision"); }
                if (target.op === "delete") { return fail(400, "api.bad_request", "Use DELETE", { detail: "use DELETE" }); }
                if (cur && target.rev === cur.rev) { return reply(200, { data: clone(cur), rev: cur.rev }); }
                const made = put(base, kind, id, target.data, writer(req), "revert");
                return reply(200, { data: clone(made), rev: made.rev });
            }
            return fail(405, "server.method_not_allowed", req.method + " is not allowed here");
        }
        function trash(base, query) {
            const rows = [];
            const hist = bases[base].hist || {};
            Object.keys(hist).forEach(function (key) {
                const at = key.indexOf("/");
                const kind = key.slice(0, at);
                const id = key.slice(at + 1);
                const h = hist[key];
                const last = h[h.length - 1];
                if (!last || last.op !== "delete" || get(base, kind, id)) { return; }
                if (query.kind && query.kind !== kind) { return; }
                const before = h.slice().reverse().filter(function (r) { return r.op !== "delete"; })[0];
                rows.push({ kind: kind, id: id, rev: last.rev, date: last.date, author: last.author, ai: last.ai, label: before ? labelOfSnapshot(before.data) : null });
            });
            rows.sort(function (a, b) { return a.date < b.date ? 1 : a.date > b.date ? -1 : 0; });
            return reply(200, { data: rows.slice(0, Math.min(1000, Number(query.limit) || 100)), rev: rev(base), next: null });
        }
        function purgePlan(base, body, apply) {
            if (!body || (body.before === undefined) === (body.keep === undefined)) { return bad("exactly one of before / keep"); }
            if (body.keep !== undefined && !(Number.isInteger(body.keep) && body.keep >= 1 && body.keep <= 100000)) { return bad("keep: 1 to 100000"); }
            let revisions = 0;
            let records = 0;
            const hist = bases[base].hist || {};
            Object.keys(hist).forEach(function (key) {
                const kind = key.slice(0, key.indexOf("/"));
                if (body.kinds && body.kinds.indexOf(kind) < 0) { return; }
                const h = hist[key];
                const deleted = h.length && h[h.length - 1].op === "delete";
                if (deleted && body.trash) {
                    const old = body.before === undefined || h[h.length - 1].date < body.before;
                    if (old) { revisions += h.length; records += 1; if (apply) { delete hist[key]; } return; }
                }
                const keepLast = deleted ? h.length - 2 : h.length - 1; // the latest revision (before the deletion) always stays
                const drop = h.map(function (r, i) {
                    if (i === keepLast || (deleted && i === h.length - 1)) { return false; }
                    if (body.before !== undefined) { return r.date < body.before; }
                    return i < h.length - body.keep - (deleted ? 1 : 0);
                });
                const n = drop.filter(Boolean).length;
                if (n) { revisions += n; if (apply) { hist[key] = h.filter(function (r, i) { return !drop[i]; }); } }
            });
            return { revisions: revisions, records: records };
        }
        function purgeRoute(req, base, parts) {
            if (parts.length === 3 && req.method === "GET") { return reply(200, { data: purges[base] || null, rev: rev(base) }); }
            if (req.method !== "POST") { return fail(405, "server.method_not_allowed", req.method + " is not allowed here"); }
            if (env.readOnly()) { return fail(403, "storage.read_only", "The base is open read-only"); }
            const body = req.body || {};
            if (parts[3] === "plan") {
                const plan = purgePlan(base, body, false);
                if (typeof plan.then === "function") { return plan; }
                return reply(200, { data: { revisions: plan.revisions, records: plan.records, size: 1048576, backup: !!bases[base].backup }, rev: rev(base) });
            }
            if (purges[base] && purges[base].state === "running") { return fail(409, "storage.purge_busy", "A purge is running"); }
            const done = purgePlan(base, body, true);
            if (typeof done.then === "function") { return done; }
            const hadBackup = !!bases[base].backup;
            if (body.backup) { bases[base].backup = false; }
            const job = { id: "purge-" + (blobCounter += 1), kind: "purge", base: base, state: "done", progress: 100, stage: "save", result: { revisions: done.revisions, records: done.records, blobs: 0, backup: hadBackup && !body.backup, size: { before: 1048576, after: 917504 } }, error: null };
            purges[base] = job;
            env.send("job", { id: job.id, kind: "purge", base: base, state: "done", progress: 100, stage: "save" });
            return reply(202, { data: clone(job), rev: rev(base) });
        }

        /* ---------- Tables (4.C) ---------- */
        const COL_TYPES = ["text", "number", "select", "multiselect", "person", "date", "checkbox", "rating", "url", "relation", "file"];
        const OPS = {
            text: ["contains", "eq", "neq", "empty", "notempty"], number: ["eq", "neq", "gt", "gte", "lt", "lte", "empty", "notempty"], select: ["is", "neq", "empty", "notempty"],
            multiselect: ["has", "hasnot", "empty", "notempty"], person: ["is", "neq", "empty", "notempty"], date: ["is", "before", "after", "empty", "notempty"], checkbox: ["is"],
            rating: ["eq", "gt", "gte", "lt", "lte"], url: ["contains", "empty", "notempty"], relation: ["has", "hasnot", "empty", "notempty"], file: ["has", "hasnot", "empty", "notempty"],
        };
        const LIST_TYPES = { multiselect: true, relation: true, file: true };
        const GROUPABLE = { select: true, multiselect: true, person: true, checkbox: true, rating: true };
        function emptyOf(type) { return LIST_TYPES[type] ? [] : type === "checkbox" ? false : type === "rating" ? 0 : type === "number" ? null : ""; }
        function isEmpty(type, v) { return v === undefined || v === null || v === "" || v === false && type !== "checkbox" || (Array.isArray(v) && !v.length) || (type === "rating" && v === 0); }
        function colOf(table, id) { return table.columns.filter(function (c) { return c.id === id; })[0] || null; }
        function cellLabel(base, col, v, lang) {
            if (Array.isArray(v)) {
                return v.map(function (id) {
                    if (col.type === "file") { const m = get(base, "media", id); return m ? pick(m.data.title, lang) : id; }
                    if (!col.target || col.target === "pages") { const p = get(base, "pages", id); return p ? p.data.title : id; }
                    const row = get(base, "rows", id);
                    const t = get(base, "tables", col.target);
                    return row && t ? pick(row.data.cells[t.data.columns[0].id], lang) : id;
                }).join(", ");
            }
            if (typeof v === "object" && v !== null) { return pick(v, lang); }
            return v === undefined || v === null ? "" : String(v);
        }
        function cellValue(col, v, lang) { return col.type === "text" ? pick(v, lang) : v; }
        function dayValue(value, today) {
            const m = /^today(?:([+-])(\d+))?$/.exec(value);
            return m ? addDays(today, m[1] ? (m[1] === "-" ? -1 : 1) * Number(m[2]) : 0) : value;
        }
        function matches(base, col, cell, op, value, lang, today) {
            const v = cellValue(col, cell, lang);
            const empty = isEmpty(col.type, cell);
            if (op === "empty") { return empty; }
            if (op === "notempty") { return !empty; }
            if (op === "neq" || op === "hasnot") {
                if (empty) { return true; }
                if (op === "hasnot") { return (cell || []).indexOf(value) < 0; }
                return col.type === "text" ? fold(v) !== fold(value) : col.type === "number" ? Number(v) !== Number(value) : String(v) !== String(value);
            }
            if (empty && col.type !== "checkbox" && col.type !== "rating") { return false; }
            if (op === "contains") { return fold(v).indexOf(fold(value)) >= 0; }
            if (op === "eq") { return col.type === "text" ? fold(v) === fold(value) : Number(v) === Number(value); }
            if (op === "is") { return col.type === "checkbox" ? !!v === (value === "true") : String(v) === value; }
            if (op === "has") { return (cell || []).indexOf(value) >= 0; }
            if (op === "gt") { return Number(v) > Number(value); }
            if (op === "gte") { return Number(v) >= Number(value); }
            if (op === "lt") { return Number(v) < Number(value); }
            if (op === "lte") { return Number(v) <= Number(value); }
            if (op === "before") { return String(v) < dayValue(value, today); }
            if (op === "after") { return String(v) > dayValue(value, today); }
            return false;
        }
        function summarise(col, rows, kind) {
            const vals = rows.map(function (r) { return r.data.cells[col.id]; }).filter(function (v) { return !isEmpty(col.type, v); });
            if (kind === "count") { return vals.length; }
            if (kind === "checked") { return rows.filter(function (r) { return r.data.cells[col.id] === true; }).length; }
            if (kind === "unique") { return new Set(vals.map(function (v) { return JSON.stringify(v); })).size; }
            if (kind === "empty") { return rows.length - vals.length; }
            if (!vals.length) { return null; }
            if (kind === "earliest") { return vals.slice().sort()[0]; }
            if (kind === "latest") { return vals.slice().sort().pop(); }
            const nums = vals.map(Number);
            if (kind === "sum") { return nums.reduce(function (a, b) { return a + b; }, 0); }
            if (kind === "min") { return Math.min.apply(null, nums); }
            if (kind === "max") { return Math.max.apply(null, nums); }
            if (kind === "average") { return Math.round(nums.reduce(function (a, b) { return a + b; }, 0) / nums.length * 100) / 100; }
            return null;
        }
        function tableQuery(base, tid, query) {
            const table = get(base, "tables", tid);
            if (!table) { return fail(404, "storage.not_found", "No table " + tid); }
            const lang = query.lang || null;
            const today = query.today || localDay();
            const view = query.view ? (table.data.views || []).filter(function (v) { return v.id === query.view; })[0] : null;
            const qerr = function (detail) { return fail(400, "notebook.table_query", "Invalid query", { detail: detail }); };
            const cerr = function (id) { return fail(400, "notebook.table_column", "Unknown column", { detail: id }); };
            if (query.view && !view) { return qerr("view: unknown"); }
            const filters = query._all.filter ? query._all.filter.filter(function (f) { return f !== ""; }).map(function (f) {
                const a = f.indexOf(":");
                const b = f.indexOf(":", a + 1);
                return { col: f.slice(0, a), op: b < 0 ? f.slice(a + 1) : f.slice(a + 1, b), value: b < 0 ? "" : f.slice(b + 1) };
            }) : query._all.filter ? [] : (view && view.filters) || [];
            const sorts = query._all.sort ? query._all.sort.filter(function (s) { return s !== ""; }).map(function (s) { const i = s.lastIndexOf(":"); return { col: s.slice(0, i), dir: s.slice(i + 1) }; }) : (view && view.sorts) || [];
            let rows = live(base, "rows").filter(function (r) { return r.data.table === tid; });
            const total = rows.length;
            for (let i = 0; i < filters.length; i += 1) {
                const col = colOf(table.data, filters[i].col);
                if (!col) { return cerr(filters[i].col); }
                if (OPS[col.type].indexOf(filters[i].op) < 0) { return qerr("op: " + filters[i].op + " does not fit " + col.type); }
                if (col.type === "number" && filters[i].value !== "" && isNaN(Number(filters[i].value))) { return qerr("value: not a number"); }
            }
            rows = rows.filter(function (r) {
                return filters.every(function (f) { const col = colOf(table.data, f.col); return matches(base, col, r.data.cells[f.col], f.op, f.value, lang, today); });
            });
            if (query.q) {
                const words = fold(query.q).split(/\s+/).filter(Boolean);
                rows = rows.filter(function (r) {
                    const hay = table.data.columns.map(function (c) { const v = r.data.cells[c.id]; return fold(typeof v === "object" && v !== null && !Array.isArray(v) ? Object.keys(v).map(function (k) { return v[k]; }).join(" ") : cellLabel(base, c, v, lang)); }).join(" ");
                    return words.every(function (w) { return hay.indexOf(w) >= 0; });
                });
            }
            const order = rows.map(function (r, i) { return { r: r, i: i }; });
            sorts.slice().reverse().forEach(function (s) {
                const col = s.col[0] === "@" ? null : colOf(table.data, s.col);
                if (!col && s.col[0] !== "@") { return; }
                const dir = s.dir === "desc" ? -1 : 1;
                order.sort(function (x, y) {
                    if (!col) { const f = s.col === "@updated" ? "updated" : "created"; return dir * numCompare(x.r[f], y.r[f]) || x.i - y.i; }
                    const a = x.r.data.cells[col.id];
                    const b = y.r.data.cells[col.id];
                    const ea = isEmpty(col.type, a) && col.type !== "checkbox";
                    const eb = isEmpty(col.type, b) && col.type !== "checkbox";
                    if (ea || eb) { return ea && eb ? x.i - y.i : ea ? 1 : -1; }
                    let c;
                    if (col.type === "number" || col.type === "rating") { c = numCompare(Number(a), Number(b)); }
                    else if (col.type === "checkbox") { c = numCompare(a ? 1 : 0, b ? 1 : 0); }
                    else if (col.type === "select") { const o = col.options || []; const ia = o.indexOf(a) < 0 ? 1e6 : o.indexOf(a); const ib = o.indexOf(b) < 0 ? 1e6 : o.indexOf(b); c = ia !== ib ? ia - ib : natural(String(a), String(b)); }
                    else if (col.type === "date") { c = numCompare(String(a), String(b)); }
                    else { c = natural(cellLabel(base, col, cellValue(col, a, lang), lang), cellLabel(base, col, cellValue(col, b, lang), lang)); }
                    return dir * c || x.i - y.i;
                });
            });
            rows = order.map(function (o) { return o.r; });
            const groupId = query.group || (view && view.type === "kanban" && !query.group ? view.groupBy : null);
            let groups;
            if (groupId) {
                const col = colOf(table.data, groupId);
                if (!col) { return cerr(groupId); }
                if (!GROUPABLE[col.type]) { return qerr("group: the column cannot group"); }
                const keys = col.type === "checkbox" ? ["true", "false"] : col.type === "rating" ? ["5", "4", "3", "2", "1", "0"] : (col.options || []).slice();
                const counts = {};
                const of = function (r) {
                    const v = r.data.cells[groupId];
                    if (col.type === "checkbox") { return [String(!!v)]; }
                    if (col.type === "rating") { return [String(v || 0)]; }
                    if (Array.isArray(v)) { return v.length ? v : [""]; }
                    return [v === undefined || v === null ? "" : String(v)];
                };
                rows.forEach(function (r) { of(r).forEach(function (k) { if (counts[k] === undefined) { counts[k] = 0; if (keys.indexOf(k) < 0 && k !== "") { keys.push(k); } } counts[k] += 1; }); });
                groups = keys.filter(function (k) { return k !== ""; }).map(function (k) { return { key: k, count: counts[k] || 0 }; });
                if (col.type !== "checkbox" && col.type !== "rating") { groups.push({ key: "", count: counts[""] || 0 }); }
                if (query.key !== undefined) { rows = rows.filter(function (r) { return of(r).indexOf(query.key) >= 0; }); }
            }
            const summaries = {};
            (query._all.sum || []).forEach(function (s) {
                const i = s.indexOf(":");
                const col = colOf(table.data, s.slice(0, i));
                if (!col) { return; }
                summaries[col.id] = summarise(col, rows, s.slice(i + 1));
            });
            const matched = rows.length;
            const from = query.cursor ? Number(query.cursor) : 0;
            let n = query.limit === undefined ? 100 : Number(query.limit);
            if (!Number.isInteger(from) || from < 0 || !Number.isInteger(n) || n < 1 || n > 1000) { return qerr("limit or cursor"); }
            const cols = query.cols ? query.cols.split(",").concat([table.data.columns[0].id]) : null;
            const page = rows.slice(from, from + n).map(function (r) {
                const c = clone(r);
                if (cols) { Object.keys(c.data.cells).forEach(function (k) { if (cols.indexOf(k) < 0) { delete c.data.cells[k]; } }); }
                return c;
            });
            const body = { data: page, rev: rev(base), next: from + n < matched ? String(from + n) : null, total: matched, tableRows: total, tableRev: table.rev };
            if (groups) { body.groups = groups; }
            if (query._all.sum) { body.summaries = summaries; }
            return reply(200, body);
        }
        /* a value into the type of a column (4.C section 6 "Conversion") */
        function convert(col, value, type, options) {
            let txt;
            if (Array.isArray(value)) { txt = value.slice(); } else if (typeof value === "object" && value !== null) { txt = pick(value, null); } else if (value === true) { txt = "true"; } else if (value === false || value === null || value === undefined || value === 0 && col.type === "rating") { txt = ""; } else { txt = String(value); }
            const asText = Array.isArray(txt) ? txt.join(", ") : txt;
            const first = Array.isArray(txt) ? (txt[0] || "") : txt;
            if (type === "text") { return typeof value === "object" && value !== null && !Array.isArray(value) ? value : asText; }
            if (type === "number") { const n = Number(String(first).replace(",", ".")); return String(first).trim() === "" || !isFinite(n) ? null : n; }
            if (type === "rating") { const n = Math.round(Number(first)); return n >= 0 && n <= 5 ? n : 0; }
            if (type === "date") { const m = /^(\d{4}-\d{2}-\d{2})/.exec(String(first)); return m && isDay(m[1]) ? m[1] : ""; }
            if (type === "url") { return /^https?:\/\/\S+$/i.test(String(first)) ? String(first) : ""; }
            if (type === "checkbox") { return !(String(asText).trim() === "" || ["false", "0", "no", "non", "off"].indexOf(fold(String(asText).trim())) >= 0); }
            if (type === "select" || type === "person") { return String(first).slice(0, type === "person" ? 80 : 200); }
            if (type === "multiselect") { return Array.isArray(txt) ? txt : String(asText).split(",").map(function (x) { return x.trim(); }).filter(function (x, i, a) { return x && a.indexOf(x) === i; }); }
            return [];
        }
        function tableColumnRoute(req, base, tid, parts) {
            if (env.readOnly()) { return fail(403, "storage.read_only", "The base is open read-only"); }
            const table = get(base, "tables", tid);
            if (!table) { return fail(404, "storage.not_found", "No table " + tid); }
            const cid = parts[5];
            const col = colOf(table.data, cid);
            const given = ifMatch(req);
            if (typeof given !== "number") { return given; }
            if (given !== table.rev) { return fail(409, "storage.conflict", "The table changed", { rev: table.rev }); }
            const body = req.body || {};
            const cerr = function (detail) { return fail(400, "notebook.table_column", "Invalid column", { detail: detail }); };
            if (!col) { return cerr("unknown column"); }
            if (col === table.data.columns[0]) { return cerr("the title column cannot change"); }
            const rows = live(base, "rows").filter(function (r) { return r.data.table === tid; });
            const next = clone(table.data);
            const ncol = colOf(next, cid);
            let written = 0;
            let cleared = 0;
            if (req.method === "DELETE") {
                next.columns = next.columns.filter(function (c) { return c.id !== cid; });
                (next.views || []).forEach(function (v) {
                    v.filters = (v.filters || []).filter(function (f) { return f.col !== cid; });
                    v.sorts = (v.sorts || []).filter(function (s) { return s.col !== cid; });
                    ["groupBy", "dateCol", "cover"].forEach(function (k) { if (v[k] === cid) { delete v[k]; } });
                    ["order", "hidden"].forEach(function (k) { if (v[k]) { v[k] = v[k].filter(function (x) { return x !== cid; }); } });
                    ["widths", "sum"].forEach(function (k) { if (v[k]) { delete v[k][cid]; } });
                });
                rows.forEach(function (r) { if (r.data.cells[cid] !== undefined) { const d = clone(r.data); delete d.cells[cid]; put(base, "rows", r.id, d, writer(req)); written += 1; } });
                put(base, "tables", tid, next, writer(req));
                env.send("table", { base: base, table: tid, rev: get(base, "tables", tid).rev, rows: written });
                return reply(200, { data: { table: clone(get(base, "tables", tid)), rows: written, cleared: 0 }, rev: rev(base) });
            }
            if (req.method !== "POST") { return fail(405, "server.method_not_allowed", req.method + " is not allowed here"); }
            if (parts[6] === "options") {
                if (["select", "multiselect", "person"].indexOf(col.type) < 0) { return cerr("the column has no options"); }
                ncol.options = (ncol.options || []).map(function (o) { return o === body.from ? body.to : o; }).filter(function (o, i, a) { return a.indexOf(o) === i; });
                rows.forEach(function (r) {
                    const v = r.data.cells[cid];
                    const has = Array.isArray(v) ? v.indexOf(body.from) >= 0 : v === body.from;
                    if (!has) { return; }
                    const d = clone(r.data);
                    d.cells[cid] = Array.isArray(v) ? v.map(function (x) { return x === body.from ? body.to : x; }).filter(function (x, i, a) { return a.indexOf(x) === i; }) : body.to;
                    put(base, "rows", r.id, d, writer(req));
                    written += 1;
                });
                put(base, "tables", tid, next, writer(req));
                env.send("table", { base: base, table: tid, rev: get(base, "tables", tid).rev, rows: written });
                return reply(200, { data: { table: clone(get(base, "tables", tid)), rows: written, cleared: 0 }, rev: rev(base) });
            }
            if (parts[6] !== "type") { return fail(404, "server.not_found", "Unknown route"); }
            if (COL_TYPES.indexOf(body.type) < 0) { return cerr("unknown type"); }
            if (body.type === "relation" && body.target && body.target !== "pages" && !get(base, "tables", body.target)) { return cerr("unknown target"); }
            if (body.type === col.type && (body.target || "pages") === (col.target || "pages")) { return reply(200, { data: { table: clone(table), rows: 0, cleared: 0 }, rev: rev(base) }); }
            const samples = [];
            const seen = {};
            const out = rows.map(function (r) {
                const from = r.data.cells[cid];
                const to = convert(col, from, body.type, body.options);
                const lost = !isEmpty(col.type, from) && isEmpty(body.type, to);
                if (lost) { cleared += 1; if (samples.length < 5) { samples.push({ id: r.id, from: from, to: to }); } }
                if (body.type === "select" || body.type === "multiselect" || body.type === "person") { [].concat(to).forEach(function (x) { if (x) { seen[x] = true; } }); }
                return { r: r, to: to };
            });
            if (body.dryRun) { return reply(200, { data: { rows: rows.length, converted: rows.length - cleared, cleared: cleared, samples: samples }, rev: rev(base) }); }
            ncol.type = body.type;
            if (body.target) { ncol.target = body.target; } else { delete ncol.target; }
            if (["select", "multiselect", "person"].indexOf(body.type) >= 0) { ncol.options = body.options || (ncol.options || []).concat(Object.keys(seen).filter(function (x) { return (ncol.options || []).indexOf(x) < 0; })); } else { delete ncol.options; }
            out.forEach(function (o) { const d = clone(o.r.data); if (isEmpty(body.type, o.to)) { delete d.cells[cid]; } else { d.cells[cid] = o.to; } put(base, "rows", o.r.id, d, writer(req)); written += 1; });
            put(base, "tables", tid, next, writer(req));
            env.send("table", { base: base, table: tid, rev: get(base, "tables", tid).rev, rows: written });
            return reply(200, { data: { table: clone(get(base, "tables", tid)), rows: written, cleared: cleared }, rev: rev(base) });
        }
        /* the cell rules of a row write (4.C section 2) */
        function rowCheck(base, id, data, patch) {
            const tid = data.table;
            const table = get(base, "tables", tid || (id.indexOf(".") > 0 ? id.slice(0, id.indexOf(".")) : ""));
            if (!table) { return fail(404, "notebook.table_missing", "No such table", { detail: tid }); }
            if (id.indexOf(table.id + ".") !== 0) { return invalid("id: must start with the table id"); }
            if (data.table !== undefined && data.table !== table.id) { return invalid("table: cannot change"); }
            const cells = data.cells || {};
            const keys = Object.keys(cells);
            for (let i = 0; i < keys.length; i += 1) {
                const col = colOf(table.data, keys[i]);
                if (!col) { return fail(400, "notebook.table_column", "Unknown column", { detail: keys[i] }); }
                const v = cells[keys[i]];
                let ok = true;
                if (v === null || v === undefined) { ok = true; }
                else if (col.type === "number") { ok = typeof v === "number" && isFinite(v); }
                else if (col.type === "checkbox") { ok = typeof v === "boolean"; }
                else if (col.type === "rating") { ok = Number.isInteger(v) && v >= 0 && v <= 5; }
                else if (col.type === "date") { ok = v === "" || (typeof v === "string" && isDay(v)); }
                else if (col.type === "url") { ok = v === "" || /^https?:\/\/\S+$/i.test(v); }
                else if (LIST_TYPES[col.type]) { ok = Array.isArray(v) && v.length <= 100; }
                else if (col.type === "text") { ok = typeof v === "string" || typeof v === "object"; }
                else { ok = typeof v === "string"; }
                if (!ok) { return fail(400, "notebook.table_cell", "Invalid cell", { detail: keys[i] }); }
                if (v === null || isEmpty(col.type, v) && col.type !== "checkbox") { if (!patch) { delete cells[keys[i]]; } }
            }
            return null;
        }
        function tableWrite(req, base, kind, parts) {
            const data = req.body && req.body.data;
            if (!data || typeof data !== "object") { return null; }
            if (kind === "tables") {
                if (data.rows !== undefined) { return invalid("rows: are their own records"); }
                const cols = data.columns;
                if (cols !== undefined) {
                    if (!Array.isArray(cols) || !cols.length || cols.length > 100 || cols[0].type !== "text") { return fail(400, "notebook.table_column", "Invalid columns", { detail: "columns" }); }
                    const id = parts[3];
                    const old = id ? get(base, "tables", id) : null;
                    if (old) {
                        const bad = old.data.columns.filter(function (c) { const n = colOf(data, c.id); return !n || n.type !== c.type || (n.target || "") !== (c.target || ""); })[0];
                        if (bad && req.method !== "PATCH" || bad && req.method === "PATCH") { return fail(400, "notebook.table_column", "A column is missing or retyped", { detail: bad.id }); }
                    }
                    for (let i = 0; i < cols.length; i += 1) { if (COL_TYPES.indexOf(cols[i].type) < 0 || !/^[A-Za-z0-9_-]{1,64}$/.test(cols[i].id || "")) { return fail(400, "notebook.table_column", "Invalid column", { detail: cols[i].id }); } }
                }
                return null;
            }
            if (kind === "rows") {
                const id = parts[3] || (req.body && req.body.id) || "";
                if (!id && req.method === "POST") { req.body.id = (data.table || "") + ".n" + Date.now().toString(36) + env.nextId().slice(1); }
                const rowId = parts[3] || req.body.id;
                if (rowId && !/^[A-Za-z0-9_-]{1,64}\.[A-Za-z0-9_-]{1,63}$/.test(rowId)) { return invalid("id: <table>.<row>"); }
                const tbl = get(base, "tables", String(rowId).split(".")[0]);
                if (tbl && req.method === "POST" && live(base, "rows").filter(function (r) { return r.data.table === tbl.id; }).length >= 20000) { return limit("rows: 20000 per table"); }
                if (req.method === "PATCH") {
                    const cur = get(base, "rows", rowId);
                    if (!cur) { return null; }
                    const merged = env.mergePatch(clone(cur.data), clone(data));
                    return rowCheck(base, rowId, merged, true);
                }
                if (req.method === "POST") { data.table = data.table || String(rowId).split(".")[0]; }
                return rowCheck(base, rowId, data, false);
            }
            return null;
        }

        /* ---------- The handler ---------- */
        const handler = function (req, parts, query) {
            const base = parts[1];
            const kind = parts[2];
            const n = parts.length;
            const write = req.method !== "GET";
            if (kind === "blobs") { return blobRoute(req, parts, base); }
            if (kind === "settings" && parts[3] === "content" && n === 4) { return req.method === "GET" ? contentGet(base) : req.method === "PUT" ? contentPut(req, base) : fail(405, "server.method_not_allowed", "Not allowed"); }
            if (kind === "settings") { return fail(400, "notebook.unknown_kind", "Reserved kind", { detail: kind }); }
            if (kind === "graph" && n === 3 && req.method === "GET") { return graph(base, query); }
            if (kind === "trash" && n === 3 && req.method === "GET") { return trash(base, query); }
            if (kind === "purge") { return purgeRoute(req, base, parts); }
            const isNotebook = notebook(base);
            if (kind === "tables" && n >= 5 && isNotebook) {
                if (parts[4] === "rows" && n === 5 && req.method === "GET") { return tableQuery(base, parts[3], query); }
                if (parts[4] === "columns" && n >= 6) { return tableColumnRoute(req, base, parts[3], parts); }
            }
            if (n === 5 && parts[4] === "backlinks" && req.method === "GET") {
                if (!isNotebook || NOTEBOOK_KINDS.concat(["templates", "media", "tables"]).indexOf(kind) < 0) { return fail(400, "notebook.unknown_kind", "Not a Notebook kind", { detail: kind }); }
                return reply(200, { data: backlinks(base, kind, parts[3]), rev: rev(base) });
            }
            if (n === 5 && parts[4] === "use" && kind === "templates" && req.method === "POST") { return useTemplate(req, base, parts[3]); }
            if (n >= 5 && (parts[4] === "history" || parts[4] === "revert")) { return historyRoute(req, base, kind, parts[3], parts, query); }
            if (isNotebook && n === 3 && req.method === "GET") {
                if (kind === "calendar" && (query.from || query.to)) { return calendarRange(base, query); }
                if (kind === "tasks" && ["state", "tag", "page", "from", "to", "today", "sort"].some(function (k) { return query[k] !== undefined; })) { return taskFilter(base, query); }
                if (kind === "journal" && ["from", "to", "tag", "mood", "order"].some(function (k) { return query[k] !== undefined; })) { return journalFilter(base, query); }
            }
            if (isNotebook && write && (n === 3 || n === 4) && req.body && req.body.data && typeof req.body.data === "object") {
                if (env.readOnly()) { return fail(403, "storage.read_only", "The base is open read-only"); }
                if (kind === "journal" && req.method === "POST" && !req.body.id && req.body.data.date) { req.body.id = req.body.data.date; }
                const id = parts[3] || req.body.id || null;
                if (kind === "journal" && req.method === "POST" && id && get(base, "journal", id)) { return fail(409, "storage.conflict", "The entry exists", { rev: get(base, "journal", id).rev }); }
                if (kind === "tables" || kind === "rows") { return tableWrite(req, base, kind, parts); }
                if (req.method !== "DELETE") {
                    const res = normalise(base, kind, id, req.body.data, req, req.method === "PATCH");
                    if (res) { return res; }
                }
            }
            return null;
        };
        handler.upload = upload; // the binary variant of XN.api: the transport of the fake server takes it
        handler.blobs = blobs;
        return handler;
    };
})();
