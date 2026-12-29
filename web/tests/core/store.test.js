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
    t.server.failNext(400, "api.bad_request", "refused");
    home.title = "lost";
    t.nb.touch();
    return settle(t.XN).then(function () {
        assert.strictEqual(t.nb.page("home"), home, "same object: the views keep their reference");
        assert.strictEqual(home.title, before);
        assert.strictEqual(list[0].code, "api.bad_request");
        assert.strictEqual(list[0].op, "update");
        data.snippets.push({ id: "sn-lost", title: "L", syntax: "js", body: "", tags: [] });
        t.server.failNext(400, "api.bad_request", "refused");
        t.nb.touch();
        return settle(t.XN);
    }).then(function () {
        assert.ok(!data.snippets.some(function (s) { return s.id === "sn-lost"; }));
        assert.strictEqual(list[1].op, "create");
        const count = data.tasks.length;
        const gone = data.tasks.splice(0, 1)[0];
        t.server.failNext(400, "api.bad_request", "refused");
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
            t.server.failNext(400, "api.bad_request", "refused");
            return t.XN.store.remove("snippets", "sn-save");
        }).then(function () { throw new Error("should fail"); }, function (e) {
            assert.strictEqual(e.code, "api.bad_request");
            assert.ok(set.snippets.some(function (s) { return s.id === "sn-save"; }), "back in the list");
            return t.XN.store.remove("snippets", "sn-save");
        }).then(function () {
            assert.ok(!set.snippets.some(function (s) { return s.id === "sn-save"; }));
            assert.strictEqual(t.server.rev("notebook", "snippets", "sn-save"), 0);
        });
    });
});

/* ---------- A network that fails: nothing lost, nothing written twice ---------- */
/* net.down: no request arrives; net.lose: the next N writes arrive and their answers are lost */
function flaky(t) {
    const real = t.server.transport;
    const net = { down: false, lose: 0 };
    t.XN.api.use(Object.assign({}, real, { request: function (req) {
        if (net.down) { return Promise.reject(new Error("cut")); }
        if (req.method !== "GET" && net.lose > 0) {
            net.lose -= 1;
            return real.request(req).then(function () { throw new Error("cut before the answer"); });
        }
        return real.request(req);
    } }));
    return net;
}
function loaded() {
    const t = served();
    t.net = flaky(t);
    return t.XN.store.load("notebook").then(function (set) { t.set = set; t.errors = errors(t.XN); return t; });
}
function record(server, kind, id) { return server.records("notebook", kind).filter(function (r) { return String(r.id) === id; }); }
function snippet(id, body) { return { id: id, title: id, syntax: "js", body: body, tags: [] }; }
function refusedAsPending(e) { assert.strictEqual(e.pending, true, "kept, not dropped: " + e.message); }
function shouldWait() { throw new Error("should wait"); }

check("without server the change stays, is announced once and is sent when the server is back", function () {
    return loaded().then(function (t) {
        const rec = snippet("sn-off", "typed offline");
        t.net.down = true;
        return t.XN.store.save("snippets", rec).then(shouldWait, refusedAsPending).then(function () {
            assert.strictEqual(t.XN.store.pending(), 1);
            assert.strictEqual(t.XN.store.unsaved(), true);
            rec.body = "typed offline, then more";
            return t.XN.store.save("snippets", rec).then(shouldWait, refusedAsPending);
        }).then(function () {
            assert.ok(t.set.snippets.indexOf(rec) >= 0 && rec.body === "typed offline, then more");
            assert.strictEqual(t.errors.length, 1);
            t.net.down = false;
            return t.XN.store.retry();
        }).then(function () {
            assert.strictEqual(t.XN.store.pending(), 0);
            assert.strictEqual(t.XN.store.unsaved(), false);
            assert.strictEqual(record(t.server, "snippets", "sn-off")[0].data.body, "typed offline, then more");
        });
    });
});

