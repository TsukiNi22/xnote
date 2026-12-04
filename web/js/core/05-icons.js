/* xnote POC - inline SVG icons (24x24, stroke = currentColor). XN.icon("search") -> <svg>.
   Add one: XN.icons.add("name", "<path d='...'/>"). No external image, no emoji. */
(function () {
    "use strict";

    const XN = window.XN;
    const P = {
        search: "<circle cx='11' cy='11' r='7'/><path d='m20 20-3.5-3.5'/>",
        home: "<path d='M3 11 12 3l9 8'/><path d='M5 10v10h14V10'/><path d='M10 20v-6h4v6'/>",
        book: "<path d='M4 4h10a4 4 0 0 1 4 4v12H8a4 4 0 0 1-4-4z'/><path d='M4 16a4 4 0 0 1 4-4h10'/>",
        wiki: "<path d='M5 3h10l4 4v14H5z'/><path d='M15 3v4h4'/><path d='M8 12h8M8 16h6'/>",
        journal: "<rect x='5' y='3' width='14' height='18' rx='2'/><path d='M9 3v18M12 8h4M12 12h4'/>",
        calendar: "<rect x='3' y='5' width='18' height='16' rx='2'/><path d='M3 10h18M8 3v4M16 3v4'/>",
        tasks: "<rect x='4' y='4' width='16' height='16' rx='2'/><path d='m8 12 3 3 5-6'/>",
        check: "<path d='m5 12 5 5 9-10'/>",
        image: "<rect x='3' y='4' width='18' height='16' rx='2'/><circle cx='9' cy='10' r='1.8'/><path d='m4 18 5-5 4 4 3-3 4 4'/>",
        video: "<rect x='3' y='5' width='14' height='14' rx='2'/><path d='m17 10 4-2v8l-4-2z'/>",
        audio: "<path d='M4 10v4M8 7v10M12 4v16M16 8v8M20 10v4'/>",
        gif: "<rect x='3' y='6' width='18' height='12' rx='2'/><path d='M8 10.5H7a1.5 1.5 0 0 0 0 3h1v-1.2M12 10v4M15 14v-4h2.5'/>",
        pdf: "<path d='M6 3h8l4 4v14H6z'/><path d='M14 3v4h4M9 13h6M9 17h4'/>",
        cube: "<path d='m12 3 8 4.5v9L12 21l-8-4.5v-9z'/><path d='m4 7.5 8 4.5 8-4.5M12 12v9'/>",
        media: "<rect x='3' y='5' width='18' height='14' rx='2'/><path d='m10 9 5 3-5 3z'/>",
        bookmark: "<path d='M6 3h12v18l-6-4-6 4z'/>",
        code: "<path d='m9 8-5 4 5 4M15 8l5 4-5 4M13.5 5l-3 14'/>",
        table: "<rect x='3' y='4' width='18' height='16' rx='2'/><path d='M3 10h18M3 15h18M9 4v16'/>",
        graph: "<circle cx='6' cy='7' r='2.4'/><circle cx='18' cy='6' r='2.4'/><circle cx='12' cy='18' r='2.4'/><path d='m8 8 3 8M16 8l-3 8M8.4 7h7.2'/>",
        template: "<rect x='3' y='3' width='18' height='18' rx='2'/><path d='M3 9h18M9 9v12'/>",
        list: "<path d='M8 6h12M8 12h12M8 18h12M4 6h.01M4 12h.01M4 18h.01'/>",
        cards: "<rect x='3' y='3' width='8' height='8' rx='1.5'/><rect x='13' y='3' width='8' height='8' rx='1.5'/><rect x='3' y='13' width='8' height='8' rx='1.5'/><rect x='13' y='13' width='8' height='8' rx='1.5'/>",
        kanban: "<rect x='3' y='4' width='5' height='16' rx='1'/><rect x='9.5' y='4' width='5' height='10' rx='1'/><rect x='16' y='4' width='5' height='13' rx='1'/>",
        lock: "<rect x='5' y='11' width='14' height='9' rx='2'/><path d='M8 11V8a4 4 0 0 1 8 0v3'/>",
        unlock: "<rect x='5' y='11' width='14' height='9' rx='2'/><path d='M8 11V8a4 4 0 0 1 7.5-2'/>",
        eye: "<path d='M2 12s4-7 10-7 10 7 10 7-4 7-10 7S2 12 2 12z'/><circle cx='12' cy='12' r='3'/>",
        eyeoff: "<path d='M3 3l18 18M10.6 6.1A9 9 0 0 1 12 5c6 0 10 7 10 7a17 17 0 0 1-3.3 4M6.5 6.7C3.9 8.5 2 12 2 12s4 7 10 7a9 9 0 0 0 4-1'/>",
        user: "<circle cx='12' cy='8' r='4'/><path d='M4 21a8 8 0 0 1 16 0'/>",
        users: "<circle cx='9' cy='8' r='3.5'/><path d='M2 20a7 7 0 0 1 14 0M16 4.5a3.5 3.5 0 0 1 0 7M18 14a7 7 0 0 1 4 6'/>",
        building: "<rect x='5' y='3' width='14' height='18' rx='1'/><path d='M9 7h2M13 7h2M9 11h2M13 11h2M9 15h2M13 15h2M10 21v-3h4v3'/>",
        pin: "<path d='M12 21s7-6.5 7-12a7 7 0 0 0-14 0c0 5.5 7 12 7 12z'/><circle cx='12' cy='9' r='2.5'/>",
        key: "<circle cx='8' cy='15' r='4'/><path d='m11 12 9-9M16 7l3 3M14 9l2 2'/>",
        shield: "<path d='M12 3 4 6v6c0 5 3.5 8 8 9 4.5-1 8-4 8-9V6z'/><path d='m9 12 2 2 4-4'/>",
        tag: "<path d='M3 12V4h8l10 10-8 8z'/><circle cx='7.5' cy='8.5' r='1.3'/>",
        plus: "<path d='M12 5v14M5 12h14'/>",
        minus: "<path d='M5 12h14'/>",
        trash: "<path d='M4 7h16M10 11v6M14 11v6M6 7l1 13h10l1-13M9 7V4h6v3'/>",
        edit: "<path d='M4 20h4L19 9l-4-4L4 16z'/><path d='m13.5 6.5 4 4'/>",
        link: "<path d='M10 14a4 4 0 0 0 5.7 0l3-3a4 4 0 0 0-5.7-5.7l-1 1'/><path d='M14 10a4 4 0 0 0-5.7 0l-3 3a4 4 0 0 0 5.7 5.7l1-1'/>",
        external: "<path d='M14 4h6v6M20 4l-9 9M18 14v5a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1V7a1 1 0 0 1 1-1h5'/>",
        close: "<path d='m6 6 12 12M18 6 6 18'/>",
        left: "<path d='m14 6-6 6 6 6'/>",
        right: "<path d='m10 6 6 6-6 6'/>",
        down: "<path d='m6 10 6 6 6-6'/>",
        up: "<path d='m6 14 6-6 6 6'/>",
        filter: "<path d='M3 5h18l-7 8v6l-4 2v-8z'/>",
        sort: "<path d='M8 4v16M4 8l4-4 4 4M16 20V4M12 16l4 4 4-4'/>",
        play: "<path d='M7 4.5v15l12-7.5z' fill='currentColor'/>",
        pause: "<path d='M7 5h3.5v14H7zM13.5 5H17v14h-3.5z' fill='currentColor'/>",
        star: "<path d='m12 3 2.7 5.6 6.1.8-4.5 4.2 1.1 6-5.4-3-5.4 3 1.1-6L3.2 9.4l6.1-.8z'/>",
        copy: "<rect x='8' y='8' width='12' height='12' rx='2'/><path d='M16 8V5a1 1 0 0 0-1-1H5a1 1 0 0 0-1 1v10a1 1 0 0 0 1 1h3'/>",
        clock: "<circle cx='12' cy='12' r='9'/><path d='M12 7v5l3 2'/>",
        menu: "<path d='M4 6h16M4 12h16M4 18h16'/>",
        settings: "<circle cx='12' cy='12' r='3'/><path d='M12 2v3M12 19v3M2 12h3M19 12h3M4.9 4.9 7 7M17 17l2.1 2.1M4.9 19.1 7 17M17 7l2.1-2.1'/>",
        globe: "<circle cx='12' cy='12' r='9'/><path d='M3 12h18M12 3a14 14 0 0 1 0 18M12 3a14 14 0 0 0 0 18'/>",
        inbox: "<path d='M3 13l3-8h12l3 8v6H3z'/><path d='M3 13h5l1 3h6l1-3h5'/>",
        flag: "<path d='M5 21V4M5 4h12l-2 4 2 4H5'/>",
        refresh: "<path d='M20 11a8 8 0 0 0-14-4M4 5v4h4M4 13a8 8 0 0 0 14 4M20 19v-4h-4'/>",
        download: "<path d='M12 4v11M7 11l5 5 5-5M5 20h14'/>",
        database: "<ellipse cx='12' cy='5' rx='8' ry='3'/><path d='M4 5v14c0 1.7 3.6 3 8 3s8-1.3 8-3V5M4 12c0 1.7 3.6 3 8 3s8-1.3 8-3'/>",
        fingerprint: "<path d='M6 11a6 6 0 0 1 12 0v2M9 20c.5-2 .5-3.5.5-6a2.5 2.5 0 0 1 5 0c0 3 .5 5 1.5 7M12 14v3M5 15c.3-1.5.4-2.5.4-4'/>",
        bolt: "<path d='M13 2 4 14h7l-1 8 9-12h-7z'/>",
        alert: "<path d='M12 3 2 20h20z'/><path d='M12 10v4M12 17.5h.01'/>",
        info: "<circle cx='12' cy='12' r='9'/><path d='M12 11v5M12 8h.01'/>",
        sun: "<circle cx='12' cy='12' r='4.5'/><path d='M12 2v3M12 19v3M2 12h3M19 12h3M4.9 4.9 7 7M17 17l2.1 2.1M4.9 19.1 7 17M17 7l2.1-2.1'/>",
        wand: "<path d='m4 20 11-11M14 4l1 2 2 1-2 1-1 2-1-2-2-1 2-1zM19 12l.7 1.3L21 14l-1.3.7L19 16l-.7-1.3L17 14l1.3-.7z'/>",
        fullscreen: "<path d='M4 9V4h5M20 9V4h-5M4 15v5h5M20 15v5h-5'/>",
        zoomin: "<circle cx='11' cy='11' r='7'/><path d='m20 20-3.5-3.5M11 8v6M8 11h6'/>",
        zoomout: "<circle cx='11' cy='11' r='7'/><path d='m20 20-3.5-3.5M8 11h6'/>",
        volume: "<path d='M4 10v4h4l5 4V6l-5 4zM16 9a4 4 0 0 1 0 6'/>",
        archive: "<rect x='3' y='4' width='18' height='4' rx='1'/><path d='M5 8v11h14V8M10 12h4'/>",
        folder: "<path d='M3 6h6l2 2h10v11H3z'/>",
        text: "<path d='M5 6h14M12 6v13M9 19h6'/>",
        hash: "<path d='M5 9h15M4 15h15M10 4 8 20M16 4l-2 16'/>",
        select: "<circle cx='12' cy='12' r='9'/><path d='m8 11 4 4 4-4'/>",
        checkbox: "<rect x='4' y='4' width='16' height='16' rx='3'/><path d='m8 12 3 3 5-6'/>",
        usb: "<path d='M12 3v14M12 17a2.5 2.5 0 1 0 0 .01M12 9l5-2v3M12 12l-5-2V8'/>",
        terminal: "<rect x='3' y='4' width='18' height='16' rx='2'/><path d='m7 9 3 3-3 3M12 15h5'/>",
        mail: "<rect x='3' y='5' width='18' height='14' rx='2'/><path d='m3 7 9 6 9-6'/>",
        phone: "<path d='M6 3h3l2 5-2.5 1.5a11 11 0 0 0 6 6L16 13l5 2v3a3 3 0 0 1-3 3A15 15 0 0 1 3 6a3 3 0 0 1 3-3z'/>",
        panic: "<path d='M12 3 3 8v8l9 5 9-5V8z'/><path d='M12 8v5M12 16h.01'/>",
    };

    XN.icons = {
        add: function (name, inner) { P[name] = inner; },
        has: function (name) { return P[name] !== undefined; },
        names: function () { return Object.keys(P); },
    };
    /* XN.icon("lock", 16) -> <svg>; size optional (CSS sets the size by default) */
    XN.icon = function (name, size) {
        const body = P[name] !== undefined ? P[name] : P.info;
        const wrap = document.createElement("span");
        wrap.innerHTML = "<svg viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round' aria-hidden='true'>" + body + "</svg>";
        const svg = wrap.firstChild;
        if (svg) { svg.setAttribute("data-icon", P[name] !== undefined ? name : "info"); } // the CSS hook (a gold star is filled)
        if (size && svg) { svg.setAttribute("width", size); svg.setAttribute("height", size); }
        return svg;
    };
})();
