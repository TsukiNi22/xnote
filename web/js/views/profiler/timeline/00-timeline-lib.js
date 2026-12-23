/* xnote POC - Profiler timeline model, pure (tests/profiler/timeline.test.js): days, the visible window (zoom, pan, presets), the ticks,
   the filters, the lanes, the clustering of dense events and the grouping by month.
   A window is {a, b}: two day numbers, both included. An event is {id, date, kind, who[], whereId, source, ...}. */
(function () {
    "use strict";

    const XN = window.XN;
    const pr = XN.profiler = XN.profiler || {};
    const tl = pr.timelineLib = {};
    const MIN_SPAN = 14;

    function parts(iso) { return String(iso).split("-").map(Number); }
    function day(iso) { const p = parts(iso); return Math.round(Date.UTC(p[0], (p[1] || 1) - 1, p[2] || 1) / 86400000); }
    function iso(n) { return new Date(n * 86400000).toISOString().slice(0, 10); }
    function pad(n) { return (n < 10 ? "0" : "") + n; }
    function first(y, m) { return day(y + "-" + pad(m) + "-01"); }
    tl.day = day;
    tl.iso = iso;
    tl.span = function (win) { return win.b - win.a + 1; };

    /* whole years from the first to the last date (events plus the extra dates given) */
    tl.extent = function (events, extra) {
        const dates = events.map(function (e) { return e.date; }).concat(extra || []).filter(Boolean).sort();
        const lo = dates.length ? parts(dates[0])[0] : 2000;
        const hi = dates.length ? parts(dates[dates.length - 1])[0] : lo;
        return { a: first(lo, 1), b: first(hi + 1, 1) - 1 };
    };
    /* keeps a window inside the extent, never smaller than two weeks */
    tl.fit = function (a, span, ext) {
        const size = Math.max(MIN_SPAN, Math.min(Math.round(span), tl.span(ext)));
        const from = Math.max(ext.a, Math.min(Math.round(a), ext.b - size + 1));
        return { a: from, b: from + size - 1 };
    };
    /* the window of a "go to": all | decade | year | month around a date */
    tl.windowFor = function (level, cursor, ext) {
        const p = parts(cursor);
        let a = ext.a;
        let b = ext.b;
        if (level === "decade") { const y = Math.floor(p[0] / 10) * 10; a = first(y, 1); b = first(y + 10, 1) - 1; }
        else if (level === "year") { a = first(p[0], 1); b = first(p[0] + 1, 1) - 1; }
        else if (level === "month") { a = first(p[0], p[1]); b = (p[1] === 12 ? first(p[0] + 1, 1) : first(p[0], p[1] + 1)) - 1; }
        /* a date outside the extent keeps its own window: it is simply empty */
        return b < ext.a || a > ext.b ? { a: a, b: b } : { a: Math.max(a, ext.a), b: Math.min(b, ext.b) };
    };
    tl.unitOf = function (win) { const s = tl.span(win); return s > 800 ? "year" : s > 62 ? "month" : "day"; };
    /* factor < 1 zooms in; anchor (0..1) is the point of the window that does not move */
    tl.zoom = function (win, factor, anchor, ext) {
        const span = tl.span(win);
        const size = Math.max(MIN_SPAN, Math.min(Math.round(span * factor), tl.span(ext)));
        const at = anchor === undefined || anchor === null ? 0.5 : anchor;
        return tl.fit(win.a + at * span - at * size, size, ext);
    };
    tl.pan = function (win, fraction, ext) {
        const span = tl.span(win);
        const shift = Math.round(span * fraction) || (fraction < 0 ? -1 : 1);
        return tl.fit(win.a + shift, span, ext);
    };
    /* position of a day in a window, 0..1 (the middle of the day) */
    tl.x = function (n, win) { return (n - win.a + 0.5) / tl.span(win); };

    /* at most about 14 labelled ticks: [{day, x, date}] */
    tl.ticks = function (win) {
        const unit = tl.unitOf(win);
        const out = [];
        const from = parts(iso(win.a));
        function add(n) { if (n >= win.a && n <= win.b) { out.push({ day: n, x: (n - win.a) / tl.span(win), date: iso(n) }); } }
        if (unit === "year") {
            const years = tl.span(win) / 365.25;
            const step = [1, 2, 5, 10, 20, 50].filter(function (s) { return years / s <= 14; })[0] || 100;
            for (let y = Math.ceil(from[0] / step) * step; first(y, 1) <= win.b; y += step) { add(first(y, 1)); }
        } else if (unit === "month") {
            const months = tl.span(win) / 30.44;
            const step = [1, 2, 3, 6].filter(function (s) { return months / s <= 14; })[0] || 12;
            let y = from[0];
            let m = Math.floor((from[1] - 1) / step) * step + 1;
            while (first(y, m) <= win.b) {
                add(first(y, m));
                m += step;
                if (m > 12) { m -= 12; y += 1; }
            }
        } else {
            const step = [1, 2, 5, 7].filter(function (s) { return tl.span(win) / s <= 16; })[0] || 14;
            for (let n = win.a; n <= win.b; n += step) { add(n); }
        }
        return out;
    };

    /* f = {kind, entity, source, confidence}; "" keeps everything, source "none" keeps the events without one */
    tl.filter = function (events, f) {
        return events.filter(function (e) {
            if (f.kind && e.kind !== f.kind) { return false; }
            if (f.entity && e.who.indexOf(f.entity) < 0 && e.whereId !== f.entity) { return false; }
            if (f.source && (f.source === "none" ? !!e.source : e.source !== f.source)) { return false; }
            return !f.confidence || e.confidence === f.confidence;
        });
    };
    /* by "kind": one lane per kind, the fullest first. by "entity": opts.first then the busiest ones, the rest in the lane "" */
    tl.lanes = function (events, by, opts) {
        const o = opts || {};
        const map = {};
        events.forEach(function (e) {
            (by === "kind" ? [e.kind] : e.who).forEach(function (id) { (map[id] = map[id] || []).push(e); });
        });
        const ids = Object.keys(map).sort(function (a, b) {
            if (by === "entity" && (a === o.first || b === o.first)) { return a === o.first ? -1 : 1; }
            return map[b].length - map[a].length || (a < b ? -1 : 1);
        });
        const max = o.max || 8;
        const shown = ids.length > max ? ids.slice(0, max - 1) : ids;
        const out = shown.map(function (id) { return { id: id, events: map[id] }; });
        const rest = events.filter(function (e) {
            const keys = by === "kind" ? [e.kind] : e.who;
            return !keys.some(function (k) { return shown.indexOf(k) >= 0; });
        });
        if (rest.length) { out.push({ id: "", events: rest }); }
        return out;
    };
    /* events of the window closer than `gap` (fraction of the width) share one mark: [{x, events, from, to}] */
    tl.cluster = function (events, win, gap) {
        const inside = events.map(function (e) { return { e: e, n: day(e.date) }; }).filter(function (v) { return v.n >= win.a && v.n <= win.b; })
            .sort(function (u, v) { return u.n - v.n; });
        const groups = [];
        inside.forEach(function (v) {
            const x = tl.x(v.n, win);
            let g = groups[groups.length - 1];
            if (!g || x - g.start >= gap) { g = { start: x, sum: 0, events: [], from: v.e.date, to: v.e.date }; groups.push(g); }
            g.sum += x;
            g.events.push(v.e);
            g.to = v.e.date;
        });
        return groups.map(function (g) { return { x: g.sum / g.events.length, events: g.events, from: g.from, to: g.to }; });
    };
    tl.histogram = function (events, ext, bins) {
        const out = [];
        for (let i = 0; i < bins; i += 1) { out.push(0); }
        events.forEach(function (e) {
            const i = Math.floor((day(e.date) - ext.a) / tl.span(ext) * bins);
            if (i >= 0 && i < bins) { out[i] += 1; }
        });
        return out;
    };
    tl.inWindow = function (events, win) { return events.filter(function (e) { const n = day(e.date); return n >= win.a && n <= win.b; }); };
    /* sorted events -> [{key: "2024-10", y, m, events}] */
    tl.months = function (events) {
        const out = [];
        events.forEach(function (e) {
            const key = e.date.slice(0, 7);
            let g = out[out.length - 1];
            if (!g || g.key !== key) { g = { key: key, y: Number(key.slice(0, 4)), m: Number(key.slice(5)), events: [] }; out.push(g); }
            g.events.push(e);
        });
        return out;
    };
})();
