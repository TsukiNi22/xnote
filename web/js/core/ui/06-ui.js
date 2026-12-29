/* xnote POC - shared UI building blocks (all return DOM nodes; strings are already translated by the caller).
   modal, toast, menu, seg, tabs, badge, chip, pageHeader, card, empty, coming, levelBadge, confirm. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = (XN.ui = {});

    /* ---------- Modal: ui.modal({title, body, width, actions: [{label, primary, danger, onClick}], onClose, sticky: a click outside does not close}) ---------- */
    const modalStack = [];
    ui.modal = function (opts) {
        const back = h("div.modal-back");
        const modal = h("div.modal", { role: "dialog", "aria-modal": "true", "aria-label": opts.title || "", style: { "--w": (opts.width || 720) + "px" } });
        const prevFocus = document.activeElement;
        function close() {
            const at = modalStack.indexOf(api);
            if (at < 0) { return; }
            modalStack.splice(at, 1);
            back.remove();
            if (prevFocus && prevFocus.focus) { try { prevFocus.focus(); } catch (e) { /* ignore */ } }
            if (opts.onClose) { opts.onClose(); }
        }
        const api = { el: modal, body: null, close: close };
        const head = h("div.modal-head", h("h2", opts.title || ""),
            h("button.icon-btn", { type: "button", "aria-label": XN.t("ui.close"), onclick: close }, XN.icon("close")));
        api.body = h("div.modal-body", opts.body || null);
        modal.appendChild(head);
        modal.appendChild(api.body);
        if (opts.actions && opts.actions.length) {
            modal.appendChild(h("div.modal-foot", opts.actions.map(function (a) {
                return h("button.btn" + (a.primary ? ".primary" : "") + (a.danger ? ".danger" : ""), { type: "button", onclick: function () { if (a.onClick) { a.onClick(api); } if (a.close !== false) { close(); } } }, a.label);
            })));
        }
        back.appendChild(modal);
        back.addEventListener("mousedown", function (ev) { if (ev.target === back && !opts.sticky) { close(); } });
        document.body.appendChild(back);
        modalStack.push(api);
        const first = modal.querySelector("input, textarea, select, button.primary") || modal.querySelector("button");
        if (first) { first.focus(); }
        return api;
    };
    /* capture phase, registered at load: the modal on top closes before a drawer under it hears Esc; the palette and the completion
       popup (above the modal) close first */
    document.addEventListener("keydown", function (ev) {
        if (ev.key !== "Escape" || !modalStack.length || XN.paletteOpen || document.querySelector(".xs-pop, .xl-card, .menu")) { return; }
        modalStack[modalStack.length - 1].close();
        ev.preventDefault();
        ev.stopImmediatePropagation();
    }, true);
    ui.confirm = function (title, text, onYes) {
        ui.modal({ title: title, width: 440, body: h("p", text), actions: [
            { label: XN.t("ui.cancel") },
            { label: XN.t("ui.confirm"), primary: true, onClick: onYes },
        ] });
    };

    /* ---------- Toast ---------- */
    ui.toast = function (message, kind) {
        let box = document.querySelector(".toasts");
        if (!box) { box = h("div.toasts", { "aria-live": "polite" }); document.body.appendChild(box); }
        const toast = h("div.toast" + (kind ? "." + kind : ""), message);
        box.appendChild(toast);
        setTimeout(function () { toast.remove(); }, 3200);
    };

    /* ---------- Menu: ui.menu(anchorEl, [{label, icon, onClick} | "-"]) ---------- */
    ui.menu = function (anchor, items) {
        document.querySelectorAll(".menu").forEach(function (m) { m.remove(); });
        const rect = anchor.getBoundingClientRect();
        const menu = h("div.menu", { role: "menu", style: { top: (rect.bottom + window.scrollY + 4) + "px", left: Math.max(8, Math.min(rect.left + window.scrollX, window.innerWidth - 220)) + "px" } });
        items.forEach(function (it) {
            if (it === "-") { menu.appendChild(h("hr")); return; }
            menu.appendChild(h("button", { type: "button", role: "menuitem", onclick: function () { menu.remove(); it.onClick(); } }, it.icon ? XN.icon(it.icon) : null, it.label));
        });
        document.body.appendChild(menu);
        function off(ev) { if (!menu.contains(ev.target)) { menu.remove(); document.removeEventListener("mousedown", off, true); } }
        setTimeout(function () { document.addEventListener("mousedown", off, true); }, 0);
        return menu;
    };

    /* ---------- Segmented control: ui.seg([{value, label, icon, disabled, title}], value, onChange) ---------- */
    ui.seg = function (options, value, onChange, label) {
        const box = h("div.seg", { role: "group", "aria-label": label || "" });
        options.forEach(function (o) {
            const btn = h("button", { type: "button", class: o.value === value ? "on" : "", disabled: o.disabled, title: o.title || "", "aria-pressed": o.value === value ? "true" : "false",
                onclick: function () { if (o.value !== value) { onChange(o.value); } } }, o.icon ? XN.icon(o.icon) : null, o.label || null);
            box.appendChild(btn);
        });
        return box;
    };

    /* ---------- Tabs: ui.tabs([{value, label, icon}], value, onChange) ---------- */
    ui.tabs = function (options, value, onChange) {
        const box = h("div.tabs", { role: "tablist" });
        options.forEach(function (o) {
            box.appendChild(h("button", { type: "button", role: "tab", class: o.value === value ? "on" : "", "aria-selected": o.value === value ? "true" : "false", onclick: function () { onChange(o.value); } },
                o.icon ? XN.icon(o.icon) : null, o.label));
        });
        return box;
    };

    ui.badge = function (text, kind) { return h("span.badge" + (kind ? "." + kind : ""), text); };
    ui.chip = function (text, opts) {
        opts = opts || {};
        const tag = opts.href ? "a.chip" : (opts.onClick ? "button.chip" : "span.chip");
        return h(tag + (opts.on ? ".on" : ""), { href: opts.href, type: opts.onClick ? "button" : null, onclick: opts.onClick }, opts.icon ? XN.icon(opts.icon) : null, text);
    };
    ui.levelBadge = function (level) {
        const icon = { open: "unlock", restricted: "lock", custom: "settings" }[level] || "lock";
        return h("span.level-badge", { "data-level": level, title: XN.t("level.desc." + level) }, XN.icon(icon), XN.t("level." + level));
    };

    /* ---------- Page header + card ---------- */
    ui.pageHeader = function (opts) {
        return h("header.page-head", opts.eyebrow ? h("div.eyebrow", opts.eyebrow) : null, h("h1", opts.title),
            opts.lead ? h("p.lead", opts.lead) : null, opts.actions ? h("div.actions", opts.actions) : null);
    };
    ui.card = function (title, children, opts) {
        opts = opts || {};
        const head = title ? (opts.actions ? h("div.card-head", h("h2", title), opts.actions) : h("h2", title)) : null;
        return h("section.card" + (opts.id ? "#" + opts.id : ""), head, children);
    };
    ui.empty = function (message, icon) { return h("div.empty", XN.icon(icon || "info"), h("div", message)); };

    /* ---------- "Coming" card: a screen / view that another session will build ---------- */
    ui.coming = function (route) {
        const label = route.viewId;
        return h("div.card.coming", XN.icon("wand"), h("h2", XN.t("coming.title")),
            h("p.muted", XN.t("coming.text", { view: label })), h("code", route.hash || ("#/" + route.mode + "/" + route.name)));
    };

    /* field helper: ui.field(label, inputNode) */
    ui.field = function (label, control) { return h("label.field", h("span", label), control); };
})();
