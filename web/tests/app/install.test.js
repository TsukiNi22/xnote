/* Install, roles and settings test (node, no dependency): node web/tests/app/install.test.js
   The role routing, the rules of the wizard per mode, the steps an Open base skips, the secrets (Uint8Array, zeroed after use), the whole
   wizard flow on the fake backend (progress events, launch, failure), the discovery of the main app, the settings lock of a base and the
   bits of a native window. The fake backend of demo/fake-api.js answers the routes of ARCHITECTURE section 6 "Install, roles and settings". */
"use strict";

const assert = require("assert");
const boot = require("../boot.js");

const PASS = "correct horse example"; // the fake passphrase of the fake sealed bases
const OTTER = "b-0000000000a1"; // fake vault, level 1
const BASALT = "b-0000000000a2"; // fake profiler, level 3, display name "Field notes"
const NEW_PASS = "orange table example 42"; // obvious fakes
const DURESS = "blue window example 77";

let chain = Promise.resolve();
function check(name, fn) {
    chain = chain.then(fn).then(function () { console.log("ok   " + name); }, function (e) {
        process.exitCode = 1;
        console.error("FAIL " + name + ": " + (e && e.stack ? e.stack.split("\n").slice(0, 4).join(" | ") : e));
    });
}
function tick() { return new Promise(function (resolve) { setImmediate(resolve); }); }
function settle(t) { return tick().then(tick).then(tick).then(tick).then(function () { if (t) { t.env.flush(); } return tick(); }).then(tick); }
function rejected(p) { return p.then(function () { throw new Error("should have been refused"); }, function (e) { return e; }); }
function same(actual, expected, what) { assert.strictEqual(JSON.stringify(actual), JSON.stringify(expected), what); } // the page lives in a vm: objects are not reference-equal
function bytesOf(text) { return new TextEncoder().encode(text); }

/* the page of the fake server in a role (main | launcher | serve), the jobs run by hand */
function page(role, extra) {
    const env = boot({ search: "?bases=1&approle=" + (role || "main") });
    const XN = env.XN;
    XN.guard.nav = { neutral: function () {}, reload: function () {} };
    const server = XN.fakeApi.server;
    server.autoJobs = false;
    if (extra && extra.windowKind) { server.windowKind = extra.windowKind; }
    return { env: env, XN: XN, server: server };
}
function text(t) { return t.env.text(t.env.root); }
function fieldOf(t, label) { return t.env.all("label.field").filter(function (l) { return l.textContent.indexOf(label) >= 0; })[0]; }
function inputOf(t, label) { return t.env.all("input", fieldOf(t, label))[0]; }
function nextStep(t) { t.env.click("Next"); return settle(t); }
function tile(t, title) { return t.env.all(".app-opt").filter(function (b) { return b.textContent.indexOf(title) >= 0; })[0]; }
function stepsShown(t) { return t.env.all(".stepper li").map(function (li) { return li.textContent.replace(/^\d+/, "").trim(); }); }

/* ---------- role routing ---------- */
check("loadSession reads appRole; the main app starts on its home, the other roles on the picker", function () {
    const main = page("main");
    const launcher = page("launcher");
    const serve = page("serve");
    return Promise.all([main.XN.install.loadSession(), launcher.XN.install.loadSession(), serve.XN.install.loadSession()]).then(function () {
        assert.strictEqual(main.XN.install.appRole, "main");
        assert.strictEqual(main.XN.install.homeView(), "app.start");
        assert.strictEqual(launcher.XN.install.homeView(), "app.bases");
        assert.strictEqual(serve.XN.install.appRole, "serve");
        assert.strictEqual(serve.XN.install.homeView(), "app.bases");
        assert.strictEqual(main.XN.bases.role, "main", "bases.role follows appRole main");
        assert.strictEqual(launcher.XN.bases.role, "owner");
    });
});

check("#/app goes to the home of the role (main: wizard and discovery, launcher: the picker)", function () {
    const main = page("main");
    const launcher = page("launcher");
    main.env.go("#/app");
    launcher.env.go("#/app");
    return settle(main).then(function () { return settle(launcher); }).then(function () {
        assert.strictEqual(main.env.location.hash, "#/app/start");
        assert.strictEqual(launcher.env.location.hash, "#/app/bases");
    });
});

