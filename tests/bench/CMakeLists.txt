# Search benchmark of M5 (task 5.B): xnote_bench, an opt-in target (-DBUILD_BENCH=ON), never part of ctest
# Run: ./xnote_bench [--records 100000] [--runs 30] [--out file.md] (Optimized build, alone, after free -h)

# =========================
# Target
# =========================
set(BENCH_TARGET xnote_bench)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}) # TARGET destination

# =========================
# Sources
# =========================
set(SRC_BENCH_PROJECT "")
if(NOT XNOTE_PACKAGE_LIB)
    set(SRC_BENCH_PROJECT ${SRC_SHARED})
    list(TRANSFORM SRC_BENCH_PROJECT PREPEND ${CMAKE_SOURCE_DIR}/)
endif()
add_executable(${BENCH_TARGET} Bench.cpp ${SRC_BENCH_PROJECT})

# =========================
# Dependencies
# =========================
target_include_directories(${BENCH_TARGET} PRIVATE ${CMAKE_SOURCE_DIR}/include/ ${GENERATED_EXCEPTION_DIR})
target_link_libraries(${BENCH_TARGET} PRIVATE utils::utils)
if(XNOTE_PACKAGE_LIB)
    target_link_libraries(${BENCH_TARGET} PRIVATE ${TARGET_LIB})
endif()
add_dependencies(${BENCH_TARGET} generated_external_exception_header)
foreach(dep ${XNOTE_DEPS})
    target_link_libraries(${BENCH_TARGET} PRIVATE xnote::${dep})
endforeach()
target_compile_definitions(${BENCH_TARGET} PRIVATE XNOTE_VERSION="${PROJECT_VERSION}")

# =========================
# Modes
# =========================
target_compile_options(${BENCH_TARGET} PRIVATE
    $<$<CONFIG:Debug>:-g -ggdb3>
    $<$<CONFIG:Optimized>:-O3 -ffast-math -funroll-loops -pipe -DNDEBUG>
)
