# Module profiler (xnote::profiler): entities, relations, timeline, sources, answers, text rules
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_PROFILER
    src/xnote/profiler/date/Date.cpp
    src/xnote/profiler/record/Record.cpp
    src/xnote/profiler/answer/Dossier.cpp
    src/xnote/profiler/answer/Answer.cpp
    src/xnote/profiler/text/Engine.cpp
    src/xnote/profiler/text/Engine-correct.cpp
    src/xnote/profiler/text/Engine-style.cpp
    src/xnote/profiler/text/Request.cpp
)
