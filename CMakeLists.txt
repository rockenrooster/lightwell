# LIGHTWELL - one CMake tree for the Windows dev build and the Android libmain.so (TECH_SPEC 2.1).
# Desktop: scripts/build-desktop.ps1 (native CMake 4.x, Ninja, llvm-mingw clang).
# Android: android/ Gradle project points externalNativeBuild here (SDK CMake 3.22.1, NDK r29).
# Browser: scripts/build-web.ps1 (Emscripten: WebAssembly and WebGL 2, the page from web/shell.html).

cmake_minimum_required(VERSION 3.22)
project(lightwell VERSION 0.1.0 LANGUAGES C CXX)  # (android/app/build.gradle versionName is kept the same)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# Sanitizer build of the tests and the headless tool (P6): no counted operator new, dynamic link.
option(LW_SANITIZE "AddressSanitizer + UBSan build of the tests and the headless tool" OFF)
# Development builds (Debug, RelWithDebInfo) keep the dev-only tools such as the level stepper; Release drops them.
if(NOT CMAKE_BUILD_TYPE STREQUAL "Release")
  add_compile_definitions(LW_DEV=1)
endif()
set(LW_STATIC_LINK -static)
if(LW_SANITIZE)
  add_compile_definitions(LW_SANITIZE=1)
  set(LW_STATIC_LINK "")
endif()

set(LW_ROOT ${CMAKE_CURRENT_SOURCE_DIR})
set(LW_TP ${LW_ROOT}/third_party)
set(LW_GEN ${CMAKE_CURRENT_BINARY_DIR}/generated)
file(MAKE_DIRECTORY ${LW_GEN})
if(NOT EXISTS ${LW_TP}/SDL/CMakeLists.txt)
  message(FATAL_ERROR "third_party/SDL is missing - run scripts/fetch-deps.ps1")
endif()

# Owner's rule: at most 4 parallel jobs, also for the Ninja that Gradle starts.
set(LW_MAX_JOBS 4 CACHE STRING "Parallel compile and link jobs (Ninja job pool)")
set_property(GLOBAL APPEND PROPERTY JOB_POOLS lw_jobs=${LW_MAX_JOBS})
set(CMAKE_JOB_POOL_COMPILE lw_jobs)
set(CMAKE_JOB_POOL_LINK lw_jobs)

if(ANDROID AND CMAKE_BUILD_TYPE STREQUAL "Release")
  add_compile_options(-g)  # unstripped libraries are kept beside the release APK
endif()

# ---- SDL3: static on the desktop, shared on Android ---------------------------------------------------------
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
# Subsystems the game never uses (the Android Java glue's own ones, joystick, haptic, hidapi, sensor, stay on).
set(SDL_VULKAN OFF CACHE BOOL "" FORCE)
set(SDL_GPU OFF CACHE BOOL "" FORCE)
set(SDL_RENDER OFF CACHE BOOL "" FORCE)
set(SDL_CAMERA OFF CACHE BOOL "" FORCE)
set(SDL_DIALOG OFF CACHE BOOL "" FORCE)
set(SDL_TRAY OFF CACHE BOOL "" FORCE)
if(ANDROID)
  set(SDL_SHARED ON CACHE BOOL "" FORCE)
  set(SDL_STATIC OFF CACHE BOOL "" FORCE)
else()
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
endif()
add_subdirectory(${LW_TP}/SDL ${CMAKE_CURRENT_BINARY_DIR}/SDL)

# ---- Build stamp ---------------------------------------------------------------------------------------------
set(LW_BUILD_NUMBER 0 CACHE STRING "The GitHub release's build number (docs/RELEASE_PIPELINE.md); 0 for a local build")
add_custom_target(lw_stamp
  COMMAND ${CMAKE_COMMAND} -DOUT=${LW_GEN}/build_stamp.h -DVERSION=${PROJECT_VERSION} -DROOT=${LW_ROOT}
          -DBUILD_NUMBER=${LW_BUILD_NUMBER}
          -P ${LW_ROOT}/cmake/BuildStamp.cmake
  BYPRODUCTS ${LW_GEN}/build_stamp.h
  COMMENT "build stamp")

