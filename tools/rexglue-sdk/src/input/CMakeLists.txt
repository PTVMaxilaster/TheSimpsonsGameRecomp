# rexinput - Input system library
# Input system and drivers for Xbox 360 controller emulation

add_library(rexinput OBJECT
    device.cpp
    input_system.cpp
    nop/nop_input_driver.cpp
)
add_library(rex::input ALIAS rexinput)

target_include_directories(rexinput PUBLIC
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

if(REXGLUE_PLATFORM_ORBIS OR CMAKE_SYSTEM_NAME STREQUAL "Orbis")
    target_sources(rexinput PRIVATE ps4/ps4_input_driver.cpp)
    # The native controller backend uses scePad and has no SDL/window-system dependency.
    target_link_libraries(rexinput PUBLIC rexcore)
else()
    target_sources(rexinput PRIVATE mnk/mnk_input_driver.cpp sdl/sdl_input_driver.cpp)
    if(WIN32)
        target_sources(rexinput PRIVATE xinput/xinput_input_driver.cpp)
    endif()
    if(ANDROID)
        target_sources(rexinput PRIVATE touch/touch_input_driver.cpp)
    endif()
    target_link_libraries(rexinput PUBLIC rexcore rexui SDL3::SDL3)
endif()
