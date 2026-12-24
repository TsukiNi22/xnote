# Module graph (xnote::graph): node / edge data shared by the Profiler and Notebook graphs
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_GRAPH
    src/xnote/graph/Label.cpp
    src/xnote/graph/Model.cpp
    src/xnote/graph/RepositorySource.cpp
    src/xnote/graph/NotebookProvider.cpp
    src/xnote/graph/ProfilerProvider.cpp
    src/xnote/graph/EdgeProvider.cpp
    src/xnote/graph/GraphBuilder.cpp
)