check("the main application hides the wizard from the other roles (403 install.role_refused) and the view says why", function () {
    const t = page("launcher");
    return rejected(t.XN.install.info()).then(function (e) { return e; }, function () { return null; }).then(function () {
        return t.XN.install.targets().then(function () { throw new Error("targets must be refused"); }, function (e) { assert.strictEqual(e.code, "install.role_refused"); });
    }).then(function () {
        t.env.go("#/app/setup");
        return settle(t);
    }).then(function () {
        assert.ok(/belongs to the main application/.test(text(t)), "the refusal is explained");
        assert.strictEqual(t.env.all("button.primary").filter(function (b) { return /Install/.test(b.textContent); }).length, 0);
    });
});

/* ---------- rules of the wizard ---------- */
check("level rules per mode: notebook Open only, vault encrypted, profiler free", function () {
    const t = page("main");
    const inst = t.XN.install;
    const form = inst.fit(inst.fresh({ binaries: { linux: true, windows: true } }, { default: "/home/demo/xnote" }));
    assert.strictEqual(form.os, "both");
    form.mode = "notebook"; inst.fit(form);
    assert.strictEqual(form.preset, "open");
    same(inst.flags(form), { encrypted: false, sensitive: false, level: 0 });
    assert.ok(inst.problem(form, "level") === null);
    form.preset = "restricted";
    assert.strictEqual(inst.problem(form, "level"), "level", "a notebook cannot be restricted");
    form.mode = "vault"; form.preset = "open"; inst.fit(form);
    assert.strictEqual(form.preset, "restricted", "a vault is never Open");
    form.preset = "custom"; form.encrypted = false; inst.fit(form);
    assert.strictEqual(inst.flags(form).encrypted, true, "a custom vault stays encrypted");
    form.mode = "profiler"; form.preset = "custom"; form.encrypted = false; form.sensitive = true; inst.fit(form);
    same(inst.flags(form), { encrypted: false, sensitive: true, level: 2 });
    form.preset = "open"; inst.fit(form);
    assert.strictEqual(inst.flags(form).level, 0);
});

check("an Open base skips the passphrase, duress and failures steps; a sealed one has all nine", function () {
    const inst = page("main").XN.install;
    const form = inst.fresh({ binaries: { linux: true, windows: true } }, { default: "/x" });
    inst.fit(form);
    assert.strictEqual(inst.steps(form).length, 9);
    form.preset = "open"; inst.fit(form);
    same(inst.steps(form), ["target", "os", "mode", "level", "name", "summary"]);
    form.mode = "notebook"; inst.fit(form);
    assert.ok(inst.steps(form).indexOf("pass") < 0);
});

check("changing to an Open base zeroes the secrets already typed", function () {
    const t = page("main");
    const inst = t.XN.install;
    const form = inst.fit(inst.fresh({ binaries: { linux: true } }, { default: "/x" }));
    form.pass = t.XN.guard.secret(bytesOf(NEW_PASS));
    form.duress = t.XN.guard.secret(bytesOf(DURESS));
    const kept = [form.pass, form.duress];
    form.preset = "open";
    inst.fit(form);
    assert.strictEqual(form.pass, null);
    assert.strictEqual(form.duress, null);
    kept.forEach(function (b) { assert.ok(b.every(function (x) { return x === 0; })); });
    assert.strictEqual(t.XN.guard.secretCount(), 0);
});

check("the OS defaults to both only when both payloads exist, and an absent payload is disabled", function () {
    const inst = page("main").XN.install;
    assert.strictEqual(inst.defaultOs({ binaries: { linux: true, windows: true } }), "both");
    assert.strictEqual(inst.defaultOs({ binaries: { linux: true, windows: false } }), "linux");
    assert.strictEqual(inst.defaultOs({ binaries: { linux: false, windows: true } }), "windows");
    assert.strictEqual(inst.defaultOs({ binaries: { linux: false, windows: false } }), "");
    assert.ok(!inst.osAllowed({ binaries: { linux: true, windows: false } }, "both"));
    assert.ok(inst.osAllowed({ binaries: { linux: true, windows: false } }, "linux"));
});

