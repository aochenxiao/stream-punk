cmake_minimum_required(VERSION 3.20)
project(example-22-version-evolution LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(example-22-version-evolution main.cpp)

target_include_directories(example-22-version-evolution PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}   # 优先命中本示例的 custom_type.hpp
    ${CMAKE_SOURCE_DIR}/include
)
target_link_libraries(example-22-version-evolution PRIVATE doctest::doctest)