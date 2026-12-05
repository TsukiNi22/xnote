/* xnote POC - Notebook tables, the four layouts: grid (spreadsheet keyboard, frozen first column, resize, summaries), board,
   gallery and calendar. Each is nb.tview.<type>(api) -> node, api {ctx, st, table, view, rows, redraw(focusKey),
   openRow(row), addRow(preset, edit), columnMenu(anchor, col)}. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;
    const ui = XN.ui;
    const t = XN.t;
    const U = XN.util;
    const tbl = nb.tbl;
    const tcell = nb.tcell;
    const pick = XN.i18n.pick;
    const tview = (nb.tview = {});
    const STEP = 20; // pixels of a keyboard or menu resize
    const MAX_MONTH = 4; // rows drawn in a day of the calendar
    const CARD_FIELDS = 4; // properties on a card
    const INLINE = ["text", "number", "date", "url"];

    /* ---------- Grid ---------- */
    tview.table = function (api) {
        const table = api.table;
        const view = api.view;
        const st = api.st;
        const cols = tbl.columns(table, view);
        const group = view.groupBy ? tbl.column(table, view.groupBy) : null;
        const groups = group ? tbl.groups(api.rows, group).filter(function (g) { return g.rows.length; }) : [{ key: null, rows: api.rows }];
        view.closed = view.closed || {};
        const flat = []; // the rows on screen, in order: grid row i + 1 (row 0 is the header)
        const cells = [[]];
        let editing = null;

        const colEls = cols.map(function (c, i) { return h("col", { style: { width: tbl.width(view, c, i) + "px" } }); });
        const total = function () { return cols.reduce(function (n, c, i) { return n + tbl.width(view, c, i); }, 0); };
        const grid = h("table.nb-grid", { role: "grid", "aria-label": pick(table.name), "aria-rowcount": String(api.rows.length + 1), style: { width: total() + "px" } });
        const applyWidth = function (i) { colEls[i].style.width = tbl.width(view, cols[i], i) + "px"; grid.style.width = total() + "px"; };

        function resizer(col, i) {
            const handle = h("span.nb-resize", { "aria-hidden": "true", title: t("nb.table.resize", { name: pick(col.name) }) });
            handle.addEventListener("mousedown", function (ev) {
                ev.preventDefault();
                ev.stopPropagation();
                let last = ev.clientX;
                const move = function (e) { tbl.resize(view, col, i, e.clientX - last); last = e.clientX; applyWidth(i); };
                const up = function () { document.removeEventListener("mousemove", move); document.removeEventListener("mouseup", up); nb.touch(); };
                document.addEventListener("mousemove", move);
                document.addEventListener("mouseup", up);
            });
            handle.addEventListener("click", function (ev) { ev.stopPropagation(); });
            return handle;
        }

        const head = h("tr", cols.map(function (c, i) {
            const sorted = view.sorts.filter(function (s) { return s.col === c.id; })[0];
            const th = h("th" + (i === 0 ? ".frozen" : ""), { scope: "col", tabindex: "-1", "data-fk": "head:" + c.id, "aria-haspopup": "menu", "aria-sort": sorted ? (sorted.dir === "asc" ? "ascending" : "descending") : null,
                onclick: function () { api.columnMenu(th, c); } },
                h("span.nb-th", XN.icon(tbl.ICONS[c.type]), h("span.nb-th-name", pick(c.name)), sorted ? XN.icon(sorted.dir === "asc" ? "up" : "down") : null),
                resizer(c, i));
            cells[0].push(th);
            return th;
        }));

        const bodies = [];
        groups.forEach(function (g) {
            const body = h("tbody");
            const closed = !!view.closed[String(g.key)];
            if (group) {
                body.appendChild(h("tr.nb-group", h("th", { colspan: String(cols.length), scope: "colgroup" },
                    h("button.nb-group-btn", { type: "button", "aria-expanded": String(!closed), "data-fk": "group:" + g.key, onclick: function () { view.closed[String(g.key)] = !closed; api.redraw("group:" + g.key); } },
                        XN.icon(closed ? "right" : "down"), g.key === "" ? h("span.muted", t("nb.table.no_value")) : tcell.show(group.type === "multiselect" ? Object.assign({}, group, { type: "select" }) : group, g.key), h("span.nb-tree-count", String(g.rows.length))))));
            }
            if (!group || !closed) {
                g.rows.forEach(function (r) {
                    const line = [];
                    flat.push(r);
                    cells.push(line);
                    body.appendChild(h("tr", { "data-row": r.id }, cols.map(function (c, i) {
                        const td = h((i === 0 ? "th.frozen" : "td") + ".t-" + c.type, { scope: i === 0 ? "row" : null, role: i === 0 ? "rowheader" : "gridcell", tabindex: "-1", "data-fk": "cell:" + r.id + ":" + c.id });
                        paint(td, r, c, i);
                        line.push(td);
                        return td;
                    })));
                });
            }
            bodies.push(body);
        });

        function paint(td, row, col, i) {
            XN.clear(td);
            td.classList.remove("editing");
            const value = row.cells[col.id];
            const node = tcell.show(col, value, { inner: -1, rate: col.type === "rating" ? function (n) { write(row, col, n); } : null });
            td.appendChild(h("div.nb-val", node));
            if (i === 0) {
                td.appendChild(h("button.nb-openrow", { type: "button", tabindex: "-1", title: t("nb.table.open_row", { name: tcell.title(table, row) }), "aria-label": t("nb.table.open_row", { name: tcell.title(table, row) }),
                    onclick: function (ev) { ev.stopPropagation(); api.openRow(row); } }, XN.icon("external")));
            }
        }
        function keyOf(r, c) { return r === 0 ? "head:" + cols[c].id : "cell:" + flat[r - 1].id + ":" + cols[c].id; }
        function posOf(el) {
            for (let r = 0; r < cells.length; r += 1) { const c = cells[r].indexOf(el); if (c >= 0) { return { r: r, c: c }; } }
            return null;
        }
        function setCurrent(pos, focus) {
            cells.forEach(function (line) { line.forEach(function (el) { el.setAttribute("tabindex", "-1"); }); });
            const el = cells[pos.r][pos.c];
            el.setAttribute("tabindex", "0");
            st.cur = keyOf(pos.r, pos.c);
            if (focus) { el.focus(); if (el.scrollIntoView) { el.scrollIntoView({ block: "nearest", inline: "nearest" }); } }
        }
        function write(row, col, value, focus) {
            row.cells[col.id] = value;
            api.save(row, col.id);
            api.redraw(focus || "cell:" + row.id + ":" + col.id);
        }

        /* start editing a cell: an input in place, a picker, or a toggle. `first` is the typed character that started it */
        function edit(pos, first) {
            const row = flat[pos.r - 1];
            const col = cols[pos.c];
            const td = cells[pos.r][pos.c];
            const key = keyOf(pos.r, pos.c);
            if (col.type === "checkbox") { write(row, col, !row.cells[col.id]); return; }
            if (col.type === "rating") { write(row, col, ((Number(row.cells[col.id]) || 0) + 1) % 6); return; }
            if (INLINE.indexOf(col.type) < 0) { tcell.choose(td, col, row, function (changed) { if (changed) { api.save(row, col.id); api.redraw(key); } else { nb.kit.focusKey(key); } }); return; }
            const typed = first !== undefined && col.type !== "date";
            const input = h("input.nb-cellinput", { type: col.type === "date" ? "date" : "text", inputmode: col.type === "number" ? "decimal" : null, "aria-label": pick(col.name) });
            input.value = typed ? first : (tbl.isEmpty(row.cells[col.id]) ? "" : String(row.cells[col.id]));
            XN.clear(td);
            td.classList.add("editing");
            td.appendChild(input);
            editing = { done: false };
            const mine = editing;
            function finish(save, then) {
                if (mine.done) { return; }
                const parsed = save ? tbl.parse(col, input.value) : undefined;
                if (save && parsed === undefined) { ui.toast(t("nb.table.invalid")); if (then) { input.focus(); return; } }
                mine.done = true;
                editing = null;
                const next = then || null;
                if (save && parsed !== undefined && parsed !== row.cells[col.id]) { write(row, col, parsed, next ? keyOf(next.r, next.c) : key); return; }
                paint(td, row, col, pos.c);
                if (next) { setCurrent(next, true); } else if (then !== false) { td.focus(); }
            }
            input.addEventListener("keydown", function (ev) {
                ev.stopPropagation();
                if (ev.key === "Escape") { ev.preventDefault(); finish(false); }
                else if (ev.key === "Enter") { ev.preventDefault(); finish(true, tbl.move(pos, "ArrowDown", cells.length, cols.length)); }
                else if (ev.key === "Tab") { const to = tbl.move(pos, "Tab", cells.length, cols.length, { shift: ev.shiftKey }); ev.preventDefault(); finish(true, to || pos); }
            });
            input.addEventListener("click", function (ev) { ev.stopPropagation(); });
            input.addEventListener("blur", function () { if (!mine.done && input.parentNode) { finish(true, false); } });
            input.focus();
            if (!typed && input.select) { input.select(); }
        }

        grid.addEventListener("keydown", function (ev) {
            const pos = posOf(ev.target);
            if (!pos || editing) { return; }
            const row = pos.r ? flat[pos.r - 1] : null;
            const col = cols[pos.c];
            const mod = ev.ctrlKey || ev.metaKey;
            if (pos.r === 0 && ev.altKey && (ev.key === "ArrowLeft" || ev.key === "ArrowRight")) {
                ev.preventDefault();
                tbl.resize(view, col, pos.c, ev.key === "ArrowRight" ? STEP : -STEP);
                applyWidth(pos.c);
                return;
            }
            if (ev.altKey) { return; }
            if (pos.r === 0 && (ev.key === "Enter" || ev.key === " ")) { ev.preventDefault(); api.columnMenu(ev.target, col); return; }
            if (row && ev.key === "Enter") {
                ev.preventDefault();
                if (ev.shiftKey) { api.openRow(row); } else if (!mod || !tcell.follow(api.ctx, col, row.cells[col.id])) { edit(pos); }
                return;
            }
            if (row && ev.key === "F2") { ev.preventDefault(); edit(pos); return; }
            if (row && ev.key === " ") { ev.preventDefault(); edit(pos); return; }
            if (row && (ev.key === "Delete" || ev.key === "Backspace")) { ev.preventDefault(); write(row, col, tbl.emptyValue(col)); return; }
            if (row && col.type === "rating" && /^[0-5]$/.test(ev.key)) { ev.preventDefault(); write(row, col, Number(ev.key)); return; }
            if (row && !mod && ev.key.length === 1 && (col.type === "text" || col.type === "url" || (col.type === "number" && /[\d.-]/.test(ev.key)))) { ev.preventDefault(); edit(pos, ev.key); return; }
            const to = tbl.move(pos, ev.key, cells.length, cols.length, { ctrl: mod, shift: ev.shiftKey });
            if (!to) { return; }
            ev.preventDefault();
            setCurrent(to, true);
        });
        grid.addEventListener("click", function (ev) {
            if (editing) { return; }
            let el = ev.target;
            while (el && el !== grid && !posOf(el)) { el = el.parentNode; }
            const pos = el && el !== grid ? posOf(el) : null;
            if (pos && pos.r) { setCurrent(pos, true); if (cols[pos.c].type === "checkbox") { edit(pos); } }
        });
        grid.addEventListener("dblclick", function (ev) {
            let el = ev.target;
            while (el && el !== grid && !posOf(el)) { el = el.parentNode; }
            const pos = el && el !== grid ? posOf(el) : null;
            if (pos && pos.r && !editing && cols[pos.c].type !== "checkbox" && cols[pos.c].type !== "rating") { edit(pos); }
        });

        view.sum = view.sum || {};
        const foot = h("tfoot", h("tr", cols.map(function (c, i) {
            const kind = view.sum[c.id] || (i === 0 ? "count" : tbl.defaultSummary(c));
            const got = kind === "none" || !api.summaries ? undefined : api.summaries[c.id];
            const value = kind === "none" ? "" : (got === undefined || got === null ? "" : got); // computed by the server on every matching row, not on this page
            const shown = c.type === "date" && /^\d{4}-/.test(value) ? XN.i18n.date(value) : value;
            return h((i === 0 ? "td.frozen" : "td"), h("button.nb-sum", { type: "button", "aria-haspopup": "menu", "aria-label": t("nb.table.summary_of", { name: pick(c.name) }) + ": " + t("nb.table.sum." + kind) + " " + shown, "data-fk": "sum:" + c.id,
                onclick: function (ev) {
                    nb.kit.menu(ev.currentTarget, tbl.summaryKinds(c).map(function (k) { return { label: t("nb.table.sum." + k), onClick: function () { view.sum[c.id] = k; api.redraw("sum:" + c.id); } }; }));
                } }, h("span.nb-sum-kind", t("nb.table.sum." + kind)), kind === "none" ? null : h("b", String(shown))));
        })));

        grid.appendChild(h("colgroup", colEls));
        grid.appendChild(h("thead", head));
        bodies.forEach(function (b) { grid.appendChild(b); });
        grid.appendChild(foot);

        /* the cell that takes the Tab: the last one used, else the first of the data */
        let start = { r: cells.length > 1 ? 1 : 0, c: 0 };
        for (let r = 0; r < cells.length; r += 1) {
            for (let c = 0; c < cols.length; c += 1) { if (keyOf(r, c) === st.cur) { start = { r: r, c: c }; } }
        }
        cells[start.r][start.c].setAttribute("tabindex", "0");
        grid.addEventListener("focusin", function (ev) { const pos = posOf(ev.target); if (pos) { setCurrent(pos, false); } });
        if (st.edit) {
            const wanted = st.edit;
            st.edit = null;
            setTimeout(function () { for (let r = 1; r < cells.length; r += 1) { if (flat[r - 1].id === wanted) { setCurrent({ r: r, c: 0 }, true); edit({ r: r, c: 0 }); return; } } }, 0);
        }

        const scroller = h("div.nb-gridwrap", { "data-scroll-key": "nb-grid:" + table.id + ":" + view.id }, grid);
        return h("div", scroller, h("button.btn.ghost.sm.nb-addrow", { type: "button", "data-fk": "addrow", onclick: function () { api.addRow({}, true); } }, XN.icon("plus"), h("span", t("nb.table.new_row"))));
    };

    /* the properties shown on a card */
    function cardFields(api, row, skip) {
        return tbl.columns(api.table, api.view).slice(1).filter(function (c) { return c.id !== skip && !tbl.isEmpty(row.cells[c.id]) && !(c.type === "rating" && !row.cells[c.id]) && c.type !== "checkbox" && c.type !== "url"; })
            .slice(0, CARD_FIELDS).map(function (c) {
                const value = row.cells[c.id];
                const node = c.type === "relation" || c.type === "file" ? h("span.muted.small", value.map(function (id) { return nb.valueLabel(c, id); }).join(", ")) : tcell.show(c, value);
                return h("span.nb-card-field", h("span.nb-card-key", pick(c.name)), node);
            });
    }

    /* arrows between cards laid out in lanes (board) or in one list (gallery) */
    function cardKeys(box, lanesOf, onAlt) {
        box.addEventListener("keydown", function (ev) {
            const lanes = lanesOf();
            let lane = -1;
            let at = -1;
            lanes.forEach(function (list, l) { const i = list.indexOf(ev.target); if (i >= 0) { lane = l; at = i; } });
            if (lane < 0) { return; }
            if (ev.altKey) { if (onAlt && (ev.key === "ArrowLeft" || ev.key === "ArrowRight")) { ev.preventDefault(); onAlt(ev.target, ev.key === "ArrowRight" ? 1 : -1); } return; }
            let to = null;
            if (ev.key === "ArrowDown") { to = lanes[lane][at + 1]; }
            else if (ev.key === "ArrowUp") { to = lanes[lane][at - 1]; }
            else if (ev.key === "Home") { to = lanes[lane][0]; }
            else if (ev.key === "End") { to = lanes[lane][lanes[lane].length - 1]; }
            else if (ev.key === "ArrowRight" || ev.key === "ArrowLeft") {
                const step = ev.key === "ArrowRight" ? 1 : -1;
                if (lanes.length === 1) { to = lanes[0][at + step]; }
                for (let l = lane + step; !to && l >= 0 && l < lanes.length; l += step) { to = lanes[l][Math.min(at, lanes[l].length - 1)]; }
            } else { return; }
            ev.preventDefault();
            if (!to) { return; }
            lanes.forEach(function (list) { list.forEach(function (el) { el.setAttribute("tabindex", el === to ? "0" : "-1"); }); });
            to.focus();
        });
    }
    function startTab(cards, current) {
        const on = cards.filter(function (c) { return c.getAttribute("data-fk") === current; })[0] || cards[0];
        cards.forEach(function (c) { c.setAttribute("tabindex", c === on ? "0" : "-1"); });
    }

    function card(api, row, key, skip, cover) {
        const el = h("button.nb-tcard", { type: "button", "data-fk": key, "data-id": row.id, onclick: function () { api.st.cur = key; api.openRow(row); } },
            cover, h("span.nb-tcard-title", tcell.title(api.table, row)), h("span.nb-tcard-fields", cardFields(api, row, skip)));
        return el;
    }

    /* ---------- Board ---------- */
    tview.kanban = function (api) {
        const table = api.table;
        const groupable = tbl.groupable(table);
        const col = tbl.column(table, api.view.groupBy) || groupable[0];
        if (!col) { return ui.state({ kind: "empty", icon: "kanban", title: t("nb.table.need_select") }); }
        const groups = tbl.groups(api.rows, col);
        const laneCards = [];
        let drag = null;
        const keyOf = function (row, key) { return "card:" + row.id + ":" + key; };
        function move(row, from, to) {
            if (from === to) { return; }
            tbl.setGroup(row, col, from, to);
            api.save(row, col.id);
            api.redraw(keyOf(row, to));
        }
        const label = function (key) {
            if (key === "") { return h("span.muted", t("nb.table.no_value")); }
            if (col.type === "checkbox") { return h("span", t("nb.table.bool." + key)); }
            return tcell.show(col.type === "multiselect" ? Object.assign({}, col, { type: "select" }) : col, key);
        };
        const board = h("div.nb-board", groups.map(function (g, i) {
            const cards = g.rows.map(function (r) {
                const el = card(api, r, keyOf(r, g.key), col.id);
                el.setAttribute("draggable", "true");
                el.setAttribute("data-lane", String(i));
                el.addEventListener("dragstart", function (ev) { drag = { row: r, from: g.key }; if (ev.dataTransfer) { ev.dataTransfer.setData("text/plain", r.id); ev.dataTransfer.effectAllowed = "move"; } });
                return el;
            });
            laneCards.push(cards);
            const preset = {};
            if (g.key !== "") { preset[col.id] = col.type === "multiselect" ? [g.key] : g.key; }
            const lane = h("section.nb-lane", { "aria-label": col.type === "checkbox" ? t("nb.table.bool." + g.key) : String(g.key === "" ? t("nb.table.no_value") : g.key) },
                h("h3.nb-lane-head", label(g.key), h("span.nb-tree-count", String(api.groupCounts && api.groupCounts[g.key] !== undefined ? api.groupCounts[g.key] : g.rows.length))),
                h("div.nb-lane-cards", cards),
                h("button.btn.ghost.sm", { type: "button", "data-fk": "add:" + g.key, onclick: function () { api.addRow(preset, true); } }, XN.icon("plus"), h("span", t("nb.table.add_card"))));
            lane.addEventListener("dragover", function (ev) { if (drag) { ev.preventDefault(); lane.classList.add("drop"); } });
            lane.addEventListener("dragleave", function () { lane.classList.remove("drop"); });
            lane.addEventListener("drop", function (ev) { ev.preventDefault(); lane.classList.remove("drop"); if (drag) { const d = drag; drag = null; move(d.row, d.from, g.key); } });
            return lane;
        }));
        cardKeys(board, function () { return laneCards; }, function (el, dir) {
            const from = Number(el.getAttribute("data-lane"));
            const to = from + dir;
            if (to < 0 || to >= groups.length) { return; }
            move(XN.util.byId(api.rows, el.getAttribute("data-id")), groups[from].key, groups[to].key);
        });
        startTab([].concat.apply([], laneCards), api.st.cur);
        return board;
    };

    /* ---------- Gallery ---------- */
    tview.cards = function (api) {
        const files = api.table.columns.filter(function (c) { return c.type === "file"; });
        const coverOf = function (row) {
            let found = null;
            files.forEach(function (c) { (row.cells[c.id] || []).forEach(function (id) { const m = nb.media(id); if (!found && m) { found = m; } }); });
            let thumb = null;
            try { thumb = found ? XN.viewers.thumb(found) : null; } catch (e) { thumb = null; } // no preview: the icon
            return h("span.nb-cover", { "aria-hidden": "true" }, thumb || XN.icon(found ? XN.viewers.icon(found.type) : "image"));
        };
        const cards = api.rows.map(function (r) { return card(api, r, "card:" + r.id, null, files.length ? coverOf(r) : null); });
        const box = h("div.nb-gallery", cards, h("button.nb-tcard.add", { type: "button", "data-fk": "addrow", onclick: function () { api.addRow({}, true); } }, XN.icon("plus"), h("span", t("nb.table.new_row"))));
        cardKeys(box, function () { return [cards]; });
        startTab(cards, api.st.cur);
        return box;
    };

    /* ---------- Calendar ---------- */
    tview.calendar = function (api) {
        const table = api.table;
        const view = api.view;
        const st = api.st;
        const cal = nb.cal;
        const col = tbl.column(table, view.dateCol) || table.columns.filter(function (c) { return c.type === "date"; })[0];
        if (!col) { return ui.state({ kind: "empty", icon: "calendar", title: t("nb.table.need_date") }); }
        const dated = api.rows.filter(function (r) { return r.cells[col.id]; }).map(function (r) { return r.cells[col.id]; }).sort();
        const sel = st.day || (dated.filter(function (d) { return d >= U.today(); })[0]) || dated[dated.length - 1] || U.today();
        st.day = sel;
        let drag = null;
        const show = function (iso, focus) { st.day = iso; api.redraw(focus); };
        function move(row, iso, focus) { row.cells[col.id] = iso; st.day = iso; api.save(row, col.id); api.redraw(focus); }
        const grid = h("div.nb-month-grid", { role: "grid", "aria-label": t("nb.cal.grid", { title: nb.monthTitle(sel) }) });
        grid.appendChild(h("div.nb-month-row.head", { role: "row" }, nb.weekdayNames("short").map(function (n) { return h("div.nb-month-wd", { role: "columnheader" }, n); })));
        cal.monthWeeks(sel).forEach(function (week) {
            grid.appendChild(h("div.nb-month-row", { role: "row" }, week.map(function (iso) {
                const mine = api.rows.filter(function (r) { return r.cells[col.id] === iso; });
                const on = iso === sel;
                const cell = h("div.nb-month-cell" + (iso.slice(0, 7) !== sel.slice(0, 7) ? ".outside" : "") + (iso === U.today() ? ".today" : "") + (on ? ".sel" : ""), {
                    role: "gridcell", tabindex: on ? "0" : "-1", "data-fk": "day:" + iso, "aria-selected": String(on), "aria-label": t("nb.cal.day_label", { date: XN.i18n.date(iso, "long"), n: mine.length }) },
                    h("span.nb-daynum", String(Number(iso.slice(8)))),
                    mine.slice(0, MAX_MONTH).map(function (r) {
                        const el = h("button.nb-ev.t-row", { type: "button", draggable: "true", tabindex: on ? "0" : "-1", "data-fk": "row:" + r.id, title: tcell.title(table, r),
                            onclick: function (ev) { ev.stopPropagation(); st.cur = "row:" + r.id; api.openRow(r); } }, h("span.nb-ev-title", tcell.title(table, r)));
                        el.addEventListener("keydown", function (ev) {
                            if (ev.key === "Enter" || ev.key === " ") { ev.stopPropagation(); return; }
                            const days = ev.altKey ? { ArrowLeft: -1, ArrowRight: 1, ArrowUp: -7, ArrowDown: 7 }[ev.key] : null;
                            if (!days) { return; }
                            ev.preventDefault(); ev.stopPropagation();
                            move(r, U.addDays(iso, days), "row:" + r.id);
                        });
                        el.addEventListener("dragstart", function (ev) { drag = r; if (ev.dataTransfer) { ev.dataTransfer.setData("text/plain", r.id); } });
                        return el;
                    }),
                    mine.length > MAX_MONTH ? h("span.nb-ev-more", t("nb.cal.more", { n: mine.length - MAX_MONTH })) : null);
                const add = function () { const preset = {}; preset[col.id] = iso; st.day = iso; api.addRow(preset, true); };
                cell.addEventListener("click", add);
                cell.addEventListener("keydown", function (ev) {
                    if (ev.target !== cell || ev.altKey || ev.ctrlKey) { return; }
                    if (ev.key === "Enter" || ev.key === " ") { ev.preventDefault(); add(); return; }
                    const to = cal.keyMove(iso, ev.key, ev.shiftKey);
                    if (to) { ev.preventDefault(); show(to, "day:" + to); }
                });
                cell.addEventListener("dragover", function (ev) { if (drag) { ev.preventDefault(); cell.classList.add("drop"); } });
                cell.addEventListener("dragleave", function () { cell.classList.remove("drop"); });
                cell.addEventListener("drop", function (ev) { ev.preventDefault(); if (drag) { const r = drag; drag = null; move(r, iso, "row:" + r.id); } });
                return cell;
            })));
        });
        const nav = function (icon, key, dir) { return h("button.icon-btn.sq", { type: "button", title: t(key), "aria-label": t(key), "data-fk": "month:" + dir, onclick: function () { show(cal.addMonths(sel, dir), "month:" + dir); } }, XN.icon(icon)); };
        const undated = api.rows.filter(function (r) { return !r.cells[col.id]; });
        return h("div.nb-tcal",
            h("div.nb-cal-bar", nav("left", "nb.cal.prev", -1), h("button.btn.sm", { type: "button", "data-fk": "month:0", onclick: function () { show(U.today(), "month:0"); } }, t("ui.today")), nav("right", "nb.cal.next", 1), h("h3.nb-cal-title", { "aria-live": "polite" }, nb.monthTitle(sel))),
            grid,
            undated.length ? h("div.nb-undated", h("span.muted.small", t("nb.table.no_value") + " (" + undated.length + ")"), undated.map(function (r) {
                return h("button.nb-ref", { type: "button", "data-fk": "row:" + r.id, onclick: function () { st.cur = "row:" + r.id; api.openRow(r); } }, tcell.title(table, r));
            })) : null);
    };
})();
