cmake_minimum_required(VERSION 3.13)

if(POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT
      "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>")
endif()

project(EngineCmakeApp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)



# === Vulkan — ДО целей, которые его используют ===
find_package(Vulkan REQUIRED)
message(STATUS "Vulkan found: ${Vulkan_FOUND}")
message(STATUS "Vulkan include dirs: ${Vulkan_INCLUDE_DIRS}")

# === GLFW — ДО add_subdirectory(EngineCmake) ===
set(GLFW_DIR "${PROJECT_SOURCE_DIR}/../../Library/glfw")
get_filename_component(GLFW_DIR "${GLFW_DIR}" ABSOLUTE)
message(STATUS "GLFW_DIR = ${GLFW_DIR}")

if(NOT EXISTS "${GLFW_DIR}/include/GLFW/glfw3.h")
  message(FATAL_ERROR "glfw3.h не найден в ${GLFW_DIR}/include/GLFW")
endif()
if(NOT EXISTS "${GLFW_DIR}/lib-vc2022/glfw3.lib")
  message(FATAL_ERROR "glfw3.lib не найден в ${GLFW_DIR}/lib-vc2022")
endif()

add_library(glfw STATIC IMPORTED)
set_target_properties(glfw PROPERTIES
    IMPORTED_LOCATION             "${GLFW_DIR}/lib-vc2022/glfw3.lib"
    INTERFACE_INCLUDE_DIRECTORIES "${GLFW_DIR}/include"
)

# === GLFW — ДО add_subdirectory(EngineCmake) ===
set(GLM_DIR "${PROJECT_SOURCE_DIR}/../../Library/glm")
get_filename_component(GLM_DIR "${GLM_DIR}" ABSOLUTE)
message(STATUS "GLM_DIR = ${GLM_DIR}")

if(NOT EXISTS "${GLM_DIR}/glm/glm.hpp")
  message(FATAL_ERROR "glm.hpp не найден в ${GLM_DIR}/glm")
endif()

add_library(glm INTERFACE IMPORTED)
set_target_properties(glm PROPERTIES
    INTERFACE_INCLUDE_DIRECTORIES "${GLM_DIR}"
)

# === STB ===
set(STB_ROOT "${PROJECT_SOURCE_DIR}/../../Library/stb-master")
get_filename_component(STB_ROOT "${STB_ROOT}" ABSOLUTE)

# Ищем stb_image.h в STB_ROOT и на один уровень глубже
find_path(STB_INCLUDE_DIR
    NAMES stb_image.h
    PATHS "${STB_ROOT}" "${STB_ROOT}/stb"
)

if(NOT STB_INCLUDE_DIR)
    message(FATAL_ERROR "stb_image.h не найден в ${STB_ROOT}")
endif()

message(STATUS "STB_INCLUDE_DIR = ${STB_INCLUDE_DIR}")

add_library(stb INTERFACE IMPORTED)
set_target_properties(stb PROPERTIES
    INTERFACE_INCLUDE_DIRECTORIES "${STB_INCLUDE_DIR}"
)

# === ImGui ===
set(IMGUI_DIR "${PROJECT_SOURCE_DIR}/../../Library/imgui")
get_filename_component(IMGUI_DIR "${IMGUI_DIR}" ABSOLUTE)
message(STATUS "IMGUI_DIR = ${IMGUI_DIR}")

if(NOT EXISTS "${IMGUI_DIR}/imgui.h")
  message(FATAL_ERROR "imgui.h не найден в ${IMGUI_DIR}")
endif()

if(NOT EXISTS "${IMGUI_DIR}/backends/imgui_impl_vulkan.h")
  message(FATAL_ERROR "imgui_impl_vulkan.h не найден в ${IMGUI_DIR}/backends")
endif()

add_library(imgui STATIC
    "${IMGUI_DIR}/imgui.cpp"
    "${IMGUI_DIR}/imgui_draw.cpp"
    "${IMGUI_DIR}/imgui_widgets.cpp"
    "${IMGUI_DIR}/imgui_tables.cpp"
    "${IMGUI_DIR}/imgui_demo.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_vulkan.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_glfw.cpp"
    "${IMGUI_DIR}/misc/cpp/imgui_stdlib.cpp"
)

target_include_directories(imgui PUBLIC
    "${IMGUI_DIR}"
    "${IMGUI_DIR}/backends"
    "${IMGUI_DIR}/misc/cpp"
)

target_link_libraries(imgui PUBLIC Vulkan::Vulkan glfw)

# === Подпроект-движок ===
add_subdirectory(EngineCmake)

# === Приложение ===
add_executable(my_app main.cpp "Application/Application.h" "Application/Application.cpp")
target_link_libraries(my_app PRIVATE EngineCmake glfw Vulkan::Vulkan  stb)

# Копируем textures рядом с my_app.exe после каждой сборки
add_custom_command(TARGET my_app POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${PROJECT_SOURCE_DIR}/textures"
        "$<TARGET_FILE_DIR:my_app>/textures"
    COMMENT "Copying textures to $<TARGET_FILE_DIR:my_app>/textures"
)

# Копируем textures рядом с my_app.exe после каждой сборки
add_custom_command(TARGET my_app POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${PROJECT_SOURCE_DIR}/shaders"
        "$<TARGET_FILE_DIR:my_app>/shaders"
    COMMENT "Copying shaders to $<TARGET_FILE_DIR:my_app>/shaders"
)

# Чтобы F5 в Visual Studio запускал процесс с рабочей директорией рядом с .exe
set_target_properties(my_app PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:my_app>"
)

if(MSVC)
  add_link_options("$<$<CONFIG:Debug,RelWithDebInfo>:/INCREMENTAL>")
endif()