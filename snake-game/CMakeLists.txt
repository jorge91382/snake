# Minimum CMake version. CLion's default toolchains (including MinGW on Windows)
# work well with 3.16 and newer.
cmake_minimum_required(VERSION 3.16)

# Project name (the runnable program is still called "snake" below).
project(SnakeGame)

# Use C++17, which CLion / MinGW and g++ all support.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Turn on helpful compiler warnings and treat them as errors so problems
# do not slip through. Also tell the compiler that this source file is
# UTF-8, because the game uses symbols such as ● and ★.
# MinGW (CLion's common default on Windows) and g++ use -Wall / -Wextra.
# MSVC (Visual Studio's compiler) uses different flags, so we check first.
if(MSVC)
    add_compile_options(/W4 /WX /utf-8)
else()
    add_compile_options(-Wall -Wextra -Werror -finput-charset=UTF-8 -fexec-charset=UTF-8)
endif()

# Build an executable named "snake" from our source file.
# On Windows this is a console program by default (a terminal window is used).
add_executable(snake src/main.cpp)