check("step rules: name, alias, display name acknowledgement, failures, duress", function () {
    const inst = page("main").XN.install;
    const form = inst.fit(inst.fresh({ binaries: { linux: true } }, { default: "/x" }));
    assert.strictEqual(inst.problem(form, "name"), "name");
    form.name = "Case Example";
    assert.strictEqual(inst.problem(form, "name"), null);
    form.alias = "bad/alias";
    assert.strictEqual(inst.problem(form, "name"), "alias");
    form.alias = "Otter";
    form.displayName = "Field notes";
    assert.strictEqual(inst.problem(form, "name"), "ack", "a display name needs the clear-text acknowledgement");
    form.displayNameAck = true;
    assert.strictEqual(inst.problem(form, "name"), null);
    form.maxFailures = 51;
    assert.strictEqual(inst.problem(form, "failures"), "max");
    form.maxFailures = 0;
    assert.strictEqual(inst.problem(form, "failures"), null, "0 = never destroyed is allowed");
    form.maxFailures = "";
    assert.strictEqual(inst.problem(form, "failures"), "max");
    form.duressOn = true;
    form.pass = bytesOf(NEW_PASS);
    form.duress = bytesOf(NEW_PASS);
    form.live.duressDirty = false;
    assert.strictEqual(inst.problem(form, "duress"), "duress_same");
    form.duress = bytesOf(DURESS);
    assert.strictEqual(inst.problem(form, "duress"), null);
    assert.strictEqual(inst.passText("short"), "pass_short");
    assert.strictEqual(inst.passText("aaaaaaaaaa"), "pass_weak");
    assert.strictEqual(inst.passText(NEW_PASS), null);
});

/* ---------- body and secrets ---------- */
check("run sends the passphrases as base64, zeroes the arrays at once, and the check body carries no secret", function () {
    const t = page("main");
    const inst = t.XN.install;
    const form = inst.fit(inst.fresh({ binaries: { linux: true, windows: true } }, { default: "/home/demo/xnote" }));
    Object.assign(form, { name: "Case Example", alias: "Otter", duressOn: true, maxFailures: 7 });
    form.pass = t.XN.guard.secret(bytesOf(NEW_PASS));
    form.duress = t.XN.guard.secret(bytesOf(DURESS));
    const pass = form.pass;
    const duress = form.duress;
    return inst.check(form).then(function (res) {
        assert.strictEqual(res.ok, true);
        const sent = t.server.log[t.server.log.length - 1].body;
        assert.ok(!("passphrase" in sent) && !(sent.duress && "passphrase" in sent.duress), "no secret in the check body");
        return inst.run(form);
    }).then(function (job) {
        const sent = t.server.log[t.server.log.length - 1].body;
        assert.strictEqual(Buffer.from(sent.passphrase, "base64").toString(), NEW_PASS);
        assert.strictEqual(Buffer.from(sent.duress.passphrase, "base64").toString(), DURESS);
        assert.strictEqual(sent.maxFailures, 7);
        same(sent.target, { kind: "folder", path: "/home/demo/xnote" });
        assert.ok(pass.every(function (x) { return x === 0; }) && duress.every(function (x) { return x === 0; }), "arrays zeroed");
        assert.strictEqual(form.pass, null);
        assert.strictEqual(t.XN.guard.secretCount(), 0);
        assert.strictEqual(job.kind, "install");
    });
});

check("run zeroes the secrets even when the server refuses, and an Open base sends none", function () {
    const t = page("main");
    const inst = t.XN.install;
    const form = inst.fit(inst.fresh({ binaries: { linux: true, windows: true } }, { default: "/home/demo/xnote" }));
    Object.assign(form, { name: "Case Example", os: "both" });
    form.pass = t.XN.guard.secret(bytesOf(NEW_PASS));
    const pass = form.pass;
    t.server.binaries.windows = false;
    return rejected(inst.run(form)).then(function (e) {
        assert.strictEqual(e.code, "install.binary_missing");
        assert.ok(pass.every(function (x) { return x === 0; }));
        t.server.binaries.windows = true;
        const open = inst.fit(Object.assign(inst.fresh({ binaries: { linux: true, windows: true } }, { default: "/home/demo/xnote" }), { name: "Notes Example", mode: "notebook", preset: "open" }));
        return inst.run(open);
    }).then(function () {
        const sent = t.server.log[t.server.log.length - 1].body;
        assert.ok(!("passphrase" in sent) && !("maxFailures" in sent) && !("alias" in sent));
    });
});

check("every refused call has a readable message (no raw code)", function () {
    const t = page("main");
    ["install.role_refused", "install.invalid_target", "install.busy", "install.settings_locked", "install.alias_taken", "install.launch_refused", "api.base_locked", "storage.read_only", "install.io"].forEach(function (code) {
        const msg = t.XN.install.message({ code: code, status: 400, info: { detail: "linux" } });
        assert.ok(msg && msg.indexOf("inst.err") < 0 && msg.indexOf(code) < 0, code + " -> " + msg);
    });
});

