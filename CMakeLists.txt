cmake_minimum_required(VERSION 3.20)
project(orbitc VERSION 0.7.14 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Build the native runtime in an optimized configuration by default while
# preserving an explicit Debug choice from the developer.
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(ORBIT_ENABLE_IPO "Enable interprocedural optimization / link-time optimization" OFF)
if(ORBIT_ENABLE_IPO)
    include(CheckIPOSupported)
    check_ipo_supported(RESULT ORBIT_IPO_SUPPORTED OUTPUT ORBIT_IPO_ERROR)
    if(ORBIT_IPO_SUPPORTED)
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)
    else()
        message(WARNING "IPO/LTO is not supported by this toolchain: ${ORBIT_IPO_ERROR}")
    endif()
endif()

# The application/runtime needs SDL3. Compiler-core tests can be configured
# without SDL by setting ORBIT_BUILD_FULL_RUNTIME=OFF.
option(ORBIT_BUILD_FULL_RUNTIME "Build orbitc, graphics, and the SDL-linked integration test" ON)

add_library(orbit_app_engine STATIC
    src/app_engine.cpp
)
add_library(ORBIT::APP_ENGINE ALIAS orbit_app_engine)
target_include_directories(orbit_app_engine PUBLIC include)
target_compile_features(orbit_app_engine PUBLIC cxx_std_20)

