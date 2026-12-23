# CMakeLists.txt - StringMosaic with CMake: the library `stringmosaic` (its public headers come with it), the tool `stringmosaic` and the tests.
#   cmake -B build && cmake --build build            the library and the tool (build/stringmosaic)
#   ctest --test-dir build                           the quick tests of the module (Python 3)
# A program adds the module with add_subdirectory(stringmosaic) or FetchContent and links it with  target_link_libraries(app stringmosaic)  (docs/INTEGRATION.md).
# Options: STRINGMOSAIC_TOOL and STRINGMOSAIC_TESTS (ON when this is the main project).
cmake_minimum_required(VERSION 3.21)
project(StringMosaic VERSION 0.18.0 LANGUAGES C)
option(STRINGMOSAIC_TOOL "build the command-line tool stringmosaic" ${PROJECT_IS_TOP_LEVEL})
option(STRINGMOSAIC_TESTS "the tests of the module (ctest; needs Python 3)" ${PROJECT_IS_TOP_LEVEL})
if(PROJECT_IS_TOP_LEVEL AND NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
find_package(Threads REQUIRED)

add_library(stringmosaic STATIC src/stringmosaic.c)
add_library(StringMosaic::stringmosaic ALIAS stringmosaic)
target_include_directories(stringmosaic PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
set_target_properties(stringmosaic PROPERTIES C_STANDARD 11 C_EXTENSIONS ON)
target_compile_options(stringmosaic PRIVATE -Wall -Wextra -falign-functions=64)   # (the speed of the hot loops does not change with where the other functions fall: Makefile)
target_link_libraries(stringmosaic PUBLIC Threads::Threads m)

if(STRINGMOSAIC_TOOL)
  add_executable(stringmosaic_tool src/stringmosaic_cli.c src/stringmosaic.c)   # its own copy of the module
  set_target_properties(stringmosaic_tool PROPERTIES OUTPUT_NAME stringmosaic C_STANDARD 11 C_EXTENSIONS ON)
  target_include_directories(stringmosaic_tool PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_compile_options(stringmosaic_tool PRIVATE -Wall -Wextra -falign-functions=64)
  target_link_libraries(stringmosaic_tool PRIVATE Threads::Threads m)
  if(WIN32)
    target_link_libraries(stringmosaic_tool PRIVATE shell32)
    target_link_options(stringmosaic_tool PRIVATE -Wl,--stack,8388608)   # the 8 MB of stack of Linux: the reading of a file recurses once per set of a chain of copies
  endif()
endif()

if(STRINGMOSAIC_TESTS AND STRINGMOSAIC_TOOL)
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_FOUND)
    enable_testing()
    add_test(NAME stringmosaic COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_tests.py quick --tool $<TARGET_FILE:stringmosaic_tool>)
  endif()
endif()
