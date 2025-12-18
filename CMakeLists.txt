cmake_minimum_required(VERSION 3.10)
project(NanoMatch)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find Threads (pthread)
find_package(Threads REQUIRED)

include_directories(include)

# Main Executable
add_executable(matching_engine src/main.cpp src/matching_engine.cpp)
target_link_libraries(matching_engine PRIVATE Threads::Threads)

# Benchmark Executable
add_executable(run_benchmark benchmarks/latency_benchmark.cpp src/matching_engine.cpp)
target_link_libraries(run_benchmark PRIVATE Threads::Threads)
