cmake_minimum_required(VERSION 3.16)
project(intent_native_core VERSION 1.0 LANGUAGES CXX)

add_executable(intent
    compiler/main.cpp
    compiler/lexer/lexer.cpp
    compiler/parser/parser.cpp
    compiler/runtime/runtime.cpp
)
target_include_directories(intent PRIVATE compiler/include)
target_compile_features(intent PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(intent PRIVATE /W4 /permissive-)
else()
    target_compile_options(intent PRIVATE -Wall -Wextra -pedantic)
endif()

enable_testing()
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME intent_tests
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/run_tests.py $<TARGET_FILE:intent>)
endif()
