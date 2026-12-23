// Regenerates the data rows of src/xnote/notebook/demo/DemoData.cpp from the fake data of the web demo (XN.demo "notebook").
// Usage (from the repository root): node src/xnote/notebook/demo/gen_demo_data.js > rows.txt
"use strict";
const boot = require("../../../web/tests/boot.js");
const demo = boot({ lang: "en" }).XN.demo.get("notebook");
const kinds = [["templates", "templates"], ["media", "media"], ["tasks", "tasks"], ["tables", "tables"], ["pages", "pages"], ["journal", "journal"], ["calendar", "events"], ["bookmarks", "bookmarks"], ["snippets", "snippets"]];
let out = "";
for (const [kind, key] of kinds) {
    const items = demo[key].map((item) => {
        const copy = Object.assign({}, item);
        if (kind === "journal") copy.id = copy.date; // the entry of a day is keyed by its date
        if (kind === "snippets") { copy.syntax = copy.lang; delete copy.lang; } // `lang` is the content language everywhere else
        return copy;
    });
    const text = JSON.stringify(items);
    if (text.includes(")DEMO\"")) throw new Error("raw string delimiter inside the data");
    out += `    {"${kind}", R"DEMO(${text})DEMO"},\n`;
}
process.stdout.write(out);