if(ORBIT_BUILD_FULL_RUNTIME)
    # Prefer an SDL3 package already installed in the toolchain. If it is absent,
    # fetch the pinned official SDL3 release and build it as part of this project.
    find_package(SDL3 CONFIG QUIET)
    if(NOT SDL3_FOUND)
        include(FetchContent)
        set(SDL_SHARED OFF CACHE BOOL "" FORCE)
        set(SDL_STATIC ON CACHE BOOL "" FORCE)
        set(SDL_TESTS OFF CACHE BOOL "" FORCE)
        set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
        set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)

        FetchContent_Declare(SDL3
            URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.18/SDL3-3.4.18.tar.gz
            URL_HASH SHA256=9c75cf16330322c217dedd2e0609f1124f1b54b8633e763467b4684d0f4334a3
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        )
        FetchContent_MakeAvailable(SDL3)
    endif()

    if(TARGET SDL3::SDL3)
        set(ORBIT_SDL_TARGET SDL3::SDL3)
    elseif(TARGET SDL3::SDL3-static)
        set(ORBIT_SDL_TARGET SDL3::SDL3-static)
    else()
        message(FATAL_ERROR "SDL3 was found/built but no supported SDL3 target exists")
    endif()

    # ORBIT GRAPHICS 0.2 (uses the same SDL3 target as ORBIT LANG)
    add_library(orbit_graphics STATIC
        libs/ORBIT_GRAPHICS/src/og.cpp
    )
    add_library(OG::OG ALIAS orbit_graphics)
    target_include_directories(orbit_graphics PUBLIC libs/ORBIT_GRAPHICS/include)
    target_link_libraries(orbit_graphics PUBLIC ${ORBIT_SDL_TARGET})
    target_compile_features(orbit_graphics PUBLIC cxx_std_20)

    set(ORBIT_CORE_SOURCES
        src/lexer.cpp
        src/parser.cpp
        src/ast.cpp
        src/formatter.cpp
        src/diagnostic.cpp
        src/module_loader.cpp
        src/ir/ir.cpp
        src/ir/interpreter.cpp
        src/ir/lowering.cpp
        src/ir/optimizer.cpp
        src/ir/analysis.cpp
        src/backend/target.cpp
        src/backend/readiness.cpp
        src/backend/machine_ir.cpp
        src/semantic.cpp
        src/runtime.cpp
        src/asset_engine.cpp
        src/olje.cpp
        src/http.cpp
        src/graphics.cpp
    )

    add_executable(orbitc src/main.cpp src/terminal/terminal.cpp ${ORBIT_CORE_SOURCES})
    target_include_directories(orbitc PRIVATE include)
    target_compile_definitions(orbitc PRIVATE ORBIT_BUILD_FULL_RUNTIME=1)
    target_link_libraries(orbitc PRIVATE orbit_graphics orbit_app_engine)
    if(WIN32)
        target_link_libraries(orbitc PRIVATE winhttp)
    endif()

    if(MSVC)
        target_compile_options(orbitc PRIVATE /W4 /permissive-)
        target_compile_options(orbit_graphics PRIVATE /W4 /permissive-)
    else()
        target_compile_options(orbitc PRIVATE -Wall -Wextra -Wpedantic)
        target_compile_options(orbit_graphics PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

if(MSVC)
    target_compile_options(orbit_app_engine PRIVATE /W4 /permissive-)
else()
    target_compile_options(orbit_app_engine PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()
if(ORBIT_BUILD_FULL_RUNTIME)
    add_executable(orbit_tests tests/tests.cpp src/terminal/terminal.cpp ${ORBIT_CORE_SOURCES})
    target_include_directories(orbit_tests PRIVATE include)
    target_link_libraries(orbit_tests PRIVATE orbit_graphics orbit_app_engine)
    if(WIN32)
        target_link_libraries(orbit_tests PRIVATE winhttp)
    endif()
    add_test(NAME orbit_tests COMMAND orbit_tests)
else()
    # SDL-free compiler executable for IR/backend development and CLI validation.
    # Graphics APIs are linked to test stubs; graphics functionality is disabled.
    set(ORBIT_CORE_SOURCES
        src/lexer.cpp
        src/parser.cpp
        src/ast.cpp
        src/formatter.cpp
        src/diagnostic.cpp
        src/module_loader.cpp
        src/ir/ir.cpp
        src/ir/interpreter.cpp
        src/ir/lowering.cpp
        src/ir/optimizer.cpp
        src/ir/analysis.cpp
        src/backend/target.cpp
        src/backend/readiness.cpp
        src/backend/machine_ir.cpp
        src/semantic.cpp
        src/runtime.cpp
        src/asset_engine.cpp
        src/olje.cpp
        src/http.cpp
    )
    add_executable(orbitc
        src/main.cpp
        src/terminal/terminal.cpp
        tests/graphics_stub.cpp
        tests/og_stub.cpp
        ${ORBIT_CORE_SOURCES}
    )
    target_include_directories(orbitc PRIVATE include libs/ORBIT_GRAPHICS/include)
    target_link_libraries(orbitc PRIVATE orbit_app_engine)
    if(WIN32)
        target_link_libraries(orbitc PRIVATE winhttp)
    endif()
    if(MSVC)
        target_compile_options(orbitc PRIVATE /W4 /permissive-)
    else()
        target_compile_options(orbitc PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

add_executable(orbit_rev10_tests tests/rev10_tests.cpp src/lexer.cpp src/parser.cpp src/ast.cpp src/formatter.cpp src/diagnostic.cpp src/module_loader.cpp)
target_include_directories(orbit_rev10_tests PRIVATE include)
add_test(NAME orbit_rev10_tests COMMAND orbit_rev10_tests)

# ORBIT APP ENGINE tests are intentionally SDL-independent.
add_executable(orbit_app_engine_tests
    tests/app_engine_tests.cpp
    src/app_engine.cpp
)
target_include_directories(orbit_app_engine_tests PRIVATE include)
add_test(NAME orbit_app_engine_tests COMMAND orbit_app_engine_tests)

# ORBIT ASSET ENGINE tests are SDL-independent.
add_executable(orbit_asset_engine_tests
    tests/asset_engine_tests.cpp
    src/asset_engine.cpp
)
target_include_directories(orbit_asset_engine_tests PRIVATE include)
add_test(NAME orbit_asset_engine_tests COMMAND orbit_asset_engine_tests)

# ORBIT IR 0.2 is an independent, SDL-free compiler core.
add_executable(orbit_ir_tests tests/ir/ir_tests.cpp src/ir/ir.cpp)
target_include_directories(orbit_ir_tests PRIVATE include)
add_test(NAME orbit_ir_tests COMMAND orbit_ir_tests)

# ORBIT IR runtime execution tests are SDL-independent.
add_executable(orbit_ir_runtime_tests tests/ir/interpreter_tests.cpp src/ir/ir.cpp src/ir/interpreter.cpp src/asset_engine.cpp src/olje.cpp src/http.cpp)
target_include_directories(orbit_ir_runtime_tests PRIVATE include)
add_test(NAME orbit_ir_runtime_tests COMMAND orbit_ir_runtime_tests)

# REV8: Asset Engine source calls must lower and execute in the independent IR runtime.
# REV9.1/REV9.2: source-runtime parity built-ins are covered by independent IR regressions.
add_test(NAME orbit_ir_asset_engine_lowering
    COMMAND $<TARGET_FILE:orbitc> ir ${CMAKE_CURRENT_SOURCE_DIR}/examples/asset_engine_012.orb)
add_test(NAME orbit_ir_asset_mesh_edit_runtime
    COMMAND $<TARGET_FILE:orbitc> run-ir ${CMAKE_CURRENT_SOURCE_DIR}/examples/asset_mesh_edit_012.orb)
add_test(NAME orbit_ir_asset_lifecycle_runtime
    COMMAND $<TARGET_FILE:orbitc> run-ir ${CMAKE_CURRENT_SOURCE_DIR}/examples/asset_ir_runtime.orb)
add_test(NAME orbit_ir_runtime_parity
    COMMAND $<TARGET_FILE:orbitc> run-ir ${CMAKE_CURRENT_SOURCE_DIR}/examples/rev9_runtime_parity.orb)
add_test(NAME orbit_ir_runtime_parity_rev9_2
    COMMAND $<TARGET_FILE:orbitc> run-ir ${CMAKE_CURRENT_SOURCE_DIR}/examples/rev9_2_runtime_parity.orb)
add_test(NAME orbit_olje_ir_runtime COMMAND $<TARGET_FILE:orbitc> run-ir ${CMAKE_CURRENT_SOURCE_DIR}/examples/olje_rev9_3.orb)
add_test(NAME orbit_olje_source_runtime COMMAND $<TARGET_FILE:orbitc> run ${CMAKE_CURRENT_SOURCE_DIR}/examples/olje_rev9_3.orb)
add_test(NAME orbit_ir_profiler_resources COMMAND $<TARGET_FILE:orbitc> run-ir ${CMAKE_CURRENT_SOURCE_DIR}/examples/ir_profiler_resources_rev9_3.orb)
add_test(NAME orbit_ir_profile_cli COMMAND $<TARGET_FILE:orbitc> run-ir ${CMAKE_CURRENT_SOURCE_DIR}/examples/ir_profile_benchmark_rev9_4_2.orb --profile)
add_test(NAME orbit_http_ir_lowering COMMAND $<TARGET_FILE:orbitc> ir ${CMAKE_CURRENT_SOURCE_DIR}/examples/http_ir_contract_rev9_3.orb)
add_test(NAME orbit_machine_call_lowering COMMAND $<TARGET_FILE:orbitc> machine-ir ${CMAKE_CURRENT_SOURCE_DIR}/examples/machine_calls_rev9_3.orb x86_64-windows-gnu)
add_test(NAME orbit_runtime_parity_suite COMMAND ${CMAKE_COMMAND} -DORBITC=$<TARGET_FILE:orbitc> -DROOT=${CMAKE_CURRENT_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_parity_suite.cmake)

# OLJE JSON parser/serializer unit tests.
add_executable(orbit_olje_tests tests/olje_tests.cpp src/olje.cpp)
target_include_directories(orbit_olje_tests PRIVATE include)
add_test(NAME orbit_olje_tests COMMAND orbit_olje_tests)

# ORBIT IR optimizer tests are SDL-independent.
add_executable(orbit_ir_optimizer_tests tests/ir/optimizer_tests.cpp src/ir/ir.cpp src/ir/optimizer.cpp)
target_include_directories(orbit_ir_optimizer_tests PRIVATE include)
add_test(NAME orbit_ir_optimizer_tests COMMAND orbit_ir_optimizer_tests)


# ORBIT SSA analysis and alloca-promotion tests are SDL-independent.
add_executable(orbit_ir_ssa_tests
    tests/ir/ssa_tests.cpp
    src/lexer.cpp src/parser.cpp src/ast.cpp src/diagnostic.cpp src/semantic.cpp
    src/ir/ir.cpp src/ir/lowering.cpp src/ir/analysis.cpp
)
target_include_directories(orbit_ir_ssa_tests PRIVATE include)
target_compile_definitions(orbit_ir_ssa_tests PRIVATE ORBIT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_test(NAME orbit_ir_ssa_tests COMMAND orbit_ir_ssa_tests)


# ORBIT backend target/ABI description and scalar readiness contract (SDL-independent).
add_executable(orbit_backend_tests
    tests/backend/backend_tests.cpp
    src/backend/target.cpp
    src/backend/readiness.cpp
    src/backend/machine_ir.cpp
    src/ir/ir.cpp
)
target_include_directories(orbit_backend_tests PRIVATE include)
add_test(NAME orbit_backend_tests COMMAND orbit_backend_tests)

# Machine IR lowering, PHI elimination, edge splitting and liveness.
add_executable(orbit_machine_ir_tests
    tests/backend/machine_ir_tests.cpp
    src/backend/machine_ir.cpp
    src/backend/target.cpp
    src/ir/ir.cpp
)
target_include_directories(orbit_machine_ir_tests PRIVATE include)
add_test(NAME orbit_machine_ir_tests COMMAND orbit_machine_ir_tests)

# ORBIT INPUT edge-state tests are independent of SDL.
add_executable(orbit_input_state_tests tests/input_state_tests.cpp)
target_include_directories(orbit_input_state_tests PRIVATE include)
add_test(NAME orbit_input_state_tests COMMAND orbit_input_state_tests)

# The test suite uses assert(); keep assertions enabled even for Release builds.
if(MSVC)
    if(ORBIT_BUILD_FULL_RUNTIME)
        target_compile_options(orbit_tests PRIVATE /UNDEBUG)
    endif()
    target_compile_options(orbit_rev10_tests PRIVATE /UNDEBUG)
    target_compile_options(orbit_app_engine_tests PRIVATE /UNDEBUG)
    target_compile_options(orbit_asset_engine_tests PRIVATE /UNDEBUG)
    target_compile_options(orbit_ir_tests PRIVATE /UNDEBUG)
    target_compile_options(orbit_ir_optimizer_tests PRIVATE /UNDEBUG)
    target_compile_options(orbit_ir_ssa_tests PRIVATE /UNDEBUG)
    target_compile_options(orbit_backend_tests PRIVATE /UNDEBUG)
    target_compile_options(orbit_machine_ir_tests PRIVATE /UNDEBUG)
    target_compile_options(orbit_input_state_tests PRIVATE /UNDEBUG)
    target_compile_options(orbit_olje_tests PRIVATE /UNDEBUG)
else()
    if(ORBIT_BUILD_FULL_RUNTIME)
        target_compile_options(orbit_tests PRIVATE -UNDEBUG)
    endif()
    target_compile_options(orbit_rev10_tests PRIVATE -UNDEBUG)
    target_compile_options(orbit_app_engine_tests PRIVATE -UNDEBUG)
    target_compile_options(orbit_asset_engine_tests PRIVATE -UNDEBUG)
    target_compile_options(orbit_ir_tests PRIVATE -UNDEBUG)
    target_compile_options(orbit_ir_optimizer_tests PRIVATE -UNDEBUG)
    target_compile_options(orbit_ir_ssa_tests PRIVATE -UNDEBUG)
    target_compile_options(orbit_backend_tests PRIVATE -UNDEBUG)
    target_compile_options(orbit_machine_ir_tests PRIVATE -UNDEBUG)
    target_compile_options(orbit_input_state_tests PRIVATE -UNDEBUG)
    target_compile_options(orbit_olje_tests PRIVATE -UNDEBUG)
endif()

# Optional coverage-guided lexer/parser fuzzing. Configure with Clang and
# -DORBIT_BUILD_FUZZERS=ON; this target is deliberately excluded from normal builds.
option(ORBIT_BUILD_FUZZERS "Build the optional libFuzzer lexer/parser target (Clang only)" OFF)
if(ORBIT_BUILD_FUZZERS)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "ORBIT_BUILD_FUZZERS requires Clang with libFuzzer support")
    endif()
    add_executable(orbit_lexer_parser_fuzz
        tests/fuzz/lexer_parser_fuzz.cpp
        src/lexer.cpp
        src/parser.cpp
        src/diagnostic.cpp
        src/semantic.cpp
    )
    target_include_directories(orbit_lexer_parser_fuzz PRIVATE include)
    target_compile_options(orbit_lexer_parser_fuzz PRIVATE -O1 -g -fno-omit-frame-pointer -fsanitize=fuzzer,address,undefined)
    target_link_options(orbit_lexer_parser_fuzz PRIVATE -fsanitize=fuzzer,address,undefined)
endif()

# ORBIT AST-to-IR lowering foundation, expanded in REV14.1 (SDL-independent).
add_executable(orbit_ir_lowering_tests
    tests/ir/lowering_tests.cpp
    src/lexer.cpp
    src/parser.cpp
    src/ast.cpp
    src/diagnostic.cpp
    src/semantic.cpp
    src/ir/ir.cpp
    src/ir/lowering.cpp
    src/ir/optimizer.cpp
)
target_include_directories(orbit_ir_lowering_tests PRIVATE include)
target_compile_definitions(orbit_ir_lowering_tests PRIVATE ORBIT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_test(NAME orbit_ir_lowering_tests COMMAND orbit_ir_lowering_tests)
if(MSVC)
    target_compile_options(orbit_ir_lowering_tests PRIVATE /W4 /permissive- /UNDEBUG)
else()
    target_compile_options(orbit_ir_lowering_tests PRIVATE -Wall -Wextra -Wpedantic -UNDEBUG)
endif()

# Language feature regression tests run the interpreter without requiring SDL3.
add_executable(orbit_language_features_tests
    tests/language_features_tests.cpp
    tests/graphics_stub.cpp
    tests/og_stub.cpp
    src/lexer.cpp
    src/parser.cpp
    src/diagnostic.cpp
    src/semantic.cpp
    src/runtime.cpp
    src/asset_engine.cpp
    src/olje.cpp
)
target_include_directories(orbit_language_features_tests PRIVATE include libs/ORBIT_GRAPHICS/include)
target_compile_definitions(orbit_language_features_tests PRIVATE ORBIT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
if(WIN32)
    # runtime.cpp and the IR HTTP intrinsic use WinHTTP for localhost integration.
    target_link_libraries(orbit_language_features_tests PRIVATE winhttp)
    target_link_libraries(orbit_ir_runtime_tests PRIVATE winhttp)
endif()
add_test(NAME orbit_language_features_tests COMMAND orbit_language_features_tests)
if(MSVC)
    target_compile_options(orbit_language_features_tests PRIVATE /W4 /permissive- /UNDEBUG)
else()
    target_compile_options(orbit_language_features_tests PRIVATE -Wall -Wextra -Wpedantic -Wno-unused-parameter -UNDEBUG)
endif()
