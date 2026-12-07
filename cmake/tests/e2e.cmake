# End to end tests (tests/e2e): the real xnote binary started by the test binary, no module of its own (no GLOB)
# Not on Windows: the test starts the binary with posix_spawn (the other tests run the code under wine)
set(TESTS_E2E "")
if(NOT WIN32)
    set(TESTS_E2E
        e2e/Page.cpp
        e2e/Bases.cpp
        e2e/Install.cpp
        e2e/Wire.cpp
        e2e/M4.cpp
        e2e/Search.cpp
    )
endif()
