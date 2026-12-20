cmake_minimum_required(VERSION 3.18)
project(TrustBank VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()

# ---- Dependencies (pinned, fetched at configure time) -----------------------
# Crow is header-only. We use it with standalone Asio (no Boost needed).
# To build offline, point FETCHCONTENT_SOURCE_DIR_CROW / _ASIO / _ARGON2 at local copies.
FetchContent_Declare(crow
  URL https://github.com/CrowCpp/Crow/archive/refs/tags/v1.2.0.tar.gz
  URL_HASH SHA256=c80d0b23c6a20f8aa6fe776669dc8a9fb984046891d2f70bfc0539d16998164b
  SOURCE_SUBDIR _do_not_add_subdirectory)   # we only need the headers
FetchContent_Declare(asio
  URL https://github.com/chriskohlhoff/asio/archive/refs/tags/asio-1-30-2.tar.gz
  URL_HASH SHA256=755bd7f85a4b269c67ae0ea254907c078d408cce8e1a352ad2ed664d233780e8
  SOURCE_SUBDIR _do_not_add_subdirectory)
# Argon2 reference implementation (CC0 / Apache-2.0); it ships no CMake build, so we compile it here.
FetchContent_Declare(argon2
  URL https://github.com/P-H-C/phc-winner-argon2/archive/refs/tags/20190702.tar.gz
  URL_HASH SHA256=daf972a89577f8772602bf2eb38b6a3dd3d922bf5724d45e7f9589b5e830442c
  SOURCE_SUBDIR _do_not_add_subdirectory)
FetchContent_MakeAvailable(crow asio argon2)

find_package(Threads REQUIRED)
find_package(SQLite3 REQUIRED)

# Portable reference build (no SSE-specific opt.c, no worker threads: we use p=1 lanes).
add_library(argon2_ref STATIC
  ${argon2_SOURCE_DIR}/src/argon2.c
  ${argon2_SOURCE_DIR}/src/core.c
  ${argon2_SOURCE_DIR}/src/encoding.c
  ${argon2_SOURCE_DIR}/src/ref.c
  ${argon2_SOURCE_DIR}/src/blake2/blake2b.c)
target_include_directories(argon2_ref PUBLIC ${argon2_SOURCE_DIR}/include PRIVATE ${argon2_SOURCE_DIR}/src)
target_compile_definitions(argon2_ref PRIVATE ARGON2_NO_THREADS)
set_target_properties(argon2_ref PROPERTIES C_STANDARD 99 POSITION_INDEPENDENT_CODE ON)
if(NOT MSVC)
  target_compile_options(argon2_ref PRIVATE -w)
endif()

add_library(trustbank_deps INTERFACE)
target_include_directories(trustbank_deps SYSTEM INTERFACE
  ${crow_SOURCE_DIR}/include
  ${asio_SOURCE_DIR}/asio/include)
target_compile_definitions(trustbank_deps INTERFACE ASIO_STANDALONE)
target_link_libraries(trustbank_deps INTERFACE argon2_ref)
if(TARGET SQLite3::SQLite3)          # CMake >= 3.30 name
  target_link_libraries(trustbank_deps INTERFACE Threads::Threads SQLite3::SQLite3)
else()
  target_link_libraries(trustbank_deps INTERFACE Threads::Threads SQLite::SQLite3)
endif()
if(WIN32)
  target_compile_definitions(trustbank_deps INTERFACE _WIN32_WINNT=0x0601)
  target_link_libraries(trustbank_deps INTERFACE ws2_32 mswsock bcrypt)
endif()

# ---- Core library (everything except main.cpp) ------------------------------
file(GLOB_RECURSE TRUSTBANK_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)
list(REMOVE_ITEM TRUSTBANK_SOURCES ${CMAKE_SOURCE_DIR}/src/main.cpp)

add_library(trustbank_core STATIC ${TRUSTBANK_SOURCES})
target_include_directories(trustbank_core PUBLIC ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(trustbank_core PUBLIC trustbank_deps)
target_compile_definitions(trustbank_core PUBLIC TRUSTBANK_VERSION="${PROJECT_VERSION}")
if(MSVC)
  target_compile_options(trustbank_core PUBLIC /W4)
else()
  target_compile_options(trustbank_core PUBLIC -Wall -Wextra -Wpedantic)
endif()

add_executable(trustbank src/main.cpp)
target_link_libraries(trustbank PRIVATE trustbank_core)

# ---- Tests ------------------------------------------------------------------
enable_testing()
file(GLOB TRUSTBANK_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/*.cpp)
add_executable(trustbank_tests ${TRUSTBANK_TEST_SOURCES})
target_include_directories(trustbank_tests PRIVATE ${CMAKE_SOURCE_DIR}/tests)
target_link_libraries(trustbank_tests PRIVATE trustbank_core)
add_test(NAME unit_tests COMMAND trustbank_tests)
if(NOT WIN32)
  add_test(NAME smoke_http
    COMMAND ${CMAKE_SOURCE_DIR}/scripts/smoke_test.sh $<TARGET_FILE:trustbank> ${CMAKE_SOURCE_DIR})
endif()

# End-to-end API tests (need Python 3; skipped when it is not installed).
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_FOUND)
  add_test(NAME api_integration
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/integration/test_api.py
            $<TARGET_FILE:trustbank> ${CMAKE_SOURCE_DIR})
endif()
