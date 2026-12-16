# examples/CMakeLists.txt - the examples as a program that uses StringMosaic from CMake: the module is a folder of the project (here the one above), added with
# add_subdirectory and linked with target_link_libraries. To build them:  cmake -S examples -B build-examples && cmake --build build-examples
cmake_minimum_required(VERSION 3.21)
project(stringmosaic_examples LANGUAGES C)
add_subdirectory(.. stringmosaic)
foreach(example minimal all_strings count units)
  add_executable(${example} ${example}.c)
  target_link_libraries(${example} stringmosaic)
endforeach()
