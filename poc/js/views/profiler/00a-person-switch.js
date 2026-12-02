/* xnote POC - Profiler: the person selector, mounted in the top bar slot (XN.shell.setTopbarSlot): previous, a button with the
   avatar, name and kind of the current person that opens a searchable list, next. Keyboard: Enter / Space / Down opens, arrows,
   Home / End and PageUp / PageDown move, Enter picks, Esc closes; [ and ] still step from anywhere in the Profiler.
   Also XN.profiler.avatar(entity, size): the main photo of a person (simulated) or its initials. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const s = XN.s;
    const PAGE = 5;
    let open = null; // the open popover: {close}
    let refocus = ""; // which button gets the focus back after the redraw that follows a switch

    function initials(name) {
        return String(name).split(/[\s._-]+/).filter(Boolean).slice(0, 2).map(function (w) { return w.charAt(0).toUpperCase(); }).join("");
    }
    /* a simulated photo: head and shoulders drawn from the seed, tokens only */
    function portrait(seed) {
        const rnd = XN.util.rng(seed);
        const back = ["var(--accent-soft)", "var(--warn-soft)", "var(--code-bg)", "var(--ok-soft)"][Math.floor(rnd() * 4)];
        const coat = ["var(--accent)", "var(--line)", "var(--warn)", "var(--muted)"][Math.floor(rnd() * 4)];
        const r = 9 + rnd() * 3;
        const cx = 20 + (rnd() - 0.5) * 4;
        return s("svg", { class: "pr-portrait", viewBox: "0 0 40 40", "aria-hidden": "true" },
            s("rect", { width: 40, height: 40, fill: back }),
            s("path", { d: "M4 40 C6 27 14 25 " + cx.toFixed(1) + " 25 S34 27 36 40 Z", fill: coat }),
            s("circle", { cx: cx.toFixed(1), cy: (17 + rnd() * 2).toFixed(1), r: r.toFixed(1), fill: "var(--muted)" }),
            s("path", { d: "M" + (cx - r).toFixed(1) + " 16 q" + r.toFixed(1) + " " + (-r - 4 - rnd() * 5).toFixed(1) + " " + (2 * r).toFixed(1) + " 0 q" + (-r).toFixed(1) + " -5 " + (-2 * r).toFixed(1) + " 0 Z", fill: "var(--text)", opacity: ".75" }));
    }

    function install(pr) {
        pr.portrait = portrait;
        pr.avatar = function (entity, size) {
            const d = pr.data();
            const profile = d.profiles && d.profiles[entity.id];
            const photo = profile && pr.profile ? pr.profile.mainPhoto(profile) : null;
            const box = h("span.pr-avatar" + (entity.type === "person" ? "" : ".square"), { style: size ? { "--av": size + "px" } : null, "aria-hidden": "true" });
            box.appendChild(photo ? portrait(photo.seed) : h("span.pr-initials", initials(entity.name)));
            return box;
        };
        /* the kind line under the name: the entity type, then the job when there is one */
        pr.kindLine = function (entity) {
            const job = pr.lib.current(pr.data(), entity, "job");
            return pr.typeLabel(entity.type) + (job ? " · " + pr.pick(job.value) : "");
        };
        pr.filterPeople = function (list, query) {
            const rows = list.map(function (p) { return { person: p, name: p.name, alias: p.aliases.join(" "), tags: p.tags.join(" "), kind: pr.kindLine(p) }; });
            if (XN.search.filter) { return XN.search.filter(rows, query, { fields: ["name", "alias", "tags", "kind"] }).map(function (r) { return r.person; }); }
            const q = pr.lib.fold(query).trim();
            return rows.filter(function (r) { return pr.lib.fold([r.name, r.alias, r.tags, r.kind].join(" ")).indexOf(q) >= 0; }).map(function (r) { return r.person; });
        };

        function closePopover() { if (open) { open.close(false); } }

        function openPopover(anchor) {
            closePopover();
            const people = pr.people();
            const current = pr.person().id;
            let shown = people;
            let active = Math.max(0, shown.findIndex(function (p) { return p.id === current; }));
            const listId = XN.util.uid("who");
            const list = h("ul.pr-who-list", { role: "listbox", id: listId, "aria-label": XN.t("pr.switch.label") });
            const input = h("input", { type: "search", class: "pr-who-input", role: "combobox", "aria-expanded": "true", "aria-controls": listId, "aria-autocomplete": "list",
                "aria-label": XN.t("pr.who.search"), placeholder: XN.t("pr.who.search"), autocomplete: "off", spellcheck: "false" });
            const pop = h("div.pr-who-pop", input, list, h("p.pr-who-foot.muted.xs", XN.t("pr.who.hint")));

            function mark() {
                const items = list.querySelectorAll("li[role='option']");
                items.forEach(function (li, i) {
                    li.classList.toggle("kb-active", i === active);
                    li.setAttribute("aria-selected", i === active ? "true" : "false");
                    if (i === active) {
                        input.setAttribute("aria-activedescendant", li.id);
                        if (li.scrollIntoView) { li.scrollIntoView({ block: "nearest" }); }
                    }
                });
                if (!items.length) { input.removeAttribute("aria-activedescendant"); }
            }
            function draw() {
                XN.clear(list);
                shown.forEach(function (p, i) {
                    list.appendChild(h("li", { role: "option", id: listId + "-" + i, "data-person": p.id, onclick: function () { pick(p.id); } },
                        pr.avatar(p, 28), h("span.pr-who-text", h("b", p.name), h("small", pr.kindLine(p))), p.id === current ? XN.icon("check") : null));
                });
                if (!shown.length) { list.appendChild(h("li.pr-who-none.muted", XN.t("pr.who.none"))); }
                mark();
            }
            function move(to) {
                if (!shown.length) { return; }
                active = Math.max(0, Math.min(shown.length - 1, to));
                mark();
            }
            function close(focusAnchor) {
                if (!open || open.pop !== pop) { return; }
                open = null;
                pop.remove();
                document.removeEventListener("mousedown", outside, true);
                anchor.setAttribute("aria-expanded", "false");
                if (focusAnchor && anchor.focus) { anchor.focus(); }
            }
            function pick(id) {
                close(false);
                refocus = "main";
                pr.switchTo(id);
            }
            function outside(ev) { if (!pop.contains(ev.target) && !anchor.contains(ev.target)) { close(false); } }
            input.addEventListener("input", function () { shown = pr.filterPeople(people, input.value); active = 0; draw(); });
            input.addEventListener("keydown", function (ev) {
                const moves = { ArrowDown: active + 1, ArrowUp: active - 1, Home: 0, End: shown.length - 1, PageDown: active + PAGE, PageUp: active - PAGE };
                if (moves[ev.key] !== undefined) { ev.preventDefault(); move(moves[ev.key]); return; }
                if (ev.key === "Enter") { ev.preventDefault(); if (shown[active]) { pick(shown[active].id); } return; }
                if (ev.key === "Escape") { ev.preventDefault(); ev.stopPropagation(); close(true); return; }
                if (ev.key === "Tab") { ev.preventDefault(); close(true); }
            });
            document.body.appendChild(pop);
            open = { pop: pop, close: close };
            anchor.setAttribute("aria-expanded", "true");
            draw();
            if (XN.ui.placeMenu) { XN.ui.placeMenu(pop, anchor); }
            document.addEventListener("mousedown", outside, true);
            input.focus();
        }

        pr.personSwitch = function () {
            closePopover();
            const cur = pr.person();
            function stepButton(key, delta, icon, label) {
                return h("button.icon-btn.sq.pr-who-step", { type: "button", "data-who": key, "aria-label": XN.t(label), title: XN.t(label) + " (" + (delta < 0 ? "[" : "]") + ")",
                    onclick: function () { refocus = key; pr.step(delta); } }, XN.icon(icon));
            }
            const main = h("button.pr-who-main", { type: "button", "data-who": "main", "aria-haspopup": "listbox", "aria-expanded": "false",
                "aria-label": XN.t("pr.who.open", { name: cur.name }), title: XN.t("pr.switch.hint"),
                onclick: function () { if (open) { closePopover(); } else { openPopover(main); } },
                onkeydown: function (ev) { if (ev.key === "ArrowDown") { ev.preventDefault(); openPopover(main); } } },
                pr.avatar(cur, 28), h("span.pr-who-text", h("b", cur.name), h("small", pr.kindLine(cur))), XN.icon("down"));
            const box = h("div.pr-who", { role: "group", "aria-label": XN.t("pr.switch.label") },
                stepButton("prev", -1, "left", "pr.switch.prev"), main, stepButton("next", 1, "right", "pr.switch.next"));
            if (refocus) {
                const key = refocus;
                refocus = "";
                setTimeout(function () { const b = box.querySelector("[data-who='" + key + "']"); if (b && b.focus) { b.focus(); } }, 0);
            }
            return box;
        };
        XN.bus.on("route", closePopover);
    }

    install(XN.profiler);
})();