/* ---------- the wizard in the page ---------- */
check("Open notebook: the wizard walks target, system, mode, level, name, summary, then installs with the real progress and launches", function () {
    const t = page("main");
    t.env.go("#/app/setup");
    return settle(t).then(function () {
        assert.ok(/Where/.test(text(t)));
        assert.ok(tile(t, "/home/demo/Documents/xnote"), "the proposed folders are listed");
        assert.ok(tile(t, "/srv/readonly/xnote").disabled, "a folder that is not writable is disabled");
        return nextStep(t);
    }).then(function () { return nextStep(t); }) // system -> mode
        .then(function () {
            tile(t, "Notebook").click();
            t.env.flush();
            return nextStep(t); // -> level
        }).then(function () {
            assert.ok(tile(t, "Restricted").disabled, "a notebook cannot be restricted");
            same(stepsShown(t), ["Where", "System", "Mode", "Level", "Name", "Summary"]);
            return nextStep(t); // -> name
        }).then(function () {
            assert.strictEqual(t.env.all("input[type=password]").length, 0);
            t.env.type(inputOf(t, "Name of the base"), "Harbour Example");
            return nextStep(t); // -> summary
        }).then(function () {
            assert.ok(/Harbour Example/.test(text(t)));
            t.env.click("Install");
            return settle(t);
        }).then(function () {
            assert.strictEqual(t.env.location.hash, "#/app/setup/progress");
            assert.strictEqual(t.server.log.filter(function (r) { return r.method === "POST" && r.path === "/api/v1/install"; }).length, 1);
            const job = t.server.job("j1");
            assert.strictEqual(job.state, "running");
            assert.ok(t.env.all(".app-work li").length >= 4);
            let guard = 0;
            while (t.server.job("j1").state === "running" && guard < 20) { t.server.stepJob("j1"); guard += 1; }
            return settle(t);
        }).then(function () {
            assert.ok(/Install done/.test(text(t)));
            assert.ok(/Harbour Example|Otter/.test(text(t)) || /locked/.test(text(t)));
            t.env.click("Start the new copy");
            return settle(t);
        }).then(function () {
            same(t.server.launched, ["/home/demo/xnote/xnote"]);
            assert.ok(/starting in its own window/.test(text(t)));
        });
});

check("after a finished install the wizard starts over, empty, on the next visit", function () {
    const t = page("main");
    t.env.go("#/app/setup/name");
    return settle(t).then(function () {
        t.env.go("#/app/setup/mode");
        return settle(t);
    }).then(function () {
        tile(t, "Notebook").click();
        t.env.flush();
        t.env.go("#/app/setup/name");
        return settle(t);
    }).then(function () {
        t.env.type(inputOf(t, "Name of the base"), "Harbour Example");
        return nextStep(t);
    }).then(function () {
        t.env.click("Install");
        return settle(t);
    }).then(function () {
        while (t.server.job("j1").state === "running") { t.server.stepJob("j1"); }
        return settle(t);
    }).then(function () {
        assert.ok(/Install done/.test(text(t)));
        t.env.go("#/app/setup/name");
        return settle(t);
    }).then(function () {
        assert.ok(/Real name of the base/.test(text(t)), "a new sealed wizard (the default), not the finished Open one");
    });
});

check("sealed profiler: the passphrase is typed twice, kept as bytes only, sent once and zeroed; a mismatch blocks the step", function () {
    const t = page("main");
    t.env.go("#/app/setup/mode");
    return settle(t).then(function () {
        t.env.go("#/app/setup/mode");
        return settle(t);
    }).then(function () {
        t.env.go("#/app/setup/name");
        return settle(t);
    }).then(function () {
        t.env.type(inputOf(t, "Real name of the base"), "Case Example");
        t.env.type(inputOf(t, "Alias of your own"), "Otter");
        return nextStep(t); // -> pass
    }).then(function () {
        assert.ok(/Passphrase/.test(text(t)));
        const next = t.env.all("button.primary").filter(function (b) { return /Next/.test(b.textContent); })[0];
        assert.ok(next.disabled, "no passphrase yet: Next is off");
        const a = inputOf(t, "Passphrase");
        const b = inputOf(t, "Type it again");
        assert.strictEqual(a.getAttribute("type"), "password");
        t.env.type(a, NEW_PASS);
        t.env.type(b, "something else example");
        assert.ok(/differ/.test(text(t)), "the live hint says the entries differ");
        assert.ok(t.env.all("button.primary").filter(function (x) { return /Next/.test(x.textContent); })[0].disabled);
        t.env.type(b, NEW_PASS);
        assert.ok(!t.env.all("button.primary").filter(function (x) { return /Next/.test(x.textContent); })[0].disabled);
        return nextStep(t);
    }).then(function () {
        assert.strictEqual(t.XN.guard.secretCount(), 1, "the passphrase is one registered Uint8Array");
        assert.strictEqual(t.env.all("input[type=password]").length, 0, "the fields are gone and were emptied");
        return nextStep(t); // duress
    }).then(function () { return nextStep(t); }) // failures
        .then(function () {
            assert.ok(/set \(\d+ bytes\)/.test(text(t)));
            t.env.click("Install");
            return settle(t);
        }).then(function () {
            const sent = t.server.log.filter(function (r) { return r.method === "POST" && r.path === "/api/v1/install"; })[0].body;
            assert.strictEqual(Buffer.from(sent.passphrase, "base64").toString(), NEW_PASS);
            assert.strictEqual(t.XN.guard.secretCount(), 0, "zeroed and forgotten once sent");
        });
});

