/* xnote POC - FAKE DATA of the Notebook demo base ("Harbour Notes"). Everything is invented: a small imaginary
   cooperative (Marlowe Harbour) building tidal sensor buoys, plus personal pages. Dates are relative to the fixed demo
   day 2026-12-02 (XN.util.today()). Documented in ARCHITECTURE.md ("Fake data").
   Shape: {base, pages[], journal[], tasks[], events[], media[], bookmarks[], snippets[], tables[], templates[]} */
(function () {
    "use strict";

    const XN = window.XN;

    const pages = [
        { id: "home", title: "Home", folder: "Start", tags: ["index"], created: "2026-09-01", updated: "2026-12-01", pinned: true, body:
`# Home

Welcome to **Harbour Notes**, the working notebook of the Marlowe Harbour cooperative.

## Projects
- [[Lanternfish project]] - tidal sensor buoys (main project)
- [[Garden plan 2027]] - allotment and greenhouse
- [[Budget 2027]]

## Reference
- [[Glossary]], [[Keyboard shortcuts]], [[Workshop safety checklist]], [[Home network notes]]
- [[Reading list]] and the table of books in *Tables*

## Personal
- [[Recette du pain au levain]], [[Voyage à Port-Alder]], [[Photographie de nuit]]

> [!note] Tip: press **Ctrl+K** to search everything, even with typos.
` },
        { id: "lanternfish-project", title: "Lanternfish project", folder: "Projects", tags: ["lanternfish", "project"], created: "2026-09-04", updated: "2026-11-30", pinned: true, body:
`# Lanternfish project

Lanternfish is a fleet of small **tidal sensor buoys** moored along the Marlowe estuary. Each buoy records water
level, temperature and salinity every minute and syncs when a boat passes near.

## Status
- [x] Prototype hull tested in the basin
- [x] First calibration run ([[Sensor calibration]])
- [ ] Field logger firmware v0.3 ([[Field logger firmware]])
- [ ] Mooring permits - see [[Mooring permits]]

## Pages
| Topic | Page | Owner |
|---|---|---|
| Mechanics | [[Buoy hardware]] | Ines |
| Data | [[Tide data pipeline]] | Tomas |
| Meetings | [[Kickoff meeting 2026-11-24]] | everyone |

![Prototype in the basin](media:m-buoy-photo)

Decisions are kept as records, for example [[Decision: SQLite on the logger]]. #lanternfish
` },
        { id: "buoy-hardware", title: "Buoy hardware", folder: "Projects", tags: ["lanternfish", "hardware"], created: "2026-09-12", updated: "2026-11-18", body:
`# Buoy hardware

## Hull
Sealed polyethylene shell, 38 cm diameter, ballast ring in the lower third. Target: stay upright in 40 cm chop.

## Electronics
- Microcontroller board with a real-time clock
- Pressure sensor for water level, thermistor for temperature, conductivity probe for salinity
- Battery pack: 2 x 18650 cells, solar trickle charge

## Open points
1. Gasket material for the sensor port
2. Antenna placement - see the 3D model in the media library
3. Calibration of every sensor: [[Sensor calibration]]

Back to [[Lanternfish project]].
` },
        { id: "sensor-calibration", title: "Sensor calibration", folder: "Projects", tags: ["lanternfish", "hardware", "data"], created: "2026-10-02", updated: "2026-11-20", body:
`# Sensor calibration

How we calibrate the pressure sensor of each buoy in the darkroom (a dark, temperature-stable room).

## Procedure
1. Stabilise the sensor for 20 minutes at room temperature.
2. Record 5 minutes of readings at 0 cm and at 50 cm of water.
3. Fit a line and store the two coefficients in the logger.

~~~python
import numpy as np

def fit_line(raw, known):
    slope, offset = np.polyfit(raw, known, 1)
    return slope, offset
~~~

> [!warn] Never calibrate with the cover off: stray light biases the thermistor.

Results are logged in [[Tide data pipeline]]. Related: [[Buoy hardware]], [[Glossary]].
` },
        { id: "tide-data-pipeline", title: "Tide data pipeline", folder: "Projects", tags: ["lanternfish", "data"], created: "2026-10-10", updated: "2026-11-27", body:
`# Tide data pipeline

From buoy to chart in four steps.

1. **Sync** - the buoy uploads its batch over short-range radio.
2. **Validate** - drop readings outside physical limits, flag gaps.
3. **Store** - append to a SQLite file, one per month ([[Decision: SQLite on the logger]]).
4. **Publish** - a nightly job writes a CSV and a chart.

## Quality checks
| Check | Rule | Action |
|---|---|---|
| Range | level between -2 m and 8 m | drop |
| Jump | more than 60 cm in one minute | flag |
| Gap | no reading for 10 minutes | interpolate, mark |

Open question: the [[Tide tables 2027]] import. See also [[Field logger firmware]].
` },
        { id: "field-logger-firmware", title: "Field logger firmware", folder: "Projects", tags: ["lanternfish", "software"], created: "2026-10-20", updated: "2026-11-29", body:
`# Field logger firmware

Version 0.3 goals: stable logging for 30 days without a reset.

- Watchdog reset on stalled radio
- Batch upload with resume
- Local storage format: [[Decision: SQLite on the logger]]

~~~cpp
void Logger::tick() {
    const Reading r = _sensors.read();
    if (!validate(r)) { return; }
    _store.append(r);
    if (_radio.linkUp()) { _radio.flush(_store); }
}
~~~

Tasks are tracked in the task list; calibration constants come from [[Sensor calibration]].
` },
        { id: "decision-sqlite-on-the-logger", title: "Decision: SQLite on the logger", folder: "Projects", tags: ["lanternfish", "software", "decision"], created: "2026-11-05", updated: "2026-11-05", template: "decision", body:
`# Decision: SQLite on the logger

**Status:** accepted - 2026-11-05

## Context
The logger must survive power cuts and keep 30 days of one-minute readings (about 43 000 rows per sensor).

## Decision
Use a single SQLite file in WAL mode, flushed every 10 readings.

## Consequences
- Easy to inspect with standard tools
- A little more flash wear than a raw ring buffer
- Part of the [[Tide data pipeline]]
` },
        { id: "kickoff-meeting-2026-11-24", title: "Kickoff meeting 2026-11-24", folder: "Meetings", tags: ["meeting", "lanternfish"], created: "2026-11-24", updated: "2026-11-24", template: "meeting", body:
`# Kickoff meeting 2026-11-24

**Attendees:** Ines Calder, Tomas Brekke, Wanjiru Oduya, Lucas Marchetti

## Agenda
1. Scope of v0.3
2. Field trial dates
3. Permits

## Notes
- Trial window: first two weeks of January, depending on [[Mooring permits]]
- Ines owns the hull, Tomas the pipeline ([[Tide data pipeline]])

## Action items
- [ ] Ask the harbour office about the permit delay
- [ ] Order spare gaskets
- [x] Share the draft plan ([[Lanternfish project]])
` },
        { id: "weekly-review-2026-w48", title: "Weekly review 2026-W48", folder: "Journal", tags: ["review"], created: "2026-11-29", updated: "2026-11-29", template: "weekly", body:
`# Weekly review 2026-W48

## Wins
- Calibration run finished ([[Sensor calibration]])
- Bread finally rose properly ([[Recette du pain au levain]])

## Slipped
- Permit paperwork ([[Mooring permits]])

## Next week
- [ ] Firmware freeze for v0.3
- [ ] Plan the trip to [[Voyage à Port-Alder]]
` },
        { id: "reading-list", title: "Reading list", folder: "Personal", tags: ["reading"], created: "2026-08-14", updated: "2026-11-12", body:
`# Reading list

Currently reading: [[The Salt Ledger]].

## Queue
- *Soundings* - essays about coastal charts
- *A Field Guide to Estuaries*
- *Le phare et la marée* (in French)

The full log with ratings is in the **Reading log** table.
` },
        { id: "the-salt-ledger", title: "The Salt Ledger", folder: "Personal", tags: ["reading", "book"], created: "2026-11-02", updated: "2026-11-21", template: "book", body:
`# The Salt Ledger

**Author:** Marit Hollander (fictional) - **Status:** reading - **Rating:** 4/5

## Summary
A novel in the form of a harbour clerk's account book, where each entry hides a small story.

## Quotes
> The tide is the only honest bookkeeper in this town.

## Thoughts
The structure echoes how we log data in [[Tide data pipeline]]. Listed in [[Reading list]].
` },
        { id: "ines-calder", title: "Ines Calder", folder: "People", tags: ["person", "lanternfish"], created: "2026-09-02", updated: "2026-11-10", template: "person", body:
`# Ines Calder

Mechanical engineer, owner of the hull design in [[Lanternfish project]].

- Works on: [[Buoy hardware]]
- Prefers short written updates over calls
- Birthday: 14 March

Met at the harbour workshop open day.
` },
        { id: "voyage-a-port-alder", title: "Voyage à Port-Alder", folder: "Personal", tags: ["travel", "personnel"], created: "2026-11-15", updated: "2026-11-26", body:
`# Voyage à Port-Alder

Idée de week-end prolongé en février pour voir le phare et les marais salants.

## À prévoir
- [ ] Réserver le train du vendredi soir
- [ ] Chambre d'hôtes près du port
- [ ] Emporter l'appareil photo ([[Photographie de nuit]])

## Budget
Voir [[Budget 2027]]. Le séjour devrait rester sous 300 euros.
` },
        { id: "recette-du-pain-au-levain", title: "Recette du pain au levain", folder: "Personal", tags: ["cuisine", "personnel"], created: "2026-10-11", updated: "2026-11-28", body:
`# Recette du pain au levain

## Ingrédients
- 500 g de farine de blé T65
- 350 g d'eau tiède
- 100 g de levain actif
- 10 g de sel

## Étapes
1. Mélanger la farine et l'eau, laisser reposer 1 heure (autolyse).
2. Ajouter le levain et le sel, pétrir doucement.
3. Quatre rabats pendant la première pousse (4 heures).
4. Façonner, laisser pousser une nuit au frais.
5. Cuire 45 minutes à 240 degrés dans une cocotte.

> [!ok] Cette fois la mie était bien alvéolée.
` },
        { id: "garden-plan-2027", title: "Garden plan 2027", folder: "Personal", tags: ["garden", "personal"], created: "2026-11-08", updated: "2026-11-25", body:
`# Garden plan 2027

## Beds
| Bed | Crop | Sowing |
|---|---|---|
| A | broad beans | February |
| B | tomatoes (greenhouse) | March |
| C | carrots, leeks | April |

## To do
- [ ] Order seeds before the January rush
- [ ] Repair the greenhouse door

Costs go into [[Budget 2027]].
` },
        { id: "workshop-safety-checklist", title: "Workshop safety checklist", folder: "Reference", tags: ["ops", "safety"], created: "2026-09-03", updated: "2026-10-30", body:
`# Workshop safety checklist

- [x] Eye protection within reach
- [x] Fire extinguisher checked (yearly)
- [ ] First aid kit restocked
- [x] Battery charging only on the metal shelf

Battery packs for [[Buoy hardware]] must never charge unattended.
` },
        { id: "home-network-notes", title: "Home network notes", folder: "Reference", tags: ["ops", "network"], created: "2026-09-20", updated: "2026-11-02", body:
`# Home network notes

Documentation addresses only (reserved ranges):

| Device | Address |
|---|---|
| Router | 192.0.2.1 |
| NAS | 192.0.2.20 |
| Printer | 192.0.2.30 |

Guest network is isolated. DNS suffix: \`home.example\`. Backups run nightly to the NAS.
` },
        { id: "keyboard-shortcuts", title: "Keyboard shortcuts", folder: "Reference", tags: ["reference"], created: "2026-09-05", updated: "2026-11-15", body:
`# Keyboard shortcuts

| Keys | Action |
|---|---|
| Ctrl+K or / | Open the search palette |
| Esc | Close a panel |
| Tab | Cycle search sections |

See also [[Glossary]].
` },
        { id: "ideas-inbox", title: "Ideas inbox", folder: "Start", tags: ["ideas"], created: "2026-09-01", updated: "2026-11-30", body:
`# Ideas inbox

- A small e-ink display for the workshop that shows today's tide
- Try a pinhole camera for [[Photographie de nuit]]
- Write up the [[Tide data pipeline]] as a short article
- Name for the next buoy generation: "Anglerfish"?
` },
        { id: "budget-2027", title: "Budget 2027", folder: "Personal", tags: ["finance"], created: "2026-11-20", updated: "2026-11-30", body:
`# Budget 2027

| Item | Estimate |
|---|---|
| Workshop rent share | 1 800 |
| Parts for [[Lanternfish project]] | 2 400 |
| Garden ([[Garden plan 2027]]) | 250 |
| Travel ([[Voyage à Port-Alder]]) | 300 |

**Total:** 4 750 (all figures invented for the demo).
` },
        { id: "glossary", title: "Glossary", folder: "Reference", tags: ["reference", "lanternfish"], created: "2026-09-06", updated: "2026-11-09", body:
`# Glossary

- **Chop** - short, steep waves
- **Mooring** - how a buoy is anchored; needs a permit ([[Mooring permits]])
- **WAL** - write-ahead log mode of SQLite
- **Datum** - the zero reference of water levels
- **Salinity** - dissolved salt content, measured by conductivity

Used across [[Lanternfish project]].
` },
        { id: "photographie-de-nuit", title: "Photographie de nuit", folder: "Personal", tags: ["photo", "personnel"], created: "2026-10-25", updated: "2026-11-14", body:
`# Photographie de nuit

Réglages de départ pour les poses longues en bord de mer :

- Ouverture f/2.8, ISO 1600, 15 secondes
- Mise au point manuelle sur une étoile brillante
- Trépied bien lesté, déclencheur à distance

Photos de test dans la bibliothèque de médias. Idée liée : [[Voyage à Port-Alder]].
` },
        { id: "scratch-orphan", title: "Scratch pad", folder: "Start", tags: ["scratch"], created: "2026-11-30", updated: "2026-11-30", body:
`# Scratch pad

A loose page that nothing links to (it shows up as an orphan in the graph).

- check the gasket supplier
- buy tape
` },
    ];

    const journal = [
        { date: "2026-12-02", mood: 4, body: "Calm morning. Reviewed the **firmware checklist** and walked to the harbour office about the [[Mooring permits]]. Bread from the weekend is almost gone." },
        { date: "2026-12-01", mood: 3, body: "Long day on the [[Tide data pipeline]]: the gap-filling step still marks too many readings. Need a better rule.\n\n- [ ] ask Tomas about interpolation limits" },
        { date: "2026-11-30", mood: 5, body: "Super journée : le prototype est resté droit dans le bassin même avec le clapot. Ines était ravie. Soirée tranquille, un peu de lecture ([[The Salt Ledger]])." },
        { date: "2026-11-29", mood: 4, body: "Wrote the [[Weekly review 2026-W48]]. Garden: moved the seed order to January." },
        { date: "2026-11-28", mood: 2, body: "Slow day, headache. Only managed small tasks: updated the [[Workshop safety checklist]]." },
        { date: "2026-11-27", mood: 4, body: "Sync with Wanjiru about the radio range. Theory says 400 m, we will see in the field." },
        { date: "2026-11-26", mood: 3, body: "Idées pour le voyage de février : [[Voyage à Port-Alder]]. Regardé les horaires de train." },
        { date: "2026-11-24", mood: 5, body: "Kickoff meeting went well - see [[Kickoff meeting 2026-11-24]]. Clear owners, clear dates." },
        { date: "2026-11-21", mood: 3, body: "Finished a chapter of [[The Salt Ledger]]. Rain all day." },
        { date: "2026-11-20", mood: 4, body: "Calibration run #2 finished. Offsets are stable within 2 mm. [[Sensor calibration]]" },
        { date: "2026-11-18", mood: 3, body: "Hull gasket test: failed after 6 hours submerged. Need another material. [[Buoy hardware]]" },
        { date: "2026-11-15", mood: 4, body: "Pain au levain essayé avec 100 g de levain : meilleure pousse. [[Recette du pain au levain]]" },
    ];

    const tasks = [
        { id: "tk1", title: "Submit mooring permit application", due: "2026-11-28", priority: 1, done: false, tags: ["lanternfish", "admin"], page: "Mooring permits" },
        { id: "tk2", title: "Order spare gaskets", due: "2026-12-02", priority: 1, done: false, tags: ["lanternfish", "hardware"], page: "Buoy hardware" },
        { id: "tk3", title: "Firmware freeze v0.3", due: "2026-12-07", priority: 1, done: false, tags: ["lanternfish", "software"], page: "Field logger firmware" },
        { id: "tk4", title: "Write interpolation rule for gaps", due: "2026-12-04", priority: 2, done: false, tags: ["data"], page: "Tide data pipeline" },
        { id: "tk5", title: "Restock the first aid kit", due: "2026-12-10", priority: 2, done: false, tags: ["ops"], page: "Workshop safety checklist" },
        { id: "tk6", title: "Book the Friday evening train", due: "2026-12-15", priority: 3, done: false, tags: ["travel"], page: "Voyage à Port-Alder" },
        { id: "tk7", title: "Order vegetable seeds", due: "2027-01-08", priority: 3, done: false, tags: ["garden"], page: "Garden plan 2027" },
        { id: "tk8", title: "Repair the greenhouse door", due: "2027-01-20", priority: 3, done: false, tags: ["garden"], page: "Garden plan 2027" },
        { id: "tk9", title: "Draft the article about the pipeline", due: null, priority: 3, done: false, tags: ["writing"], page: "Ideas inbox" },
        { id: "tk10", title: "Ask the harbour office about the permit delay", due: "2026-12-02", priority: 2, done: false, tags: ["admin"], page: "Mooring permits" },
        { id: "tk11", title: "Share the draft plan", due: "2026-11-24", priority: 2, done: true, tags: ["lanternfish"], page: "Lanternfish project" },
        { id: "tk12", title: "Second calibration run", due: "2026-11-20", priority: 1, done: true, tags: ["lanternfish", "data"], page: "Sensor calibration" },
        { id: "tk13", title: "Back up the NAS to the offsite disk", due: "2026-11-30", priority: 2, done: true, tags: ["ops"], page: "Home network notes" },
        { id: "tk14", title: "Tester une nouvelle farine pour le pain", due: "2026-12-06", priority: 3, done: false, tags: ["cuisine"], page: "Recette du pain au levain" },
        { id: "tk15", title: "Print the safety checklist for the door", due: "2026-12-03", priority: 3, done: false, tags: ["ops"], page: "Workshop safety checklist" },
    ];

    const events = [
        { id: "ev1", date: "2026-12-02", time: "10:30", title: "Harbour office visit", kind: "meeting" },
        { id: "ev2", date: "2026-12-03", time: "14:00", title: "Radio range test with Wanjiru", kind: "meeting" },
        { id: "ev3", date: "2026-12-07", time: "", title: "Firmware freeze", kind: "deadline" },
        { id: "ev4", date: "2026-12-09", time: "18:30", title: "Cooperative dinner", kind: "personal" },
        { id: "ev5", date: "2026-12-14", time: "09:00", title: "Basin test of buoy #2", kind: "meeting" },
        { id: "ev6", date: "2026-12-20", time: "", title: "Workshop closes for the holidays", kind: "personal" },
        { id: "ev7", date: "2027-01-05", time: "", title: "Field trial window opens", kind: "deadline" },
        { id: "ev8", date: "2026-11-24", time: "10:00", title: "Kickoff meeting", kind: "meeting" },
        { id: "ev9", date: "2027-02-12", time: "", title: "Weekend at Port-Alder", kind: "travel" },
        { id: "ev10", date: "2026-12-18", time: "16:00", title: "Permit decision expected", kind: "deadline" },
    ];

    /* media: seeds drive the generated placeholders; no real file exists */
    const media = [
        { id: "m-buoy-photo", type: "image", title: "Prototype buoy in the basin", ext: "jpg", size: 2480000, seed: "buoy", dims: "4032 x 3024", tags: ["lanternfish"], caption: "Basin test, November" },
        { id: "m-estuary", type: "image", title: "Estuary at low tide", ext: "png", size: 3120000, seed: "estuary", dims: "3840 x 2160", tags: ["photo"] },
        { id: "m-night-stars", type: "image", title: "Night test exposure 15 s", ext: "jpg", size: 1980000, seed: "stars", dims: "6000 x 4000", tags: ["photo"] },
        { id: "m-wave-gif", type: "gif", title: "Chop test in the basin (loop)", ext: "gif", size: 5400000, seed: "wave", tags: ["lanternfish"] },
        { id: "m-loader-gif", type: "gif", title: "Sync indicator animation", ext: "gif", size: 640000, seed: "loader", tags: ["software"] },
        { id: "m-basin-video", type: "video", title: "Basin test - buoy staying upright", ext: "mp4", size: 48000000, seed: "basin", duration: 94, tags: ["lanternfish"], caption: "1080p, 94 s" },
        { id: "m-walkthrough", type: "video", title: "Workshop walkthrough", ext: "webm", size: 31000000, seed: "workshop", duration: 212, tags: ["ops"] },
        { id: "m-radio-memo", type: "audio", title: "Voice memo - radio range ideas", ext: "m4a", size: 1900000, seed: "memo", duration: 78, tags: ["lanternfish"] },
        { id: "m-harbour-sounds", type: "audio", title: "Harbour ambience recording", ext: "flac", size: 22000000, seed: "harbour", duration: 150, tags: ["photo"] },
        { id: "m-datasheet", type: "pdf", title: "Pressure sensor datasheet", ext: "pdf", size: 880000, seed: "datasheet", pages: 12, tags: ["hardware"] },
        { id: "m-permit-form", type: "pdf", title: "Mooring permit form (blank)", ext: "pdf", size: 240000, seed: "permit", pages: 3, tags: ["admin"] },
        { id: "m-hull-3d", type: "model", title: "Buoy hull shell", ext: "gltf", size: 1250000, seed: "hull", shape: "torus", tags: ["lanternfish", "hardware"] },
        { id: "m-bracket-3d", type: "model", title: "Antenna bracket (print file)", ext: "stl", size: 410000, seed: "bracket", shape: "pyramid", tags: ["hardware"] },
        { id: "m-gear-3d", type: "model", title: "Winch gear", ext: "obj", size: 330000, seed: "gear", shape: "gear", tags: ["hardware"] },
        { id: "m-cube-3d", type: "model", title: "Electronics housing", ext: "gltf", size: 520000, seed: "housing", shape: "cube", tags: ["hardware"] },
    ];

    const bookmarks = [
        { id: "b1", title: "How tidal harmonics are predicted", url: "https://tides.example/harmonics", site: "tides.example", excerpt: "A gentle introduction to the sum of cosines behind every tide table.", tags: ["data", "reference"], saved: "2026-11-02", archived: true, blocked: 14,
            reader: ["Tide predictions are built from a sum of cosine waves, one per astronomical influence. The two largest come from the moon and the sun.", "To predict a tide at a given harbour, we need its harmonic constants: amplitude and phase for each component.", "Real heights also depend on weather: pressure and wind can shift the water level by tens of centimetres."] },
        { id: "b2", title: "SQLite in WAL mode: what to know", url: "https://db.example/wal", site: "db.example", excerpt: "Checkpoints, readers and writers, and crash safety in write-ahead log mode.", tags: ["software"], saved: "2026-11-05", archived: true, blocked: 9,
            reader: ["WAL mode lets readers keep working while a writer appends to the log. Changes are merged into the main file at checkpoints.", "For an embedded logger the key setting is how often to checkpoint: too rare grows the log, too often wears the flash."] },
        { id: "b3", title: "Choosing a gasket material for submerged enclosures", url: "https://seals.example/guide", site: "seals.example", excerpt: "Silicone versus EPDM versus nitrile for long immersion.", tags: ["hardware"], saved: "2026-11-18", archived: false, blocked: 22,
            reader: ["For months underwater, EPDM and silicone are the usual choices. Nitrile swells in some oils but does well in plain water.", "Compression set matters more than hardness: choose a grade rated for continuous compression."] },
        { id: "b4", title: "Sourdough troubleshooting chart", url: "https://bread.example/chart", site: "bread.example", excerpt: "A dense crumb? A flat loaf? Match symptoms to causes.", tags: ["cuisine"], saved: "2026-10-29", archived: false, blocked: 17,
            reader: ["A dense crumb usually points to under-fermentation: give the dough more time or a warmer spot.", "A flat loaf can mean over-proofing. Try a shorter final rise in the fridge."] },
        { id: "b5", title: "Night photography basics", url: "https://photo.example/night", site: "photo.example", excerpt: "Exposure triangle for the dark: aperture, ISO and the 500 rule.", tags: ["photo"], saved: "2026-10-26", archived: false, blocked: 11,
            reader: ["Open the lens as wide as it goes, raise the ISO, and keep the shutter open as long as stars stay sharp.", "The 500 rule: divide 500 by your focal length to get a safe exposure time in seconds."] },
        { id: "b6", title: "Short-range radio: range versus antenna height", url: "https://radio.example/range", site: "radio.example", excerpt: "Why a few extra centimetres of antenna height can double your range over water.", tags: ["hardware"], saved: "2026-11-27", archived: true, blocked: 8,
            reader: ["Over water the main limit is the horizon: raising both antennas extends the line of sight.", "Reflection from the water surface can cancel the signal. A small height change can move you out of a null."] },
        { id: "b7", title: "Port-Alder: lighthouse and salt marshes", url: "https://visit.example/port-alder", site: "visit.example", excerpt: "Opening hours, trains and where to eat.", tags: ["travel"], saved: "2026-11-15", archived: false, blocked: 26,
            reader: ["The lighthouse is open on weekends from February. The salt marshes are best at sunrise.", "Trains from the main station run every two hours; the last one leaves at 20:10."] },
        { id: "b8", title: "A readable guide to PID tuning", url: "https://control.example/pid", site: "control.example", excerpt: "Tuning without a PhD: start with P, add D, finish with I.", tags: ["software", "reference"], saved: "2026-09-30", archived: false, blocked: 6,
            reader: ["Start with proportional gain only, raise it until the system oscillates, then back off by half.", "Add derivative to calm the overshoot and a touch of integral to remove steady-state error."] },
        { id: "b9", title: "Greenhouse tomatoes: first sowing dates", url: "https://garden.example/tomatoes", site: "garden.example", excerpt: "When to sow indoors for a March planting.", tags: ["garden"], saved: "2026-11-08", archived: false, blocked: 13,
            reader: ["Sow seeds indoors six to eight weeks before the last frost, at around 20 degrees.", "Move seedlings to bigger pots once the first true leaves appear."] },
        { id: "b10", title: "Open data: estuary water quality 2025", url: "https://data.example/estuary-2025", site: "data.example", excerpt: "A public dataset to compare our buoy readings with.", tags: ["data"], saved: "2026-11-22", archived: true, blocked: 4,
            reader: ["The dataset covers 14 stations with monthly samples of temperature, salinity and turbidity.", "Download as CSV; units and sampling depths are described in the readme."] },
    ];

    const snippets = [
        { id: "s1", title: "Debounce a function", syntax: "js", tags: ["web"], desc: "Wait for a pause before calling.", code:
`function debounce(fn, ms) {
    let timer = 0;
    return function (...args) {
        clearTimeout(timer);
        timer = setTimeout(() => fn.apply(this, args), ms);
    };
}` },
        { id: "s2", title: "Read a CSV with the standard library", syntax: "python", tags: ["data"], desc: "No dependency needed.", code:
`import csv

def read_rows(path: str) -> list[dict]:
    with open(path, newline="", encoding="utf-8") as fh:
        return list(csv.DictReader(fh))` },
        { id: "s3", title: "Nightly backup with rsync", syntax: "bash", tags: ["ops"], desc: "Mirror the workshop folder to the NAS.", code:
`#!/bin/bash
set -euo pipefail
SRC="$HOME/workshop/"
DST="nas.home.example:/backups/workshop/"
rsync -a --delete --info=stats1 "$SRC" "$DST"` },
        { id: "s4", title: "RAII timer", syntax: "cpp", tags: ["cpp"], desc: "Measure a scope.", code:
`#include <chrono>
#include <iostream>

class ScopeTimer {
    public:
        ScopeTimer() : _start(std::chrono::steady_clock::now()) {}
        ~ScopeTimer() {
            const auto d = std::chrono::steady_clock::now() - _start;
            std::cout << std::chrono::duration_cast<std::chrono::milliseconds>(d).count() << " ms\\n";
        }
    private:
        std::chrono::steady_clock::time_point _start;
};` },
        { id: "s5", title: "Daily average per sensor", syntax: "sql", tags: ["data"], desc: "Group readings by day.", code:
`SELECT sensor_id,
       date(ts) AS day,
       avg(level_cm) AS avg_level,
       count(*) AS samples
FROM readings
WHERE ts >= date('now', '-30 days')
GROUP BY sensor_id, day
ORDER BY day DESC;` },
        { id: "s6", title: "Parse a key=value line", syntax: "rust", tags: ["rust"], desc: "Returns None when malformed.", code:
`fn parse_pair(line: &str) -> Option<(&str, &str)> {
    let (key, value) = line.split_once('=')?;
    Some((key.trim(), value.trim()))
}` },
        { id: "s7", title: "Logger settings", syntax: "json", tags: ["config"], desc: "Example configuration of a buoy.", code:
`{
    "sample_seconds": 60,
    "flush_every": 10,
    "radio": { "channel": 7, "retries": 3 },
    "calibration": { "slope": 0.9984, "offset": -1.2 }
}` },
        { id: "s8", title: "Dark mode tokens", syntax: "css", tags: ["web"], desc: "Variables switched by an attribute.", code:
`:root { --bg: #ffffff; --text: #1d1f23; }
:root[data-theme="dark"] {
    --bg: #15171b;
    --text: #e6e7ea;
}
body { background: var(--bg); color: var(--text); }` },
    ];

    const templates = [
        { id: "blank", name: { en: "Blank page", fr: "Page vierge" }, icon: "wiki", desc: { en: "An empty page with a title.", fr: "Une page vide avec un titre." }, body: "# {{title}}\n\n" },
        { id: "meeting", name: { en: "Meeting notes", fr: "Compte rendu de réunion" }, icon: "users", desc: { en: "Attendees, agenda, notes and action items.", fr: "Participants, ordre du jour, notes et actions." },
            body: "# {{title}}\n\n**Attendees:** \n\n## Agenda\n1. \n\n## Notes\n- \n\n## Action items\n- [ ] \n" },
        { id: "decision", name: { en: "Decision record", fr: "Décision" }, icon: "flag", desc: { en: "Context, decision and consequences.", fr: "Contexte, décision et conséquences." },
            body: "# {{title}}\n\n**Status:** proposed - {{date}}\n\n## Context\n\n## Decision\n\n## Consequences\n- \n" },
        { id: "book", name: { en: "Book note", fr: "Fiche de lecture" }, icon: "book", desc: { en: "Summary, quotes and thoughts.", fr: "Résumé, citations et réflexions." },
            body: "# {{title}}\n\n**Author:** - **Status:** to read - **Rating:** /5\n\n## Summary\n\n## Quotes\n> \n\n## Thoughts\n" },
        { id: "person", name: { en: "Person", fr: "Personne" }, icon: "user", desc: { en: "A contact card with context.", fr: "Une fiche contact avec du contexte." },
            body: "# {{title}}\n\n- Role: \n- Works on: \n- Notes: \n\nMet: {{date}}\n" },
        { id: "weekly", name: { en: "Weekly review", fr: "Revue hebdomadaire" }, icon: "calendar", desc: { en: "Wins, slipped items, next week.", fr: "Réussites, retards, semaine suivante." },
            body: "# {{title}}\n\n## Wins\n- \n\n## Slipped\n- \n\n## Next week\n- [ ] \n" },
    ];

    /* Notion-like tables. column types: text, number, select, multiselect, date, checkbox, url, rating.
       view types: table, cards, kanban (groupBy = a select column id). */
    const tables = [
        { id: "projects", icon: "kanban", name: { en: "Projects", fr: "Projets" },
            columns: [
                { id: "name", name: { en: "Name", fr: "Nom" }, type: "text" },
                { id: "status", name: { en: "Status", fr: "Statut" }, type: "select", options: ["Idea", "Planned", "In progress", "Done"] },
                { id: "owner", name: { en: "Owner", fr: "Responsable" }, type: "select", options: ["Ines", "Tomas", "Wanjiru", "Lucas"] },
                { id: "due", name: { en: "Due", fr: "Échéance" }, type: "date" },
                { id: "budget", name: { en: "Budget", fr: "Budget" }, type: "number" },
                { id: "tags", name: { en: "Tags", fr: "Tags" }, type: "multiselect", options: ["hardware", "software", "data", "admin", "garden"] },
                { id: "link", name: { en: "Link", fr: "Lien" }, type: "url" },
            ],
            rows: [
                { id: "r1", cells: { name: "Hull v2 redesign", status: "In progress", owner: "Ines", due: "2026-12-20", budget: 600, tags: ["hardware"], link: "https://wiki.example/hull" } },
                { id: "r2", cells: { name: "Field logger firmware v0.3", status: "In progress", owner: "Tomas", due: "2026-12-07", budget: 150, tags: ["software"], link: "" } },
                { id: "r3", cells: { name: "Mooring permits", status: "Planned", owner: "Lucas", due: "2026-12-18", budget: 90, tags: ["admin"], link: "https://harbour.example/permits" } },
                { id: "r4", cells: { name: "Radio range study", status: "Planned", owner: "Wanjiru", due: "2027-01-05", budget: 220, tags: ["hardware", "data"], link: "" } },
                { id: "r5", cells: { name: "Nightly publication job", status: "Done", owner: "Tomas", due: "2026-11-15", budget: 0, tags: ["software", "data"], link: "" } },
                { id: "r6", cells: { name: "Solar charge controller", status: "Idea", owner: "Ines", due: "", budget: 310, tags: ["hardware"], link: "" } },
                { id: "r7", cells: { name: "Public dashboard", status: "Idea", owner: "Tomas", due: "", budget: 120, tags: ["software", "data"], link: "" } },
                { id: "r8", cells: { name: "Greenhouse repair", status: "Planned", owner: "Lucas", due: "2027-01-20", budget: 80, tags: ["garden"], link: "" } },
                { id: "r9", cells: { name: "Calibration protocol", status: "Done", owner: "Wanjiru", due: "2026-11-20", budget: 40, tags: ["data", "hardware"], link: "" } },
            ],
            views: [
                { id: "all", name: { en: "All", fr: "Tout" }, type: "table", filters: [], sorts: [{ col: "due", dir: "asc" }] },
                { id: "board", name: { en: "Board", fr: "Tableau" }, type: "kanban", groupBy: "status", filters: [], sorts: [] },
                { id: "cards", name: { en: "Cards", fr: "Cartes" }, type: "cards", filters: [], sorts: [{ col: "budget", dir: "desc" }] },
            ] },
        { id: "reading", icon: "book", name: { en: "Reading log", fr: "Journal de lectures" },
            columns: [
                { id: "title", name: { en: "Title", fr: "Titre" }, type: "text" },
                { id: "author", name: { en: "Author", fr: "Auteur" }, type: "text" },
                { id: "state", name: { en: "State", fr: "État" }, type: "select", options: ["To read", "Reading", "Finished"] },
                { id: "rating", name: { en: "Rating", fr: "Note" }, type: "rating" },
                { id: "finished", name: { en: "Finished on", fr: "Terminé le" }, type: "date" },
                { id: "owned", name: { en: "Owned", fr: "Possédé" }, type: "checkbox" },
                { id: "pages", name: { en: "Pages", fr: "Pages" }, type: "number" },
            ],
            rows: [
                { id: "b1", cells: { title: "The Salt Ledger", author: "Marit Hollander", state: "Reading", rating: 4, finished: "", owned: true, pages: 312 } },
                { id: "b2", cells: { title: "Soundings", author: "Cyrus Venn", state: "To read", rating: 0, finished: "", owned: false, pages: 224 } },
                { id: "b3", cells: { title: "A Field Guide to Estuaries", author: "Dalia Roux", state: "To read", rating: 0, finished: "", owned: true, pages: 180 } },
                { id: "b4", cells: { title: "Le phare et la marée", author: "Odile Kerven", state: "Finished", rating: 5, finished: "2026-09-18", owned: true, pages: 256 } },
                { id: "b5", cells: { title: "Tables of the Tide", author: "Pavel Ostrand", state: "Finished", rating: 3, finished: "2026-08-02", owned: false, pages: 140 } },
                { id: "b6", cells: { title: "Small Machines", author: "Yuki Aldous", state: "Finished", rating: 4, finished: "2026-10-09", owned: true, pages: 298 } },
                { id: "b7", cells: { title: "Cartes et territoires marins", author: "Benoît Larue", state: "To read", rating: 0, finished: "", owned: false, pages: 340 } },
            ],
            views: [
                { id: "all", name: { en: "All", fr: "Tout" }, type: "table", filters: [], sorts: [{ col: "title", dir: "asc" }] },
                { id: "shelf", name: { en: "Shelf", fr: "Étagère" }, type: "kanban", groupBy: "state", filters: [], sorts: [] },
                { id: "top", name: { en: "Best rated", fr: "Mieux notés" }, type: "cards", filters: [{ col: "rating", op: "gte", value: "4" }], sorts: [{ col: "rating", dir: "desc" }] },
            ] },
        { id: "equipment", icon: "database", name: { en: "Equipment", fr: "Matériel" },
            columns: [
                { id: "item", name: { en: "Item", fr: "Objet" }, type: "text" },
                { id: "category", name: { en: "Category", fr: "Catégorie" }, type: "select", options: ["Sensor", "Power", "Radio", "Tool", "Camera"] },
                { id: "qty", name: { en: "Quantity", fr: "Quantité" }, type: "number" },
                { id: "location", name: { en: "Location", fr: "Lieu" }, type: "select", options: ["Workshop", "Basin", "Garage", "Home"] },
                { id: "bought", name: { en: "Bought", fr: "Acheté" }, type: "date" },
                { id: "working", name: { en: "Working", fr: "Fonctionne" }, type: "checkbox" },
                { id: "labels", name: { en: "Labels", fr: "Étiquettes" }, type: "multiselect", options: ["spare", "fragile", "loan", "calibrated"] },
            ],
            rows: [
                { id: "e1", cells: { item: "Pressure sensor 0-1 bar", category: "Sensor", qty: 6, location: "Workshop", bought: "2026-08-12", working: true, labels: ["calibrated"] } },
                { id: "e2", cells: { item: "Conductivity probe", category: "Sensor", qty: 3, location: "Workshop", bought: "2026-09-02", working: true, labels: ["fragile"] } },
                { id: "e3", cells: { item: "18650 cell", category: "Power", qty: 24, location: "Workshop", bought: "2026-09-20", working: true, labels: ["spare"] } },
                { id: "e4", cells: { item: "Solar panel 5 W", category: "Power", qty: 4, location: "Garage", bought: "2026-10-05", working: true, labels: [] } },
                { id: "e5", cells: { item: "Radio module", category: "Radio", qty: 5, location: "Workshop", bought: "2026-09-14", working: false, labels: ["spare"] } },
                { id: "e6", cells: { item: "Soldering station", category: "Tool", qty: 1, location: "Workshop", bought: "2025-05-03", working: true, labels: ["loan"] } },
                { id: "e7", cells: { item: "Tripod", category: "Camera", qty: 2, location: "Home", bought: "2024-11-23", working: true, labels: [] } },
                { id: "e8", cells: { item: "Camera body", category: "Camera", qty: 1, location: "Home", bought: "2023-03-30", working: true, labels: ["fragile"] } },
                { id: "e9", cells: { item: "Gasket set (EPDM)", category: "Tool", qty: 12, location: "Basin", bought: "2026-11-10", working: true, labels: ["spare"] } },
            ],
            views: [
                { id: "all", name: { en: "All", fr: "Tout" }, type: "table", filters: [], sorts: [{ col: "category", dir: "asc" }] },
                { id: "where", name: { en: "By location", fr: "Par lieu" }, type: "kanban", groupBy: "location", filters: [], sorts: [] },
                { id: "broken", name: { en: "Needs repair", fr: "À réparer" }, type: "table", filters: [{ col: "working", op: "is", value: "false" }], sorts: [] },
            ] },
    ];

    XN.demo.set("notebook", {
        base: { name: "Harbour Notes", owner: "Marlowe Harbour Cooperative", created: "2026-09-01" },
        pages: pages, journal: journal, tasks: tasks, events: events, media: media, bookmarks: bookmarks, snippets: snippets, tables: tables, templates: templates,
    });
})();
