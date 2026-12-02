/* xnote POC - controls of the graph renderer (option `controls` of XN.graphview.create): a one-row toolbar (turn, tilt, reset,
   re-arrange and freeze under "More"), a display options drawer over the left of the canvas, which never moves it (layers, names,
   isolation, search, categories, forces, the caller's filters), the axes and a fullscreen where the options stay beside the graph.
   Escape closes the menu, then the drawer, then leaves the fullscreen. Reusable by any mode. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const s = XN.s;
    const gv = XN.graphview = XN.graphview || {};
    const AXIS = 22;

    function t(key) { return XN.t(key); }
    function tool(icon, key, onClick) { return h("button.icon-btn.sq", { type: "button", "aria-label": t(key), title: t(key), onclick: onClick }, XN.icon(icon)); }
    function section(title, body) { return h("fieldset.gv-section", h("legend", title), body); }
    function check(key, checked, onChange) {
        return h("label.gv-check", h("input", { type: "checkbox", checked: checked, "data-opt": key, onchange: function (ev) { onChange(ev.target.checked); } }), h("span", t(key)));
    }
    function range(key, value, min, max, step, onChange) {
        const shown = h("output.mono", String(value));
        const input = h("input", { type: "range", min: min, max: max, step: step, value: value, "aria-label": t(key), "data-opt": key,
            oninput: function (ev) { shown.textContent = ev.target.value; onChange(Number(ev.target.value)); } });
        return h("label.gv-range", h("span", t(key)), input, shown);
    }
    /* the X, Y, Z axes as the camera sees them; click: the start angle, double click: the whole start view */
    function gizmo(view) {
        const box = s("svg", { class: "gv-axes-svg", viewBox: "-32 -32 64 64", "aria-hidden": "true" });
        view.onDraw(function () {
            XN.clear(box);
            gv.axes(view.camera).sort(function (a, b) { return a.depth - b.depth; }).forEach(function (a) {
                box.appendChild(s("line", { class: "gv-axis " + a.name.toLowerCase(), x1: 0, y1: 0, x2: (a.x * AXIS).toFixed(1), y2: (a.y * AXIS).toFixed(1) }));
                box.appendChild(s("text", { class: "gv-axis-name", x: (a.x * (AXIS + 6)).toFixed(1), y: (a.y * (AXIS + 6) + 3).toFixed(1), "text-anchor": "middle" }, a.name));
            });
        });
        return h("button.gv-axes", { type: "button", "aria-label": t("gv.axes"), title: t("gv.axes"), onclick: function () { view.resetAngle(); }, ondblclick: function () { view.reset(); } }, box);
    }

    function layersSection(view, opts) {
        const names = opts.layerNames || [];
        const hidden = opts.hidden || {};
        if (!names.length) { return null; }
        return section(t("gv.layers"), names.map(function (name, i) {
            return h("label.gv-check", h("input", { type: "checkbox", checked: !hidden[i], "data-layer": String(i), onchange: function (ev) { view.setLayer(i, ev.target.checked); } }), h("span", name));
        }));
    }
    function displaySection(view) {
        const search = h("input.gv-search", { type: "search", placeholder: t("gv.search"), "aria-label": t("gv.search"), value: view.show.query || "",
            oninput: function (ev) { view.search(ev.target.value); },
            onkeydown: function (ev) {
                if (ev.key !== "Enter") { return; }
                const found = view.search(ev.target.value);
                if (found.length) { view.select(found[0]); view.focusNode(found[0]); }
                ev.preventDefault();
            } });
        return section(t("gv.display"), [search,
            check("gv.names", view.show.names, function (on) { view.setShow({ names: on }); }),
            check("gv.isolate", !!view.show.isolate, function (on) { view.setShow({ isolate: on }); })]);
    }
    function categoriesSection(view, opts) {
        if (!view.categories) { return null; }
        const kinds = [];
        opts.nodes.forEach(function (n) { const k = n.kind || "other"; if (kinds.indexOf(k) < 0) { kinds.push(k); } });
        const names = opts.categoryNames || {};
        const chips = h("div.gv-chips", { role: "group", "aria-label": t("gv.categories") });
        function paint() {
            chips.hidden = !view.categories.on;
            XN.clear(chips);
            kinds.forEach(function (k) {
                const open = !!view.categories.open[k];
                chips.appendChild(h("button.chip" + (open ? ".on" : ""), { type: "button", "aria-pressed": open ? "true" : "false", "data-category": k, title: t("gv.cats_hint"),
                    onclick: function () {
                        view.toggleCategory(k);
                        const again = chips.querySelector("[data-category=" + k + "]");
                        if (again) { again.focus(); }
                    } }, names[k] || k));
            });
        }
        let seen = "";
        view.onDraw(function () {
            const now = JSON.stringify(view.categories);
            if (now !== seen) { seen = now; paint(); }
        });
        return section(t("gv.categories"), [check("gv.cats_only", !!view.categories.on, function (on) { view.setCategories(on); }), chips]);
    }
    function forcesSection(view) {
        const p = view.physics;
        if (!p) { return null; }
        return section(t("gv.forces"), [
            check("gv.forces_on", p.on, function (on) { view.setPhysics({ on: on }); }),
            range("gv.strength", p.strength, 0.2, 3, 0.1, function (v) { view.setPhysics({ strength: v }); }),
            range("gv.distance", p.distance, 40, 280, 10, function (v) { view.setPhysics({ distance: v }); }),
            check("gv.cluster", p.cluster, function (on) { view.setPhysics({ cluster: on }); })]);
    }

    gv.controls = function (view, opts) {
        const state = opts.controls;
        const svg = view.svg;
        /* the drawer covers part of the canvas: closed until asked; the fullscreen has room for it beside the graph */
        if (state.panel === undefined) { state.panel = false; }
        if (state.fullPanel === undefined) { state.fullPanel = (window.innerWidth || 1000) >= 600; }
        const home = { width: opts.width || 1000, height: opts.height || 640 };
        const stage = h("div.gv-stage", view.el);

        const modeBox = h("span");
        const turns = [
            tool("left", "gv.turn_left", function () { view.rotate(-15, 0); }), tool("right", "gv.turn_right", function () { view.rotate(15, 0); }),
            tool("up", "gv.tilt_up", function () { view.rotate(0, 8); }), tool("down", "gv.tilt_down", function () { view.rotate(0, -8); })];
        function drawMode(focus) {
            XN.clear(modeBox);
            modeBox.appendChild(XN.ui.seg([{ value: "layers", label: t("gv.mode.layers") }, { value: "flat", label: t("gv.mode.flat") }], view.camera.mode,
                function (v) { view.setMode(v); drawMode(true); }, t("gv.view")));
            turns.forEach(function (b) { b.disabled = view.camera.mode === "flat"; });
            if (focus) { const on = modeBox.querySelector("button.on"); if (on) { on.focus(); } }
        }
        drawMode(false);

        let freeze = null;
        if (view.physics) {
            freeze = h("button.btn.sm.gv-freeze", { type: "button", onclick: function () { view.setPhysics({ frozen: !view.physics.frozen }); } });
            let was = null;
            view.onDraw(function () {
                if (was === view.physics.frozen) { return; }
                was = view.physics.frozen;
                freeze.textContent = t(was ? "gv.resume" : "gv.freeze");
                freeze.setAttribute("aria-pressed", was ? "true" : "false");
            });
        }
        const panel = h("div.gv-options", { role: "group", "aria-label": t("gv.options") },
            layersSection(view, opts), displaySection(view), categoriesSection(view, opts), forcesSection(view),
            opts.filters && opts.filters.length ? section(t("gv.filters"), opts.filters) : null);
        function wide(text) { return h("span.gv-wide", text); }
        const panelButton = h("button.btn.sm", { type: "button", "data-act": "panel", title: t("gv.options"), "aria-label": t("gv.options"), onclick: function () {
            showPanel(!panelOpen());
        } }, XN.icon("filter"), wide(t("gv.options")));
        function panelOpen() { return state.full ? state.fullPanel : state.panel; }
        function paintPanel() {
            panel.hidden = !panelOpen();
            panelButton.setAttribute("aria-expanded", panelOpen() ? "true" : "false");
        }
        function showPanel(on) {
            if (state.full) { state.fullPanel = on; } else { state.panel = on; }
            paintPanel();
        }
        const fullLabel = wide(t("gv.fullscreen"));
        const fullButton = h("button.btn.sm", { type: "button", "data-act": "fullscreen", "aria-pressed": "false", title: t("gv.fullscreen"), "aria-label": t("gv.fullscreen"),
            onclick: function () { view.setFullscreen(!state.full); } }, XN.icon("fullscreen"), fullLabel);

        function zoom(cls) { return h("span." + cls, tool("zoomout", "viewer.zoom_out", function () { view.zoom(1 / 1.25); }), tool("zoomin", "viewer.zoom_in", function () { view.zoom(1.25); })); }
        /* the less used buttons, and the zoom where the bar is too narrow for it */
        const more = h("div.gv-more", { role: "group", "aria-label": t("gv.more") },
            h("div.gv-more-turns", turns), zoom("gv-more-zoom"),
            h("button.btn.sm", { type: "button", "data-act": "reset", title: t("gv.reset_key"), onclick: function () { showMore(false); view.reset(); } }, t("gv.reset")),
            h("button.btn.sm", { type: "button", "data-act": "rearrange", onclick: function () { showMore(false); view.rearrange(); } }, XN.icon("refresh"), t("gv.rearrange")),
            freeze);
        more.hidden = true;
        const moreButton = h("button.btn.sm", { type: "button", "data-act": "more", "aria-expanded": "false", onclick: function () { showMore(more.hidden); } }, XN.icon("menu"), t("gv.more"));
        function showMore(on) {
            more.hidden = !on;
            moreButton.setAttribute("aria-expanded", on ? "true" : "false");
        }

        const bar = h("div.gv-bar", { role: "group", "aria-label": t("gv.toolbar") }, modeBox,
            zoom("gv-zoom"),
            h("button.btn.sm", { type: "button", "data-act": "fit", title: t("gv.fit_key"), onclick: function () { view.fit(); } }, t("gv.fit")),
            moreButton, h("span.grow"), panelButton, fullButton, gizmo(view), more);
        const frame = h("div.gv-frame", bar, h("div.gv-body", panel, stage));
        paintPanel();
        stage.addEventListener("pointerdown", function () { showMore(false); });
        bar.addEventListener("focusout", function (ev) {
            const to = ev.relatedTarget;
            if (to && to !== moreButton && !more.contains(to)) { showMore(false); }
        });

        /* ---------- fullscreen: the frame covers the page; the browser goes fullscreen too when it can ---------- */
        let native = false;
        function leftNative() {
            if (!frame.isConnected && frame.isConnected !== undefined) { document.removeEventListener("fullscreenchange", leftNative); return; }
            if (native && !document.fullscreenElement && state.full) { native = false; view.setFullscreen(false); }
        }
        /* the canvas takes the shape of its room, so nothing is lost around it */
        function shape() {
            const box = stage.getBoundingClientRect();
            if (state.full && box.width > 0 && box.height > 0) {
                const k = box.width < 600 ? 1 : Math.max(1, box.width / 1400);
                state.size = { width: Math.round(box.width / k), height: Math.round(box.height / k) };
            }
            const size = state.full && state.size ? state.size : home;
            view.resize(size.width, size.height);
        }
        function paint(on) {
            frame.classList.toggle("full", on);
            if (on) { frame.setAttribute("role", "dialog"); frame.setAttribute("aria-modal", "true"); frame.setAttribute("aria-label", opts.ariaLabel || t("gv.toolbar")); }
            else { frame.removeAttribute("role"); frame.removeAttribute("aria-modal"); frame.removeAttribute("aria-label"); }
            fullLabel.textContent = t(on ? "gv.exit_full" : "gv.fullscreen");
            fullButton.setAttribute("title", fullLabel.textContent);
            fullButton.setAttribute("aria-label", fullLabel.textContent);
            showMore(false);
            paintPanel();
            fullButton.setAttribute("aria-pressed", on ? "true" : "false");
        }
        view.setFullscreen = function (on) {
            state.full = !!on;
            paint(state.full);
            const page = document.documentElement;
            if (state.full) {
                if (page && page.requestFullscreen) {
                    native = true;
                    document.addEventListener("fullscreenchange", leftNative);
                    const asked = page.requestFullscreen();
                    if (asked && asked.catch) { asked.catch(function () { native = false; }); }
                }
                svg.focus();
            } else {
                if (native) { native = false; if (document.fullscreenElement && document.exitFullscreen) { document.exitFullscreen(); } }
                state.size = null;
                fullButton.focus();
            }
            if (window.requestAnimationFrame) { window.requestAnimationFrame(shape); } else { shape(); }
        };
        frame.addEventListener("keydown", function (ev) {
            if (ev.key !== "Escape") { return; }
            if (!more.hidden) { showMore(false); moreButton.focus(); }
            else if (!state.full && state.panel && panel.contains(ev.target)) { showPanel(false); panelButton.focus(); }
            else if (state.full) { view.setFullscreen(false); }
            else { return; }
            ev.preventDefault();
            ev.stopPropagation();
        });
        view.el = frame;
        /* a redraw of the caller keeps the fullscreen */
        if (state.full) {
            paint(true);
            if (window.requestAnimationFrame) { window.requestAnimationFrame(shape); }
        }
        return frame;
    };
})();
