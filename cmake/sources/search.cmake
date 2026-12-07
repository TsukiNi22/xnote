# Module search (xnote::search): FTS5 index, tiers, c2dmp fuzzy, completion, trigrams, phonetic key
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_SEARCH
    src/xnote/search/Text.cpp
    src/xnote/search/Match.cpp
    src/xnote/search/Extract.cpp
    src/xnote/search/Functions.cpp
    src/xnote/search/Index.cpp
    src/xnote/search/Engine.cpp
    # completion, related items, palette recents, cross-base merge (5.B)
    src/xnote/search/complete/Complete.cpp
    src/xnote/search/complete/Similar.cpp
    src/xnote/search/complete/Recents.cpp
    src/xnote/search/complete/Merge.cpp
)
