cmake_minimum_required(VERSION 3.16)
project(edge_yolo_stub CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT DEFINED NCNN_INCLUDE_DIR)
  message(FATAL_ERROR "NCNN_INCLUDE_DIR not set")
endif()
if(NOT DEFINED NCNN_BUILD_DIR)
  message(FATAL_ERROR "NCNN_BUILD_DIR not set")
endif()

add_executable(edge_yolo_stub main.cpp)

target_include_directories(edge_yolo_stub PRIVATE
  ${NCNN_INCLUDE_DIR}
  ${NCNN_BUILD_DIR}/src
  ${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb
)

# OpenMP (NCNN built with NCNN_OPENMP=ON)
find_package(OpenMP REQUIRED)

target_link_libraries(edge_yolo_stub PRIVATE
  ${NCNN_BUILD_DIR}/src/libncnn.a
  OpenMP::OpenMP_CXX
  pthread
  dl
  m
)
