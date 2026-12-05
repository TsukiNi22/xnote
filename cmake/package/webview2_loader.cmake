# WebView2Loader.dll (Microsoft.Web.WebView2, BSD-3-Clause) shipped beside xnote.exe: the window of Windows loads it from the folder
# of the executable (never the PATH). Fetched once, from the pinned NuGet package, and checked against its SHA-256: a different file
# is a configure error. XNOTE_WEBVIEW2_LOADER=<path> uses a local copy of the DLL instead (no network)
#   cmake -DXNOTE_WEBVIEW2_LOADER=/path/to/WebView2Loader.dll ...
# Sets XNOTE_WEBVIEW2_LOADER_FILE (the DLL to install)
set(XNOTE_WEBVIEW2_VERSION 1.0.4314.35)
set(XNOTE_WEBVIEW2_SHA256 90778deb1b77e36292828b4b5833c9255c27533f40e0ddd55891ae718944edc4)
set(XNOTE_WEBVIEW2_LOADER "" CACHE FILEPATH "A local WebView2Loader.dll (x64) to package instead of the one of the pinned NuGet package")

if(XNOTE_WEBVIEW2_LOADER)
    if(NOT EXISTS "${XNOTE_WEBVIEW2_LOADER}")
        message(FATAL_ERROR "XNOTE_WEBVIEW2_LOADER '${XNOTE_WEBVIEW2_LOADER}' does not exist")
    endif()
    set(XNOTE_WEBVIEW2_LOADER_FILE "${XNOTE_WEBVIEW2_LOADER}")
else()
    set(WEBVIEW2_DIR "${CMAKE_BINARY_DIR}/_webview2")
    set(WEBVIEW2_DLL "${WEBVIEW2_DIR}/runtimes/win-x64/native/WebView2Loader.dll")
    if(NOT EXISTS "${WEBVIEW2_DLL}")
        file(DOWNLOAD
            "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/${XNOTE_WEBVIEW2_VERSION}"
            "${WEBVIEW2_DIR}/webview2.nupkg"
            EXPECTED_HASH SHA256=${XNOTE_WEBVIEW2_SHA256}
            TLS_VERIFY ON
        )
        file(ARCHIVE_EXTRACT INPUT "${WEBVIEW2_DIR}/webview2.nupkg" DESTINATION "${WEBVIEW2_DIR}" PATTERNS "runtimes/win-x64/native/WebView2Loader.dll")
    endif()
    if(NOT EXISTS "${WEBVIEW2_DLL}")
        message(FATAL_ERROR "WebView2Loader.dll not found in the package Microsoft.Web.WebView2 ${XNOTE_WEBVIEW2_VERSION}")
    endif()
    set(XNOTE_WEBVIEW2_LOADER_FILE "${WEBVIEW2_DLL}")
endif()
