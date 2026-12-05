# WebView2 SDK header (Windows)

- Source: NuGet package `Microsoft.Web.WebView2` 1.0.4314.35 (`build/native/include/WebView2.h`, unmodified)
- SHA-256 of the package: `90778deb1b77e36292828b4b5833c9255c27533f40e0ddd55891ae718944edc4`
- License: BSD-3-Clause (Microsoft), see `LICENSE`
- Used by: `src/xnote/window/windows/WebView2.cpp` (COM API called directly, header only: no static library).
  `WebView2Loader.dll` (same package, `runtimes/win-x64/native/`) is loaded at run time from the folder of `xnote.exe`.
- `EventToken.h`: the one file of xnote here (a 5-line shim of the Windows SDK header MinGW-w64 lacks)
