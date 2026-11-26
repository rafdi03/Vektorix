cmake_minimum_required(VERSION 3.20)
project(Vektorix VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MINGW)
    set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG -s")
endif()

include(FetchContent)

# Matikan build contoh, test, dan target uninstall bawaan GLFW & Eigen
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)

set(EIGEN_BUILD_DOC OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(EIGEN_BUILD_PKGCONFIG OFF CACHE BOOL "" FORCE)

# 1. GLFW
FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW TRUE
)

# 2. Dear ImGui
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.5
    GIT_SHALLOW TRUE
)

# 3. ImPlot
FetchContent_Declare(
    implot
    GIT_REPOSITORY https://github.com/epezent/implot.git
    GIT_TAG v0.16
    GIT_SHALLOW TRUE
)

# 4. ImPlot3D (tanpa CMakeLists sendiri, sumber diambil manual)
FetchContent_Declare(
    implot3d
    GIT_REPOSITORY https://github.com/brenocq/implot3d.git
    GIT_TAG v0.5
    GIT_SHALLOW TRUE
)

# 5. Eigen (Header-only, cukup di-populate tanpa menjalankan CMakeLists internalnya)
FetchContent_Declare(
    eigen
    GIT_REPOSITORY https://gitlab.com/libeigen/eigen.git
    GIT_TAG 3.4.0
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(glfw imgui implot)
FetchContent_Populate(implot3d)
FetchContent_Populate(eigen)

# Kompilasi sumber ImGui & ImPlot
add_library(imgui_lib STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    ${implot_SOURCE_DIR}/implot.cpp
    ${implot_SOURCE_DIR}/implot_items.cpp
    ${implot3d_SOURCE_DIR}/implot3d.cpp
    ${implot3d_SOURCE_DIR}/implot3d_items.cpp
    ${implot3d_SOURCE_DIR}/implot3d_meshes.cpp
)

target_include_directories(imgui_lib PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
    ${implot_SOURCE_DIR}
    ${implot3d_SOURCE_DIR}
)
target_link_libraries(imgui_lib PUBLIC glfw opengl32)

# Executable Utama Vektorix
add_executable(Vektorix src/main.cpp)

if(WIN32)
    target_sources(Vektorix PRIVATE resources/vektorix.rc)
endif()

target_include_directories(Vektorix PRIVATE src ${eigen_SOURCE_DIR})
target_link_libraries(Vektorix PRIVATE imgui_lib windowscodecs ole32 comdlg32)

# Static linking untuk portable build (MinGW)
if(MINGW)
    target_link_options(Vektorix PRIVATE
        -static-libgcc
        -static-libstdc++
        -static
        -mwindows
    )
endif()

# Copy assets next to Vektorix.exe after build
add_custom_command(TARGET Vektorix POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:Vektorix>/assets"
    COMMENT "Copying assets next to Vektorix.exe"
)

option(VEKTORIX_BUILD_TESTS "Build Vektorix core tests" ON)
if(VEKTORIX_BUILD_TESTS)
    enable_testing()
    add_executable(VektorixCoreTests tests/core_tests.cpp)
    target_include_directories(VektorixCoreTests PRIVATE src ${eigen_SOURCE_DIR})
    target_link_libraries(VektorixCoreTests PRIVATE windowscodecs ole32)
    add_test(NAME VektorixCoreTests COMMAND VektorixCoreTests)

    add_executable(VektorixValidationTests tests/validate_15_problems.cpp)
    target_include_directories(VektorixValidationTests PRIVATE src ${eigen_SOURCE_DIR})
    target_link_libraries(VektorixValidationTests PRIVATE windowscodecs ole32)
    add_test(NAME VektorixValidationTests COMMAND VektorixValidationTests)
endif()