# ---- Shaders: validated as GLSL ES 3.00 with their prelude, embedded as raw strings (TECH_SPEC 2.1, 5.1) -------
file(GLOB LW_SHADER_FILES CONFIGURE_DEPENDS ${LW_ROOT}/shaders/*.vert ${LW_ROOT}/shaders/*.frag)
file(GLOB LW_SHADER_PRELUDES CONFIGURE_DEPENDS ${LW_ROOT}/shaders/*.glsl)
find_program(LW_GLSLANG glslangValidator HINTS $ENV{VULKAN_SDK}/Bin C:/VulkanSDK/1.4.363.0/Bin)
set(LW_SHADER_STAMPS)
if(LW_GLSLANG)
  foreach(src ${LW_SHADER_FILES})
    get_filename_component(name ${src} NAME)
    set(stamp ${LW_GEN}/glsl/${name}.ok)
    add_custom_command(OUTPUT ${stamp}
      COMMAND ${CMAKE_COMMAND} -DIN=${src} -DSHADERS=${LW_ROOT}/shaders -DOUT=${LW_GEN}/glsl/${name}
              -DGLSLANG=${LW_GLSLANG} -DSTAMP=${stamp} -P ${LW_ROOT}/cmake/ValidateShader.cmake
      DEPENDS ${src} ${LW_SHADER_PRELUDES} ${LW_ROOT}/cmake/ValidateShader.cmake
      COMMENT "glslangValidator ${name}"
      VERBATIM)
    list(APPEND LW_SHADER_STAMPS ${stamp})
  endforeach()
else()
  message(WARNING "glslangValidator not found: shaders are not validated at build time")
endif()
add_custom_command(OUTPUT ${LW_GEN}/shader_sources.inc
  COMMAND ${CMAKE_COMMAND} -DSHADERS=${LW_ROOT}/shaders -DOUT=${LW_GEN}/shader_sources.inc -P ${LW_ROOT}/cmake/EmbedShaders.cmake
  DEPENDS ${LW_SHADER_FILES} ${LW_SHADER_PRELUDES} ${LW_ROOT}/cmake/EmbedShaders.cmake ${LW_SHADER_STAMPS}
  COMMENT "embed shaders"
  VERBATIM)
add_custom_target(lw_shaders DEPENDS ${LW_GEN}/shader_sources.inc)

set(LW_WARN -Wall -Wextra -Wno-missing-field-initializers -Werror)
set(LW_LANG_FLAGS $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti> -fno-math-errno)

# ---- Libraries -----------------------------------------------------------------------------------------------
file(GLOB LW_CORE_SRC CONFIGURE_DEPENDS ${LW_ROOT}/src/core/*.cpp)
if(LW_SANITIZE)
  list(FILTER LW_CORE_SRC EXCLUDE REGEX "alloc_counter\\.cpp$")
endif()
add_library(lw_core STATIC ${LW_CORE_SRC})
target_include_directories(lw_core PUBLIC ${LW_ROOT}/src ${LW_GEN})
target_compile_options(lw_core PUBLIC ${LW_LANG_FLAGS} PRIVATE ${LW_WARN})
add_dependencies(lw_core lw_stamp)
if(ANDROID)
  target_link_libraries(lw_core PUBLIC log)
endif()

file(GLOB LW_SIM_SRC CONFIGURE_DEPENDS ${LW_ROOT}/src/sim/*.cpp)
if(LW_SIM_SRC)
  add_library(lw_sim STATIC ${LW_SIM_SRC})
  target_link_libraries(lw_sim PUBLIC lw_core)
  # Determinism (TECH_SPEC 3.6): integers only; optimised even in Debug so the bot's soaks are fast.
  target_compile_options(lw_sim PRIVATE ${LW_WARN} -ffp-contract=off $<$<CONFIG:Debug>:-O2>)
else()
  add_library(lw_sim INTERFACE)
  target_link_libraries(lw_sim INTERFACE lw_core)
endif()

file(GLOB LW_AUDIO_SRC CONFIGURE_DEPENDS ${LW_ROOT}/src/audio/*.cpp)
add_library(lw_audio STATIC ${LW_AUDIO_SRC})
target_link_libraries(lw_audio PUBLIC lw_core)
target_compile_options(lw_audio PRIVATE ${LW_WARN} $<$<CONFIG:Debug>:-O2>)

file(GLOB LW_APP_SRC CONFIGURE_DEPENDS ${LW_ROOT}/src/gfx/*.cpp ${LW_ROOT}/src/game/*.cpp ${LW_ROOT}/src/platform/*.cpp)

if(ANDROID)
  add_library(main SHARED ${LW_APP_SRC})
  target_link_libraries(main PRIVATE lw_sim lw_audio lw_core SDL3::SDL3-shared GLESv3 EGL android log)
  target_compile_options(main PRIVATE ${LW_WARN})
  target_link_options(main PRIVATE -Wl,--no-undefined -Wl,-z,max-page-size=16384)
  add_dependencies(main lw_shaders)
elseif(EMSCRIPTEN)
  # One thread (a page served over plain HTTP has no SharedArrayBuffer), WebGL 2 for OpenGL ES 3.0, the canvas and the
  # loading line from web/shell.html; index.html, index.js and index.wasm in the build directory.
  add_executable(lightwell ${LW_APP_SRC})
  set_target_properties(lightwell PROPERTIES OUTPUT_NAME index SUFFIX ".html")
  target_link_libraries(lightwell PRIVATE lw_sim lw_audio lw_core SDL3::SDL3-static)
  target_compile_options(lightwell PRIVATE ${LW_WARN})
  target_link_options(lightwell PRIVATE -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sGL_ENABLE_GET_PROC_ADDRESS=1
    -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=64MB -sSTACK_SIZE=2MB -sENVIRONMENT=web
    "SHELL:--shell-file ${LW_ROOT}/web/shell.html" $<$<CONFIG:Release>:-O3>)
  set_property(TARGET lightwell APPEND PROPERTY LINK_DEPENDS ${LW_ROOT}/web/shell.html)
  add_dependencies(lightwell lw_shaders)
else()
  add_executable(lightwell ${LW_APP_SRC})
  target_include_directories(lightwell SYSTEM PRIVATE ${LW_TP}/khronos)
  target_link_libraries(lightwell PRIVATE lw_sim lw_audio lw_core SDL3::SDL3-static)
  target_compile_options(lightwell PRIVATE ${LW_WARN})
  target_link_options(lightwell PRIVATE ${LW_STATIC_LINK})
  add_dependencies(lightwell lw_shaders)

  # The headless tool and the tests link the simulation, the audio and the game's pure parts (no GL).
  set(LW_PURE_GAME_SRC)
  foreach(f feedback.cpp save.cpp gesture.cpp)
    if(EXISTS ${LW_ROOT}/src/game/${f})
      list(APPEND LW_PURE_GAME_SRC ${LW_ROOT}/src/game/${f})
    endif()
  endforeach()
  file(GLOB LW_TOOL_EXTRA CONFIGURE_DEPENDS ${LW_ROOT}/src/tools/audio_render.cpp)
  add_executable(lightwell_headless ${LW_ROOT}/src/tools/headless.cpp ${LW_TOOL_EXTRA} ${LW_PURE_GAME_SRC})
  target_link_libraries(lightwell_headless PRIVATE lw_sim lw_audio lw_core)
  target_compile_options(lightwell_headless PRIVATE ${LW_WARN})
  target_link_options(lightwell_headless PRIVATE ${LW_STATIC_LINK})

  add_executable(lightwell_tests ${LW_ROOT}/src/tools/tests.cpp ${LW_ROOT}/src/tools/tests_sim.cpp ${LW_PURE_GAME_SRC})
  target_link_libraries(lightwell_tests PRIVATE lw_sim lw_audio lw_core)
  target_compile_options(lightwell_tests PRIVATE ${LW_WARN})
  target_link_options(lightwell_tests PRIVATE ${LW_STATIC_LINK})
endif()
