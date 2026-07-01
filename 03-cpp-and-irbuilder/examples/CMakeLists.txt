# The way real LLVM projects build: let CMake find the installed LLVM and hand
# you its include dirs + libraries. Equivalent to the llvm-config one-liner, but
# scales to many files and is how the LLVM tree itself builds.
#
#   source ../../env.sh
#   cmake -S . -B build -G Ninja -DLLVM_DIR="$(llvm-config --cmakedir)"
#   cmake --build build
#   ./build/build_ir
cmake_minimum_required(VERSION 3.20)
project(cpp_irbuilder C CXX)   # LLVM's CMake config runs a C-language check

find_package(LLVM REQUIRED CONFIG)
message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")

add_executable(build_ir build_ir.cpp)
target_compile_features(build_ir PRIVATE cxx_std_17)   # LLVM 22 headers need C++17
target_include_directories(build_ir PRIVATE ${LLVM_INCLUDE_DIRS})
target_compile_definitions(build_ir PRIVATE ${LLVM_DEFINITIONS})

# Map the high-level component "core" to the concrete libraries to link.
llvm_map_components_to_libnames(LLVM_LIBS core)
target_link_libraries(build_ir PRIVATE ${LLVM_LIBS})