check("an answer lost after a create, an update or a delete: the next try writes nothing twice", function () {
    return loaded().then(function (t) {
        const rec = snippet("sn-lost", "one");
        t.net.lose = 1;
        return t.XN.store.save("snippets", rec).then(shouldWait, refusedAsPending).then(function () { return t.XN.store.retry(); }).then(function () {
            assert.strictEqual(t.XN.store.pending(), 0);
            assert.strictEqual(record(t.server, "snippets", "sn-lost").length, 1);
            assert.strictEqual(t.server.rev("notebook", "snippets", "sn-lost"), 1);
            rec.body = "two";
            t.net.lose = 1;
            return t.XN.store.save("snippets", rec).then(shouldWait, refusedAsPending);
        }).then(function () { return t.XN.store.retry(); }).then(function () {
            assert.strictEqual(t.server.rev("notebook", "snippets", "sn-lost"), 2);
            assert.strictEqual(rec.body, "two");
            t.net.lose = 1;
            return t.XN.store.remove("snippets", "sn-lost").then(shouldWait, refusedAsPending);
        }).then(function () { return t.XN.store.retry(); }).then(function () {
            assert.strictEqual(t.XN.store.pending(), 0);
            assert.strictEqual(t.server.rev("notebook", "snippets", "sn-lost"), 0);
            assert.ok(!t.set.snippets.some(function (s) { return s.id === "sn-lost"; }));
            assert.ok(!t.errors.some(function (e) { return e.conflict; }), "no false conflict");
        });
    });
});

check("edited again after a lost answer: the last text is the one saved", function () {
    return loaded().then(function (t) {
        const rec = snippet("sn-more", "first");
        t.net.lose = 1;
        return t.XN.store.save("snippets", rec).then(shouldWait, refusedAsPending).then(function () {
            rec.body = "second";
            return t.XN.store.save("snippets", rec);
        }).then(function () {
            rec.body = "third";
            t.net.lose = 1;
            return t.XN.store.save("snippets", rec).then(shouldWait, refusedAsPending);
        }).then(function () {
            rec.body = "fourth";
            return t.XN.store.save("snippets", rec);
        }).then(function () {
            assert.strictEqual(record(t.server, "snippets", "sn-more").length, 1);
            assert.strictEqual(record(t.server, "snippets", "sn-more")[0].data.body, "fourth");
            assert.ok(!t.errors.some(function (e) { return e.conflict; }), "no false conflict");
        });
    });
});

check("created without answer then removed: the server copy goes too", function () {
    return loaded().then(function (t) {
        t.net.lose = 1;
        return t.XN.store.save("snippets", snippet("sn-gone", "x")).then(shouldWait, refusedAsPending).then(function () {
            return t.XN.store.remove("snippets", "sn-gone");
        }).then(function () {
            assert.strictEqual(t.server.rev("notebook", "snippets", "sn-gone"), 0);
            assert.strictEqual(t.XN.store.pending(), 0);
        });
    });
});

check("text arrives whole: 1 byte to 1 MB, accents, euro, 4-byte emoji, combined characters, through a cut", function () {
    const unit = "\u00e9\u00e0\u00e7 \u20ac \ud83e\udd80\ud83d\udc69\u200d\ud83d\udcbb e\u0301 n\u0303 \"quoted\" \\ </script>\r\n\t\u2028\u2029 ";
    const texts = ["a", "\u00e9", "\u20ac", "\ud83e\udd80", "e\u0301", unit, unit.repeat(64), unit.repeat(Math.ceil(1048576 / Buffer.byteLength(unit)))];
    return loaded().then(function (t) {
        return texts.reduce(function (chain, body, i) {
            const id = "sn-text-" + i;
            return chain.then(function () {
                const rec = snippet(id, body);
                t.net.lose = 1;
                return t.XN.store.save("snippets", rec).then(shouldWait, refusedAsPending).then(function () { return t.XN.store.retry(); }).then(function () {
                    const got = record(t.server, "snippets", id)[0].data.body;
                    assert.ok(Buffer.from(got, "utf8").equals(Buffer.from(body, "utf8")), "bytes of text " + i + " (" + Buffer.byteLength(body) + ")");
                });
            });
        }, Promise.resolve()).then(function () { assert.ok(Buffer.byteLength(texts[texts.length - 1]) >= 1048576); });
    });
});

check("after a cut of the events the records are listed again; what was edited here is kept", function () {
    return loaded().then(function (t) {
        const mine = snippet("sn-mine", "base");
        let listener = null;
        const real = t.XN.api.transport();
        t.XN.api.use(Object.assign({}, real, { events: function (fn) { listener = fn; return function () {}; } }));
        return t.XN.store.save("snippets", mine).then(function () {
            t.XN.store.attach("notebook", t.set, { base: t.set.base.id, revs: { snippets: { "sn-mine": 1 } } });
            listener({ type: "link", data: { up: false } });
            t.server.external("notebook", "snippets", "sn-away", { title: "Written while cut", syntax: "js", body: "", tags: [] }, "MCP");
            t.net.down = true;
            mine.body = "typed while cut";
            return t.XN.store.save("snippets", mine).then(shouldWait, refusedAsPending);
        }).then(function () {
            t.net.down = false;
            listener({ type: "link", data: { up: true } });
            listener({ type: "reconnect", data: null });
            return settle(t.XN);
        }).then(function () {
            assert.ok(t.set.snippets.some(function (s) { return s.id === "sn-away"; }), "what was written elsewhere arrived");
            assert.strictEqual(mine.body, "typed while cut");
            assert.strictEqual(record(t.server, "snippets", "sn-mine")[0].data.body, "typed while cut");
        });
    });
});

