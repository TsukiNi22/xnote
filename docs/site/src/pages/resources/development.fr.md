+++
title = "Développement"
summary = "Modes de build, tests, build Windows, organisation des sources, workflows et sortie d'une version."
keywords = "développement build make debug asan optimized tests ctest gtest windows mingw wine sources organisation hook xstyle workflows release tag pré-version version changelog doc site"
+++

## Build {#build}

```bash "Terminal"
make                                                 # configure & compile dans build/ (./xnote à la racine)
make debug                                           # build Debug (-g -ggdb3)
make asan                                            # build AddressSanitizer
make optimized                                       # build Optimized
make release                                         # builds Debug, Asan & Optimized
make package                                         # paquets RPM / DEB / Arch de chaque variante
cmake --build build --target get_unregistered_files  # fichiers .cpp absents de SRC / SRC_SHARED
```

> [!NOTE]
> Chaque nouveau `.cpp` va dans `SRC` (exécutable seulement) ou `SRC_SHARED` (exécutable et tests) du `CMakeLists.txt`.

## Tests {#tests}

```bash "Terminal"
make tests                                # Debug + BUILD_TESTS=ON, puis ctest
./unit_tests                              # le binaire GoogleTest, à la racine
```

## Windows {#windows}

Compilé en croisé depuis Linux avec MinGW-w64 (`mingw64-gcc-c++ mingw64-libutils` sur Fedora) :

```bash "Terminal"
scripts/deps.sh all
cmake -S . -B build -DCMAKE_BUILD_TYPE=Optimized -DXNOTE_STATIC_DEPS=ON && cmake --build build --target xnote --parallel 2   # Linux ./xnote
cmake -S . -B build-windows -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain/mingw-w64.cmake -DCMAKE_BUILD_TYPE=Optimized -DXNOTE_STATIC_DEPS=ON -DXNOTE_PAYLOAD="$PWD/xnote"
cmake --build build-windows --target xnote --parallel 2   # ./xnote.exe à la racine
WINEPATH=/usr/x86_64-w64-mingw32/sys-root/mingw/bin wine ./xnote.exe --help
scripts/bundle_windows.sh --build build-windows --payload xnote   # dist/xnote-windows-x64.zip, --installer for the setup
```

Les paquets Windows demandent `WebView2Loader.dll` : la configuration télécharge le paquet NuGet `Microsoft.Web.WebView2` épinglé (réseau, SHA-256 vérifié) ; `-DXNOTE_WEBVIEW2_LOADER=<chemin>` utilise une copie locale.

## Sources {#layout}

| Chemin | Contenu |
|---|---|
| `src/xnote/` | sources par module : `core` (`App`, ligne de commande, boucle), `storage`, `server`, `api`, `notebook`, `ui`, `window` |
| `include/xnote/` | en-têtes ; `exception/` est généré depuis `cmake/config/exceptions/` |
| `tests/xnote/` | tests unitaires (GoogleTest), un dossier par module |
| `web/` | l'interface : `js/core/<domaine>/`, `js/views/<mode>/<domaine>/`, tests node dans `tests/<mode>/` |
| `cmake/` | codes d'exception, paquets (CPack, Arch), toolchain MinGW-w64 |
| `docs/site/` | sources de ce site (Markdown + `gen/`) |

## Hook de pre-commit {#hook}

`.githooks/pre-commit` vérifie les lignes indexées avec [xstyle](https://github.com/TsukiNi22/xstyle) : un problème `major` refuse le commit, un `minor` donne un avertissement ; sans xstyle il avertit seulement. Un nouveau clone l'active avec `git config core.hooksPath .githooks` ; `git commit --no-verify` (ou `XSTYLE_HOOK=0`) le saute une fois.

## Ce site {#docs}

```bash "Terminal"
python3 ~/.claude/skills/better-html-doc/scripts/build_site.py --site docs/site --out docs
```

Les pages sont écrites dans `docs/` et publiées sur `gh-pages` par `Docs - Pages (CD)` au push suivant. `docs/graph.html` se met à jour tout seul depuis le dépôt.

## Workflows et versions {#workflows}

| Workflow | Fait |
|---|---|
| `Dispatch (CI/CD)` | à chaque push de `main` ou d'un tag `v*` (pas `*.md` / `*.txt` / `docs/` seuls, un changement de `CMakeLists.txt` ou `cmake/` compte toujours) : décide ce qui tourne |
| `Lint (CI)` | `shellcheck`, `actionlint` et `xstyle` à chaque push de `main` |
| `Unit Tests (CI)` | Linux Debug puis AddressSanitizer, Windows sous `wine` : toujours en premier |
| `Build (CI)` | vérification du build (Linux et Windows) quand aucun paquet n'est construit |
| `Build - Packages (CI/CD)` | paquets RPM / DEB / Arch (+ `mingw64-`), signés et publiés sur `gh-pages` |
| `Release - GitHub (CD)` | la release GitHub d'un tag stable, depuis sa section de `CHANGELOG.md`, paquets joints |
| `Docs - Pages (CD)` | copie `docs/` sur `gh-pages` |

La version est celle de `project(... VERSION X.Y.Z)` dans le `CMakeLists.txt` ; un tag dont la version diffère est refusé. Un tag `vX.Y.Z` (sa section `## vX.Y.Z - date` doit exister dans `CHANGELOG.md`) construit les paquets stables et la release ; un tag `vX.Y.Z-<suffixe>` ou un commit avec `[build]` les paquets `-pre` ; `[ignore]` saute la CI.
