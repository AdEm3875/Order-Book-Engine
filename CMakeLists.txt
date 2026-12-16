cmake_minimum_required(VERSION 3.16)
project(LimitOrderBook VERSION 2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CheckIPOSupported)
check_ipo_supported(RESULT ipo_supported OUTPUT ipo_error)
if(ipo_supported)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
endif()

add_library(order_book_lib
    src/OrderBook.cpp
)

target_include_directories(order_book_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

add_executable(order_book_cli  src/main.cpp)
add_executable(order_book_test tests/test_order_book.cpp)
add_executable(benchmark       src/benchmark.cpp)

target_link_libraries(order_book_cli  PRIVATE order_book_lib)
target_link_libraries(order_book_test PRIVATE order_book_lib)
target_link_libraries(benchmark       PRIVATE order_book_lib)

set(ALL_TARGETS order_book_lib order_book_cli order_book_test benchmark)
foreach(tgt IN LISTS ALL_TARGETS)
    if(MSVC)
        target_compile_options(${tgt} PRIVATE /W4 $<$<CONFIG:Release>:/O2 /Ob2 /Oi /Ot>)
    else()
        target_compile_options(${tgt} PRIVATE -Wall -Wextra -Wpedantic $<$<CONFIG:Release>:-O3>)
    endif()
endforeach()

enable_testing()
add_test(NAME OrderBookUnitTests COMMAND order_book_test)
