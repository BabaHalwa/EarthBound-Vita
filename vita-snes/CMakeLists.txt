cmake_minimum_required(VERSION 3.20)
project(EarthBoundVita LANGUAGES C CXX)
if(NOT VITA)
  message(FATAL_ERROR "Use the VitaSDK toolchain")
endif()
set(CMAKE_CXX_STANDARD 17)
include("$ENV{VITASDK}/share/vita.cmake")
find_package(ZLIB REQUIRED)
set(vita2d "${CMAKE_CURRENT_SOURCE_DIR}/../audit-src/libvita2d/libvita2d" CACHE PATH "Prepared libvita2d source and library")
option(EARTHBOUND_RELEASE "Build the final EarthBound release" OFF)
option(EARTHBOUND_FRONTEND "Build the SNES frontend test" OFF)
option(EARTHBOUND_WIDE_EXPERIMENT "Build isolated widescreen research" OFF)
option(EARTHBOUND_PLUS "Build the isolated Snes9x 2005 Plus test" OFF)
if(EARTHBOUND_RELEASE)
  set(core "${CMAKE_BINARY_DIR}/core")
  set(core_library snes9x2005_libretro_vita.a)
elseif(EARTHBOUND_WIDE_EXPERIMENT)
  set(core "${CMAKE_CURRENT_SOURCE_DIR}/../build-earthbound-wide/core")
  set(core_library snes9x2005_libretro_vita.a)
elseif(EARTHBOUND_FRONTEND)
  set(core "${CMAKE_CURRENT_SOURCE_DIR}/../build-earthbound/core")
  set(core_library snes9x2005_libretro_vita.a)
elseif(EARTHBOUND_PLUS)
  set(core "${CMAKE_CURRENT_SOURCE_DIR}/../build-snes-plus/core")
  set(core_library snes9x2005_plus_libretro_vita.a)
else()
  set(core "${CMAKE_CURRENT_SOURCE_DIR}/../build-snes/core")
  set(core_library snes9x2005_libretro_vita.a)
endif()
if(EARTHBOUND_FRONTEND)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(safe_vita2d "${CMAKE_BINARY_DIR}/vita2d-safe")
  execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../gpsp-native/prepare_vita2d.py" "${vita2d}/source" "${safe_vita2d}" COMMAND_ERROR_IS_FATAL ANY)
  set(frontend_sources frontend.cpp quick_menu.cpp localization.cpp touch_input.cpp menu_media.cpp intro_media.cpp ../gpsp-native/third_party/sha256/sha256.c "${safe_vita2d}/vita2d_safe.c" "${safe_vita2d}/vita2d_draw_safe.c" "${safe_vita2d}/vita2d_texture_safe.c")
else()
  set(frontend_sources main.cpp)
endif()
add_executable(earthbound ${frontend_sources} audio_output.cpp
  ${core}/libretro-common/compat/compat_posix_string.c
  ${core}/libretro-common/compat/compat_strcasestr.c
  ${core}/libretro-common/compat/compat_strl.c
  ${core}/libretro-common/compat/fopen_utf8.c
  ${core}/libretro-common/encodings/encoding_utf.c
  ${core}/libretro-common/file/file_path.c
  ${core}/libretro-common/file/file_path_io.c
  ${core}/libretro-common/streams/file_stream.c
  ${core}/libretro-common/streams/file_stream_transforms.c
  ${core}/libretro-common/string/stdstring.c
  ${core}/libretro-common/time/rtime.c
  ${core}/libretro-common/vfs/vfs_implementation.c)
target_include_directories(earthbound PRIVATE "${core}/libretro-common/include" "${vita2d}/include" "${vita2d}/source" "${safe_vita2d}" ../gpsp-native)
target_compile_definitions(earthbound PRIVATE VITA)
if(EARTHBOUND_WIDE_EXPERIMENT)
  target_compile_definitions(earthbound PRIVATE EARTHBOUND_WIDE_EXPERIMENT=1)
endif()
if(EARTHBOUND_RELEASE)
  target_compile_definitions(earthbound PRIVATE EARTHBOUND_RELEASE=1)
endif()
if(EARTHBOUND_PLUS)
  target_compile_definitions(earthbound PRIVATE EARTHBOUND_PLUS=1)
endif()
target_compile_options(earthbound PRIVATE -Wall -Wextra -O2 -mcpu=cortex-a9)
target_link_libraries(earthbound PRIVATE "${core}/${core_library}" "${vita2d}/libvita2d.a" ZLIB::ZLIB SceAvPlayer_stub SceAudio_stub SceCtrl_stub SceDisplay_stub SceGxm_stub SceIofilemgr_stub SceKernelThreadMgr_stub SceLibKernel_stub SceSysmem_stub SceSysmodule_stub SceAppMgr_stub SceCommonDialog_stub ScePower_stub SceTouch_stub m)
vita_create_self(earthbound-eboot.bin earthbound)
if(EARTHBOUND_RELEASE)
  set(package earthbound-vita.vpk)
  set(title_id EBWD00001)
  set(title "EarthBound")
  set(version "01.00")
