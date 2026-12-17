cmake_minimum_required(VERSION 3.21)
project(doodlebold_sai_plugin LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# The plugin is loaded from a copy of itself in a sandbox: it carries its C++ runtime inside (here, and the static flags below).
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(SAI_PLUGIN_TESTS "Build the tests (needs GoogleTest)" ON)
set(SAI_PLUGIN_PRIVATE_SAMPLES "" CACHE PATH
    "A folder of the owner's own .sai and .sai2 files, kept out of the repository: the tests then check the plugin on them too")
set(DOODLEBOLD_SOURCE_DIR "" CACHE PATH
    "A Doodlebold checkout, only read: the tests then also run the plugin in Doodlebold's own plugin host, built from it")

# The plugin's code, apart from its entry point, so the tests can reach its parts.
add_library(sai_plugin_code STATIC
  src/Sai1Reader.cpp src/Sai2Reader.cpp src/Sai2Tiles.cpp src/SaiBlendModes.cpp src/SaiCipher.cpp src/SaiKey.cpp src/SaiLayerFile.cpp src/SaiRaster.cpp
  src/SaiText.cpp src/SaiVfsReader.cpp)
target_include_directories(sai_plugin_code PUBLIC src include)
set_target_properties(sai_plugin_code PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
if(MSVC)
  target_compile_options(sai_plugin_code PRIVATE /W4)
else()
  target_compile_options(sai_plugin_code PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
endif()

# The plugin: sai.so / sai.dll / sai.dylib, exporting only doodlebold_plugin_entry.
add_library(sai MODULE src/Plugin.cpp)
target_link_libraries(sai PRIVATE sai_plugin_code)
set_target_properties(sai PROPERTIES PREFIX "" CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
if(APPLE)
  set_target_properties(sai PROPERTIES SUFFIX ".dylib")  # CMake names a macOS module .so; Doodlebold looks for .dylib
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_link_options(sai PRIVATE -Wl,--exclude-libs,ALL -Wl,--no-undefined)
  # The C++ runtime inside the plugin where the system has its static library (Fedora: libstdc++-static), so the plugin
  # doesn't depend on the user's. Without it the plugin uses the system's libstdc++.so, which doodlebold-plugin-host, a C++
  # program itself, has loaded already.
  include(CheckLinkerFlag)
  check_linker_flag(CXX -static-libstdc++ SAI_PLUGIN_HAS_STATIC_LIBSTDCXX)
  if(SAI_PLUGIN_HAS_STATIC_LIBSTDCXX)
    target_link_options(sai PRIVATE -static-libstdc++ -static-libgcc)
  else()
    message(STATUS "No static libstdc++: the plugin will need the system's libstdc++.so")
  endif()
endif()

if(SAI_PLUGIN_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