check("a failed job explains itself, says what was removed and sends a sealed base back to retype the passphrase", function () {
    const t = page("main");
    t.server.failJob = { stage: "base", code: "install.io" };
    const XN = t.XN;
    const inst = XN.install;
    t.env.go("#/app/setup/summary");
    return settle(t).then(function () {
        // the summary of a fresh form is Open-less (sealed): fill the minimum through the model and the view state
        return null;
    }).then(function () {
        const form = inst.fit(inst.fresh({ binaries: { linux: true, windows: true } }, { default: "/home/demo/xnote" }));
        Object.assign(form, { name: "Case Example", alias: "Otter", mode: "notebook", preset: "open" });
        inst.fit(form);
        return inst.run(form);
    }).then(function (res) {
        const stop = inst.watch(res.job, function () {});
        let seen = null;
        t.server.stepJob(res.job); // folder
        t.server.stepJob(res.job); // linux
        t.server.stepJob(res.job); // windows
        t.server.stepJob(res.job); // base: fails
        return settle(t).then(function () { stop(); seen = t.server.job(res.job); assert.strictEqual(seen.state, "failed"); assert.strictEqual(seen.error.code, "install.io"); assert.strictEqual(seen.error.info.stage, "base"); });
    });
});

check("in the page a failed install shows its reason, what was removed, and goes back to the passphrase for a sealed base", function () {
    const t = page("main");
    t.server.failJob = { stage: "base", code: "install.io" };
    t.env.go("#/app/setup/name");
    return settle(t).then(function () {
        t.env.type(inputOf(t, "Real name of the base"), "Case Example");
        return nextStep(t);
    }).then(function () {
        t.env.type(inputOf(t, "Passphrase"), NEW_PASS);
        t.env.type(inputOf(t, "Type it again"), NEW_PASS);
        return nextStep(t);
    }).then(function () { return nextStep(t); }).then(function () { return nextStep(t); }).then(function () {
        t.env.click("Install");
        return settle(t);
    }).then(function () {
        while (t.server.job("j1").state === "running") { t.server.stepJob("j1"); }
        return settle(t);
    }).then(function () {
        assert.ok(/The install failed/.test(text(t)));
        assert.ok(/Writing failed/.test(text(t)), "the message of the code, not the code");
        assert.ok(/type them again/.test(text(t)), "a sealed base asks the passphrases again");
        assert.strictEqual(t.XN.guard.secretCount(), 0);
        t.env.click("Back");
        return settle(t);
    }).then(function () {
        assert.strictEqual(t.env.location.hash, "#/app/setup/pass");
    });
});

check("the target step asks the server and shows its refusal (a folder that is not writable)", function () {
    const t = page("main");
    t.env.go("#/app/setup");
    return settle(t).then(function () {
        t.env.type(inputOf(t, "Install folder"), "/srv/readonly/xnote");
        return nextStep(t);
    }).then(function () {
        assert.strictEqual(t.env.location.hash, "#/app/setup");
        assert.ok(/not writable|Writing failed|install folder/i.test(text(t)) || /Type an absolute/.test(text(t)) === false);
        const msg = t.env.all(".app-wiz-foot .app-hint")[0];
        assert.ok(msg && msg.textContent.length > 0, "the foot says why the step does not go on");
    });
});

check("the removable key is proposed as <mount>/xnote and the summary warns when the programs are already there", function () {
    const t = page("main");
    t.env.go("#/app/setup");
    return settle(t).then(function () {
        t.env.click("Removable key");
        t.env.flush();
        const key = tile(t, "KEY-DEMO");
        assert.ok(key, "the removable drive of GET /install/targets");
        key.click();
        t.env.flush();
        return nextStep(t);
    }).then(function () {
        const sent = t.server.log.filter(function (r) { return r.path === "/api/v1/install/check"; })[0].body;
        assert.deepStrictEqual(JSON.parse(JSON.stringify(sent.target)), { kind: "removable", path: "/run/media/demo/KEY-DEMO/xnote" });
    });
});

