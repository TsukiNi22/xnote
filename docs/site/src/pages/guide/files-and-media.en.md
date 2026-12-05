+++
title = "Files and media viewers"
summary = "Importing files into a base, the accepted types, the PDF, image, audio, video and 3D viewers, what they never run, and what a duress setup does to files."
section = "guide"
order = 11
keywords = "files media blobs upload import pdf image audio video 3d gltf obj stl viewer svg html scripts 4 GiB range encrypted padme duress decoy wipe delete storage used"
+++

The media library imports files into the base, with the button or by dropping them. Each file shows a progress bar and its errors by name (type, size, busy, no space, read-only). The library shows the storage used by the base, and a delete removes both the record and its file.

## What is accepted {#types}

| Family | Types |
|---|---|
| Images | png, jpeg, webp, avif, gif |
| Video | mp4, webm, ogg, mov |
| Audio | mp3, flac, wav, m4a, opus |
| Documents | pdf |
| 3D | glTF (json, glb), OBJ, STL |

A file is read piece by piece, never whole into memory, and may be 4 GiB at most. xnote checks the first bytes against the declared type; a mismatch is refused. svg, html, xml, scripts, archives and executables are always refused: active content must not be served from the app's own origin. Two uploads run at once per base. The same content sent twice is stored once.

## Viewers {#viewers}

| Viewer | Notes |
|---|---|
| PDF | PDF.js 6.5.438, served from the app, page by page with previous and next. Scripts inside a PDF never run; there are no CJK maps and no WebAssembly image decoders |
| Images and GIF | the browser's own decoder |
| Audio and video | native players that seek through `Range`, without downloading the whole file |
| 3D | three.js 0.187.0 with the glTF, OBJ and STL loaders and orbit controls, auto-rotate and a download button; without WebGL it shows a download link |

Viewers load from the app's own origin and never from the network. A viewer points at the file route; there is no `blob:` address. At lock and at wipe every viewer element is dropped and the page reloads.

## On an encrypted or restricted base {#sealed}

On a sealed base each file is encrypted as it arrives, under a key of its own, in records of 1 MiB. No plain temporary file is written. A seek opens only the records it needs. A restricted (sensitive) base also pads every file (Padme, 12 % more at most), so a file cannot be recognised by its exact size. Nothing is cached by the browser above level 0.

Deleting a file on an encrypted or sensitive base overwrites it once before removing it. Files no record uses any more are swept when the base opens.

## Duress passphrase {#duress}

The `wipe` answer is as fast as a real unlock whatever the files: the blob folder is renamed, an empty one is created, and the old one is overwritten and removed in the background (a crash leaves that to the next open). With a `decoy`, the real and the decoy regions have different keys and the usage shown never counts the other region. But the files of both regions sit in one folder, so their sizes and dates are visible to someone who knows both; the app shows a one-time notice before the first upload into a base that has a duress passphrase.

## Limits {#limits}

- The plain pieces of a file pass through the HTTP library's string buffers, and the webview's media pipeline and PDF.js keep decoded content out of reach of xnote's zeroing. The reload at lock is the mitigation.
- The dates of the files are visible. On an encrypted (not restricted) base the file size shows too: the plain size plus 28 bytes per MiB.
- Flash, copy-on-write file systems and snapshots keep old blocks after an overwrite.
- Decoded pages and meshes stay in the page until the lock reloads it.
- A file nobody refers to yet stays 24 hours before a purge removes it.
- A file a live record uses cannot be deleted by itself (`storage.blob_in_use`).
