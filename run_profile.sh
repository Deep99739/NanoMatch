#!/bin/bash
set -e # Exit immediately if a command exits with a non-zero status.

# Define build directory
BUILD_DIR="build"

echo "========================================"
echo "   Building LockFree Matching Engine"
echo "========================================"

# Create build directory if it doesn't exist
if [ ! -d "$BUILD_DIR" ]; then
  mkdir "$BUILD_DIR"
  echo "Created $BUILD_DIR directory."
fi

# Navigate to build directory
cd "$BUILD_DIR"

# Run CMake and Make
echo "Running CMake..."
cmake ..
echo "Compiling..."
make -j$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 1)

echo "========================================"
echo "   Build Complete"
echo "========================================"

# Determine what to run based on the first argument
if [ "$1" == "benchmark" ]; then
    echo "   Running Benchmark Suite"
    echo "========================================"
    
    if [ -f "./run_benchmark" ]; then
        ./run_benchmark
        
        echo "========================================"
        echo "   Benchmark Results"
        echo "========================================"
        # Check where the results were written (cwd is build)
        if [ -f "benchmark_results.txt" ]; then
            cat benchmark_results.txt
            # Move it to project root for visibility if needed, or just leave it
            # cp benchmark_results.txt ../benchmark_results.txt
        elif [ -f "../benchmark_results.txt" ]; then
             cat "../benchmark_results.txt"
        fi
    else
        echo "Error: run_benchmark executable not found!"
        exit 1
    fi

else
    echo "   Running Matching Engine"
    echo "========================================"
    
    if [ -f "./matching_engine" ]; then
        ./matching_engine
    else
        echo "Error: matching_engine executable not found!"
        exit 1
    fi
fi