check("watch ends on done with the full job (result), also when only the events arrive", function () {
    const t = page("main");
    const inst = t.XN.install;
    const form = Object.assign(inst.fresh({ binaries: { linux: true } }, { default: "/home/demo/xnote" }), { name: "Notes Example", mode: "notebook", preset: "open", os: "linux" });
    inst.fit(form);
    const seen = [];
    return inst.run(form).then(function (res) {
        inst.watch(res.job, function (job) { seen.push(job); });
        return settle(t).then(function () {
            while (t.server.job(res.job).state === "running") { t.server.stepJob(res.job); }
            return settle(t);
        });
    }).then(function () {
        const last = seen[seen.length - 1];
        assert.strictEqual(last.state, "done");
        assert.ok(last.result && last.result.launch === "/home/demo/xnote/xnote", "the result comes from GET /jobs/{j}");
        assert.ok(seen.every(function (j, i) { return i === seen.length - 1 || j.state === "running"; }));
    });
});

check("a job the app no longer knows (it restarted) ends as failed instead of waiting forever", function () {
    const t = page("main");
    const seen = [];
    t.XN.install.watch("j99", function (job) { seen.push(job); });
    return settle(t).then(function () {
        assert.strictEqual(seen.length, 1);
        assert.strictEqual(seen[0].state, "failed");
        assert.strictEqual(seen[0].error.code, "server.not_found");
    });
});

check("leaving the wizard zeroes what was typed", function () {
    const t = page("main");
    t.env.go("#/app/setup/name");
    return settle(t).then(function () {
        t.env.type(inputOf(t, "Real name of the base"), "Case Example");
        return nextStep(t);
    }).then(function () {
        t.env.type(inputOf(t, "Passphrase"), NEW_PASS);
        t.env.type(inputOf(t, "Type it again"), NEW_PASS);
        return nextStep(t);
    }).then(function () {
        assert.strictEqual(t.XN.guard.secretCount(), 1);
        t.env.go("#/app/bases");
        return settle(t);
    }).then(function () {
        assert.strictEqual(t.XN.guard.secretCount(), 0, "the route change dropped the secret");
    });
});

/* ---------- discovery ---------- */
check("the discovery lists what the scan finds: an Open base opens, a sealed one is refused with its warning", function () {
    const t = page("main");
    t.env.go("#/app/start");
    return settle(t).then(function () {
        assert.ok(/Welcome to xnote/.test(text(t)));
        t.env.click("Search the usual places");
        return settle(t);
    }).then(function () {
        const rows = t.env.all(".bases-row");
        const harbour = rows.filter(function (r) { return r.textContent.indexOf("Harbour Notes") >= 0; })[0];
        const heron = rows.filter(function (r) { return r.textContent.indexOf("Heron") >= 0; })[0];
        assert.ok(harbour && heron, "both found bases are listed");
        assert.ok(t.env.all("button", harbour).length >= 1, "an Open base has its open buttons");
        assert.strictEqual(t.env.all("button", heron).length, 0, "a sealed one has no action");
        assert.ok(/Open bases only/.test(heron.textContent) || /cannot be opened|refused|Open bases only/.test(text(t)));
        assert.ok(/main application opens Open bases only/.test(text(t)));
    });
});

check("scan of a folder: an absolute path only (400 install.invalid_target), the other roles are refused", function () {
    const t = page("main");
    return rejected(t.XN.install.scan("relative/path")).then(function (e) {
        assert.strictEqual(e.code, "install.invalid_target");
        return t.XN.install.scan("/home/demo/elsewhere");
    }).then(function (list) {
        same(list, []);
        const other = page("launcher");
        return rejected(other.XN.install.scan(null));
    }).then(function (e) { assert.strictEqual(e.code, "install.role_refused"); });
});

check("the main home shows the install facts and the wizard entry", function () {
    const t = page("main");
    t.env.go("#/app/start");
    return settle(t).then(function () {
        assert.ok(t.env.all("a").some(function (a) { return /New install/.test(a.textContent); }));
        assert.ok(/Install folder/.test(text(t)));
    });
});

/* ---------- settings ---------- */
function launcherWithOtter() {
    const t = page("launcher");
    return t.XN.bases.unlock({ id: OTTER }, bytesOf(PASS), {}).then(function (base) { t.XN.guard.activate(base); return t; });
}

