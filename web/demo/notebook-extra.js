/* xnote POC - Notebook: extra FAKE DATA for the Notebook views, merged into the demo base of demo/notebook.js (the API of the real server
   serves the records only: the lists of people and sections are derived by XN.store).
   Pages get authors, a source language, translations (page.tr[lang] = {title, body}) and embedded media; the journal gets tags,
   linked tasks and events and older entries ("on this day"); events get an end time and a note; the tables get person, relation,
   file and rating columns plus gallery and calendar views. Everything is invented. */
(function () {
    "use strict";

    const XN = window.XN;
    const data = XN.demo.get("notebook");
    const page = function (id) { return XN.util.byId(data.pages, id); };

    data.people = ["Ines Calder", "Tomas Brekke", "Wanjiru Oduya", "Lucas Marchetti"];
    data.sections = ["Start", "Projects", "Meetings", "People", "Reference", "Personal", "Journal", "Inbox"];

    /* ---------- Authors and source language ---------- */
    const AUTHORS = {
        "home": ["Ines Calder", "Tomas Brekke"], "lanternfish-project": ["Ines Calder", "Tomas Brekke", "Wanjiru Oduya"], "buoy-hardware": ["Ines Calder"],
        "sensor-calibration": ["Wanjiru Oduya"], "tide-data-pipeline": ["Tomas Brekke"], "field-logger-firmware": ["Tomas Brekke"], "decision-sqlite-on-the-logger": ["Tomas Brekke", "Ines Calder"],
        "kickoff-meeting-2026-11-24": ["Lucas Marchetti"], "workshop-safety-checklist": ["Lucas Marchetti"], "glossary": ["Wanjiru Oduya"],
    };
    data.pages.forEach(function (p) {
        p.authors = AUTHORS[p.id] || ["Anonymous"];
        p.lang = p.tags.indexOf("personnel") >= 0 ? "fr" : "en";
    });

    /* ---------- Translations (universal media: the same media ids in every language) ---------- */
    const translate = function (id, lang, title, body) { const p = page(id); if (p) { p.tr = p.tr || {}; p.tr[lang] = { title: title, body: body }; } };
    translate("home", "fr", "Accueil",
        "# Accueil\n\nBienvenue dans **Harbour Notes**, le carnet de travail de la coopérative Marlowe Harbour.\n\n## Projets\n- [[Lanternfish project]] - bouées de mesure des marées (projet principal)\n- [[Garden plan 2027]] - potager et serre\n\n## Référence\n- [[Glossary]], [[Keyboard shortcuts]], [[Workshop safety checklist]]\n\n> [!note] Astuce : **Ctrl+K** cherche partout, même avec des fautes de frappe.\n");
    translate("buoy-hardware", "fr", "Matériel de la bouée",
        "# Matériel de la bouée\n\n## Coque\nCoque étanche en polyéthylène, 38 cm de diamètre, anneau de lest dans le tiers inférieur.\n\n![Coque, à faire tourner](media:m-hull-3d)\n\n## Électronique\n- Carte à microcontrôleur avec horloge temps réel\n- Capteur de pression, thermistance, sonde de conductivité\n- Deux cellules 18650 et recharge solaire\n\nRetour à [[Lanternfish project]].\n");
    translate("voyage-a-port-alder", "en", "Trip to Port-Alder",
        "# Trip to Port-Alder\n\nIdea for a long weekend in February to see the lighthouse and the salt marshes.\n\n## To plan\n- [ ] Book the Friday evening train\n- [ ] Guest house near the harbour\n- [ ] Bring the camera ([[Photographie de nuit]])\n\n## Budget\nSee [[Budget 2027]].\n");

    /* ---------- Embeds in the middle of a page ---------- */
    const insertBefore = function (id, mark, text) {
        const p = page(id);
        if (!p) { return; }
        const at = p.body.indexOf(mark);
        p.body = at < 0 ? p.body.replace(/\s*$/, "\n\n") + text : p.body.slice(0, at) + text + "\n\n" + p.body.slice(at);
    };
    insertBefore("buoy-hardware", "## Electronics", "![Hull shell: drag or use the arrows to turn it](media:m-hull-3d)");
    insertBefore("buoy-hardware", "## Open points", "![Chop test in the basin, looped](media:m-wave-gif)");
    insertBefore("lanternfish-project", "## Pages", "![Basin test: the buoy stays upright](media:m-basin-video)");
    insertBefore("lanternfish-project", "Decisions are kept", "## Work in progress\n\n![Open projects of the team](media:table-projects)");
    insertBefore("sensor-calibration", "## Procedure", "![Screenshot: the calibration run of November](media:m-estuary)");
    insertBefore("tide-data-pipeline", "## Quality checks", "Rules in detail: [[Sensor calibration#Procedure]] and [[Buoy hardware#Hull]].");

    /* ---------- Journal: tags, links, more days ---------- */
    const J = {
        "2026-12-02": { tags: ["lanternfish", "ops"], tasks: ["tk2", "tk10"], events: ["ev1"] },
        "2026-12-01": { tags: ["lanternfish", "data"], tasks: ["tk4"] },
        "2026-11-30": { tags: ["lanternfish", "reading"] },
        "2026-11-29": { tags: ["review", "garden"] },
        "2026-11-28": { tags: ["health"], tasks: ["tk1"] },
        "2026-11-27": { tags: ["lanternfish", "radio"] },
        "2026-11-26": { tags: ["travel"], tasks: ["tk6"] },
        "2026-11-24": { tags: ["lanternfish", "meeting"], tasks: ["tk11"], events: ["ev8"] },
        "2026-11-21": { tags: ["reading"] },
        "2026-11-20": { tags: ["lanternfish", "data"], tasks: ["tk12"] },
        "2026-11-18": { tags: ["lanternfish", "hardware"] },
        "2026-11-15": { tags: ["cuisine"] },
    };
    data.journal.forEach(function (j) { const x = J[j.date] || {}; j.tags = x.tags || []; j.tasks = x.tasks || []; j.events = x.events || []; });
    const entry = function (date, mood, tags, body) { data.journal.push({ date: date, mood: mood, tags: tags, tasks: [], events: [], body: body }); };
    entry("2026-11-02", 4, ["reading"], "Started [[The Salt Ledger]] on the train. The first chapter is a list of boats that never came back.");
    entry("2026-10-30", 3, ["lanternfish", "data"], "Sketched the first version of the [[Tide data pipeline]] on a napkin. Four boxes, three arrows.");
    entry("2026-10-02", 5, ["lanternfish", "hardware"], "First pressure readings from the darkroom: the sensor is alive. Notes went into [[Sensor calibration]].");
    entry("2025-12-02", 4, ["garden"], "First frost on the allotment. Wrapped the fig tree and drained the water butt.");
    entry("2025-11-25", 3, ["lanternfish"], "Coffee with Ines about measuring the tide from a floating box. Probably a silly idea.");
    data.journal.sort(function (a, b) { return a.date < b.date ? 1 : -1; });

    /* ---------- Events: end times, notes, a few more ---------- */
    const ev = function (id, patch) { const e = XN.util.byId(data.events, id); if (e) { Object.assign(e, patch); } };
    ev("ev1", { endTime: "11:15", note: "Ask about the permit delay." });
    ev("ev2", { endTime: "16:00", note: "Bring both radio modules." });
    ev("ev4", { endTime: "22:00" });
    ev("ev5", { endTime: "12:00" });
    ev("ev6", { end: "2027-01-03" });
    ev("ev9", { end: "2027-02-14" });
    data.events.push(
        { id: "ev11", date: "2026-12-02", time: "14:00", endTime: "16:00", title: "Firmware focus block", kind: "focus", note: "Watchdog reset." },
        { id: "ev12", date: "2026-12-02", time: "", title: "Order deadline for gaskets", kind: "deadline" },
        { id: "ev13", date: "2026-12-08", time: "09:30", endTime: "10:00", title: "Weekly sync", kind: "meeting" },
        { id: "ev14", date: "2026-12-11", time: "13:00", endTime: "17:00", title: "Mould the second gasket", kind: "focus" },
        { id: "ev15", date: "2026-12-15", time: "09:30", endTime: "10:00", title: "Weekly sync", kind: "meeting" },
        { id: "ev16", date: "2026-11-30", time: "11:00", endTime: "12:00", title: "Basin test of buoy #1", kind: "meeting" }
    );

    /* ---------- Tables: more column types and views ---------- */
    const table = function (id) { return XN.util.byId(data.tables, id); };
    const projects = table("projects");
    if (projects) {
        const owner = projects.columns.filter(function (c) { return c.id === "owner"; })[0];
        const FULL = { Ines: "Ines Calder", Tomas: "Tomas Brekke", Wanjiru: "Wanjiru Oduya", Lucas: "Lucas Marchetti" };
        owner.type = "person";
        owner.options = data.people.slice();
        projects.columns.push(
            { id: "priority", name: { en: "Priority", fr: "Priorité" }, type: "rating" },
            { id: "pages", name: { en: "Wiki pages", fr: "Pages wiki" }, type: "relation" },
            { id: "files", name: { en: "Files", fr: "Fichiers" }, type: "file" });
        const EXTRA = {
            r1: [4, ["buoy-hardware"], ["m-hull-3d", "m-buoy-photo"]], r2: [5, ["field-logger-firmware", "decision-sqlite-on-the-logger"], []], r3: [5, [], ["m-permit-form"]],
            r4: [3, ["lanternfish-project"], ["m-radio-memo"]], r5: [2, ["tide-data-pipeline"], []], r6: [1, ["buoy-hardware"], ["m-bracket-3d"]], r7: [2, ["tide-data-pipeline"], []],
            r8: [3, ["garden-plan-2027"], []], r9: [4, ["sensor-calibration"], ["m-datasheet"]],
        };
        projects.rows.forEach(function (r) {
            r.cells.owner = FULL[r.cells.owner] || r.cells.owner;
            const x = EXTRA[r.id] || [0, [], []];
            r.cells.priority = x[0];
            r.cells.pages = x[1];
            r.cells.files = x[2];
        });
        projects.views.push({ id: "plan", name: { en: "Calendar", fr: "Calendrier" }, type: "calendar", dateCol: "due", filters: [], sorts: [] });
    }
    const reading = table("reading");
    if (reading) { reading.views.push({ id: "finished", name: { en: "Finished", fr: "Terminés" }, type: "calendar", dateCol: "finished", filters: [], sorts: [] }); }
})();
