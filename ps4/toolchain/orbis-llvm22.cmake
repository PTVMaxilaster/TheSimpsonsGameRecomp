# Cross-compilation toolchain for the PS4 Orbis target.
# CI supplies OO_SDK, PS4_LIBCXX and PS4_FIXINC after bootstrapping them.
if(NOT DEFINED ENV{OO_SDK} OR NOT DEFINED ENV{PS4_LIBCXX} OR NOT DEFINED ENV{PS4_FIXINC})
    message(FATAL_ERROR "Set OO_SDK, PS4_LIBCXX and PS4_FIXINC before configuring the Orbis toolchain")
endif()

file(TO_CMAKE_PATH "$ENV{OO_SDK}" ORBIS_SDK_ROOT)
file(TO_CMAKE_PATH "$ENV{PS4_LIBCXX}" ORBIS_LIBCXX_ROOT)
file(TO_CMAKE_PATH "$ENV{PS4_FIXINC}" ORBIS_FIXINC_ROOT)

# OpenOrbis uses a FreeBSD-derived ABI and musl. Keep FreeBSD's CMake platform
# behavior for POSIX source selection, but identify the target as Orbis through
# the explicit REXGLUE_PLATFORM_ORBIS option in the project.
set(CMAKE_SYSTEM_NAME FreeBSD)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_C_COMPILER clang-22)
set(CMAKE_CXX_COMPILER clang++-22)
set(CMAKE_C_COMPILER_TARGET x86_64-pc-freebsd12-elf)
set(CMAKE_CXX_COMPILER_TARGET x86_64-pc-freebsd12-elf)
set(CMAKE_SYSROOT "${ORBIS_SDK_ROOT}")
set(CMAKE_FIND_ROOT_PATH "${ORBIS_SDK_ROOT}" "${ORBIS_LIBCXX_ROOT}")

set(_ORBIS_COMMON_FLAGS
    "-march=btver2 -fshort-wchar -fPIC -funwind-tables -D__PS4__ -DPS4 -D__ORBIS__ -D__SIZEOF_WCHAR_T__=2 -D_BSD_SOURCE=1 -D_GNU_SOURCE -U__FreeBSD__ -isystem ${ORBIS_FIXINC_ROOT} -isystem ${ORBIS_SDK_ROOT}/include")
set(CMAKE_C_FLAGS_INIT "${_ORBIS_COMMON_FLAGS}")
# libc++ wrappers must precede the Orbis C headers/fixinc overlays so that
# <cstring>, <cstdio>, and the other C++ wrappers can include their paired C headers.
set(CMAKE_CXX_FLAGS_INIT
    "-march=btver2 -fshort-wchar -fPIC -funwind-tables -D__PS4__ -DPS4 -D__ORBIS__ -D__SIZEOF_WCHAR_T__=2 -D_BSD_SOURCE=1 -D_GNU_SOURCE -U__FreeBSD__ -nostdinc++ -isystem ${ORBIS_LIBCXX_ROOT}/include/c++/v1 -isystem ${ORBIS_FIXINC_ROOT} -isystem ${ORBIS_SDK_ROOT}/include")
# OpenOrbis executables use the SDK's linker script and crt1.o, not the
# FreeBSD host driver's default crti/crtbegin/crtend startup sequence or GCC
# runtime libraries. Keep the final link entirely inside the PS4 sysroot.
set(_ORBIS_LINK_FLAGS
    "-fuse-ld=lld-22 -nostdlib -Wl,-m,elf_x86_64 -Wl,--script=${ORBIS_SDK_ROOT}/link.x -Wl,--eh-frame-hdr -L${ORBIS_SDK_ROOT}/lib -L${ORBIS_LIBCXX_ROOT}/lib")
# Only executable images are PIE. CMake links rexruntime as a shared object,
# where -shared and -pie are mutually exclusive in lld.
set(CMAKE_EXE_LINKER_FLAGS_INIT "${_ORBIS_LINK_FLAGS} -Wl,-pie")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${_ORBIS_LINK_FLAGS}")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "${_ORBIS_LINK_FLAGS}")

# Match the OpenOrbis/ps4-kit link contract: libSceLibcInternal supplies
# internal libc entry points used by the SDK's musl archive (including
# __uflow), and static runtime archives are grouped so cross-archive
# dependencies are resolved regardless of extraction order.
set(CMAKE_C_STANDARD_LIBRARIES_INIT
    "-Wl,--start-group -lkernel -lc -lSceLibcInternal ${ORBIS_SDK_ROOT}/lib/libclang_rt.builtins-x86_64.a -Wl,--end-group ${ORBIS_SDK_ROOT}/lib/crt1.o")
set(CMAKE_CXX_STANDARD_LIBRARIES_INIT
    "-Wl,--start-group ${ORBIS_LIBCXX_ROOT}/lib/libc++.a ${ORBIS_LIBCXX_ROOT}/lib/libc++abi.a ${ORBIS_SDK_ROOT}/lib/libunwind.a -lkernel -lc -lSceLibcInternal ${ORBIS_SDK_ROOT}/lib/libclang_rt.builtins-x86_64.a -Wl,--end-group ${ORBIS_SDK_ROOT}/lib/crt1.o")
