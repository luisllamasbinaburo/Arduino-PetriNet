cmake_minimum_required(VERSION 3.10)
project(PetriNetTests CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(tests tests.cpp ../../src/PetriNetLib.cpp)
target_include_directories(tests PRIVATE ../../src)

enable_testing()
add_test(NAME tests COMMAND tests)
