# Vendored viewers

Third-party code served from the app's own origin (`/vendor/...`), pinned, never fetched at run time. Task 4.B vendors them;
task 4.E wires them into the media views. THIRD_PARTY rows: see `docs/dev/changes/v1.4.0-pre/4.B.md`.

| Library | Version | License | Source | Tarball SHA-256 |
|---|---|---|---|---|
| PDF.js (`pdfjs-dist`) | 6.5.438 | Apache-2.0 (`pdfjs/LICENSE`) | https://registry.npmjs.org/pdfjs-dist/-/pdfjs-dist-6.5.438.tgz | `7461aefcd27c4ef0dd76f9ca5760f09466eb6b3f934432670c12132e7b3d6faa` |
| three.js (`three`) | 0.187.0 | MIT (`three/LICENSE`) | https://registry.npmjs.org/three/-/three-0.187.0.tgz | `ff540832ded0cfe919764d24a3d88f3e2a05f23303f876423e4f893841e90728` |

## Files and SHA-256 (of the files as they are in this folder)

### PDF.js (unchanged files of `package/build` and `package/standard_fonts`)

| File | SHA-256 |
|---|---|
| `pdfjs/pdf.min.mjs` | `3a88402882cfa3e7e72c2c9b5149f52f0f88baf1c5b62aa11a41abdbc2072440` |
| `pdfjs/pdf.worker.min.mjs` | `1e64c8240e54735ec5913b37acd5134747799cb8c6bb3777c70adbc01232d2aa` |
| `pdfjs/standard_fonts/*` (16 files) | `2174289c9ec247d8e2963079fd4845bd34c5a943492f5b9cc31c1ec020dfd47c` (SHA-256 of the sorted `name:sha256` lines) |

### three.js (`package/build` unchanged; `package/examples/jsm` with one change, below)

| File | SHA-256 |
|---|---|
| `three/controls/OrbitControls.js` | `55875ffbc8b86ba31badcb83e0d0fc5395c13b092c710185d9143ddbc0294fe8` |
| `three/loaders/GLTFLoader.js` | `9c3b6b27784dcf1f1f660ec0b872d0d7b2bf8bdaf31f1d9c275763f003604088` |
| `three/loaders/OBJLoader.js` | `f0244d3c2623e2547df97b190cff6c5e639df2c45e4cd51288585861a614fd90` |
| `three/loaders/STLLoader.js` | `319e88198321782ea1beb1f9d916e6c1a00489e894925b1aa01baba3155bec35` |
| `three/three.core.js` | `613e370f76638fdef83926642bf256dc9615684922de1ce1f63a8583e5d78578` |
| `three/three.module.js` | `104f56145899722094556490d787aae0617cc2fc3382f31df02d724ea1aee341` |
| `three/utils/BufferGeometryUtils.js` | `1c65f27ba43725dfb8088769bad9ac79d4e802e06e176411d38eec5da49fd90d` |
| `three/utils/SkeletonUtils.js` | `6ed06893a413aea61b6031867cb145a2e6f79b92a4f70f5cb24b403c262e9308` |

## The one change
The loaders, utils and controls of `examples/jsm` import the bare name `from 'three';`, which a browser resolves only with an
import map (an inline script, refused by the CSP). In each of these files that one specifier became a relative path:
`from 'three';` -> `from '../three.module.js';` (`loaders/GLTFLoader.js`, `loaders/OBJLoader.js`, `loaders/STLLoader.js`,
`utils/BufferGeometryUtils.js`, `utils/SkeletonUtils.js`, `controls/OrbitControls.js`). Nothing else differs from the tarball.
`three.module.js` imports `./three.core.js`, so both stay side by side.

## What is not vendored (and what it costs)
- PDF.js `cmaps/` (CJK fonts that a PDF does not embed show with a fallback), `wasm/` (JBIG2 and JPEG 2000 images: the
  `wasm-unsafe-eval` that a WebAssembly module needs is not in the CSP, and PDF.js falls back to its JavaScript decoders or skips
  the image), the scripting sandbox (`pdf.sandbox`) and the viewer UI (`web/`): the app draws pages on a canvas itself.
- three.js `WebGPU` builds, `three.tsl.js`, every other loader and effect.

## How 4.E uses them under the CSP (`script-src 'self'`, no `eval`, no inline script)
- Both are ES modules: `import("/vendor/three/three.module.js")`, `import("/vendor/three/loaders/GLTFLoader.js")`...
  (`type="module"` scripts and dynamic `import()` of a same-origin URL are allowed by `script-src 'self'`).
- PDF.js: `import * as pdfjs from "/vendor/pdfjs/pdf.min.mjs"`, then `pdfjs.GlobalWorkerOptions.workerSrc = "/vendor/pdfjs/pdf.worker.min.mjs"`
  (a same-origin worker file, no `Blob` worker), and pass `{standardFontDataUrl: "/vendor/pdfjs/standard_fonts/", useWorkerFetch: false, disableFontFace: false}`
  to `getDocument` (this version has no `eval` or `new Function` in its code: the options only point it at the font files).
- Give the viewer the bytes of `GET /api/v1/b/{b}/blobs/{id}` (`fetch`, then an `ArrayBuffer`): never a `data:` or a cross-origin URL.
- The decoded pages and meshes live in the page, out of reach of xnote's zeroing: the reload on lock is the mitigation.

## noble (server mode: pairing and end-to-end encryption in the page)

| Library | Version | License | Source (release asset, unchanged) | SHA-256 |
|---|---|---|---|---|
| noble-curves | 1.9.7 | MIT (`noble/LICENSE-curves`) | https://github.com/paulmillr/noble-curves/releases/download/1.9.7/noble-curves.js | `7b61d17b926c59f0a25fde8cea36a1e399b217786d6a8e4e6e00e5033cc7a48e` |
| noble-ciphers | 1.3.0 | MIT (`noble/LICENSE-ciphers`) | https://github.com/paulmillr/noble-ciphers/releases/download/1.3.0/noble-ciphers.js | `c12a82647dfacb28a4e544e8c3b3dbe50c387efea13aa9a139fb3da40d92aabe` |

| File | SHA-256 |
|---|---|
| `noble/LICENSE-ciphers` | `f36671a5487c9c5050efacb58011c37c24c55a889803cb036cf9d9a6347c1e2d` |
| `noble/LICENSE-curves` | `4f221aee6e072336700c408c68ab3b96a3fc09f6aebe6f48f1bd99e5ef13faec` |
| `noble/noble-ciphers.js` | `c12a82647dfacb28a4e544e8c3b3dbe50c387efea13aa9a139fb3da40d92aabe` |
| `noble/noble-curves.js` | `7b61d17b926c59f0a25fde8cea36a1e399b217786d6a8e4e6e00e5033cc7a48e` |

## Update
Download the new tarball into an empty folder, unpack it, copy the same files, redo the one change, recompute the table
(`web/tests/vendor.test.js` fails until this page and the files agree), and update `THIRD_PARTY_NOTICES.md` through the release task.
