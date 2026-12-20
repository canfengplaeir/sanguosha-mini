cmake_minimum_required(VERSION 3.16)
project(sanguosha_mini VERSION 1.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(SGS_SANITIZE "Enable ASan/UBSan (GCC/Clang, Linux/macOS)" OFF)
option(SGS_MINGW_STATIC "Static-link MinGW runtime libraries on Windows" ON)

file(GLOB SGS_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
list(REMOVE_ITEM SGS_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp")

add_library(sgs_core STATIC ${SGS_SOURCES})
target_include_directories(sgs_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")

if(MSVC)
    target_compile_options(sgs_core PUBLIC /utf-8 /W4)
else()
    target_compile_options(sgs_core PUBLIC -Wall -Wextra -Wshadow)
endif()

if(SGS_SANITIZE AND NOT MSVC)
    target_compile_options(sgs_core PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer -g)
    target_link_options(sgs_core PUBLIC -fsanitize=address,undefined)
endif()

if(MINGW AND SGS_MINGW_STATIC)
    target_link_options(sgs_core PUBLIC -static)
endif()

add_executable(sgs src/main.cpp)
target_link_libraries(sgs PRIVATE sgs_core)

enable_testing()
add_executable(smoke_test tests/smoke_test.cpp)
target_link_libraries(smoke_test PRIVATE sgs_core)
add_test(NAME smoke_test COMMAND smoke_test)

add_executable(sgs_selftest
    tests/selftest.cpp
    tests/selftest_rules.cpp
    tests/selftest_rules_faq.cpp
    tests/selftest_identity.cpp
    tests/selftest_ai.cpp
    tests/selftest_audit.cpp
    tests/selftest_arch.cpp)
target_include_directories(sgs_selftest PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
target_link_libraries(sgs_selftest PRIVATE sgs_core)
add_test(NAME selftest_verify COMMAND sgs_selftest --verify)
add_test(NAME selftest_fuzz_ai
         COMMAND sgs_selftest --fuzz --games 5 --mode all --policy ai --seed 1
                 --out "${CMAKE_CURRENT_BINARY_DIR}/failures")
add_test(NAME selftest_fuzz_script
         COMMAND sgs_selftest --fuzz --games 5 --mode all --policy script --seed 1
                 --out "${CMAKE_CURRENT_BINARY_DIR}/failures")
