cmake_minimum_required(VERSION 3.22.1)
project(motoraudio LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(oboe REQUIRED CONFIG)

add_library(motoraudio SHARED motor_audio.cpp)

target_include_directories(motoraudio PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/vendor/tinysoundfont"
)

target_compile_options(motoraudio PRIVATE -O3 -Wall -Wextra)
target_link_libraries(motoraudio PRIVATE oboe::oboe android log)
