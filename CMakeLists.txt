cmake_minimum_required(VERSION 3.23)
project(gorilla-audio LANGUAGES C CXX)

find_package(Threads REQUIRED)
include(FetchContent)
FetchContent_Declare(miniaudio
    URL https://codeload.github.com/mackron/miniaudio/tar.gz/f40cf03f80cdb7e741d43e53b7e706e8c1394bcf
    SOURCE_SUBDIR gorilla-source-only
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(miniaudio)

add_library(gorilla-audio src/audio_mixer.cpp src/miniaudio.c)
target_compile_features(gorilla-audio PUBLIC cxx_std_20)
target_include_directories(gorilla-audio PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_include_directories(gorilla-audio SYSTEM PRIVATE "${miniaudio_SOURCE_DIR}")
target_link_libraries(gorilla-audio PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
if(UNIX AND NOT APPLE)
    target_link_libraries(gorilla-audio PRIVATE m)
endif()

if(PROJECT_IS_TOP_LEVEL)
    enable_testing()
    set(TEST_TARGET unit-tests)
else()
    set(TEST_TARGET gorilla-audio-unit-tests)
endif()
add_executable(${TEST_TARGET} EXCLUDE_FROM_ALL tests/unit_tests.cpp)
target_link_libraries(${TEST_TARGET} PRIVATE gorilla-audio)
add_test(NAME audio.pcm_mix COMMAND ${TEST_TARGET} pcm-mix)
