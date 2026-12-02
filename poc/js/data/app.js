/* xnote POC - FAKE DATA of the application screens (launch, picker, settings, migration). Everything is invented:
   neutral names, example.* domains, 192.0.2.0/24 / 198.51.100.0/24 / 100.64.x.x addresses, no real device or person.
   Shape:
     {base, version, installs[], devices[], mcp: {log[], inbox[]}, scanFolders[]}
     install = {id, name, path, kind: "folder" | "usb" | "system", os[], created, bases[]}
     base    = {id, folder, mode, level: "open" | "restricted" | "custom", custom: {encrypted, sensitive},
                name (real name: encrypted when the base is, never shown while locked), alias (clear), display (custom
                display name, clear, optional), size, opened (ISO day), failures, maxFailures, pinned, synced (fake LAN sync)}
   The demo base of each mode is a base of the first install (its mode / level match the POC toolbar). */
(function () {
    "use strict";

    const XN = window.XN;

    const marlowe = {
        id: "marlowe", name: "Marlowe workstation", path: "/home/demo/xnote", kind: "folder", os: ["linux", "windows"], created: "2026-09-01",
        bases: [
            { id: "harbour-notes", folder: "harbour-notes", mode: "notebook", level: "open", custom: { encrypted: false, sensitive: false }, name: "Harbour Notes", pinned: true, synced: true, size: "3.4 MB", opened: "2026-12-01", failures: 0, maxFailures: 5 },
            { id: "registry-survey", folder: "registry-survey", mode: "profiler", level: "open", custom: { encrypted: false, sensitive: false }, name: "Public registry survey", size: "1.1 MB", opened: "2026-11-20", failures: 0, maxFailures: 5 },
            { id: "blue-heron", folder: "b-7f3a", mode: "profiler", level: "restricted", custom: { encrypted: true, sensitive: true }, name: "Case Blue Heron", alias: "Otter", pinned: true, size: "2.8 MB", opened: "2026-12-01", failures: 0, maxFailures: 5 },
            { id: "grey-lantern", folder: "b-c91d", mode: "profiler", level: "restricted", custom: { encrypted: true, sensitive: true }, name: "Case Grey Lantern", alias: "Otter", size: "0.9 MB", opened: "2026-10-14", failures: 2, maxFailures: 5 },
            { id: "personal-vault", folder: "b-02e8", mode: "vault", level: "restricted", custom: { encrypted: true, sensitive: true }, name: "Personal Vault", alias: "Fern", display: "Shopping lists", size: "0.4 MB", opened: "2026-12-02", failures: 0, maxFailures: 5 },
            { id: "team-vault", folder: "b-a45c", mode: "vault", level: "custom", custom: { encrypted: true, sensitive: false }, name: "Team Vault", alias: "Quartz", synced: true, size: "0.6 MB", opened: "2026-11-30", failures: 0, maxFailures: 8 },
        ],
    };
    const usb = {
        id: "usb-demo", name: "USB key KEY-DEMO", path: "/media/demo/KEY-DEMO/xnote", kind: "usb", os: ["linux", "windows"], created: "2026-11-02",
        bases: [
            { id: "field-journal", folder: "field-journal", mode: "notebook", level: "open", custom: { encrypted: false, sensitive: false }, name: "Field journal", synced: true, size: "0.8 MB", opened: "2026-11-27", failures: 0, maxFailures: 5 },
            { id: "usb-secret", folder: "b-19be", mode: "profiler", level: "restricted", custom: { encrypted: true, sensitive: true }, name: "Case Amber Gate", alias: "Maple", size: "1.7 MB", opened: "2026-11-27", failures: 0, maxFailures: 5 },
        ],
    };
    const share = {
        id: "shared-folder", name: "Shared folder", path: "/srv/share/xnote", kind: "folder", os: ["linux"], created: "2026-06-18",
        bases: [
            { id: "survey-archive", folder: "survey-archive", mode: "profiler", level: "open", custom: { encrypted: false, sensitive: false }, name: "Archive 2025", size: "5.2 MB", opened: "2026-08-02", failures: 0, maxFailures: 5 },
        ],
    };

    XN.data.register("app", {
        base: { name: "xnote" },
        version: "0.1.0-poc",
        installs: [marlowe, usb, share],
        /* folders the "choose a folder" dialog proposes: path -> install id (null = no base there) */
        scanFolders: [
            { path: "/home/demo/xnote", install: "marlowe" },
            { path: "/media/demo/KEY-DEMO/xnote", install: "usb-demo" },
            { path: "/srv/share/xnote", install: "shared-folder" },
            { path: "/home/demo/Documents", install: null },
            { path: "/home/demo/Downloads", install: null },
        ],
        devices: [
            { id: "dev-willow", name: "Willow (phone)", kind: "phone", net: "lan", addr: "192.0.2.41", paired: "2026-11-28", seen: "2026-12-02 09:14", agent: "Firefox Mobile" },
            { id: "dev-birch", name: "Birch (laptop)", kind: "laptop", net: "tailscale", addr: "100.64.3.12", paired: "2026-11-20", seen: "2026-12-01 22:47", agent: "Firefox" },
            { id: "dev-cedar", name: "Cedar (tablet)", kind: "tablet", net: "lan", addr: "192.0.2.58", paired: "2026-10-30", seen: "2026-11-25 18:02", agent: "Chromium" },
        ],
        mcp: {
            log: [
                { id: "c1", at: "2026-12-02 09:41", tool: "search", args: "buoy calibration", mode: "full-propose", result: "ok", note: "5 results" },
                { id: "c2", at: "2026-12-02 09:42", tool: "read_page", args: "Sensor calibration", mode: "full-propose", result: "ok", note: "1.4 KB" },
                { id: "c3", at: "2026-12-02 09:44", tool: "propose_edit", args: "Sensor calibration", mode: "full-propose", result: "inbox", note: "proposal p1" },
                { id: "c4", at: "2026-12-02 09:47", tool: "write_page", args: "Mooring checklist", mode: "read", result: "refused", note: "read-only active" },
                { id: "c5", at: "2026-12-02 09:52", tool: "propose_page", args: "Mooring checklist", mode: "full-propose", result: "inbox", note: "proposal p2" },
                { id: "c6", at: "2026-12-02 10:03", tool: "list_tags", args: "", mode: "full-propose", result: "ok", note: "14 tags" },
            ],
            inbox: [
                { id: "p1", at: "2026-12-02 09:44", author: "Tsukini", kind: "edit", target: "Sensor calibration", status: "pending",
                    before: "# Sensor calibration\n\nRun the calibration in the darkroom.\nUse the 2 bar reference chamber.\nLog the offset in the field log.\n",
                    after: "# Sensor calibration\n\nRun the calibration in the darkroom.\nUse the 2 bar reference chamber, then repeat at 4 bar.\nLog the offset in the field log.\nRecalibrate every 90 days.\n" },
                { id: "p2", at: "2026-12-02 09:52", author: "Tsukini", kind: "create", target: "Mooring checklist", status: "pending",
                    before: "",
                    after: "# Mooring checklist\n\n- [ ] Check the shackle pins\n- [ ] Photograph the anchor chain\n- [ ] Update the permit log\n" },
                { id: "p3", at: "2026-12-01 17:20", author: "Tsukini", kind: "edit", target: "Glossary", status: "pending",
                    before: "# Glossary\n\n- Buoy: a floating sensor\n- Mooring: how a buoy is held in place\n",
                    after: "# Glossary\n\n- Buoy: a floating sensor\n- Mooring: how a buoy is held in place\n- Salinity: salt content of the water\n" },
            ],
        },
    });
})();
