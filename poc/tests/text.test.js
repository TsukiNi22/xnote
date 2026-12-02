/* xnote POC - tests of the text tool: rule engine, diff and view. node poc/tests/text.test.js */
"use strict";
const assert = require("assert");
const boot = require("./boot.js");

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

if (failed) { console.log(failed + " failed"); process.exit(1); }
