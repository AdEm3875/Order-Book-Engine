cmake_minimum_required(VERSION 3.16)
project(LimitOrderBook VERSION 1.0 LANGUAGES CXX)

# Require C++20 standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Enable Link-Time Optimization (LTO / LTCG) across library boundaries
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)

# 1. Define Core Library Target
add_library(order_book_lib
    src/OrderBook.cpp
)

target_include_directories(order_book_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# 2. Define Executable Targets FIRST
add_executable(order_book_test src/main.cpp)
target_link_libraries(order_book_test PRIVATE order_book_lib)

add_executable(benchmark src/benchmark.cpp)
target_link_libraries(benchmark PRIVATE order_book_lib)

# 3. Apply Compiler Optimization Flags AFTER targets exist
if(MSVC)
    target_compile_options(order_book_lib PRIVATE /O2 /Ob2 /Oi /Ot)
    target_compile_options(order_book_test PRIVATE /O2 /Ob2 /Oi /Ot)
    target_compile_options(benchmark PRIVATE /O2 /Ob2 /Oi /Ot)
else()
    target_compile_options(order_book_lib PRIVATE -O3)
    target_compile_options(order_book_test PRIVATE -O3)
    target_compile_options(benchmark PRIVATE -O3)
endif()