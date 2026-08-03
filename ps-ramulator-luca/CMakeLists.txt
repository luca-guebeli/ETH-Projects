cmake_minimum_required(VERSION 3.15)

# Project Name
project(TraceVis)

# C++ Standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Source Files
file(GLOB SRC_FILES
    "${CMAKE_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_SOURCE_DIR}/src/*.h"
)

# ImGui Source Files (including DirectX9 and Win32 backends)
file(GLOB IMGUI_FILES
    "${CMAKE_SOURCE_DIR}/vendor/ImGui/*.cpp"
    "${CMAKE_SOURCE_DIR}/vendor/ImGui/*.h"
)

# Include DirectX9 and Win32 backend files
set(IMGUI_BACKEND_FILES
    "${CMAKE_SOURCE_DIR}/vendor/ImGui/backends/imgui_impl_dx9.cpp"
    "${CMAKE_SOURCE_DIR}/vendor/ImGui/backends/imgui_impl_dx9.h"
    "${CMAKE_SOURCE_DIR}/vendor/ImGui/backends/imgui_impl_win32.cpp"
    "${CMAKE_SOURCE_DIR}/vendor/ImGui/backends/imgui_impl_win32.h"
)

# Include Directories
include_directories(
    "${CMAKE_SOURCE_DIR}/src"
    "${CMAKE_SOURCE_DIR}/vendor/ImGui"
    "${CMAKE_SOURCE_DIR}/vendor/ImGui/backends"
    "${CMAKE_SOURCE_DIR}/vendor/ImGui/misc"
)

# Executable Target
add_executable(${PROJECT_NAME} ${SRC_FILES} ${IMGUI_FILES} ${IMGUI_BACKEND_FILES})

# Link Required Libraries for DirectX 9
target_link_libraries(${PROJECT_NAME} d3d9 d3dcompiler)

# Output Directory
set_target_properties(${PROJECT_NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

# Copy Fonts Directory to the Output Directory
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/x64/Debug/Fonts"
        "$<TARGET_FILE_DIR:${PROJECT_NAME}>/Fonts"
)

# Preprocessor Definitions for ImGui DX9
target_compile_definitions(${PROJECT_NAME} PRIVATE IMGUI_USE_DIRECTX9)