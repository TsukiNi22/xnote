/* XN.store test (node, no dependency): node web/tests/core/store.test.js
   The Notebook records against the fake backend of demo/fake-api.js: first load, edits sent as create / update / delete, rollback
   on a refused change, conflicts, the events of the server, the router waiting for the records, the views writing through the store. */
"use strict";

const assert = require("assert");
const boot = require("../boot.js");

let chain = Promise.resolve();
function check(name, fn) {
    chain = chain.then(fn).then(function () { console.log("ok   " + name); }, function (e) {
        process.exitCode = 1;
        console.error("FAIL " + name + ": " + (e && e.stack ? e.stack.split("\n").slice(0, 4).join(" | ") : e));
    });
}
function plain(v) { return JSON.parse(JSON.stringify(v)); }
/* the demo page: the store adopted the demo data, the fake server holds a copy */
function demo(opts) {
    const env = boot(opts);
    return { env: env, XN: env.XN, server: env.XN.fakeApi.server, nb: env.XN.notebook };
}
/* a page served by the real server: nothing in memory until XN.store.load, the fake server stands for it */
function served() {
    const t = demo();
    const sets = { notebook: plain(t.XN.demo.get("notebook")) };
    t.XN.store.forget("notebook");
    t.server = t.XN.fakeApi.create(sets);
    t.XN.api.use(t.server.transport);
    return t;
}
function settle(XN) {
    return Promise.resolve().then(function () { return XN.store.idle("notebook"); }).then(function () { return Promise.resolve(); });
}
function lastWrite(server) { return server.log[server.log.length - 1]; }
function errors(XN) { const list = []; XN.bus.on("store-error", function (ev) { list.push(ev); }); return list; }

check("the demo base is adopted at once: the views read it synchronously, the server holds the same records", function () {
    const t = demo();
    const data = t.XN.data.get("notebook");
    assert.ok(data.pages.length > 10);
    assert.strictEqual(t.XN.store.ready("notebook"), true);
    assert.strictEqual(t.server.records("notebook", "pages").length, data.pages.length);
    assert.strictEqual(t.server.records("notebook", "journal").length, data.journal.length);
    return settle(t.XN).then(function () { assert.strictEqual(t.server.log.length, 0, "no request before an edit"); });
});

check("an edit announced with XN.bus 'data' is sent as an update with the revision it started from", function () {
    const t = demo();
    t.nb.page("home").title = "Home sweet home";
    t.nb.touch();
    return settle(t.XN).then(function () {
        const w = lastWrite(t.server);
        assert.strictEqual(w.method, "PUT");
        assert.strictEqual(w.path, "/api/v1/b/notebook/pages/home");
        assert.strictEqual(w.ifMatch, "1");
        assert.strictEqual(w.body.data.title, "Home sweet home");
        assert.strictEqual(w.body.data.id, undefined, "the id is the key, not a field");
        assert.strictEqual(w.body.author, t.XN.author.get());
        assert.strictEqual(t.server.rev("notebook", "pages", "home"), 2);
        t.nb.page("home").pinned = false;
        t.nb.touch();
        return settle(t.XN);
    }).then(function () { assert.strictEqual(lastWrite(t.server).ifMatch, "2", "the next edit starts from the new revision"); });
});

check("only the records that changed are sent; an untouched base sends nothing", function () {
    const t = demo();
    t.nb.touch();
    t.nb.page("home").title = "A";
    t.nb.page("glossary").title = "B";
    t.nb.touch();
    return settle(t.XN).then(function () {
        const puts = t.server.log.filter(function (l) { return l.method === "PUT"; });
        assert.strictEqual(puts.map(function (l) { return l.path.split("/").pop(); }).sort().join(), "glossary,home");
        assert.strictEqual(t.server.log.length, 2);
    });
});

