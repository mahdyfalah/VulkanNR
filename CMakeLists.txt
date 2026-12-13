cmake_minimum_required(VERSION 3.19)
project(vulkannr LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Vulkan REQUIRED COMPONENTS glslc)

include(FetchContent)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(glfw GIT_REPOSITORY https://github.com/glfw/glfw.git GIT_TAG 3.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(glfw)

# Every shader in shaders/ is compiled to build/shaders/<file name>.spv, e.g. triangle.vert -> triangle.vert.spv.
set(SHADER_DIR ${CMAKE_BINARY_DIR}/shaders)
file(GLOB SHADER_SOURCES CONFIGURE_DEPENDS shaders/*.vert shaders/*.frag shaders/*.comp)
foreach(source ${SHADER_SOURCES})
    get_filename_component(name ${source} NAME)
    set(spv ${SHADER_DIR}/${name}.spv)
    add_custom_command(
        OUTPUT ${spv}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${SHADER_DIR}
        COMMAND Vulkan::glslc ${source} -o ${spv}
        DEPENDS ${source})
    list(APPEND SHADER_SPVS ${spv})
endforeach()
add_custom_target(shaders DEPENDS ${SHADER_SPVS})

add_executable(vulkannr
    src/main.cpp
    src/window.cpp
    src/vulkan_context.cpp
    src/swapchain.cpp
    src/renderer.cpp
    src/triangle_pass.cpp)
target_link_libraries(vulkannr PRIVATE Vulkan::Vulkan glfw)
target_compile_definitions(vulkannr PRIVATE
    SHADER_DIR="${SHADER_DIR}"
    VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
    VULKAN_HPP_HANDLE_ERROR_OUT_OF_DATE_AS_SUCCESS)
add_dependencies(vulkannr shaders)

# GPU compute sanity check: c = a + b, compared with the CPU.
add_executable(vector_add_test tests/vector_add.cpp)
target_link_libraries(vector_add_test PRIVATE Vulkan::Vulkan)
target_compile_definitions(vector_add_test PRIVATE SHADER_DIR="${SHADER_DIR}")
add_dependencies(vector_add_test shaders)
