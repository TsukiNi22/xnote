"""""""""""""""""""""""""""""""""""""""""""""""""""""""""""""""

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  04/12/2026 by Tsukini

File Name:
##  embed_assets.py

File Description:
##  Pack the web UI (web/) for the binary: gzip, SHA-256 ETag and MIME type of each file,
##  one blob linked by .incbin (assets_pack.S) and its index (assets_index.cpp)
"""""""""""""""""""""""""""""""""""""""""""""""""""""""""""""""

##### Import #####
# Import that can't be in the try
from sys import exit, stderr

# Import that can be checked
try:
    from argparse import ArgumentParser, Namespace
    from fnmatch import fnmatch
    from hashlib import sha256
    from pathlib import Path
    import gzip
except ImportError as e:
    stderr.write(f"Import Error ({__file__}): {e}\n")
    exit(255)

# Check if the program is call and not imported
if __name__ != "__main__":
    stderr.write(f"The {__file__} can only be executed and not imported!\n")
    exit(255)

##### Const #####
OK: int = 0
KO: int = 1
DEFAULT_MIME: str = "application/octet-stream"
FORMATS: tuple[str, ...] = ("elf", "pe")
BLOB_SYMBOL: str = "xnote_ui_pack"
DEFAULT_EXCLUDE: tuple[str, ...] = ("tests/*", "*.md", ".*", "*/.*") # never served: node tests, docs, hidden files

# Types of the web UI, charset for the text ones (the pages are UTF-8)
MIME: dict[str, str] = {
    ".html": "text/html; charset=utf-8",
    ".htm": "text/html; charset=utf-8",
    ".css": "text/css; charset=utf-8",
    ".js": "text/javascript; charset=utf-8",
    ".mjs": "text/javascript; charset=utf-8",
    ".json": "application/json",
    ".map": "application/json",
    ".txt": "text/plain; charset=utf-8",
    ".svg": "image/svg+xml",
    ".png": "image/png",
    ".jpg": "image/jpeg",
    ".jpeg": "image/jpeg",
    ".gif": "image/gif",
    ".webp": "image/webp",
    ".ico": "image/x-icon",
    ".woff": "font/woff",
    ".woff2": "font/woff2",
    ".ttf": "font/ttf",
    ".otf": "font/otf",
    ".wasm": "application/wasm",
    ".pdf": "application/pdf",
    ".xml": "application/xml",
}

##### Tools #####
def parse_arguments() -> Namespace:
    parser = ArgumentParser(description="Pack the web UI for the binary")
    parser.add_argument("--web", required=True, type=Path, help="folder of the web UI")
    parser.add_argument("--out", required=True, type=Path, help="folder of the generated files")
    parser.add_argument("--format", required=True, choices=FORMATS, help="object format of the target: elf (Linux) or pe (Windows)")
    parser.add_argument("--exclude", action="append", default=[], help="glob of a path to leave out (relative to --web), repeatable")
    return parser.parse_args()

def cpp_string(value: str) -> str:
    return '"' + value.replace("\\", "\\\\").replace('"', '\\"') + '"'

def write_if_changed(path: Path, content: bytes) -> None:
    # An unchanged file keeps its date: no useless recompilation
    if path.exists() and path.read_bytes() == content: return
    path.write_bytes(content)

def list_files(web: Path, exclude: list[str]) -> list[Path]:
    files = []
    for file in sorted(web.rglob("*"), key=lambda found: found.relative_to(web).as_posix()): # byte order of the paths: the C++ side searches by bisection
        relative = file.relative_to(web).as_posix()
        if not file.is_file() or any(fnmatch(relative, pattern) for pattern in exclude): continue
        files.append(file)
    return files

##### Program #####
args = parse_arguments()
if not args.web.is_dir() or not (args.web / "index.html").is_file():
    stderr.write(f"The web folder '{args.web}' has no index.html\n")
    exit(KO)

# Gzip each file: no date and a fixed level, the same files give the same pack
blob = bytearray()
entries = []
digest = sha256()
for file in list_files(args.web, list(DEFAULT_EXCLUDE) + args.exclude):
    raw = file.read_bytes()
    packed = gzip.compress(raw, compresslevel=9, mtime=0)
    path = "/" + file.relative_to(args.web).as_posix()
    etag = sha256(raw).hexdigest()
    entries.append((path, MIME.get(file.suffix.lower(), DEFAULT_MIME), etag, len(blob), len(packed)))
    blob += packed
    digest.update(f"{path}:{etag}\n".encode())

args.out.mkdir(parents=True, exist_ok=True)
pack = args.out / "assets_pack.bin"
write_if_changed(pack, bytes(blob))

# Assembler: the blob in the read-only data. The digest in the file changes the cache key of ccache (it cannot see .incbin)
if args.format == "elf":
    section = '    .section .rodata\n'
    typed = f"    .type {BLOB_SYMBOL}, @object\n    .size {BLOB_SYMBOL}, {len(blob)}\n"
    stack = '    .section .note.GNU-stack,"",@progbits\n' # no executable stack
else:
    section = '    .section .rdata,"dr"\n'
    typed = ""
    stack = ""
assembler = (
    f"/* Generated by cmake/scripts/embed_assets.py: do not edit */\n"
    f"{section}"
    f"    .balign 16\n"
    f"    .ascii \"xnote-ui-pack-{digest.hexdigest()}\"\n"
    f"    .balign 16\n"
    f"    .globl {BLOB_SYMBOL}\n"
    f"{BLOB_SYMBOL}:\n"
    f"    .incbin {cpp_string(str(pack.resolve().as_posix()))}\n"
    f"    .byte 0\n"
    f"{typed}"
    f"{stack}"
)
write_if_changed(args.out / "assets_pack.S", assembler.encode())

# Index: one line by file
lines = "\n".join(f"    {{{cpp_string(path)}, {cpp_string(mime)}, {cpp_string(etag)}, {offset}u, {size}u}}," for path, mime, etag, offset, size in entries)
index = (
    "// Generated by cmake/scripts/embed_assets.py: do not edit\n"
    "#include \"xnote/ui/Pack.hpp\"\n"
    "\n"
    "const xnote::ui::PackEntry xnote::ui::pack_entries[] = {\n"
    f"{lines}\n"
    "    {nullptr, nullptr, nullptr, 0u, 0u}, // keeps the array non empty\n"
    "};\n"
    f"const std::size_t xnote::ui::pack_count = {len(entries)}u;\n"
)
write_if_changed(args.out / "assets_index.cpp", index.encode())

print(f"Embedded assets: {len(entries)} files, {len(blob)} bytes gzip")
exit(OK)
