# For more information about using CMake with Android Studio, read the
# documentation: https://d.android.com/studio/projects/add-native-code.html

cmake_minimum_required(VERSION 3.22.1)

project("sms3dmap")

# 指定 C++ 标准为 C++20，并强制要求编译器必须支持
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 添加子目录
add_subdirectory(freetype)

# Creates your game shared library. The name must be the same as the
# one used for loading in your Kotlin/Java or AndroidManifest.txt files.
add_library(sms3dmap SHARED
        AndroidOut.cpp
        lz4.c
        smol-atlas.cpp
        SolTrack.c
        solar_track.cpp
        third_party/lzma/LzmaDec.c
        SMS3Dmap.cpp)

# Searches for a package provided by the game activity dependency
find_package(game-activity REQUIRED CONFIG)

# Forces the linker to keep the JNI entry point for GameActivity
set(CMAKE_SHARED_LINKER_FLAGS
        "${CMAKE_SHARED_LINKER_FLAGS} -u Java_com_google_androidgamesdk_GameActivity_initializeNativeCode")

# Configure libraries CMake uses to link your target library.
target_link_libraries(sms3dmap
        # The game activity
        game-activity::game-activity_static

        freetype

        # EGL and other dependent libraries required for drawing
        # and interacting with Android system
        EGL
        GLESv3
        jnigraphics
        android
        log
        z)

target_include_directories(sms3dmap PRIVATE
        freetype/include
)

#为调试模式禁用优化，防止某些变量不可见
set(CMAKE_CXX_FLAGS_DEBUG "-O0 -g -DDEBUG")
set(CMAKE_C_FLAGS_DEBUG "-O0 -g -DDEBUG")