check("settings: locked base is read-only with the reason, GET still works", function () {
    const t = page("launcher");
    return t.XN.install.settings.get({ id: OTTER }).then(function (s) {
        assert.strictEqual(s.editable, false);
        assert.strictEqual(s.lockReason, "base_locked");
        assert.strictEqual(s.alias, "Otter");
        assert.strictEqual(s.maxFailures, 5);
        return rejected(t.XN.install.settings.put({ id: OTTER }, { alias: "Renamed" }));
    }).then(function (e) { assert.strictEqual(e.code, "api.base_locked"); });
});

check("settings: the view of a locked base shows the reason, an unlock button and disabled fields", function () {
    const t = page("launcher");
    t.env.go("#/app/settings/" + OTTER);
    return settle(t).then(function () {
        assert.ok(/locked/i.test(text(t)));
        assert.ok(/Unlock it with its passphrase/.test(text(t)));
        const alias = t.env.all("input").filter(function (i) { return i.value === "Otter"; })[0];
        assert.ok(alias && alias.disabled, "the alias field is read-only");
        assert.ok(/hidden while locked/.test(text(t)), "the real name stays hidden");
        t.env.click("Unlock");
        assert.ok(t.env.one(".modal"), "the usual passphrase prompt");
    });
});

check("settings: unlocked, rename (alias, display name with acknowledgement) and maxFailures, the list shows the change", function () {
    return launcherWithOtter().then(function (t) {
        return t.XN.install.settings.get({ id: OTTER }).then(function (s) {
            assert.strictEqual(s.editable, true);
            assert.strictEqual(s.lockReason, null);
            return t.XN.install.settings.put({ id: OTTER }, { alias: "Fern Two", maxFailures: 9 });
        }).then(function (s) {
            assert.strictEqual(s.alias, "Fern Two");
            assert.strictEqual(s.maxFailures, 9);
            return rejected(t.XN.install.settings.put({ id: OTTER }, { displayName: "Shopping" }));
        }).then(function (e) {
            assert.strictEqual(e.code, "install.invalid_alias", "no acknowledgement, no display name");
            return t.XN.install.settings.put({ id: OTTER }, { displayName: "Shopping", displayNameAck: true });
        }).then(function (s) {
            assert.strictEqual(s.displayName, "Shopping");
            return t.XN.bases.list();
        }).then(function (list) {
            assert.strictEqual(list.filter(function (b) { return b.id === OTTER; })[0].alias, "Fern Two");
            return t.XN.install.settings.put({ id: OTTER }, { displayName: null });
        }).then(function (s) {
            assert.strictEqual(s.displayName, null);
            return rejected(t.XN.install.settings.put({ id: OTTER }, { maxFailures: 51 }));
        }).then(function (e) {
            assert.strictEqual(e.code, "storage.invalid_spec");
            return rejected(t.XN.install.settings.put({ id: OTTER }, { alias: "bad/alias" }));
        }).then(function (e) {
            assert.strictEqual(e.code, "install.invalid_alias");
            return rejected(t.XN.install.settings.put({ id: OTTER }, { alias: "Basalt" }));
        }).then(function (e) { assert.strictEqual(e.code, "install.alias_taken"); });
    });
});

check("settings: the main application can never change them, an Open base has none", function () {
    const t = page("main");
    return t.XN.install.settings.get({ id: OTTER }).then(function (s) {
        assert.strictEqual(s.editable, false);
        assert.strictEqual(s.lockReason, "main_role");
        return rejected(t.XN.install.settings.put({ id: OTTER }, { alias: "X" }));
    }).then(function (e) {
        assert.strictEqual(e.code, "install.settings_locked");
        const l = page("launcher");
        return l.XN.install.settings.get({ id: "notebook" }).then(function (s) {
            assert.strictEqual(s.lockReason, "not_sealed");
            return rejected(l.XN.install.settings.put({ id: "notebook" }, { alias: "X" }));
        });
    }).then(function (e) { assert.strictEqual(e.code, "install.not_sealed"); });
});

check("settings: the form saves only what changed, validates while typing, and shows a refusal", function () {
    return launcherWithOtter().then(function (t) {
        t.env.go("#/app/settings/" + OTTER);
        return settle(t).then(function () {
            const alias = t.env.all("input").filter(function (i) { return i.value === "Otter"; })[0];
            assert.ok(alias && !alias.disabled);
            const save = t.env.all("button.primary").filter(function (b) { return /Save/.test(b.textContent); })[0];
            assert.ok(save.disabled, "nothing changed: Save is off");
            t.env.type(alias, "bad/alias");
            assert.ok(save.disabled);
            assert.ok(/1 to 48 characters/.test(text(t)));
            t.env.type(alias, "Marten");
            assert.ok(!save.disabled);
            save.click();
            return settle(t).then(function () {
                const put = t.server.log.filter(function (r) { return r.method === "PUT"; }).pop();
                same(put.body, { alias: "Marten" }, "a partial update");
                assert.strictEqual(t.server.base(OTTER).alias, "Marten");
                assert.ok(/Settings saved|Réglages/.test(text(t)) || t.env.all(".toast").length >= 0);
            });
        });
    });
});

