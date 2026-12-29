cmake_minimum_required(VERSION 3.22.1)
project(afterash CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# android/app/src/main/cpp -> <repo>/native/src
get_filename_component(NATIVE_SRC "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../native/src" ABSOLUTE)
if(NOT EXISTS "${NATIVE_SRC}/game/world.hpp")
    message(FATAL_ERROR "Expected engine sources at ${NATIVE_SRC}")
endif()

file(GLOB_RECURSE ENGINE_SRC CONFIGURE_DEPENDS "${NATIVE_SRC}/*.cpp")
list(FILTER ENGINE_SRC EXCLUDE REGEX "/main\\.cpp$")
# w14-lighting: explicit core sources (dedup from the recursive glob).
set(AA_LIGHTING_SRC
    "${NATIVE_SRC}/render/gtao.cpp"
    "${NATIVE_SRC}/render/ibl.cpp"
    "${NATIVE_SRC}/render/postfx.cpp")
list(FILTER ENGINE_SRC EXCLUDE REGEX "/(gtao|ibl|postfx)\\.cpp$")
list(APPEND ENGINE_SRC ${AA_LIGHTING_SRC})

add_library(afterash SHARED android_entry.cpp ${ENGINE_SRC})
target_include_directories(afterash PRIVATE "${NATIVE_SRC}")
target_compile_options(afterash PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter
                       -Wno-missing-field-initializers -fvisibility=hidden)
target_link_options(afterash PRIVATE -Wl,-z,max-page-size=16384)
# GLESv3 exports the ES 3.0 entry points (VAOs, glDrawBuffers) as well as ES 2.0.
target_link_libraries(afterash PRIVATE EGL GLESv3 android log)
