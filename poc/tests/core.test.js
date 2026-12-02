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
