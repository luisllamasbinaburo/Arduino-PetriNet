cmake_minimum_required(VERSION 3.10)
project(PetriNetSimulator CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(petri_sim main.cpp ../../src/PetriNetLib.cpp)
target_include_directories(petri_sim PRIVATE ../../src)
if(MSVC)
  target_compile_definitions(petri_sim PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
