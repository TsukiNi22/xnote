/* xnote - tests of the text tool: rule engine, diff and view. node web/tests/profiler/text.test.js */
"use strict";
const assert = require("assert");
const boot = require("../boot.js");

const env = boot({ lang: "en" });
const XN = env.XN;
const tx = XN.profiler.textLib;
let failed = 0;
function check(name, fn) {
    try { fn(); console.log("ok   " + name); } catch (e) { failed += 1; console.log("FAIL " + name + "\n" + e.stack); }
}
function run(text, rule) { return tx.apply(text, [Object.assign({ id: "x", on: true }, rule)]); }

check("spelling and punctuation correct, keeping capitals", function () {
    assert.strictEqual(run("Teh adress , i know!!", { type: "spelling" }).text, "The address , i know!!");
    assert.strictEqual(run("hello  there , i am here!!  ok", { type: "punctuation" }).text, "Hello there, I am here! Ok");
});
check("word replaces whole words only; regex keeps its groups; a bad pattern is reported", function () {
    assert.strictEqual(run("cat category Cat", { type: "word", from: "cat", to: "dog" }).text, "dog category Dog");
    assert.strictEqual(run("at 18h30", { type: "regex", from: "(\\d+)h(\\d+)", to: "$1:$2" }).text, "at 18:30");
    assert.strictEqual(run("abc", { type: "regex", from: "(", to: "" }).errors.length, 1);
});
check("tone, sentence length, greeting and signature", function () {
    assert.strictEqual(run("We can't go.", { type: "tone", value: "formal" }).text, "We cannot go.");
    assert.strictEqual(run("We do not go.", { type: "tone", value: "casual" }).text, "We don't go.");
    assert.strictEqual(run("one two three four five six, and seven eight.", { type: "length", value: 5 }).text, "one two three four five six. Seven eight.");
    assert.strictEqual(run("Text.", { type: "greeting", value: "Hello," }).text, "Hello,\n\nText.");
    const signed = run("Text.", { type: "signature", value: "E." }).text;
    assert.strictEqual(signed, "Text.\n\nE.");
    assert.strictEqual(run(signed, { type: "signature", value: "E." }).hits.length, 0);
});
check("a disabled rule does nothing and the order matters", function () {
    const rules = [{ id: "a", type: "word", from: "a", to: "b", on: true }, { id: "b", type: "word", from: "b", to: "c", on: true }];
    assert.strictEqual(tx.apply("a", rules).text, "c");
    assert.strictEqual(tx.apply("a", [rules[1], rules[0]]).text, "b");
    rules[0].on = false;
    assert.strictEqual(tx.apply("a", rules).text, "a");
});
check("modes: correct uses the set, style the person, both never puts their typos back", function () {
    const speech = { formality: 3, sentence: "long", typos: [{ from: "receive", to: "recieve" }], emoji: "rare", vocabulary: ["consignment"], expressions: [], greeting: "", signature: "E. Voss" };
    const set = [{ id: "s", type: "spelling", on: true }];
    const input = "We recieve teh shipment.";
    assert.strictEqual(tx.rewrite(input, { mode: "correct", rules: set, speech: speech }).text, "We receive the shipment.");
    assert.ok(/^We recieve teh consignment\.\n\nE\. Voss$/.test(tx.rewrite("We receive teh shipment.", { mode: "style", rules: set, speech: speech }).text));
    assert.ok(tx.rewrite(input, { mode: "both", rules: set, speech: speech }).text.indexOf("We receive the consignment.") === 0);
});
check("the diff gives back both texts", function () {
    const a = "the  shipment is late, call me";
    const b = "The consignment is late. Call me now";
    const parts = tx.diff(a, b);
    assert.strictEqual(parts.filter(function (p) { return p.op !== "add"; }).map(function (p) { return p.text; }).join(""), a);
    assert.strictEqual(parts.filter(function (p) { return p.op !== "del"; }).map(function (p) { return p.text; }).join(""), b);
});
check("the view shows the diff and the hits, accepts the result and orders the rules", function () {
    env.go("#/profiler/text/elena-voss");
    assert.ok(env.all(".pr-diff ins").length > 0);
    assert.ok(env.all(".pr-hits li").length > 3);
    const area = env.one("textarea[data-focus-key='pr-text']");
    const before = area.value;
    env.click("Accept");
    assert.notStrictEqual(env.one("textarea[data-focus-key='pr-text']").value, before);
    const names = function () { return env.all(".pr-rules li b").map(function (x) { return env.text(x); }).join(); };
    const first = names();
    const down = env.one(".pr-rules li button[data-key='r1:down']");
    down.dispatchEvent({ type: "click", target: down, preventDefault: function () {}, stopPropagation: function () {} });
    assert.notStrictEqual(names(), first);
});
check("rule sets survive a reload; anything unreadable gives the default sets", function () {
    const data = {};
    const storage = { getItem: function (k) { return k in data ? data[k] : null; }, setItem: function (k, v) { data[k] = String(v); }, removeItem: function (k) { delete data[k]; } };
    const sets = tx.loadSets(storage);
    sets[0].rules[0].on = false;
    tx.saveSets(storage, sets);
    assert.strictEqual(tx.loadSets(storage)[0].rules[0].on, false);
    tx.clearSets(storage);
    assert.strictEqual(tx.loadSets(storage)[0].rules[0].on, true);
    data[tx.STORE] = "[{\"id\":1}]";
    assert.strictEqual(tx.loadSets(storage)[0].id, "cleanup");
    assert.strictEqual(tx.loadSets(null)[0].id, "cleanup");
});
check("the view stores a change of the rules", function () {
    const box = env.one(".pr-rules li input");
    box.checked = false;
    box.dispatchEvent({ type: "change", target: box });
    assert.ok(env.window.localStorage.getItem(tx.STORE).indexOf("\"on\":false") >= 0);
});

