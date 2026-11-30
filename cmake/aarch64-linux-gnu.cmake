# Cross-compile for ARM64 Linux (the Anbernic RG DS Plus on BananaOS) with the
# distribution's aarch64-linux-gnu gcc. Used by scripts/build_rgds.sh, which
# passes TLK_RGDS_SYSROOT (arm64 development files unpacked from .debs) and
# TLK_RGDS_SDL3 (the SDL3 it built).
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(CMAKE_C_COMPILER   aarch64-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER aarch64-linux-gnu-g++)

set(TLK_RGDS_SYSROOT "$ENV{TLK_RGDS_SYSROOT}" CACHE PATH "arm64 development files")
set(TLK_RGDS_SDL3 "$ENV{TLK_RGDS_SDL3}" CACHE PATH "SDL3 install prefix for arm64")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES TLK_RGDS_SYSROOT TLK_RGDS_SDL3)

set(CMAKE_FIND_ROOT_PATH /usr/aarch64-linux-gnu ${TLK_RGDS_SYSROOT}/usr ${TLK_RGDS_SDL3})
set(CMAKE_LIBRARY_ARCHITECTURE aarch64-linux-gnu)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# The sysroot is not the compiler's own, so name its directories.
set(_tlk_inc "-isystem ${TLK_RGDS_SYSROOT}/usr/include -isystem ${TLK_RGDS_SYSROOT}/usr/include/aarch64-linux-gnu")
set(CMAKE_C_FLAGS_INIT   "${_tlk_inc}")
set(CMAKE_CXX_FLAGS_INIT "${_tlk_inc}")
# --as-needed: the OpenGL presenter resolves GL at run time, so no libGL entry
# is left in the executable; the handheld has OpenGL ES only.
set(CMAKE_EXE_LINKER_FLAGS_INIT
    "-L${TLK_RGDS_SYSROOT}/usr/lib/aarch64-linux-gnu -Wl,--as-needed -Wl,--allow-shlib-undefined")

# Tests and try_run go through qemu-user when it is installed.
find_program(TLK_QEMU_AARCH64 qemu-aarch64)
if(TLK_QEMU_AARCH64)
    set(CMAKE_CROSSCOMPILING_EMULATOR "${TLK_QEMU_AARCH64};-L;/usr/aarch64-linux-gnu")
endif()