check("a new record is a POST with its id and the author; a deleted one is a DELETE", function () {
    const t = demo();
    const data = t.XN.data.get("notebook");
    data.snippets.unshift({ id: "sn-new", title: "New one", syntax: "js", body: "x", tags: [] });
    t.nb.touch();
    return settle(t.XN).then(function () {
        const w = lastWrite(t.server);
        assert.strictEqual(w.method, "POST");
        assert.strictEqual(w.path, "/api/v1/b/notebook/snippets");
        assert.strictEqual(w.body.id, "sn-new");
        assert.strictEqual(w.body.data.title, "New one");
        assert.strictEqual(t.server.rev("notebook", "snippets", "sn-new"), 1);
        data.snippets.splice(0, 1);
        t.nb.touch();
        return settle(t.XN);
    }).then(function () {
        const w = lastWrite(t.server);
        assert.strictEqual(w.method, "DELETE");
        assert.strictEqual(w.ifMatch, "1");
        assert.strictEqual(t.server.rev("notebook", "snippets", "sn-new"), 0);
    });
});

check("the journal is keyed by its date", function () {
    const t = demo();
    const entry = t.XN.data.get("notebook").journal[0];
    entry.mood = "calm";
    t.nb.touch();
    return settle(t.XN).then(function () {
        const w = lastWrite(t.server);
        assert.strictEqual(w.path, "/api/v1/b/notebook/journal/" + entry.date);
        assert.strictEqual(w.body.data.date, entry.date);
    });
});

check("a refused update puts the record back; a refused create removes it; a refused delete brings it back", function () {
    const t = demo();
    const list = errors(t.XN);
    const data = t.XN.data.get("notebook");
    const home = t.nb.page("home");
    const before = home.title;
    t.server.failNext(500, "storage.io", "disk full");
    home.title = "lost";
    t.nb.touch();
    return settle(t.XN).then(function () {
        assert.strictEqual(t.nb.page("home"), home, "same object: the views keep their reference");
        assert.strictEqual(home.title, before);
        assert.strictEqual(list[0].code, "storage.io");
        assert.strictEqual(list[0].op, "update");
        data.snippets.push({ id: "sn-lost", title: "L", syntax: "js", body: "", tags: [] });
        t.server.failNext(500, "storage.io", "disk full");
        t.nb.touch();
        return settle(t.XN);
    }).then(function () {
        assert.ok(!data.snippets.some(function (s) { return s.id === "sn-lost"; }));
        assert.strictEqual(list[1].op, "create");
        const count = data.tasks.length;
        const gone = data.tasks.splice(0, 1)[0];
        t.server.failNext(500, "storage.io", "disk full");
        t.nb.touch();
        return settle(t.XN).then(function () {
            assert.strictEqual(data.tasks.length, count);
            assert.ok(data.tasks.some(function (x) { return x.id === gone.id && x.title === gone.title; }));
            assert.strictEqual(list[2].op, "delete");
        });
    });
});

check("a read-only base refuses the edit: 403, record restored", function () {
    const t = demo();
    const list = errors(t.XN);
    t.server.readOnly = true;
    const home = t.nb.page("home");
    const before = home.title;
    home.title = "nope";
    t.nb.touch();
    return settle(t.XN).then(function () {
        assert.strictEqual(home.title, before);
        assert.strictEqual(list[0].code, "storage.read_only");
    });
});

check("a conflict takes the version of the server and says so", function () {
    const t = demo();
    const list = errors(t.XN);
    const home = t.nb.page("home");
    home.title = "My edit";
    const theirs = Object.assign(plain(t.server.records("notebook", "pages")[0].data), { title: "Changed by someone else" });
    t.server.external("notebook", "pages", "home", theirs, "Tomas Brekke");
    t.nb.touch();
    return settle(t.XN).then(function () {
        assert.strictEqual(list.length, 1);
        assert.strictEqual(list[0].conflict, true);
        assert.strictEqual(t.nb.page("home"), home);
        assert.strictEqual(home.title, "Changed by someone else");
        home.title = "Edit again";
        t.nb.touch();
        return settle(t.XN);
    }).then(function () {
        assert.strictEqual(list.length, 1, "the revision is the current one: the second edit goes through");
        assert.strictEqual(t.server.records("notebook", "pages")[0].data.title, "Edit again");
    });
});

