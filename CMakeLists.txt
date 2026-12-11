cmake_minimum_required(VERSION 3.24)
project(revc_fpv VERSION 0.1.0 LANGUAGES C CXX)

# Two games: the macOS version of GTA Vice City (reVC, arm64), and the PC
# version (gta-vc.exe 1.0, 32-bit Windows), cross-compiled from Linux with:
#   cmake -S . -B build/win32 -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-i686.cmake
if(APPLE)
  # The game executable is arm64-only, so the plugin must be too.
  set(CMAKE_OSX_ARCHITECTURES arm64)
  set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "")
elseif(WIN32)
  if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "gta-vc.exe is 32-bit: configure with -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-i686.cmake")
  endif()
  enable_language(RC)
else()
  message(FATAL_ERROR "reVC-fpv targets GTA Vice City on macOS (reVC) or on Windows (cross-compiled with MinGW).")
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(LIBFPV_DIR "$ENV{HOME}/Projects/libfpv" CACHE PATH "libfpv source checkout (for its headers)")
# Kamikaze: local development builds only. libfpv.h lays fpv_frame out
# differently with LIBFPV_KAMIKAZE (12 radio channels instead of 10), so the
# plugin must be built for the kind of libfpv it loads (libfpv
# docs/INTEGRATION.md "Build the game for the same kind of libfpv"); the plugin
# refuses the other kind (src/fpvapi.cpp). On a kamikaze dev machine
# (LIBFPV_KAMIKAZE_DEV=1 or true, libfpv CLAUDE.md) it defaults to ON.
set(_kamikaze_default OFF)
if("$ENV{LIBFPV_KAMIKAZE_DEV}" STREQUAL "1" OR "$ENV{LIBFPV_KAMIKAZE_DEV}" STREQUAL "true")
  set(_kamikaze_default ON)
endif()
option(REVC_FPV_KAMIKAZE "Local development builds only: libfpv's warhead (needs a libfpv built with it)" ${_kamikaze_default})
if(NOT EXISTS "${LIBFPV_DIR}/include/libfpv.h")
  message(FATAL_ERROR "libfpv.h not found in ${LIBFPV_DIR}/include. Pass -DLIBFPV_DIR=/path/to/libfpv.")
endif()

# The game logic, shared by both platforms; each adds its own layer (src/mac, src/win).
set(REVC_FPV_SHARED_SOURCES
  src/autotest.cpp
  src/damage.cpp
  src/drone.cpp
  src/ear.cpp
  src/effects.cpp
  src/fpvapi.cpp
  src/input.cpp
  src/model.cpp
  src/pilot.cpp
  src/sfx.cpp
  src/standin.cpp
  src/vc.cpp
  src/view.cpp
  src/wind.cpp
  src/world.cpp)
if(REVC_FPV_KAMIKAZE)
  list(APPEND REVC_FPV_SHARED_SOURCES src/kamikaze.cpp)
endif()

# The mod's version and commit for libfpv's F8 > About tab (and the Windows
# binaries' version info), regenerated on every build (cmake/build_info.cmake).
set(REVC_FPV_BUILD_INFO "${CMAKE_BINARY_DIR}/generated/build_info.h")
add_custom_target(revc_fpv_build_info
  COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_SOURCE_DIR} -DOUT=${REVC_FPV_BUILD_INFO} -DVERSION=${PROJECT_VERSION}
          -P ${CMAKE_SOURCE_DIR}/cmake/build_info.cmake
  BYPRODUCTS ${REVC_FPV_BUILD_INFO}
  VERBATIM)

