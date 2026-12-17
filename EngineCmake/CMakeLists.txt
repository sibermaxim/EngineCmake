add_library(EngineCmake EngineCmake.cpp EngineCmake.h 
Platform.h Platform.cpp "Renderer.h" "Renderer.cpp" "ApplicationInterface.h")

target_include_directories(EngineCmake PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_compile_features(EngineCmake PUBLIC cxx_std_20)

target_link_libraries(EngineCmake PUBLIC glfw Vulkan::Vulkan)

target_link_libraries(EngineCmake PUBLIC imgui)

# ← ЭТОГО НЕ ХВАТАЛО: GLFW должен быть виден при компиляции Platform.cpp/Platform.h
target_link_libraries(EngineCmake PUBLIC glfw Vulkan::Vulkan glm stb)