check("the events of the server update, add and remove records, and tell the views", function () {
    const t = demo();
    const data = t.XN.data.get("notebook");
    let told = 0;
    t.XN.bus.on("data", function (ev) { if (ev.remote) { told += 1; } });
    const home = plain(t.server.records("notebook", "pages")[0].data);
    home.title = "From the MCP";
    t.server.external("notebook", "pages", "home", home, "MCP");
    return settle(t.XN).then(function () {
        assert.strictEqual(t.nb.page("home").title, "From the MCP");
        t.server.external("notebook", "snippets", "sn-mcp", { title: "Added by MCP", syntax: "js", body: "", tags: [] }, "MCP");
        return settle(t.XN);
    }).then(function () {
        const sn = data.snippets.filter(function (s) { return s.id === "sn-mcp"; })[0];
        assert.ok(sn && sn.title === "Added by MCP");
        t.server.external("notebook", "snippets", "sn-mcp", null, "MCP");
        return settle(t.XN);
    }).then(function () {
        assert.ok(!data.snippets.some(function (s) { return s.id === "sn-mcp"; }));
        assert.ok(told >= 3);
        assert.strictEqual(t.server.log.filter(function (l) { return l.method !== "GET"; }).length, 0, "applying a remote change sends nothing back");
    });
});

check("an edit not sent yet is kept when the server changes the same record", function () {
    const t = demo();
    const home = t.nb.page("home");
    home.title = "Mine";
    const theirs = plain(t.server.records("notebook", "pages")[0].data);
    theirs.title = "Theirs";
    t.server.external("notebook", "pages", "home", theirs, "MCP");
    return settle(t.XN).then(function () { assert.strictEqual(home.title, "Mine"); });
});

check("XN.store.load: the first load fetches every kind, the records come back as the views know them", function () {
    const t = served();
    const expected = plain(t.XN.demo.get("notebook"));
    assert.strictEqual(t.XN.store.ready("notebook"), false);
    assert.strictEqual(t.XN.data.get("notebook"), null);
    return t.XN.store.load("notebook").then(function (set) {
        assert.strictEqual(t.XN.data.get("notebook"), set);
        assert.strictEqual(set.base.name, expected.base.name);
        t.XN.store.KINDS.notebook.forEach(function (kind) { const key = t.XN.store.SET_KEY[kind] || kind; assert.strictEqual(set[key].length, expected[key].length, kind); });
        assert.deepStrictEqual(plain(set.pages[0]), plain(expected.pages[0]));
        assert.deepStrictEqual(plain(set.journal[0]), plain(expected.journal[0]));
        assert.ok(set.events.length > 0, "the calendar events come from the calendar kind");
        assert.deepStrictEqual(plain(set.events[0]), Object.assign({ tags: [] }, plain(expected.events[0])), "an event stored without tags loads with an empty list");
        assert.ok(set.sections.indexOf("Projects") >= 0, "the sections come from the folders of the pages");
        assert.ok(set.people.length > 0, "the people come from the authors of the pages");
        return t.XN.store.load("notebook");
    }).then(function (again) {
        assert.strictEqual(again, t.XN.data.get("notebook"));
        assert.strictEqual(t.server.log.filter(function (l) { return l.path === "/api/v1/bases"; }).length, 1, "loaded once");
    });
});

check("the app views read the store: an empty data set before the load, the loaded one after loadAll", function () {
    const t = served();
    assert.strictEqual(t.XN.store.data("notebook").pages.length, 0);
    assert.strictEqual(t.XN.store.data("notebook").events.length, 0);
    assert.strictEqual(t.XN.store.ready("app"), false);
    return t.XN.store.loadAll().then(function () {
        assert.strictEqual(t.XN.store.ready("app"), true);
        assert.ok(t.XN.store.data("notebook").pages.length > 0);
        assert.strictEqual(t.XN.store.data("notebook"), t.XN.data.get("notebook"));
    });
});

check("a calendar event is written through the calendar route, a journal entry by its date", function () {
    const t = served();
    return t.XN.store.load("notebook").then(function (set) {
        set.events.push({ id: "ev-new", title: "Review", date: "2026-01-05" });
        set.journal.push({ date: "2030-01-01", body: "x", mood: 3, tags: [], tasks: [], events: [] });
        return t.XN.store.sync("notebook");
    }).then(function () {
        assert.ok(t.server.records("notebook", "calendar").some(function (r) { return r.id === "ev-new" && r.data.title === "Review" && r.data.id === undefined; }));
        assert.ok(t.server.records("notebook", "journal").some(function (r) { return r.id === "2030-01-01" && r.data.date === "2030-01-01"; }));
    });
});

