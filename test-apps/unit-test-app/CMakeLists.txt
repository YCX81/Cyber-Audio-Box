# The following lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)

# Add extra component directories (point to the root components directory)
set(EXTRA_COMPONENT_DIRS
    "../../components"
)

# Include ESP-IDF components
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(unit_test_app)
