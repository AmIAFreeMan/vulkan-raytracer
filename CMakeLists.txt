cmake_minimum_required(VERSION 3.15)
project(Raytracer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(RAYTRACER_WERROR "Treat compiler warnings as errors" OFF)
option(RAYTRACER_ENABLE_ASAN "Enable AddressSanitizer and UndefinedBehaviorSanitizer (GCC/Clang)" OFF)

find_package(Vulkan REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED sdl2)

find_program(GLSLC_EXECUTABLE NAMES glslc HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/x86_64/bin")
if(NOT GLSLC_EXECUTABLE)
    message(FATAL_ERROR "glslc not found! Install the Vulkan SDK or add glslc to your PATH.")
endif()

set(PROJECT_SOURCES
    src/app/main.cpp
    src/app/App.cpp
    src/scene/SceneManager.cpp
    src/ui/BitmapFont.cpp
    src/ui/UIMath.cpp
    src/ui/BlenderUI.cpp
    src/vulkan/VulkanContext.cpp
    src/vulkan/VulkanSwapchain.cpp
    src/vulkan/VulkanBuffer.cpp
    src/vulkan/VulkanPipeline.cpp
    src/vulkan/VulkanRenderer.cpp
)

set(PROJECT_HEADERS
    include/app/VulkanApp.h
    include/scene/SceneManager.h
    include/ui/BitmapFont.h
    include/ui/UIMath.h
    include/ui/BlenderUI.h
)

add_executable(Raytracer ${PROJECT_SOURCES} ${PROJECT_HEADERS})

target_include_directories(Raytracer PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${Vulkan_INCLUDE_DIRS}
    ${SDL2_INCLUDE_DIRS}
)

target_link_libraries(Raytracer PRIVATE
    Vulkan::Vulkan
    ${SDL2_LIBRARIES}
)

if(SDL2_LIBRARY_DIRS)
    target_link_directories(Raytracer PRIVATE ${SDL2_LIBRARY_DIRS})
endif()

if(MSVC)
    target_compile_options(Raytracer PRIVATE /W4 /permissive-)
    if(RAYTRACER_WERROR)
        target_compile_options(Raytracer PRIVATE /WX)
    endif()
else()
    target_compile_options(Raytracer PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    if(RAYTRACER_WERROR)
        target_compile_options(Raytracer PRIVATE -Werror)
    endif()
    if(RAYTRACER_ENABLE_ASAN)
        target_compile_options(Raytracer PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -g)
        target_link_options(Raytracer PRIVATE -fsanitize=address,undefined)
    endif()
endif()

set(SHADER_SRC "${CMAKE_CURRENT_SOURCE_DIR}/shaders/raytrace.comp")
set(SHADER_OUT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/shaders")
set(SHADER_SPV "${SHADER_OUT_DIR}/raytrace.comp.spv")

add_custom_command(
    OUTPUT "${SHADER_SPV}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${SHADER_OUT_DIR}"
    COMMAND "${GLSLC_EXECUTABLE}" "${SHADER_SRC}" -o "${SHADER_SPV}"
    DEPENDS "${SHADER_SRC}"
    COMMENT "Compiling compute shader: ${SHADER_SRC} -> ${SHADER_SPV}"
    VERBATIM
)

add_custom_target(RaytracerShaders DEPENDS "${SHADER_SPV}")
add_dependencies(Raytracer RaytracerShaders)