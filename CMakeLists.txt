cmake_minimum_required(VERSION 3.10)

# Set the project name
project(DataRetrieval)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Add executable
add_executable(data_retrieval data_retrieval.cpp)

# Optional: Set compiler flags for debugging and optimization
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_options(data_ret PRIVATE -g -Wall -Wextra)
elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
    target_compile_options(data_ret PRIVATE -O3 -DNDEBUG)
endif()