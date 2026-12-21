cmake_minimum_required(VERSION 3.22.1)
project(twilight_native LANGUAGES CXX)

add_library(twilight_native SHARED native_bridge.cpp rom_reader.cpp)
target_compile_features(twilight_native PRIVATE cxx_std_17)
target_compile_options(twilight_native PRIVATE -Wall -Wextra -Werror)
target_compile_definitions(twilight_native PRIVATE _FILE_OFFSET_BITS=64)
