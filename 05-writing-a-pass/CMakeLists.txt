# Build the pass as a loadable plugin (a MODULE library). LLVM symbols are left
# undefined and resolved from the `opt` process at load time — that's why we do
# NOT link LLVM libraries here, and why macOS needs dynamic_lookup.
#
#   source ../env.sh
#   cmake -S . -B build -G Ninja -DLLVM_DIR="$(llvm-config --cmakedir)"
#   cmake --build build
#   opt -load-pass-plugin=./build/libInstCount.dylib -passes=count-insts \
#       -disable-output examples/sample.ll
cmake_minimum_required(VERSION 3.20)
project(inst_count_pass C CXX)

find_package(LLVM REQUIRED CONFIG)

add_library(InstCount MODULE InstCount.cpp)
target_compile_features(InstCount PRIVATE cxx_std_17)
target_include_directories(InstCount PRIVATE ${LLVM_INCLUDE_DIRS})
target_compile_definitions(InstCount PRIVATE ${LLVM_DEFINITIONS})

# Resolve LLVM symbols from the host process at dlopen time (macOS).
if(APPLE)
  target_link_options(InstCount PRIVATE -Wl,-undefined,dynamic_lookup)
endif()
