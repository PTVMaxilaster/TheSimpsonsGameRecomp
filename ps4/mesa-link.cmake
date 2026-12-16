# Narrow RADV + VideoOut integration for the Simpsons executable.
# Mirrors ps4-kit/gpu/ps4-kit.cmake:ps4_kit_link_mesa without importing its
# unrelated process runtime, allocator, wrappers, or global linker settings.
# OpenOrbis uses a FreeBSD-shaped target triple, but its libc is musl-derived. The Mesa
# cross file must undefine __FreeBSD__ for libc++ headers (the same ABI view used to build libc++).
function(simpsons_link_ps4_mesa target)
    if(NOT REXGLUE_PLATFORM_ORBIS AND NOT CMAKE_SYSTEM_NAME STREQUAL "Orbis")
        message(FATAL_ERROR "simpsons_link_ps4_mesa is only valid for Orbis")
    endif()

    set(PS4_KIT_GPU_DIR "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../tools/ps4-kit/gpu")
    if(NOT EXISTS "${PS4_KIT_GPU_DIR}/ps4_vk_wsi.cpp"
       OR NOT EXISTS "${PS4_KIT_GPU_DIR}/ps4_vk_wsi.h")
        message(FATAL_ERROR "The pinned ps4-kit GPU sources are missing; initialize submodules recursively")
    endif()

    if(NOT DEFINED PS4_MESA_BUILD)
        if(DEFINED ENV{PS4_MESA_BUILD})
            set(PS4_MESA_BUILD "$ENV{PS4_MESA_BUILD}" CACHE PATH "PS4 Mesa static library directory")
        else()
            set(PS4_MESA_BUILD "${CMAKE_BINARY_DIR}/ps4-kit-build/build/mesa" CACHE PATH
                "PS4 Mesa static library directory")
        endif()
    endif()
    if(NOT DEFINED PS4_MESA_SRC)
        if(DEFINED ENV{PS4_MESA_SRC})
            set(PS4_MESA_SRC "$ENV{PS4_MESA_SRC}" CACHE PATH
                "PS4 Mesa source tree (Vulkan headers)")
        else()
            get_filename_component(_ps4_mesa_src_default
                "${PS4_MESA_BUILD}/../../src/mesa" ABSOLUTE)
            set(PS4_MESA_SRC "${_ps4_mesa_src_default}" CACHE PATH
                "PS4 Mesa source tree (Vulkan headers)")
        endif()
    endif()

    set(_ps4_mesa_archives
        src/amd/vulkan/libvulkan_radeon.a
        src/amd/common/libamd_common.a
        src/amd/compiler/libaco.a
        src/amd/addrlib/libaddrlib.a
        src/vulkan/util/libvulkan_util.a
        src/compiler/spirv/libvtn.a
        src/compiler/nir/libnir.a
        src/compiler/libcompiler.a
        src/util/libxmlconfig.a
        src/util/libmesa_util.a
        src/util/libmesa_util_simd.a
        src/util/libmesa_util_clflush.a
        src/util/libmesa_util_clflushopt.a
        src/util/libparson.a
        src/util/blake3/libblake3.a
        src/c11/impl/libmesa_util_c11.a
    )
    set(_ps4_mesa_libraries)
    foreach(_archive IN LISTS _ps4_mesa_archives)
        if(NOT EXISTS "${PS4_MESA_BUILD}/${_archive}")
            message(FATAL_ERROR
                "Missing PS4 Mesa archive: ${PS4_MESA_BUILD}/${_archive}. "
                "Build the pinned ps4-kit Mesa 26.0.8 RADV libraries first.")
        endif()
        list(APPEND _ps4_mesa_libraries "${PS4_MESA_BUILD}/${_archive}")
    endforeach()

    if(NOT EXISTS "${PS4_MESA_SRC}/include/vulkan/vulkan.h")
        message(FATAL_ERROR "Missing Mesa Vulkan headers under ${PS4_MESA_SRC}/include")
    endif()

    if(NOT DEFINED ORBIS_SDK_ROOT)
        message(FATAL_ERROR "ORBIS_SDK_ROOT must be provided by orbis-llvm22.cmake")
    endif()
    # ps4-kit normally supplies zlib in its prepared PS4_SYSROOT, not in
    # the OpenOrbis SDK itself. Keep the archive explicit so CI and local
    # builds can point at the exact cross-compiled zlib they provide.
    if(NOT DEFINED PS4_MESA_ZLIB_LIBRARY)
        if(DEFINED ENV{PS4_MESA_ZLIB_LIBRARY})
            set(PS4_MESA_ZLIB_LIBRARY "$ENV{PS4_MESA_ZLIB_LIBRARY}" CACHE FILEPATH
                "PS4 zlib archive used by Mesa's shader cache")
        elseif(DEFINED PS4_SYSROOT)
            set(PS4_MESA_ZLIB_LIBRARY "${PS4_SYSROOT}/lib/libz.a" CACHE FILEPATH
                "PS4 zlib archive used by Mesa's shader cache")
        else()
            set(PS4_MESA_ZLIB_LIBRARY "${ORBIS_SDK_ROOT}/lib/libz.a" CACHE FILEPATH
                "PS4 zlib archive used by Mesa's shader cache")
        endif()
    endif()
    if(NOT EXISTS "${PS4_MESA_ZLIB_LIBRARY}")
        message(FATAL_ERROR
            "PS4 zlib archive not found: ${PS4_MESA_ZLIB_LIBRARY}. "
            "Set PS4_MESA_ZLIB_LIBRARY to the cross-compiled libz.a "
            "(ps4-kit uses PS4_SYSROOT/lib/libz.a).")
    endif()

    target_sources(${target} PRIVATE
        "${PS4_KIT_GPU_DIR}/ps4_vk_wsi.cpp"
        "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/ps4-kit-hooks.cpp"
    )
    target_include_directories(${target} PRIVATE
        "${PS4_KIT_GPU_DIR}"
        "${PS4_MESA_SRC}/include"
    )
    # RADV's dispatch tables use weak entry points; whole-archive is required
    # or the statically linked ICD can silently expose null function pointers.
    target_link_libraries(${target} PRIVATE
        "-Wl,--whole-archive" ${_ps4_mesa_libraries} "-Wl,--no-whole-archive"
        "${PS4_MESA_ZLIB_LIBRARY}"
        -lSceVideoOut
        -lSceSystemService
    )
endfunction()
