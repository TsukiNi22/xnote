/* xnote - tests of the OSINT tool catalogue and its page. node web/tests/profiler/osint.test.js */
"use strict";
const assert = require("assert");
const boot = require("../boot.js");

const env = boot({ lang: "en" });
const XN = env.XN;
const osint = XN.profiler.osint;
let failed = 0;
function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { failed += 1; console.log("FAIL " + name + "\n" + e.stack); }
}

check("every tool has a name, a license, what it finds in both languages and a command for each input", function () {
    osint.TOOLS.forEach(function (tool) {
        assert.ok(tool.name && tool.license && tool.what.en && tool.what.fr, tool.id);
        tool.inputs.forEach(function (type) {
            assert.ok(osint.INPUTS.indexOf(type) >= 0, tool.id + " " + type);
            assert.ok(tool.mode === "online" ? /^https:\/\/.*\{\}/.test(tool.url) : /\{\}/.test(tool.cmd[type]), tool.id + " " + type);
        });
    });
    osint.INPUTS.forEach(function (type) { assert.ok(osint.forInput(type).length > 0, type); });
});
check("hostile inputs are refused or quoted", function () {
    ["-oProxy", "a b", "x;rm -rf ~", "$(id)", ""].forEach(function (v) { assert.ok(!osint.valid("username", v), v); });
    assert.ok(!osint.valid("domain", "-h.example.org"));
    assert.ok(!osint.valid("image", "--config=x"));
    assert.strictEqual(osint.quote("a'b $(id).jpg"), "'a'\\''b $(id).jpg'");
    assert.strictEqual(osint.command(osint.get("exiftool"), "image", "my photo.jpg"), "exiftool -G -a 'my photo.jpg'");
    assert.strictEqual(osint.command(osint.get("holehe"), "email", "-x@example.org"), "");
    const curl = osint.command(osint.get("nominatim"), "place", "Quai d'Est & co");
    assert.ok(curl.indexOf("Quai%20d%27Est%20%26%20co") > 0, curl);
});
check("install methods follow the system", function () {
    const tool = osint.get("exiftool");
    assert.strictEqual(osint.installs(tool, "fedora")[0].method, "dnf");
    assert.strictEqual(osint.installs(tool, "debian")[0].method, "apt");
    assert.strictEqual(osint.installs(tool, "windows")[0].method, "exe");
});
check("a run is simulated and deterministic", function () {
    const run = function () { return osint.run(osint.get("holehe"), "email", "a@example.org", "tor").join("\n"); };
    assert.strictEqual(run(), run());
    assert.ok(/simulated/.test(run()) && /route: tor/.test(run()));
});
check("the page lists the catalogue by input and a tool opens its panel with the command", function () {
    env.go("#/profiler/tools/email/holehe");
    env.flush();
    assert.ok(env.all("table tbody").length >= 1);
    assert.ok(env.one(".drawer .pr-cmd code"), "no command");
    assert.ok(/^holehe --only-used .+@/.test(env.text(env.one(".drawer .pr-cmd code"))));
    env.click("Run it", env.one(".drawer"));
    env.flush();
    assert.ok(env.one(".drawer .pr-console") || /sensitive/i.test(env.text(env.one(".drawer"))));
});
check("a missing tool offers the install methods and the automatic install", function () {
    env.go("#/profiler/tools/username/sherlock");
    env.flush();
    assert.ok(env.all(".drawer .pr-installs dt").length >= 2);
    env.click("Auto install", env.one(".drawer"));
    for (let i = 0; i < 10; i += 1) { env.flush(); }
    assert.ok(XN.profiler.osintInstalled(osint.get("sherlock")));
});

if (failed) { console.log(failed + " failed"); process.exit(1); }
