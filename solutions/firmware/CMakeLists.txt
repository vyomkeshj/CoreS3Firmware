# The following lines of boilerplate have to be in your project's CMakeLists
# in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.5)

# include($ENV{ADF_PATH}/CMakeLists.txt)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

if("${IDF_TARGET}" STREQUAL "esp32p4")
    set(EXTRA_COMPONENT_DIRS "$ENV{IDF_PATH}/examples/ethernet/basic/components/ethernet_init")
endif()

list(APPEND EXTRA_COMPONENT_DIRS "../../components")

list(APPEND EXTRA_COMPONENT_DIRS "../common")

if(NOT DEFINED ENV{OPENAI_API_KEY})
  message(WARNING "Env variable OPENAI_API_KEY not set, using hardcoded key")
  set(OPENAI_API_KEY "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")
else()
  set(OPENAI_API_KEY "$ENV{OPENAI_API_KEY}")
endif()

add_compile_definitions(OPENAI_API_KEY="${OPENAI_API_KEY}")

project(firmware)