const fuzzy = { type: "fuzzy", list: "business" };
check("near words: typos are replaced, words of the list, plurals, addresses and far words are left alone", function () {
    const res = run("The shipemnt and the Invoise, later: parcels, shipments, shipment, documnet.", fuzzy);
    assert.strictEqual(res.text, "The shipment and the Invoice, later: parcels, shipments, shipment, document.");
    assert.strictEqual(res.hits.length, 3);
    assert.ok(res.hits[0].score >= 0.38 && res.hits[0].score < 1 && res.hits[0].distance < 0 && res.hits[0].target === "shipment");
    const safe = "see shipmnet.example, shipmnet@mail.example, https://x.example/shipmnet and #shipmnet";
    assert.strictEqual(run(safe, fuzzy).text, safe);
});
check("near words: the threshold is per rule, flag changes nothing, a list of one's own may replace with other words", function () {
    assert.strictEqual(run("the shipemnt", Object.assign({ threshold: 90 }, fuzzy)).hits.length, 0);
    const flagged = run("ask Lindqivst", { type: "fuzzy", list: "names", action: "flag" });
    assert.strictEqual(flagged.text, "ask Lindqivst");
    assert.ok(flagged.hits[0].flag && flagged.hits[0].target === "Lindqvist");
    assert.strictEqual(run("Brb, shipmnt", { type: "fuzzy", list: "custom", words: "brb => be right back\nshipment" }).text, "Be right back, shipment");
    assert.strictEqual(run("anything", { type: "fuzzy", list: "custom", words: "" }).hits.length, 0);
});
check("hashtags, paragraphs and the last full stop", function () {
    assert.strictEqual(run("Day.", { type: "hashtags", value: "#a #b" }).text, "Day.\n\n#a #b");
    assert.strictEqual(run("Day #x.", { type: "hashtags", value: "#a" }).hits.length, 0);
    assert.strictEqual(run("One. Two! Three? Four. 🙂", { type: "paragraphs", value: 2 }).text, "One. Two!\n\nThree? Four. 🙂");
    assert.strictEqual(run("ok. see you. 🙂", { type: "final" }).text, "ok. see you 🙂");
    assert.strictEqual(run("wait...", { type: "final" }).hits.length, 0);
});
check("presets: Email, Instagram, LinkedIn, formal letter and chat, each rule with an example", function () {
    const sets = tx.defaultSets();
    ["email", "instagram", "linkedin", "letter", "chat"].forEach(function (id) {
        const set = sets.filter(function (x) { return x.id === id; })[0];
        assert.ok(set && set.group && set.rules.filter(function (r) { return r.on; }).length >= 4, id);
        assert.deepStrictEqual(set.rules.map(function (r) { return r.id; }).join(), tx.sortRules(set.rules).map(function (r) { return r.id; }).join(), id);
    });
    sets.forEach(function (set) { set.rules.forEach(function (r) { assert.ok(tx.example(r), set.id + " " + r.type); }); });
    assert.ok(tx.apply("see you", sets.filter(function (x) { return x.id === "letter"; })[0].rules).text.indexOf("Dear Sir or Madam,") === 0);
});
check("sets and groups: create, duplicate, rename a group, remove but never the last", function () {
    const sets = tx.defaultSets();
    const count = sets.length;
    const copy = tx.duplicateSet(sets, "email", "Mine");
    assert.ok(copy.id !== "email" && copy.group === "letters" && sets.length === count + 1);
    copy.rules[0].on = false;
    assert.strictEqual(sets.filter(function (x) { return x.id === "email"; })[0].rules[0].on, true);
    const empty = tx.newSet(sets, "New", "Work");
    assert.strictEqual(empty.rules.length, 0);
    assert.strictEqual(tx.groups(sets).map(function (g) { return g.key; }).join(), "general,social,letters,Work");
    tx.renameGroup(sets, "Work", "Office");
    assert.strictEqual(empty.group, "Office");
    assert.ok(tx.removeSet(sets, empty.id));
    while (sets.length > 1) { tx.removeSet(sets, sets[0].id); }
    assert.strictEqual(tx.removeSet(sets, sets[0].id), null);
});
check("sets saved before the groups are kept and get the new presets", function () {
    const old = [{ id: "cleanup", name: { en: "Mine now", fr: "À moi" }, rules: [{ id: "r1", type: "spelling", on: false }] }];
    const loaded = tx.loadSets({ getItem: function () { return JSON.stringify(old); } });
    assert.strictEqual(loaded[0].name.en, "Mine now");
    assert.strictEqual(loaded[0].rules[0].on, false);
    assert.strictEqual(loaded[0].group, "general");
    assert.ok(loaded.length === tx.defaultSets().length && loaded.some(function (x) { return x.id === "linkedin"; }));
    const again = tx.loadSets({ getItem: function () { return JSON.stringify(loaded.slice(0, 2)); } });
    assert.strictEqual(again.length, 2, "a preset removed later does not come back");
});
check("the view: one click switches the set; categories, search, folded settings and a threshold", function () {
    const one = boot({ lang: "en" });
    one.go("#/profiler/text");
    one.one("[data-set=linkedin]").click();
    one.flush();
    assert.strictEqual(one.one("[data-set=linkedin]").getAttribute("aria-pressed"), "true");
    assert.strictEqual(one.all(".pr-rule-cats section").map(function (x) { return x.getAttribute("data-category"); }).join(), "correct,style,message");
    assert.ok(one.all(".pr-rules li .pr-ex").length === one.all(".pr-rules li").length && one.all(".pr-rule-set").length === one.all(".pr-rules li").length);
    assert.ok(one.all(".pr-rule-set").every(function (d) { return !d.open; }));
    const range = one.one(".pr-level input");
    range.value = "95";
    range.dispatchEvent({ type: "input", target: range });
    assert.ok(one.window.localStorage.getItem(XN.profiler.textLib.STORE).indexOf("\"threshold\":95") >= 0);
    const search = one.one("[data-focus-key=pr-tx-search]");
    search.value = "hashtag";
    search.dispatchEvent({ type: "input", target: search });
    assert.strictEqual(one.all(".pr-rules li").map(function (li) { return li.getAttribute("data-rule"); }).join(), "hashtags");
    search.value = "zzzz";
    search.dispatchEvent({ type: "input", target: search });
    assert.strictEqual(one.all(".pr-rules li").length, 0);
});
check("the view creates a duplicate set from the form and shows the flagged words", function () {
    const one = boot({ lang: "en" });
    one.go("#/profiler/text");
    one.one("[data-set=linkedin]").click();
    const area = one.one("textarea[data-focus-key='pr-text']");
    one.type(area, "the shipmnet is late");
    assert.ok(one.one(".pr-diff mark.pr-flag"));
    const before = one.all("[data-set]").length;
    one.one("[data-act=set_copy]").click();
    one.flush();
    one.click("Save");
    assert.strictEqual(one.all("[data-set]").length, before + 1);
    assert.ok(one.all("[data-set]").some(function (b) { return one.text(b) === "LinkedIn (copy)" && b.getAttribute("aria-pressed") === "true"; }));
});

if (failed) { console.log(failed + " failed"); process.exit(1); }