/* ---------- The wiki editor: "saved" only once confirmed, the typed text never dropped ---------- */
function editor() {
    return loaded().then(function (t) {
        t.env.go("#/notebook/wiki/glossary/edit");
        t.type = function (value) {
            const area = t.env.one("textarea.nb-source");
            area.value = value;
            area.dispatchEvent({ type: "input", target: area });
        };
        t.state = function () { const el = t.env.one(".nb-save-state"); return el ? el.textContent : null; };
        t.saved = function () { return t.env.all(".toast", t.env.document.body).some(function (el) { return el.textContent === "Page saved"; }); };
        t.stored = function () { return record(t.server, "pages", "glossary")[0].data.body; };
        return t;
    });
}

check("the editor stays with its text while the server does not answer, and confirms once it does", function () {
    return editor().then(function (t) {
        t.net.down = true;
        t.type("typed offline \u20ac \ud83e\udd80");
        t.env.click("Save");
        assert.ok(!t.saved(), "no confirmation before the server");
        return settle(t.XN).then(function () {
            assert.ok(/Not saved yet/.test(t.state()), t.state());
            assert.strictEqual(t.env.one("textarea.nb-source").value, "typed offline \u20ac \ud83e\udd80");
            assert.strictEqual(t.XN.drafts.dirty(), true);
            assert.ok(!t.saved());
            t.net.down = false;
            return t.XN.store.retry();
        }).then(function () {
            assert.strictEqual(t.stored(), "typed offline \u20ac \ud83e\udd80");
            assert.strictEqual(t.XN.drafts.dirty(), false);
            assert.ok(/Page saved/.test(t.state()), t.state());
        });
    });
});

check("a page changed elsewhere while typing: the editor keeps the text and overwrites only when asked again", function () {
    return editor().then(function (t) {
        t.type("my version");
        const theirs = Object.assign(plain(record(t.server, "pages", "glossary")[0].data), { body: "their version" });
        t.server.external("notebook", "pages", "glossary", theirs, "Tomas Brekke");
        return settle(t.XN).then(function () {
            t.env.click("Save");
            assert.ok(/changed elsewhere/.test(t.state()), t.state());
            assert.strictEqual(t.stored(), "their version");
            assert.strictEqual(t.env.one("textarea.nb-source").value, "my version");
            t.env.click("Save");
            return settle(t.XN);
        }).then(function () {
            assert.strictEqual(t.stored(), "my version");
            assert.ok(t.saved());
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

check("a refused write keeps what was typed on screen until the user closes it", function () {
    return loaded().then(function (t) {
        const typed = "ligne une é €\n\uD83D\uDE00 line two";
        t.server.failNext(413, "api.too_large", "too large");
        return t.XN.store.save("snippets", snippet("sn-big", typed)).then(shouldWait, function (e) {
            assert.strictEqual(e.status, 413);
            const area = t.env.all("textarea").filter(function (a) { return a.value.indexOf(typed) >= 0; })[0];
            assert.ok(area, "the refused text is offered");
            assert.strictEqual(record(t.server, "snippets", "sn-big").length, 0);
        });
    });
});

check("a success message waits for the server: ok, pending, refused", function () {
    return loaded().then(function (t) {
        const nb = t.XN.notebook;
        const list = t.XN.data.get("notebook").snippets;
        list.push(snippet("sn-c1", "one"));
        return nb.commit("done").then(function (state) {
            assert.strictEqual(state, "ok");
            t.net.down = true;
            list.push(snippet("sn-c2", "two"));
            return nb.commit("done");
        }).then(function (state) {
            assert.strictEqual(state, "pending");
            t.net.down = false;
            return t.XN.store.retry();
        }).then(function () {
            assert.strictEqual(record(t.server, "snippets", "sn-c2").length, 1);
            t.server.failNext(400, "api.bad_request", "no");
            list.push(snippet("sn-c3", "three"));
            return nb.commit("done");
        }).then(function (state) { assert.strictEqual(state, "refused"); });
    });
});

chain.then(function () { if (process.exitCode) { console.error("store.test.js: failures"); } });