elseif(EARTHBOUND_WIDE_EXPERIMENT)
  set(package earthbound-wide-test.vpk)
  set(title_id EBWD00001)
  set(title "EarthBound Wide Test")
  set(version "00.09")
elseif(EARTHBOUND_FRONTEND)
  set(package earthbound-themes-test.vpk)
  set(title_id EBVT00001)
  set(title "EarthBound")
  set(version "00.05")
elseif(EARTHBOUND_PLUS)
  set(package earthbound-plus-test.vpk)
  set(title_id EBVP00001)
  set(title "EarthBound Plus Test")
  set(version "00.01")
else()
  set(package earthbound-test.vpk)
  set(title_id EBVT00001)
  set(title "EarthBound Test")
  set(version "00.02")
endif()
set(frontend_assets)
if(EARTHBOUND_RELEASE)
  foreach(asset icon0.png pic0.png livearea/contents/bg0.png livearea/contents/startup.png livearea/contents/template.xml)
    list(APPEND frontend_assets FILE "${CMAKE_CURRENT_SOURCE_DIR}/../assets/sce_sys/${asset}" "sce_sys/${asset}")
  endforeach()
  list(APPEND frontend_assets FILE "${CMAKE_CURRENT_SOURCE_DIR}/../RELEASE_NOTES.md" "RELEASE_NOTES.md")
endif()
if(EARTHBOUND_FRONTEND AND EXISTS "${CMAKE_BINARY_DIR}/media/startup.mp4")
  foreach(asset startup.mp4 menutheme.pcm yes.pcm no.pcm pause.pcm confirm.pcm)
    list(APPEND frontend_assets FILE "${CMAKE_BINARY_DIR}/media/${asset}" "media/${asset}")
  endforeach()
endif()
if(EARTHBOUND_WIDE_EXPERIMENT)
  list(APPEND frontend_assets FILE "${CMAKE_CURRENT_SOURCE_DIR}/WIDESCREEN-RESEARCH.md" "WIDESCREEN-RESEARCH.md"
    FILE "${CMAKE_CURRENT_SOURCE_DIR}/HOST-OVERDRAW.md" "HOST-OVERDRAW.md")
endif()
if(EARTHBOUND_FRONTEND)
  list(APPEND frontend_assets FILE "${CMAKE_CURRENT_SOURCE_DIR}/FEATURES.md" "FEATURES.md"
    FILE "${CMAKE_CURRENT_SOURCE_DIR}/CREDITS.md" "CREDITS.md"
    FILE "${CMAKE_CURRENT_SOURCE_DIR}/MEDIA.md" "MEDIA.md"
    FILE "${CMAKE_CURRENT_SOURCE_DIR}/COMPARISON.md" "COMPARISON.md"
    FILE "${CMAKE_CURRENT_SOURCE_DIR}/../gpsp-native/fonts/strawberry.bin" "fonts/strawberry.bin"
    FILE "${CMAKE_CURRENT_SOURCE_DIR}/../gpsp-native/fonts/unicode.bin" "fonts/unicode.bin"
    FILE "${CMAKE_CURRENT_SOURCE_DIR}/../gpsp-native/fonts/notice.bin" "fonts/notice.bin"
    FILE "${CMAKE_CURRENT_SOURCE_DIR}/../gpsp-native/fonts/dejavu-LICENSE.txt" "licenses/dejavu.txt"
    FILE "${CMAKE_CURRENT_SOURCE_DIR}/../gpsp-native/fonts/fredoka-OFL.txt" "licenses/fredoka-OFL.txt"
    FILE "${CMAKE_CURRENT_SOURCE_DIR}/../gpsp-native/fonts/pixelifysans-OFL.txt" "licenses/pixelifysans-OFL.txt"
    FILE "${CMAKE_CURRENT_SOURCE_DIR}/../gpsp-native/third_party/sha256/README.md" "licenses/sha256.txt")
endif()
if(EARTHBOUND_RELEASE)
  set(package_readme "${CMAKE_CURRENT_SOURCE_DIR}/../README.md")
elseif(EARTHBOUND_WIDE_EXPERIMENT)
  set(package_readme "${CMAKE_CURRENT_SOURCE_DIR}/WIDESCREEN-RESEARCH.md")
else()
  set(package_readme "${CMAKE_CURRENT_SOURCE_DIR}/README.md")
endif()
vita_create_vpk(${package} ${title_id} earthbound-eboot.bin VERSION "${version}" NAME "${title}"
  ${frontend_assets}
  FILE "${core}/copyright" "licenses/snes9x2005.txt"
  FILE "${CMAKE_CURRENT_SOURCE_DIR}/../COPYING" "licenses/GPL-2.0.txt"
  FILE "${vita2d}/../LICENSE" "licenses/vita2d.txt"
  FILE "${CMAKE_CURRENT_SOURCE_DIR}/../gpsp-native/licenses/zlib.txt" "licenses/zlib.txt"
  FILE "${package_readme}" "README.md")
