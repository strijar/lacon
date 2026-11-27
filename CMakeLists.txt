cmake_minimum_required(VERSION 3.16)
project(lacon LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(lacon STATIC
    src/core/object.cpp
    src/core/event.cpp
    src/core/area.cpp
    src/core/color.cpp
    src/core/math.cpp
    src/core/style.cpp
    src/core/object_style.cpp
    src/core/object_draw.cpp
    src/display/display.cpp
    src/draw/draw_buffer.cpp
    src/draw/draw.cpp
    src/draw/draw_sw.cpp
)
target_include_directories(lacon PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(lacon PUBLIC -fno-exceptions -fno-rtti)
target_compile_options(lacon PRIVATE -Wall -Wextra -Wpedantic)

add_executable(object_tree examples/object_tree/main.cpp)
target_link_libraries(object_tree PRIVATE lacon)
target_compile_options(object_tree PRIVATE -Wall -Wextra -Wpedantic)

add_executable(events examples/events/main.cpp)
target_link_libraries(events PRIVATE lacon)
target_compile_options(events PRIVATE -Wall -Wextra -Wpedantic)

add_executable(foundation examples/foundation/main.cpp)
target_link_libraries(foundation PRIVATE lacon)
target_compile_options(foundation PRIVATE -Wall -Wextra -Wpedantic)

add_executable(styles examples/styles/main.cpp)
target_link_libraries(styles PRIVATE lacon)
target_compile_options(styles PRIVATE -Wall -Wextra -Wpedantic)

add_executable(draw_buffer examples/draw_buffer/main.cpp)
target_link_libraries(draw_buffer PRIVATE lacon)
target_compile_options(draw_buffer PRIVATE -Wall -Wextra -Wpedantic)

add_executable(draw examples/draw/main.cpp)
target_link_libraries(draw PRIVATE lacon)
target_compile_options(draw PRIVATE -Wall -Wextra -Wpedantic)

add_executable(display examples/display/main.cpp)
target_link_libraries(display PRIVATE lacon)
target_compile_options(display PRIVATE -Wall -Wextra -Wpedantic)
