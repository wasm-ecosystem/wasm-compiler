cmake_minimum_required(VERSION 3.18)
project(vb_fuzz_native_bindings LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

get_filename_component(REPOSITORY_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)

if(NOT DEFINED CXX_TARGET)
  if(CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
    set(CXX_TARGET "x86_64")
  elseif(CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
    set(CXX_TARGET "aarch64")
  else()
    message(FATAL_ERROR "Unsupported host architecture for the debugger fuzz binding: ${CMAKE_HOST_SYSTEM_PROCESSOR}")
  endif()
endif()

find_package(Python REQUIRED COMPONENTS Interpreter Development.Module)
include("${REPOSITORY_ROOT}/cmake/FuzzDependencies.cmake")

set(PYBIND11_FINDPYTHON ON)
add_subdirectory("${REPOSITORY_ROOT}/thirdparty/pybind11" "${CMAKE_CURRENT_BINARY_DIR}/pybind11")

pybind11_add_module(vb_fuzz_native binding.cpp "${REPOSITORY_ROOT}/fuzz/reference/FuzzTools.cpp")
target_include_directories(vb_fuzz_native PRIVATE "${REPOSITORY_ROOT}/fuzz/reference")
target_link_libraries(vb_fuzz_native PRIVATE Binaryen::Binaryen wabt::wabt)
target_compile_features(vb_fuzz_native PRIVATE cxx_std_20)
