/* Shared core APIs of the shell (booted in the node DOM of tests/boot.js): node poc/tests/core.test.js */
"use strict";

const assert = require("assert");
const boot = require("./boot.js");

function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { console.error("FAIL " + name + ": " + e.message); process.exitCode = 1; }
}

check("top-bar slot: a view mounts its control, a chrome redraw keeps it, another view empties it", function () {
    const env = boot({ lang: "en" });
    env.go("#/notebook/home");
    const slot = function () { return env.one(".topbar-slot", env.root); };
    assert.ok(slot().hidden, "empty slot is hidden");
    const node = env.XN.h("button.pick", "Person");
    env.XN.shell.setTopbarSlot(node);
    assert.ok(!slot().hidden && slot().contains(node));
    env.XN.state.set({ sideRail: true });
    assert.ok(slot().contains(node), "kept when the chrome is rebuilt");
    env.XN.shell.renderView();
    assert.ok(slot().contains(node), "kept when the same view is drawn again");
    env.go("#/notebook/tasks");
    assert.ok(slot().hidden && !slot().contains(node), "cleared by another view");
});

/* ---------- search field completion, list / table filter ---------- */
function key(el, name, extra) {
    const ev = Object.assign({ type: "keydown", key: name, target: el, defaultPrevented: false, preventDefault: function () { this.defaultPrevented = true; }, stopPropagation: function () { this.cancelBubble = true; } }, extra || {});
    el.dispatchEvent(ev);
    return ev;
}
check("searchField: completion popup under body, arrows / Ctrl+N, Enter and Tab accept, Esc closes", function () {
    const env = boot({ lang: "en" });
    const typed = [];
    const field = env.XN.ui.searchField({ items: ["Sensor cables", "Sensor calibration", { label: "Bread", keywords: "levain" }], source: "Pages", onInput: function (v) { typed.push(v); } });
    env.document.body.appendChild(field);
    const input = field.querySelector("input");
    env.type(input, "sensr");
    const pop = function () { return env.one(".xs-pop"); };
    assert.strictEqual(pop().parentNode, env.document.body, "never inside a scroll box");
    assert.strictEqual(env.all(".xs-item").length, 2);
    assert.ok(env.text(pop()).indexOf("1 / 2 of 3") >= 0, env.text(pop()));
    assert.ok(env.one(".xs-item mark") && env.one(".xs-source"));
    key(input, "ArrowDown");
    assert.ok(env.all(".xs-item")[1].classList.contains("kb-active"));
    key(input, "p", { ctrlKey: true });
    assert.ok(env.all(".xs-item")[0].classList.contains("kb-active"));
    key(input, "n", { ctrlKey: true });
    assert.ok(key(input, "Enter").defaultPrevented);
    assert.strictEqual(input.value, "Sensor calibration");
    assert.strictEqual(typed[typed.length - 1], "Sensor calibration");
    assert.ok(!pop(), "closed once accepted");
    env.type(input, "levain");
    key(input, "Tab");
    assert.strictEqual(input.value, "Bread");
    env.type(input, "sens");
    key(input, "Escape");
    assert.ok(!pop() && input.value === "sens", "Esc closes, the text stays");
    env.type(input, "zzzz");
    assert.ok(!pop(), "nothing above the threshold: no popup");
    field.remove();
});
check("searchField: without items the candidates are the rows of the list it filters", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    const field = XN.ui.searchField({ onInput: function () {} });
    const box = XN.h("div", field, XN.ui.list([{ title: "Tide table", sub: "harbour", href: "#/x" }, { title: "Buoy log", href: "#/y" }]));
    env.document.body.appendChild(box);
    const input = field.querySelector("input");
    env.type(input, "tid");
    assert.deepStrictEqual(env.all(".xs-label").map(function (x) { return x.textContent; }), ["Tide table"]);
    box.remove();
});
check("list and table: filter ranks and highlights, query only highlights, a sorted table keeps its order", function () {
    const env = boot({ lang: "en" });
    const XN = env.XN;
    const items = [{ title: "Notes", sub: "sensor log" }, { title: "Sensor calibration" }, { title: "Bread" }];
    const titles = function (node) { return node.querySelectorAll(".title").map(function (x) { return x.textContent; }); };
    assert.deepStrictEqual(titles(XN.ui.list(items, { filter: "senosr" })), ["Sensor calibration", "Notes"]);
    assert.deepStrictEqual(titles(XN.ui.list(items, { query: "sensor" })), ["Notes", "Sensor calibration", "Bread"]);
    assert.ok(XN.ui.list(items, { query: "sensor" }).querySelector(".title mark"));
    assert.ok(/noresults/.test(XN.ui.list(items, { filter: "qqqq" }).className));
    const cols = [{ key: "name", label: "Name" }, { key: "size", label: "Size" }];
    const rows = [{ name: "Old sensor", size: 1 }, { name: "Sensor", size: 2 }, { name: "Bread", size: 3 }];
    const first = function (node) { return node.querySelectorAll("tbody tr").map(function (tr) { return tr.querySelector("td").textContent; }); };
    assert.deepStrictEqual(first(XN.ui.table({ cols: cols, rows: rows, filter: "sensor" })), ["Sensor", "Old sensor"]);
    assert.deepStrictEqual(first(XN.ui.table({ cols: cols, rows: rows, filter: "sensor", sort: { key: "size", dir: "asc" } })), ["Old sensor", "Sensor"]);
});
