# pugixml 1.16 (third_party/pugixml, MIT): XML of the KeePass files, GraphML and GEXF
add_library(xnote_pugixml STATIC
    ${CMAKE_SOURCE_DIR}/third_party/pugixml/pugixml.cpp
)
add_library(xnote::pugixml ALIAS xnote_pugixml)
target_include_directories(xnote_pugixml SYSTEM PUBLIC ${CMAKE_SOURCE_DIR}/third_party/pugixml)
target_compile_options(xnote_pugixml PRIVATE
    -w # third-party code: no warning
    -g0
    -O2
)