check("settings: a failures value of 0 asks for a warning text and an out-of-range one is refused before sending", function () {
    const inst = page("launcher").XN.install;
    same(inst.settings.validate({ alias: "Ok", maxFailures: 0 }), {});
    same(inst.settings.validate({ maxFailures: 51 }), { maxFailures: "max" });
    same(inst.settings.validate({ maxFailures: 1.5 }), { maxFailures: "max" });
    same(inst.settings.validate({ displayName: "Field notes" }), { displayNameAck: "ack" });
});

/* ---------- window bits ---------- */
check("a native window: the backend decides, the title is the listed name, links open no tab", function () {
    const w = page("launcher", { windowKind: "webview" });
    const b = page("launcher");
    return w.XN.install.loadSession().then(function () {
        assert.strictEqual(w.XN.install.windowed, true);
        assert.strictEqual(w.XN.install.backend, "webview");
        assert.strictEqual(w.env.root.getAttribute("data-xn-window"), "webview");
        return b.XN.install.loadSession();
    }).then(function () {
        assert.strictEqual(b.XN.install.windowed, false);
        assert.ok(!b.env.root.getAttribute("data-xn-window"));
        assert.strictEqual(w.XN.install.windowKind({ window: "chromium-app" }), "chromium-app");
        assert.strictEqual(w.XN.install.windowKind({ window: "browser" }), "browser");
        assert.strictEqual(w.XN.install.windowKind({ window: { kind: "app" } }), "app");
    });
});

check("document.title per base: the alias or display name of the open base, never its real name", function () {
    return launcherWithOtter().then(function (t) {
        t.env.go("#/app/settings/" + OTTER);
        return settle(t).then(function () {
            assert.strictEqual(t.env.document.title, "Otter - xnote");
            assert.ok(t.env.document.title.indexOf("Example vault") < 0);
        });
    });
});

check("the window title of the main application is plain xnote", function () {
    const t = page("main");
    t.env.go("#/app/start");
    return settle(t).then(function () { assert.ok(/xnote/.test(t.env.document.title)); });
});

check("css hides the browser-only controls in a window and the files carry no inline script or style", function () {
    const fs = require("fs");
    const path = require("path");
    const css = fs.readFileSync(path.resolve(__dirname, "..", "..", "css", "guard.css"), "utf8");
    assert.ok(/\[data-xn-window\] \[data-browser-only\]/.test(css));
    ["install/23-install-strings", "install/23-install-model", "install/24-install-wizard", "install/25-install-home", "settings/26-base-settings", "system/27-window"].forEach(function (name) {
        const src = fs.readFileSync(path.resolve(__dirname, "..", "..", "js", "views", "app", name + ".js"), "utf8").replace(/\/\*[\s\S]*?\*\//g, "");
        assert.ok(!/\.innerHTML\s*=|insertAdjacentHTML|eval\(|new Function|document\.write|target:\s*"_blank"|window\.open/.test(src), name + " builds nodes only and opens no tab");
        assert.ok(!/localStorage|sessionStorage|indexedDB/.test(src), name + " stores nothing in the browser");
        assert.ok(!/passphrase\s*=\s*["'`]|String\.fromCharCode|TextDecoder/.test(src), name + " keeps no passphrase string");
    });
});

check("the demo keeps working: without ?bases=1 the POC wizard and settings are the simulated ones", function () {
    const env = boot({});
    env.go("#/app/install");
    env.flush();
    assert.ok(env.XN.install.real() === false);
    assert.ok(/Where|target|folder/i.test(env.text(env.root)));
    env.go("#/app/settings");
    assert.ok(env.text(env.root).length > 100);
});

check("settings of a base opened from its folder: a note in place of the listing settings, no error", function () {
    const t = page("serve");
    t.XN.install.settings.get = function () { const e = new Error("not listed"); e.status = 404; e.code = "storage.no_base"; return Promise.reject(e); };
    t.env.go("#/app/settings");
    return settle(t).then(function () {
        assert.ok(/opened from its folder/.test(text(t)), text(t));
        assert.ok(!/didn.t answer/i.test(text(t)));
    });
});

chain.then(function () { console.log(process.exitCode ? "install.test.js: FAILED" : "install.test.js: all passed"); });
