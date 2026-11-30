cmake_minimum_required(VERSION 3.16)
project(lacon LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(LACON_USE_FREETYPE "Enable loading scalable fonts through FreeType" ON)
option(LACON_USE_PNG "Enable PNG decoding through libpng" ON)

if(LACON_USE_FREETYPE)
    find_package(Freetype REQUIRED)
endif()
if(LACON_USE_PNG)
    find_package(PNG 1.6 REQUIRED)
endif()

set(LACON_RENDER_TARGET "RGB888" CACHE STRING "Software render target: RGB888 or RGB565")
set_property(CACHE LACON_RENDER_TARGET PROPERTY STRINGS RGB888 RGB565)
if(LACON_RENDER_TARGET STREQUAL "RGB888")
    set(lacon_blend_source src/draw/draw_blend_rgb888.cpp)
elseif(LACON_RENDER_TARGET STREQUAL "RGB565")
    set(lacon_blend_source src/draw/draw_blend_rgb565.cpp)
else()
    message(FATAL_ERROR "LACON_RENDER_TARGET must be RGB888 or RGB565")
endif()

add_library(lacon STATIC
    ${lacon_blend_source}
    src/core/object.cpp
    src/core/object_layout.cpp
    src/core/object_scroll.cpp
    src/layouts/flex.cpp
    src/layouts/grid.cpp
    src/core/group.cpp
    src/input/keyboard_input.cpp
    src/core/event.cpp
    src/core/timer.cpp
    src/core/area.cpp
    src/core/color.cpp
    src/core/math.cpp
    src/core/text.cpp
    src/core/style.cpp
    src/core/gradient.cpp
    src/core/object_style.cpp
    src/core/object_draw.cpp
    src/display/display.cpp
    src/draw/png.cpp
    src/draw/draw_buffer.cpp
    src/draw/draw.cpp
    src/draw/draw_sw.cpp
    src/draw/draw_line.cpp
    src/draw/draw_rect.cpp
    src/draw/draw_gradient.cpp
    src/draw/draw_label.cpp
    src/font/font.cpp
    src/font/bitmap_font.cpp
    src/widgets/label.cpp
    src/widgets/image.cpp
    src/widgets/dropdown.cpp
    src/widgets/textarea.cpp
    src/widgets/keyboard.cpp
    src/widgets/table.cpp
    src/widgets/spinbox.cpp
    src/widgets/switch.cpp
    src/widgets/slider.cpp
    src/widgets/button.cpp
    src/input/pointer_input.cpp
)
target_compile_definitions(lacon PUBLIC
    LACON_USE_FREETYPE=$<BOOL:${LACON_USE_FREETYPE}>
    LACON_USE_PNG=$<BOOL:${LACON_USE_PNG}>)
if(LACON_USE_FREETYPE)
    target_link_libraries(lacon PUBLIC Freetype::Freetype)
endif()
if(LACON_USE_PNG)
    target_link_libraries(lacon PUBLIC PNG::PNG)
endif()
target_include_directories(lacon PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(lacon PRIVATE -fno-exceptions -fno-rtti)
# The optional Python module may catch allocations in SWIG-generated code.
# All ordinary consumers keep the core compilation policy.
target_compile_options(lacon INTERFACE
    $<$<NOT:$<BOOL:$<TARGET_PROPERTY:LACON_PYTHON_MODULE>>>:-fno-exceptions>
    -fno-rtti)
target_compile_options(lacon PRIVATE -Wall -Wextra -Wpedantic)

option(LACON_BUILD_EXTRA "Build application widgets in extra/" OFF)
if(LACON_BUILD_EXTRA)
    add_library(lacon_extra STATIC
        extra/widgets/spectrum.cpp
        extra/widgets/waterfall.cpp
    )
    target_include_directories(lacon_extra PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/extra")
    target_link_libraries(lacon_extra PUBLIC lacon)
    target_compile_options(lacon_extra PRIVATE -Wall -Wextra -Wpedantic)
endif()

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

if(LACON_RENDER_TARGET STREQUAL "RGB888")
    add_executable(draw examples/draw/main.cpp)
    target_link_libraries(draw PRIVATE lacon)
    target_compile_options(draw PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(LACON_RENDER_TARGET STREQUAL "RGB888")
    add_executable(display examples/display/main.cpp)
    target_link_libraries(display PRIVATE lacon)
    target_compile_options(display PRIVATE -Wall -Wextra -Wpedantic)
endif()

option(LACON_BUILD_SDL_EXAMPLE "Build the SDL2 window driver and visual examples" OFF)
if(LACON_BUILD_SDL_EXAMPLE)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2>=2.0.5)
    add_library(lacon_sdl STATIC
        src/drivers/sdl_window.cpp
        src/drivers/sdl_keyboard_input.cpp
        src/drivers/sdl_pointer_input.cpp
        src/drivers/sdl_event_loop.cpp
    )
    target_link_libraries(lacon_sdl PUBLIC lacon PkgConfig::SDL2)
    target_compile_options(lacon_sdl PRIVATE -Wall -Wextra -Wpedantic)

    add_executable(sdl_example examples/sdl/main.cpp)
    target_link_libraries(sdl_example PRIVATE lacon_sdl)
    target_compile_options(sdl_example PRIVATE -Wall -Wextra -Wpedantic)

    add_library(lacon_example_sdl STATIC examples/common/sdl_app.cpp)
    target_include_directories(lacon_example_sdl PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/examples")
    target_link_libraries(lacon_example_sdl PUBLIC lacon_sdl)
    target_compile_options(lacon_example_sdl PRIVATE -Wall -Wextra -Wpedantic)

    if(LACON_BUILD_EXTRA AND LACON_USE_FREETYPE)
        add_executable(waterfall extra/examples/waterfall/main.cpp)
        target_link_libraries(waterfall PRIVATE lacon_extra lacon_example_sdl)
        target_compile_options(waterfall PRIVATE -Wall -Wextra -Wpedantic)

        add_executable(spectrum extra/examples/spectrum/main.cpp)
        target_link_libraries(spectrum PRIVATE lacon_extra lacon_example_sdl)
        target_compile_options(spectrum PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_executable(partial_display examples/partial_display/main.cpp examples/bitmap_font/montserrat_28.cpp)
    target_link_libraries(partial_display PRIVATE lacon_example_sdl)
    target_compile_options(partial_display PRIVATE -Wall -Wextra -Wpedantic)

    add_executable(bitmap_font examples/bitmap_font/main.cpp examples/bitmap_font/montserrat_28.cpp)
    target_link_libraries(bitmap_font PRIVATE lacon_example_sdl)
    target_compile_options(bitmap_font PRIVATE -Wall -Wextra -Wpedantic)

    if(LACON_USE_FREETYPE)
        add_executable(timers examples/timers/main.cpp)
        target_link_libraries(timers PRIVATE lacon_example_sdl)
        target_compile_options(timers PRIVATE -Wall -Wextra -Wpedantic)

        add_executable(lines examples/lines/main.cpp)
        target_link_libraries(lines PRIVATE lacon_example_sdl)
        target_compile_options(lines PRIVATE -Wall -Wextra -Wpedantic)

        add_executable(gradient examples/gradient/main.cpp)
        target_link_libraries(gradient PRIVATE lacon_example_sdl)
        target_compile_options(gradient PRIVATE -Wall -Wextra -Wpedantic)

        add_executable(keyboard examples/keyboard/main.cpp)
        target_link_libraries(keyboard PRIVATE lacon_example_sdl)
        target_compile_options(keyboard PRIVATE -Wall -Wextra -Wpedantic)

        add_executable(table examples/table/main.cpp)
        target_link_libraries(table PRIVATE lacon_example_sdl)
        target_compile_options(table PRIVATE -Wall -Wextra -Wpedantic)

        add_executable(spinbox examples/spinbox/main.cpp)
        target_link_libraries(spinbox PRIVATE lacon_example_sdl)
        target_compile_options(spinbox PRIVATE -Wall -Wextra -Wpedantic)

        add_executable(textarea examples/textarea/main.cpp)
        target_link_libraries(textarea PRIVATE lacon_example_sdl)
        target_compile_options(textarea PRIVATE -Wall -Wextra -Wpedantic)

        add_executable(dropdown examples/dropdown/main.cpp)
        target_link_libraries(dropdown PRIVATE lacon_example_sdl)
        target_compile_options(dropdown PRIVATE -Wall -Wextra -Wpedantic)

        add_executable(switch_example examples/switch/main.cpp)
        target_link_libraries(switch_example PRIVATE lacon_example_sdl)
        target_compile_options(switch_example PRIVATE -Wall -Wextra -Wpedantic)

        add_executable(slider examples/slider/main.cpp)
        target_link_libraries(slider PRIVATE lacon_example_sdl)
        target_compile_options(slider PRIVATE -Wall -Wextra -Wpedantic)

        add_executable(rect examples/rect/main.cpp)
        target_link_libraries(rect PRIVATE lacon_example_sdl)
        target_compile_options(rect PRIVATE -Wall -Wextra -Wpedantic)

        add_executable(scroll examples/scroll/main.cpp)
        target_link_libraries(scroll PRIVATE lacon_example_sdl)
        target_compile_options(scroll PRIVATE -Wall -Wextra -Wpedantic)

        add_executable(grid examples/grid/main.cpp)
        target_link_libraries(grid PRIVATE lacon_example_sdl)
        target_compile_options(grid PRIVATE -Wall -Wextra -Wpedantic)

        add_executable(layout examples/layout/main.cpp)
        target_link_libraries(layout PRIVATE lacon_example_sdl)
        target_compile_options(layout PRIVATE -Wall -Wextra -Wpedantic)

        if(LACON_USE_PNG)
            add_executable(button examples/button/main.cpp)
            target_link_libraries(button PRIVATE lacon_example_sdl)
            target_compile_options(button PRIVATE -Wall -Wextra -Wpedantic)
        endif()
    endif()
endif()

if(LACON_USE_FREETYPE AND LACON_RENDER_TARGET STREQUAL "RGB888")
    add_executable(label examples/label/main.cpp)
    target_link_libraries(label PRIVATE lacon)
    target_compile_options(label PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(LACON_RENDER_TARGET STREQUAL "RGB888")
    add_executable(image examples/image/main.cpp)
    target_link_libraries(image PRIVATE lacon)
    target_compile_options(image PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(LACON_USE_PNG AND LACON_RENDER_TARGET STREQUAL "RGB888")
    add_executable(png examples/png/main.cpp)
    target_link_libraries(png PRIVATE lacon)
    target_compile_options(png PRIVATE -Wall -Wextra -Wpedantic)
endif()

option(LACON_BUILD_PYTHON "Build the experimental header-generated Python subset" OFF)
if(LACON_BUILD_PYTHON)
    if(CMAKE_VERSION VERSION_LESS 3.18)
        message(FATAL_ERROR "LACON_BUILD_PYTHON requires CMake >= 3.18")
    endif()
    find_package(SWIG 4.0 REQUIRED)
    find_package(Python3 REQUIRED COMPONENTS Interpreter Development.Module)
    include(UseSWIG)
    set_target_properties(lacon PROPERTIES POSITION_INDEPENDENT_CODE ON)
    set(CMAKE_SWIG_OUTDIR "${CMAKE_CURRENT_BINARY_DIR}/python")
    set_source_files_properties(src/python/lacon.i PROPERTIES
        CPLUSPLUS ON USE_SWIG_DEPENDENCIES TRUE)
    set_property(SOURCE src/python/lacon.i APPEND PROPERTY DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/src/python/runtime.py")
    swig_add_library(lacon_python TYPE MODULE LANGUAGE python SOURCES src/python/lacon.i src/python/binding.cpp)
    set_property(TARGET lacon_python PROPERTY SWIG_USE_TARGET_INCLUDE_DIRECTORIES TRUE)
    set_property(TARGET lacon_python PROPERTY LACON_PYTHON_MODULE TRUE)
    target_compile_options(lacon_python PRIVATE -fexceptions)
    target_compile_definitions(lacon_python PRIVATE
        SWIG_DIRECTOR_NORTTI)
    target_include_directories(lacon_python PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(lacon_python PRIVATE lacon Python3::Module)
    if(LACON_BUILD_SDL_EXAMPLE)
        set_target_properties(lacon_sdl PROPERTIES POSITION_INDEPENDENT_CODE ON)
        target_link_libraries(lacon_python PRIVATE lacon_sdl)
        target_compile_definitions(lacon_python PRIVATE LACON_PYTHON_SDL)
        set_property(TARGET lacon_python PROPERTY SWIG_COMPILE_DEFINITIONS LACON_PYTHON_SDL)
    endif()
    set_target_properties(lacon_python PROPERTIES
        OUTPUT_NAME lacon
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_SWIG_OUTDIR}"
    )
endif()