check("XN.store.load pages the lists and fails with an XN.api.Error when no base is open", function () {
    const t = served();
    return t.XN.store.load("notebook").then(function () {
        const pages = t.server.log.filter(function (l) { return /\/pages\?/.test(l.path); });
        assert.ok(/limit=500/.test(pages[0].path));
        t.XN.store.forget("notebook");
        t.XN.api.use({ request: function () { return Promise.reject(new Error("down")); } });
        return t.XN.store.load("notebook").then(function () { throw new Error("should fail"); }, function (e) { assert.strictEqual(e.code, "net.unreachable"); });
    });
});

check("XN.store.save and remove resolve when the server accepted, and reject with the error after the rollback", function () {
    const t = served();
    return t.XN.store.load("notebook").then(function (set) {
        const rec = { id: "sn-save", title: "Saved", lang: "js", body: "", tags: [] };
        return t.XN.store.save("snippets", rec).then(function (saved) {
            assert.strictEqual(saved, rec);
            assert.ok(set.snippets.indexOf(rec) >= 0);
            assert.strictEqual(t.server.rev("notebook", "snippets", "sn-save"), 1);
            rec.title = "Saved twice";
            return t.XN.store.save("snippets", rec);
        }).then(function () {
            assert.strictEqual(t.server.rev("notebook", "snippets", "sn-save"), 2);
            t.server.failNext(500, "storage.io", "disk full");
            return t.XN.store.remove("snippets", "sn-save");
        }).then(function () { throw new Error("should fail"); }, function (e) {
            assert.strictEqual(e.code, "storage.io");
            assert.ok(set.snippets.some(function (s) { return s.id === "sn-save"; }), "back in the list");
            return t.XN.store.remove("snippets", "sn-save");
        }).then(function () {
            assert.ok(!set.snippets.some(function (s) { return s.id === "sn-save"; }));
            assert.strictEqual(t.server.rev("notebook", "snippets", "sn-save"), 0);
        });
    });
});

check("the router waits for the records: a loading line, then the view; a failure shows a retry button", function () {
    const t = served();
    t.env.go("#/notebook/wiki");
    assert.ok(/Loading the base/.test(t.env.text()), "loading line");
    assert.ok(!/Lanternfish project/.test(t.env.text()));
    return settle(t.XN).then(function () { return new Promise(function (resolve) { setImmediate(resolve); }); }).then(function () {
        t.env.flush();
        assert.ok(/Lanternfish project/.test(t.env.text()), "the wiki is drawn with the loaded pages");
        assert.ok(!t.env.one(".callout.warn pre"));
        t.XN.store.forget("notebook");
        t.XN.api.use({ request: function () { return Promise.reject(new Error("down")); } });
        t.env.go("#/notebook/tasks");
        return new Promise(function (resolve) { setImmediate(resolve); });
    }).then(function () {
        assert.ok(/could not be loaded/.test(t.env.text()));
        const retry = t.env.all("button").filter(function (b) { return /Retry/.test(b.textContent); })[0];
        assert.ok(retry);
        t.XN.api.use(t.server.transport);
        retry.click ? retry.click() : retry.dispatchEvent({ type: "click" });
        return new Promise(function (resolve) { setImmediate(resolve); });
    }).then(function () {
        t.env.flush();
        assert.ok(t.XN.store.ready("notebook"));
        assert.ok(!/could not be loaded/.test(t.env.text()));
    });
});

check("a view writes through the store: a task checked in the Tasks page reaches the server", function () {
    const t = demo();
    t.env.go("#/notebook/tasks");
    const task = t.XN.data.get("notebook").tasks.filter(function (x) { return !x.done; })[0];
    const box = t.env.all("input").filter(function (i) { return i.getAttribute("aria-label") === task.title; })[0];
    assert.ok(box, "checkbox of " + task.title);
    box.checked = true;
    box.dispatchEvent({ type: "change", target: box });
    return settle(t.XN).then(function () {
        const w = lastWrite(t.server);
        assert.strictEqual(w.method, "PUT");
        assert.strictEqual(w.path, "/api/v1/b/notebook/tasks/" + task.id);
        assert.strictEqual(w.body.data.done, true);
    });
});

chain.then(function () { if (process.exitCode) { console.error("store.test.js: failures"); } });
