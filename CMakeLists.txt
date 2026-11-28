cmake_minimum_required(VERSION 3.16)
project(lacon LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Freetype REQUIRED)
find_package(PNG 1.6 REQUIRED)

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
    src/draw/png.cpp
    src/draw/draw_buffer.cpp
    src/draw/draw.cpp
    src/draw/draw_sw.cpp
    src/draw/draw_label.cpp
    src/font/font.cpp
    src/widgets/label.cpp
    src/widgets/image.cpp
    src/widgets/button.cpp
    src/input/pointer_input.cpp
)
target_link_libraries(lacon PUBLIC Freetype::Freetype PNG::PNG)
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

option(LACON_BUILD_SDL_EXAMPLE "Build the SDL2 window driver and example" OFF)
if(LACON_BUILD_SDL_EXAMPLE)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2>=2.0.5)
    add_library(lacon_sdl STATIC
        src/drivers/sdl_window.cpp
        src/drivers/sdl_pointer_input.cpp
        src/drivers/sdl_event_loop.cpp
    )
    target_link_libraries(lacon_sdl PUBLIC lacon PkgConfig::SDL2)
    target_compile_options(lacon_sdl PRIVATE -Wall -Wextra -Wpedantic)

    add_executable(sdl_example examples/sdl/main.cpp)
    target_link_libraries(sdl_example PRIVATE lacon_sdl)
    target_compile_options(sdl_example PRIVATE -Wall -Wextra -Wpedantic)

    add_executable(button examples/button/main.cpp)
    target_link_libraries(button PRIVATE lacon_sdl)
    target_compile_options(button PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(label examples/label/main.cpp)
target_link_libraries(label PRIVATE lacon)
target_compile_options(label PRIVATE -Wall -Wextra -Wpedantic)

add_executable(image examples/image/main.cpp)
target_link_libraries(image PRIVATE lacon)
target_compile_options(image PRIVATE -Wall -Wextra -Wpedantic)

add_executable(png examples/png/main.cpp)
target_link_libraries(png PRIVATE lacon)
target_compile_options(png PRIVATE -Wall -Wextra -Wpedantic)
