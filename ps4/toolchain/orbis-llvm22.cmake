# Cross-compilation toolchain for the PS4 Orbis target.
# CI supplies OO_SDK, PS4_LIBCXX and PS4_FIXINC after bootstrapping them.
if(NOT DEFINED ENV{OO_SDK} OR NOT DEFINED ENV{PS4_LIBCXX} OR NOT DEFINED ENV{PS4_FIXINC} OR NOT DEFINED ENV{PS4_SYSROOT})
    message(FATAL_ERROR "Set OO_SDK, PS4_LIBCXX, PS4_FIXINC and PS4_SYSROOT before configuring the Orbis toolchain")
endif()

file(TO_CMAKE_PATH "$ENV{OO_SDK}" ORBIS_SDK_ROOT)
file(TO_CMAKE_PATH "$ENV{PS4_LIBCXX}" ORBIS_LIBCXX_ROOT)
file(TO_CMAKE_PATH "$ENV{PS4_FIXINC}" ORBIS_FIXINC_ROOT)
file(TO_CMAKE_PATH "$ENV{PS4_SYSROOT}/libc-overlay" ORBIS_SYSROOT_OVERLAY_ROOT)
if(NOT EXISTS "${ORBIS_SYSROOT_OVERLAY_ROOT}/machine/fpu.h" OR NOT EXISTS "${ORBIS_SYSROOT_OVERLAY_ROOT}/bits/signal.h")
    message(FATAL_ERROR "PS4 sysroot signal-context overlay is missing; run ps4-kit prepare-sysroot.sh")
endif()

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
    "-march=btver2 -fshort-wchar -fPIC -funwind-tables -D__PS4__ -DPS4 -D__ORBIS__ -D__SIZEOF_WCHAR_T__=2 -D_BSD_SOURCE=1 -D_GNU_SOURCE -U__FreeBSD__ -isystem ${ORBIS_SYSROOT_OVERLAY_ROOT} -isystem ${ORBIS_FIXINC_ROOT} -isystem ${ORBIS_SDK_ROOT}/include")
set(CMAKE_C_FLAGS_INIT "${_ORBIS_COMMON_FLAGS}")
# libc++ wrappers must precede the Orbis C headers/fixinc overlays so that
# <cstring>, <cstdio>, and the other C++ wrappers can include their paired C headers.
set(CMAKE_CXX_FLAGS_INIT
    "-march=btver2 -fshort-wchar -fPIC -funwind-tables -D__PS4__ -DPS4 -D__ORBIS__ -D__SIZEOF_WCHAR_T__=2 -D_BSD_SOURCE=1 -D_GNU_SOURCE -U__FreeBSD__ -nostdinc++ -isystem ${ORBIS_LIBCXX_ROOT}/include/c++/v1 -isystem ${ORBIS_SYSROOT_OVERLAY_ROOT} -isystem ${ORBIS_FIXINC_ROOT} -isystem ${ORBIS_SDK_ROOT}/include")
# OpenOrbis executables use the SDK's linker script and crt1.o, not the
# FreeBSD host driver's default crti/crtbegin/crtend startup sequence or GCC
# runtime libraries. Keep the final link entirely inside the PS4 sysroot.
# create-fself expects a PT_GNU_RELRO segment when the ELF contains .data.rel.ro.
# Without -z relro, lld emits the section but omits that program header; the
# converter dereferences the missing header and panics instead of reporting an error.
set(_ORBIS_LINK_FLAGS
    "-fuse-ld=lld-22 -nostdlib -Wl,-m,elf_x86_64 -Wl,--script=${ORBIS_SDK_ROOT}/link.x -Wl,--eh-frame-hdr -Wl,-z,relro -L${ORBIS_SDK_ROOT}/lib -L${ORBIS_LIBCXX_ROOT}/lib")
# Only executable images are PIE. Keep the executable's forced musl helper
# extraction out of shared-library links: applying -u,__uflow globally causes
# rexruntime.so to embed/export libc's protected helper and conflicts with the
# executable's own static libc at final link.
set(CMAKE_EXE_LINKER_FLAGS_INIT "${_ORBIS_LINK_FLAGS} -Wl,-pie -Wl,-u,__uflow ${ORBIS_SDK_ROOT}/lib/crt1.o")
# libc.a is linked into the runtime DSO for its internal dependencies, but its
# implementation symbols must not be exported to the executable. In
# particular, musl's protected __uflow cannot satisfy references from the
# executable; the executable must resolve those against its own libc.a.
# OpenOrbis shared libraries require crtlib.o: it supplies .data.sce_module_param,
# __dso_handle and sceLibc. Without it create-fself cannot convert the runtime DSO
# and dereferences the missing module-parameter section.
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${_ORBIS_LINK_FLAGS} -Wl,--exclude-libs,libc.a ${ORBIS_SDK_ROOT}/lib/crtlib.o")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "${_ORBIS_LINK_FLAGS}")

# Keep the C and C++ runtime archives grouped so cross-archive dependencies
# resolve regardless of extraction order. crt1.o is executable startup code:
# it references main() and must never be injected into shared runtime DSOs.
# -u,__uflow and crt1.o are executable-only above.
set(CMAKE_C_STANDARD_LIBRARIES_INIT
    "-Wl,--start-group -lkernel -lc -lSceLibcInternal -lScePad -lSceUserService -lSceAudioOut -Wl,--end-group")
set(CMAKE_CXX_STANDARD_LIBRARIES_INIT
    "-Wl,--start-group ${ORBIS_LIBCXX_ROOT}/lib/libc++.a ${ORBIS_LIBCXX_ROOT}/lib/libc++abi.a ${ORBIS_SDK_ROOT}/lib/libunwind.a -lkernel -lc -lSceLibcInternal -lScePad -lSceUserService -lSceAudioOut -Wl,--end-group")
