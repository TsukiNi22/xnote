/* xnote - Notebook > Media library: image / GIF / video / audio / PDF / 3D files on the real routes (docs/dev/api/M4-4B.md).
   Import (button or drop) streams the file with its progress, the viewers point at the route URL (XN.media), the storage used is the sum of the sizes of the
   media of the base. On the demo backend the files are drawn placeholders.
   Route: #/notebook/media[/<media id>] (id opens the viewer). View id: notebook.media */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;
    const ui = XN.ui;
    const t = XN.t;
    const queue = []; // the imports of this session: {name, size, sent, state: "sending" | "done" | "failed", message, abort}
    let decoyShown = {}; // base id -> the one-time decoy notice was shown
    const ERRORS = { "storage.blob_mime": "nb.media.err.mime", "storage.blob_too_large": "nb.media.err.large", "storage.blob_busy": "nb.media.err.busy", "storage.no_space": "nb.media.err.space", "storage.read_only": "nb.media.err.readonly" };

    function errorText(err) { return ERRORS[err.code] ? t(ERRORS[err.code]) : t("nb.media.err.failed", { message: err.message }); }

    /* a base with a duress decoy: said once, before the first file goes into the real region */
    /* the flag comes from GET blobs/usage only (true on the unlocked real region), never from the listing of the bases */
    function decoyNotice(next) {
        const id = XN.store.baseId("notebook");
        if (decoyShown[id]) { next(); return; }
        XN.api.get("/b/" + encodeURIComponent(id) + "/blobs/usage").then(function (res) { return !!(res.data && res.data.duress); }, function () { return false; }).then(function (duress) {
            if (!duress) { next(); return; }
            decoyShown[id] = true;
            ui.modal({ title: t("nb.media.decoy_title"), width: 480, body: h("p", t("nb.media.decoy_text")), actions: [{ label: t("ui.cancel") }, { label: t("nb.media.decoy_ok"), primary: true, onClick: function () { next(); } }] });
        });
    }
    function importFiles(files, ctx) {
        const list = Array.prototype.slice.call(files || []);
        if (!list.length) { return; }
        decoyNotice(function () {
            list.forEach(function (file) {
                const job = { name: file.name, size: file.size, sent: 0, state: "sending", message: "", controller: typeof AbortController === "function" ? new AbortController() : null };
                queue.unshift(job);
                ctx.refresh();
                XN.media.add(file, { onProgress: function (sent) { job.sent = sent; paint(job); }, signal: job.controller ? job.controller.signal : null }).then(function () {
                    job.state = "done";
                    job.sent = job.size;
                }, function (err) {
                    job.state = "failed";
                    job.message = errorText(err);
                }).then(function () { ctx.refresh(); });
            });
        });
    }
    const bars = new Map();
    function paint(job) { const bar = bars.get(job); if (bar) { bar.value = job.size ? job.sent / job.size : 1; } }

    function queueBox(ctx) {
        const rows = queue.slice(0, 6).map(function (job) {
            const bar = h("progress", { max: 1, value: job.size ? job.sent / job.size : 1, "aria-label": job.name });
            bars.set(job, bar);
            return h("li.nb-upload." + job.state, h("span.nb-ellipsis", job.name), job.state === "sending" ? bar : null, h("span.muted.xs", job.state === "failed" ? job.message : job.state === "done" ? t("nb.media.uploaded") : XN.util.fmtSize(job.size)),
                job.state === "sending" && job.controller ? h("button.btn.sm", { type: "button", onclick: function () { job.controller.abort(); } }, t("ui.cancel")) : null,
                job.state !== "sending" ? h("button.icon-btn", { type: "button", "aria-label": t("ui.close"), onclick: function () { queue.splice(queue.indexOf(job), 1); ctx.refresh(); } }, XN.icon("close")) : null);
        });
        return rows.length ? h("ul.nb-uploads", { "aria-live": "polite" }, rows) : null;
    }

    function askDelete(ctx, m) {
        ui.confirmDanger(t("nb.media.delete_title", { title: XN.i18n.pick(m.title) }), t("nb.media.delete_text"), function () {
            const done = function () { ui.toast(t("nb.media.deleted")); ctx.refresh(); };
            if (XN.media.live(m)) { XN.media.remove(m).then(done, function (err) { ui.toast(errorText(err)); }); return; }
            ctx.data.media.splice(ctx.data.media.indexOf(m), 1);
            nb.touch();
            done();
        });
    }

    XN.views.register("notebook.media", {
        titleKey: "nb.nav.media", icon: "media", section: "library", order: 10, wide: true, count: function (ctx) { return ctx.data.media.length; },
        render: function (ctx) {
            const st = ctx.local;
            st.type = st.type || "all";
            const grid = h("div");
            const count = h("span");
            const input = h("input", { type: "file", multiple: "", hidden: "", "aria-label": t("nb.media.import"), accept: "image/*,video/*,audio/*,application/pdf,.glb,.gltf,.obj,.stl" });
            input.addEventListener("change", function () { importFiles(input.files, ctx); input.value = ""; });
            function meta(m) {
                const size = XN.media.size(m);
                return t("media.type." + m.type) + (size ? " - " + XN.util.fmtSize(size) : "") + (m.duration ? " - " + XN.util.fmtTime(m.duration) : "") + (m.pages ? " - " + m.pages + " p." : "");
            }
            const pick = function (v) { return XN.i18n.pick(v); };
            function importButton() { return { label: t("nb.media.import"), icon: "plus", onClick: function () { input.click(); } }; }
            function fill() {
                const q = String(st.q || "").trim();
                XN.clear(grid);
                let list = ctx.data.media.filter(function (m) { return st.type === "all" || m.type === st.type; });
                if (q) { list = XN.search.filter(list, q, { fields: [{ key: "title", get: function (m) { return pick(m.title); } }, { key: "tags", weight: 0.8, get: function (m) { return (m.tags || []).join(" "); } }] }); }
                count.textContent = t("nb.media.count", { n: list.length });
                if (!list.length && st.q) { grid.appendChild(ui.state({ kind: "noresults", query: st.q, onClear: function () { st.q = ""; ctx.refresh(); } })); return; }
                if (!list.length) { grid.appendChild(ui.state({ kind: "empty", icon: "media", title: t("nb.media.none"), text: t("nb.media.none_text"), action: importButton() })); return; }
                grid.appendChild(h("div.grid.nb-media-grid", { style: { "--min": "190px" } }, list.map(function (m) {
                    return h("button.tile.nb-media", { type: "button", title: pick(m.title), onclick: function () { XN.viewers.open(m, { onDelete: function (rec) { askDelete(ctx, rec); } }); } }, XN.viewers.thumb(m),
                        h("div.title.nb-ellipsis", nb.kit.mark(pick(m.title), q)), h("div.xs.muted", meta(m)));
                })));
            }
            fill();
            /* the sizes of the stored files come from their info: fetched once, the grid is redrawn when they arrive */
            const pending = ctx.data.media.filter(function (m) { return XN.media.live(m) && !XN.media.size(m); });
            if (pending.length && !st.sized) {
                st.sized = true;
                Promise.all(pending.map(function (m) { return XN.media.info(m).catch(function () { return null; }); })).then(function () { ctx.refresh(); });
            }
            const counts = XN.util.groupBy(ctx.data.media, function (m) { return m.type; });
            const types = [{ value: "all", label: t("ui.all") + " " + ctx.data.media.length }].concat(XN.viewers.types.map(function (ty) { return { value: ty, icon: XN.viewers.icon(ty), label: t("media.type." + ty) + " " + (counts[ty] ? counts[ty].length : 0) }; }));
            if (ctx.params[0] && !st.opened) {
                const m = nb.media(ctx.params[0]);
                st.opened = true;
                if (m) { setTimeout(function () { XN.viewers.open(m, { onDelete: function (rec) { askDelete(ctx, rec); } }); }, 0); }
            } else if (!ctx.params[0]) { st.opened = false; }
            const bar = ui.toolbar({ search: { value: st.q || "", placeholder: t("nb.media.search"), onInput: function (v) { st.q = v; fill(); }, items: function () { return ctx.data.media.map(function (m) { return { label: pick(m.title), keywords: (m.tags || []).join(" "), icon: XN.viewers.icon(m.type) }; }); } }, seg: ui.seg(types, st.type, function (v) { st.type = v; ctx.refresh(); }, t("nb.media.filter")), count: count });
            const page = ui.page({ eyebrow: t("mode.notebook"), title: t("nb.nav.media"), lead: t("nb.media.lead"), wide: true, primary: importButton() },
                bar, queueBox(ctx), grid, h("p.muted.xs", t("nb.media.storage", { size: XN.util.fmtSize(XN.media.storage()) })), h("p.muted.xs", t("nb.media.note")), input);
            /* drop files anywhere on the page */
            page.addEventListener("dragover", function (ev) { if (ev.dataTransfer && Array.prototype.indexOf.call(ev.dataTransfer.types || [], "Files") >= 0) { ev.preventDefault(); } });
            page.addEventListener("drop", function (ev) { if (ev.dataTransfer && ev.dataTransfer.files && ev.dataTransfer.files.length) { ev.preventDefault(); importFiles(ev.dataTransfer.files, ctx); } });
            return page;
        },
    });
})();