if(APPLE)
  # Only GLFW's headers are needed; SOURCE_SUBDIR points at a folder without a
  # CMakeLists.txt so the library itself isn't built.
  include(FetchContent)
  FetchContent_Declare(glfw
    URL https://github.com/glfw/glfw/archive/refs/tags/3.4.tar.gz
    URL_HASH SHA256=c038d34200234d071fae9345bc455e4a8f2f544ab60150765d7704e08f3dac01
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR include)
  FetchContent_MakeAvailable(glfw)

  # The plugin uses the game's own GLFW: its imports must name the game's
  # libglfw.3.dylib, so the references resolve to the copy the game already
  # loaded (and dyld interposing applies to the game's calls). A stub with the
  # same install name stands in for it at link time; it is never shipped.
  add_library(glfw_stub SHARED cmake/glfw_stub.c)
  set_target_properties(glfw_stub PROPERTIES
    OUTPUT_NAME glfw.3
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/stub"
    INSTALL_NAME_DIR "@loader_path/../Frameworks"
    BUILD_WITH_INSTALL_NAME_DIR ON
    MACOSX_RPATH OFF)
  target_link_options(glfw_stub PRIVATE -Wl,-compatibility_version,3.0.0 -Wl,-current_version,3.4.0)

  add_library(revc_fpv SHARED
    ${REVC_FPV_SHARED_SOURCES}
    src/mac/audio.cpp
    src/mac/hook.cpp
    src/mac/log.cpp
    src/mac/paths.cpp
    src/mac/plugin.cpp
    src/mac/render.cpp
    src/mac/vc_mac.cpp)

  add_dependencies(revc_fpv revc_fpv_build_info)
  if(REVC_FPV_KAMIKAZE)
    target_compile_definitions(revc_fpv PRIVATE LIBFPV_KAMIKAZE)
  endif()

  target_include_directories(revc_fpv PRIVATE
    src
    src/mac
    "${CMAKE_BINARY_DIR}/generated"
    "${LIBFPV_DIR}/include"
    "${LIBFPV_DIR}/docs/renderers"
    "${glfw_SOURCE_DIR}/include")
  # libfpv.dylib is loaded at runtime (src/fpvapi.cpp); the header only declares.
  target_compile_definitions(revc_fpv PRIVATE
    REVC_FPV_VERSION="${PROJECT_VERSION}"
    GL_SILENCE_DEPRECATION
    GLFW_INCLUDE_NONE)
  target_compile_options(revc_fpv PRIVATE -fvisibility=hidden -Wall -Wextra -Wno-unused-parameter)
  target_link_libraries(revc_fpv PRIVATE glfw_stub
    "-framework OpenGL" "-framework AudioToolbox" "-framework CoreAudio")
  set_target_properties(revc_fpv PROPERTIES
    PREFIX ""
    # Labelled libfpv, as libfpv's integration guide asks (not libfpv.dylib, which is libfpv's own).
    OUTPUT_NAME libfpv-reVC
    SUFFIX ".dylib"
    MACOSX_RPATH OFF
    BUILD_WITH_INSTALL_NAME_DIR ON
    INSTALL_NAME_DIR "@loader_path")
endif()

if(WIN32)
  # libfpv-VC.asi: the loader (Ultimate ASI Loader or modloader loads it). It
  # hooks the game loop and the window, and hot-reloads the core.
  add_library(revc_fpv_loader SHARED
    src/win/loader.cpp
    src/win/log.cpp
    src/win/patch.cpp
    src/win/paths.cpp
    src/win/loader.rc)
  set_target_properties(revc_fpv_loader PROPERTIES PREFIX "" OUTPUT_NAME "libfpv-VC" SUFFIX ".asi")

  # libfpv-VC.core.dll: the mod itself.
  add_library(revc_fpv_core SHARED
    ${REVC_FPV_SHARED_SOURCES}
    src/win/audio.cpp
    src/win/core.cpp
    src/win/input_win.cpp
    src/win/log.cpp
    src/win/patch.cpp
    src/win/paths.cpp
    src/win/render.cpp
    src/win/vc_win.cpp
    src/win/video.cpp
    src/win/core.rc)
  set_target_properties(revc_fpv_core PROPERTIES PREFIX "" OUTPUT_NAME "libfpv-VC.core")
  target_link_libraries(revc_fpv_core PRIVATE winmm d3d9)
  # The core appends to the log the loader started.
  target_compile_definitions(revc_fpv_core PRIVATE FPVLOG_APPEND)

  foreach(target revc_fpv_loader revc_fpv_core)
    add_dependencies(${target} revc_fpv_build_info)
    # docs/renderers: fpv_video_d3d9.h, the video feed's renderer (src/win/video.cpp)
    target_include_directories(${target} PRIVATE
      src
      src/win
      "${CMAKE_BINARY_DIR}/generated"
      "${LIBFPV_DIR}/include"
      "${LIBFPV_DIR}/docs/renderers")
    # libfpv.dll is loaded at runtime (src/fpvapi.cpp); the header only declares.
    target_compile_definitions(${target} PRIVATE LIBFPV_STATIC REVC_FPV_VERSION="${PROJECT_VERSION}")
    if(REVC_FPV_KAMIKAZE)
      target_compile_definitions(${target} PRIVATE LIBFPV_KAMIKAZE)
    endif()
    target_compile_options(${target} PRIVATE $<$<COMPILE_LANGUAGE:C,CXX>:-Wall -Wextra -Wno-unused-parameter>)
    target_link_options(${target} PRIVATE -static)
  endforeach()
endif()

# Release check (tools/check_libfpv.cpp): a libfpv.dylib has every function the
# plugin loads. Not part of the default build.
if(APPLE)
  add_executable(check_libfpv EXCLUDE_FROM_ALL tools/check_libfpv.cpp)
  target_include_directories(check_libfpv PRIVATE src "${LIBFPV_DIR}/include")
endif()
