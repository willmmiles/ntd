if(ESP_PLATFORM)
  idf_component_register(INCLUDE_DIRS "src")
  target_compile_definitions(${COMPONENT_LIB} INTERFACE NTD_CHECKS=${CONFIG_NTD_CHECKS})
  target_compile_features(${COMPONENT_LIB} INTERFACE cxx_std_11)
  return()
endif()

cmake_minimum_required(VERSION 3.16)
project(ntd VERSION 0.1.0 LANGUAGES CXX)

add_library(ntd INTERFACE)
add_library(ntd::ntd ALIAS ntd)
target_include_directories(ntd INTERFACE src)
target_compile_features(ntd INTERFACE cxx_std_11)
