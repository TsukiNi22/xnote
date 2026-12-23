/* xnote POC - Notebook calendar and journal logic, DOM-free (tested by tests/notebook/notebook.test.js): month grid, weeks, keyboard
   moves between days, items of a day (events, tasks, journal), event moves, journal filters, grouping, "on this day".
   Namespaces: XN.notebook.cal, XN.notebook.jr, and XN.notebook.monthGrid. */
(function () {
    "use strict";

    const XN = window.XN;
    const U = XN.util;
    const nb = (XN.notebook = XN.notebook || {});
    const cal = (nb.cal = {});
    const jr = (nb.jr = {});

    /* weeks (Monday first) of a month: [[iso | null x7] x n] */
    nb.monthGrid = function (year, month0) {
        const lead = (new Date(year, month0, 1).getDay() + 6) % 7;
        const days = new Date(year, month0 + 1, 0).getDate();
        const cells = [];
        for (let i = 0; i < lead; i += 1) { cells.push(null); }
        for (let d = 1; d <= days; d += 1) { cells.push(year + "-" + U.pad2(month0 + 1) + "-" + U.pad2(d)); }
        while (cells.length % 7) { cells.push(null); }
        const weeks = [];
        for (let i = 0; i < cells.length; i += 7) { weeks.push(cells.slice(i, i + 7)); }
        return weeks;
    };
    /* the full weeks around a month, the days of the neighbour months included */
    cal.monthWeeks = function (iso) {
        const first = iso.slice(0, 7) + "-01";
        let day = cal.weekStart(first);
        const weeks = [];
        do {
            const week = [];
            for (let i = 0; i < 7; i += 1) { week.push(day); day = U.addDays(day, 1); }
            weeks.push(week);
        } while (day.slice(0, 7) === iso.slice(0, 7));
        return weeks;
    };
    cal.weekStart = function (iso) { return U.addDays(iso, -((U.parseISO(iso).getDay() + 6) % 7)); };
    cal.week = function (iso) {
        const start = cal.weekStart(iso);
        const out = [];
        for (let i = 0; i < 7; i += 1) { out.push(U.addDays(start, i)); }
        return out;
    };
    cal.addMonths = function (iso, n) {
        const d = U.parseISO(iso);
        const target = new Date(d.getFullYear(), d.getMonth() + n, 1);
        const days = new Date(target.getFullYear(), target.getMonth() + 1, 0).getDate();
        target.setDate(Math.min(d.getDate(), days));
        return U.iso(target);
    };
    cal.weekNumber = function (iso) {
        const thursday = U.addDays(cal.weekStart(iso), 3); // the Thursday decides the ISO week year
        return 1 + Math.floor(U.diffDays(thursday, thursday.slice(0, 4) + "-01-01") / 7);
    };
    /* keyboard move from a day: the new day, or null when the key is not a move */
    cal.keyMove = function (iso, key, shift) {
        switch (key) {
            case "ArrowLeft": return U.addDays(iso, -1);
            case "ArrowRight": return U.addDays(iso, 1);
            case "ArrowUp": return U.addDays(iso, -7);
            case "ArrowDown": return U.addDays(iso, 7);
            case "Home": return cal.weekStart(iso);
            case "End": return U.addDays(cal.weekStart(iso), 6);
            case "PageUp": return cal.addMonths(iso, shift ? -12 : -1);
            case "PageDown": return cal.addMonths(iso, shift ? 12 : 1);
            default: return null;
        }
    };

    cal.KINDS = ["meeting", "deadline", "personal", "travel", "focus"];
    /* items of one day: events (timed after all-day), then tasks due, then the journal entry */
    cal.itemsOf = function (data, iso, show) {
        const on = function (key) { return !show || show[key] !== false; };
        const out = [];
        if (on("events")) {
            data.events.filter(function (e) { return e.date <= iso && (e.end || e.date) >= iso; })
                .sort(function (a, b) { return (a.time || "").localeCompare(b.time || "") || a.title.localeCompare(b.title); })
                .forEach(function (e) { out.push({ type: "event", id: e.id, kind: e.kind, title: e.title, time: e.time || "", end: e.endTime || "", date: iso, ref: e }); });
        }
        if (on("tasks")) {
            data.tasks.forEach(function (t) { if (t.due === iso) { out.push({ type: "task", id: t.id, kind: "task", title: t.title, time: "", end: "", date: iso, done: t.done, ref: t }); } });
        }
        if (on("journal")) {
            data.journal.forEach(function (j) { if (j.date === iso) { out.push({ type: "journal", id: "j" + iso, kind: "journal", title: "", time: "", end: "", date: iso, ref: j }); } });
        }
        return out;
    };
    /* move an event or a task to another day (a multi-day event keeps its length); journal entries do not move */
    cal.move = function (item, iso) {
        if (item.type === "task") { item.ref.due = iso; return true; }
        if (item.type !== "event") { return false; }
        const e = item.ref;
        if (e.end) { e.end = U.addDays(iso, U.diffDays(e.end, e.date)); }
        e.date = iso;
        return true;
    };
    /* check a quick form: returns the key of the first problem, or "" */
    cal.problem = function (event) {
        if (!String(event.title || "").trim()) { return "title"; }
        if (!/^\d{4}-\d{2}-\d{2}$/.test(event.date || "")) { return "date"; }
        if (event.endTime && (!event.time || event.endTime <= event.time)) { return "end"; }
        return "";
    };
    /* upcoming days that have something, from `from`: [{date, items}] */
    cal.agenda = function (data, from, days, show) {
        const out = [];
        for (let i = 0; i < days; i += 1) {
            const date = U.addDays(from, i);
            const items = cal.itemsOf(data, date, show);
            if (items.length) { out.push({ date: date, items: items }); }
        }
        return out;
    };

    /* ---------- Journal ---------- */
    jr.byDate = function (journal) {
        const out = {};
        journal.forEach(function (j) { out[j.date] = j; });
        return out;
    };
    /* filter {q, tag, mood, month} - newest first */
    jr.filter = function (journal, f) {
        const q = String(f.q || "").trim();
        let out = journal.filter(function (j) {
            if (f.tag && (j.tags || []).indexOf(f.tag) < 0) { return false; }
            if (f.mood && j.mood !== f.mood) { return false; }
            return !f.month || j.date.slice(0, 7) === f.month;
        });
        if (q) {
            out = XN.search.filter(out, q, { keepOrder: true, fields: [
                { key: "body", get: function (j) { return j.body; } }, { key: "tags", get: function (j) { return (j.tags || []).join(" "); } }, { key: "meta", get: function (j) { return j.date; } }] });
        }
        return out.slice().sort(function (a, b) { return a.date < b.date ? 1 : -1; });
    };
    /* [{month: "YYYY-MM", entries}] from a newest-first list */
    jr.groupByMonth = function (entries) {
        const out = [];
        entries.forEach(function (j) {
            const month = j.date.slice(0, 7);
            if (!out.length || out[out.length - 1].month !== month) { out.push({ month: month, entries: [] }); }
            out[out.length - 1].entries.push(j);
        });
        return out;
    };
    /* the entries of the same day one week, one month and every year before */
    jr.onThisDay = function (journal, iso) {
        const map = jr.byDate(journal);
        const out = [];
        const add = function (date, ago, n) { if (map[date]) { out.push({ entry: map[date], ago: ago, n: n }); } };
        add(U.addDays(iso, -7), "week", 1);
        add(cal.addMonths(iso, -1), "month", 1);
        journal.filter(function (j) { return j.date.slice(5) === iso.slice(5) && j.date < iso; })
            .sort(function (a, b) { return a.date < b.date ? 1 : -1; })
            .forEach(function (j) { out.push({ entry: j, ago: "year", n: Number(iso.slice(0, 4)) - Number(j.date.slice(0, 4)) }); });
        return out;
    };
    /* consecutive days with an entry, ending today (or yesterday when today is not written yet) */
    jr.streak = function (journal, today) {
        const map = jr.byDate(journal);
        let day = map[today] ? today : U.addDays(today, -1);
        let n = 0;
        while (map[day]) { n += 1; day = U.addDays(day, -1); }
        return n;
    };
    jr.tags = function (journal) {
        const count = {};
        journal.forEach(function (j) { (j.tags || []).forEach(function (t) { count[t] = (count[t] || 0) + 1; }); });
        return Object.keys(count).sort(function (a, b) { return count[b] - count[a] || a.localeCompare(b); });
    };
    /* append a quick line to the entry of a day (created when missing); #words become tags */
    jr.quickAdd = function (journal, date, text, now) {
        const line = String(text).trim();
        if (!line) { return null; }
        let entry = jr.byDate(journal)[date];
        if (!entry) { entry = { date: date, mood: 3, body: "", tags: [] }; journal.unshift(entry); }
        entry.body = (entry.body ? entry.body.replace(/\s+$/, "") + "\n" : "") + (entry.body && !/(^|\n)- [^\n]*$/.test(entry.body.replace(/\s+$/, "")) ? "\n" : "") + "- " + (now ? now + " " : "") + line;
        jr.mergeTags(entry, line);
        return entry;
    };
    jr.mergeTags = function (entry, text) {
        entry.tags = entry.tags || [];
        const re = /(^|\s)#([A-Za-zÀ-ɏ][\w-]*)/g;
        let m;
        while ((m = re.exec(text))) { if (entry.tags.indexOf(m[2]) < 0) { entry.tags.push(m[2]); } }
        return entry.tags;
    };
})();
