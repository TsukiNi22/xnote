# Tests of the module ui (xnote::ui), from tests/ (no GLOB); its task adds each new test file here

# The root CMakeLists adds tests/ before it sets GENERATED_EXCEPTION_DIR: the tests would not find ExternalCode (UiWebDirInvalid...)
if(NOT GENERATED_EXCEPTION_DIR)
    set(GENERATED_EXCEPTION_DIR "${CMAKE_SOURCE_DIR}/include/xnote/exception")
endif()

set(TESTS_UI
    xnote/ui/Assets.cpp
    xnote/ui/Mime.cpp
)
