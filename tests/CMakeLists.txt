find_package(GTest REQUIRED)
include(GoogleTest)

# libsai, for the tests only: an independent decryption and reader to check the plugin's own against (it reads from a path;
# tests aren't sandboxed). Its own CMakeLists sets options for every target, so it isn't added whole. And the PNG reader
# libsai's samples carry, for SAI's own PNG exports of the sample files.
set(LIBSAI_DIR "${PROJECT_SOURCE_DIR}/third_party/libsai")
file(GLOB LIBSAI_SOURCES "${LIBSAI_DIR}/source/*.cpp")
add_library(libsai STATIC ${LIBSAI_SOURCES})
target_include_directories(libsai PUBLIC "${LIBSAI_DIR}/include")
# libsai's asserts are size guesses, not checks of the file (its flattened-picture reader asserts a tile row is at least as long
# as unpacked, which well-compressed tiles aren't): off in every build, as in a release.
target_compile_definitions(libsai PRIVATE NDEBUG)
add_library(stb_image STATIC "${LIBSAI_DIR}/samples/stb_image.c")
target_include_directories(stb_image PUBLIC "${LIBSAI_DIR}/samples")

add_executable(sai_plugin_tests FakeHost.cpp SaiPages.cpp TestCipher.cpp OpenSai1Test.cpp CipherTest.cpp RobustnessTest.cpp Sai2TilesTest.cpp OpenSai2Test.cpp
                                PrivateSamplesTest.cpp)
target_link_libraries(sai_plugin_tests PRIVATE sai_plugin_code libsai stb_image GTest::gtest_main ${CMAKE_DL_LIBS})
target_compile_definitions(sai_plugin_tests PRIVATE SAI_PLUGIN_PATH="$<TARGET_FILE:sai>"
                           SAI_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/libsai-samples"
                           SAI_LAB_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/sai2-lab"
                           SAI_PRIVATE_SAMPLES="${SAI_PLUGIN_PRIVATE_SAMPLES}")
add_dependencies(sai_plugin_tests sai)
gtest_discover_tests(sai_plugin_tests DISCOVERY_MODE PRE_TEST)

# Doodlebold's own plugin host, built unchanged from a Doodlebold checkout, and the plugin run in it (Linux: the helper's
# seccomp filter and memory limit are Linux's; on Windows it needs the AppContainer Doodlebold starts it in).
if(DOODLEBOLD_SOURCE_DIR AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set(HOST_SOURCES "${DOODLEBOLD_SOURCE_DIR}/src/plugin_host")
  if(NOT EXISTS "${HOST_SOURCES}/PluginHostMain.cpp")
    message(FATAL_ERROR "DOODLEBOLD_SOURCE_DIR has no src/plugin_host/PluginHostMain.cpp")
  endif()
  add_executable(doodlebold-plugin-host "${HOST_SOURCES}/PluginHostMain.cpp" "${HOST_SOURCES}/PluginHostRestrictions.cpp")
  target_include_directories(doodlebold-plugin-host PRIVATE "${DOODLEBOLD_SOURCE_DIR}/src" "${DOODLEBOLD_SOURCE_DIR}/plugins/include")
  target_link_libraries(doodlebold-plugin-host PRIVATE ${CMAKE_DL_LIBS})

  add_executable(sai_plugin_host_tests FakeHost.cpp SaiPages.cpp TestCipher.cpp RealHostTest.cpp)
  target_include_directories(sai_plugin_host_tests PRIVATE "${DOODLEBOLD_SOURCE_DIR}/src")
  target_link_libraries(sai_plugin_host_tests PRIVATE sai_plugin_code libsai GTest::gtest_main ${CMAKE_DL_LIBS})
  target_compile_definitions(sai_plugin_host_tests PRIVATE SAI_PLUGIN_PATH="$<TARGET_FILE:sai>"
                             DOODLEBOLD_PLUGIN_HOST="$<TARGET_FILE:doodlebold-plugin-host>"
                             SAI_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/libsai-samples"
                           SAI_LAB_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/sai2-lab")
  add_dependencies(sai_plugin_host_tests sai doodlebold-plugin-host)
  gtest_discover_tests(sai_plugin_host_tests DISCOVERY_MODE PRE_TEST)
endif()
