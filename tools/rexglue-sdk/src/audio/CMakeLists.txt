if(REXGLUE_BUILD_AUDIO_WORKER_ONLY)
    # Compile the SDL-independent common worker while the native output driver
    # is not part of this narrow gate.
    add_library(rexaudio_worker OBJECT audio_system.cpp)
    target_link_libraries(rexaudio_worker PUBLIC rexcore)
    target_include_directories(rexaudio_worker PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    )
elseif(REXGLUE_PLATFORM_ORBIS OR CMAKE_SYSTEM_NAME STREQUAL "Orbis")
    # Native Orbis audio path: no SDL audio source or SDL link dependency.
    # Keep XMA decoding in the same target as the platform output driver.
    add_library(rexaudio_orbis OBJECT
        audio_driver.cpp
        audio_system.cpp
        xma_context.cpp
        xma_decoder.cpp
        xma_register_file.cpp
        ps4/ps4_audio_system.cpp
        ps4/ps4_audio_driver.cpp
    )
    add_library(rex::audio ALIAS rexaudio_orbis)
    target_include_directories(rexaudio_orbis PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    )
    target_link_libraries(rexaudio_orbis
        PUBLIC rexcore
        PRIVATE libavcodec libavutil "-lSceAudioOut"
    )
else()
    add_library(rexaudio OBJECT
        audio_driver.cpp
        audio_system.cpp
        xma_context.cpp
        xma_decoder.cpp
        xma_register_file.cpp
        nop/nop_audio_system.cpp
        sdl/sdl_audio_system.cpp
        sdl/sdl_audio_driver.cpp
    )
    add_library(rex::audio ALIAS rexaudio)
    target_include_directories(rexaudio PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    )
    target_link_libraries(rexaudio
        PUBLIC rexcore SDL3::SDL3
        PRIVATE libavcodec libavutil
    )
endif()
