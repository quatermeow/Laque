cmake_minimum_required(VERSION 3.20)
project(laque LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(LAQUE_WITH_PRESETS "Include optional widget, docking, chart, and editor presets" ON)
option(LAQUE_BUILD_SHARED "Build shared library instead of static library" OFF)
option(LAQUE_BUILD_EXAMPLES "Build hello, selftest, and C ABI test binaries" OFF)

set(LAQUE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")

file(GLOB LAQUE_CORE_SRC
    "${LAQUE_ROOT}/src/core/*.cpp"
    "${LAQUE_ROOT}/src/layout/*.cpp"
    "${LAQUE_ROOT}/src/ui/*.cpp"
    "${LAQUE_ROOT}/src/text/*.cpp"
    "${LAQUE_ROOT}/src/platform/null/*.cpp"
    "${LAQUE_ROOT}/src/render/*.cpp"
    "${LAQUE_ROOT}/src/render/core/*.cpp"
    "${LAQUE_ROOT}/src/render/null/*.cpp"
)

if(LAQUE_WITH_PRESETS)
    file(GLOB LAQUE_PRESET_SRC "${LAQUE_ROOT}/src/presets/*.cpp" "${LAQUE_ROOT}/src/capi/*.cpp")
    list(APPEND LAQUE_CORE_SRC ${LAQUE_PRESET_SRC})
endif()

if(WIN32)
    file(GLOB LAQUE_PLAT_SRC
        "${LAQUE_ROOT}/src/text/dwrite/*.cpp"
        "${LAQUE_ROOT}/src/text/ttf/*.cpp"
        "${LAQUE_ROOT}/src/platform/win32/*.cpp"
        "${LAQUE_ROOT}/src/render/d3d11/*.cpp"
        "${LAQUE_ROOT}/src/render/d3d12/*.cpp"
        "${LAQUE_ROOT}/src/render/d3d9/*.cpp"
        "${LAQUE_ROOT}/src/render/gl/renderer.cpp"
        "${LAQUE_ROOT}/src/render/gl/fx.cpp"
        "${LAQUE_ROOT}/src/render/vulkan/*.cpp"
    )
elseif(EMSCRIPTEN)
    file(GLOB LAQUE_PLAT_SRC
        "${LAQUE_ROOT}/src/text/ttf/*.cpp"
        "${LAQUE_ROOT}/src/platform/web/*.cpp"
        "${LAQUE_ROOT}/src/render/webgl/*.cpp"
    )
elseif(ANDROID)
    file(GLOB LAQUE_PLAT_SRC
        "${LAQUE_ROOT}/src/text/ttf/*.cpp"
        "${LAQUE_ROOT}/src/platform/android/*.cpp"
        "${LAQUE_ROOT}/src/render/gles/*.cpp"
        "${LAQUE_ROOT}/src/render/vulkan/*.cpp"
    )
elseif(APPLE)
    file(GLOB LAQUE_PLAT_SRC
        "${LAQUE_ROOT}/src/text/ttf/*.cpp"
        "${LAQUE_ROOT}/src/platform/macos/*.cpp"
        "${LAQUE_ROOT}/src/render/metal/*.cpp"
        "${LAQUE_ROOT}/src/render/gl/macos.cpp"
        "${LAQUE_ROOT}/src/render/vulkan/*.cpp"
    )
else()
    file(GLOB LAQUE_PLAT_SRC
        "${LAQUE_ROOT}/src/text/ttf/*.cpp"
        "${LAQUE_ROOT}/src/platform/linux/*.cpp"
        "${LAQUE_ROOT}/src/render/gl/linux.cpp"
        "${LAQUE_ROOT}/src/render/gl/wayland.cpp"
        "${LAQUE_ROOT}/src/render/vulkan/*.cpp"
    )
endif()

set(LAQUE_SOURCES ${LAQUE_CORE_SRC} ${LAQUE_PLAT_SRC})

if(LAQUE_BUILD_SHARED)
    add_library(laque SHARED ${LAQUE_SOURCES})
    if(WIN32)
        target_compile_definitions(laque PRIVATE LAQUE_BUILD_DLL)
    else()
        target_compile_definitions(laque PRIVATE LAQUE_BUILD_SHARED)
        set_target_properties(laque PROPERTIES POSITION_INDEPENDENT_CODE ON)
    endif()
else()
    add_library(laque STATIC ${LAQUE_SOURCES})
    set_target_properties(laque PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()

target_include_directories(laque
    PUBLIC "${LAQUE_ROOT}/include"
    PRIVATE "${LAQUE_ROOT}/src"
)

if(MSVC)
    target_compile_options(laque PRIVATE /W4 /WX /permissive- /utf-8 /EHsc /O2)
    target_compile_definitions(laque PUBLIC UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(laque PUBLIC
        d3d11 d3d12 d3d9 opengl32 dxgi d3dcompiler dcomp dwrite dwmapi
        windowscodecs user32 gdi32 ole32 oleaut32 oleacc imm32 comdlg32 shell32
    )
else()
    target_compile_options(laque PRIVATE -Wall -Wextra -Werror -O2)
    if(EMSCRIPTEN)
        target_compile_options(laque PUBLIC -sUSE_WEBGL2=1 -sFULL_ES3=1)
    elseif(ANDROID)
        target_link_libraries(laque PUBLIC android EGL GLESv3 log dl)
    elseif(APPLE)
        target_link_libraries(laque PUBLIC
            "-framework Cocoa" "-framework Metal" "-framework OpenGL" "-framework QuartzCore" dl
        )
    else()
        target_link_libraries(laque PUBLIC dl pthread)
    endif()
endif()

if(LAQUE_BUILD_EXAMPLES AND NOT EMSCRIPTEN)
    add_executable(laque_hello "${LAQUE_ROOT}/examples/hello.cpp")
    target_link_libraries(laque_hello PRIVATE laque)

    add_executable(laque_selftest "${LAQUE_ROOT}/examples/selftest.cpp")
    target_include_directories(laque_selftest PRIVATE "${LAQUE_ROOT}/src")
    target_link_libraries(laque_selftest PRIVATE laque)

    add_executable(laque_cabitest "${LAQUE_ROOT}/examples/cabitest.cpp")
    target_include_directories(laque_cabitest PRIVATE "${LAQUE_ROOT}/include")
    if(NOT WIN32)
        target_link_libraries(laque_cabitest PRIVATE dl)
    endif()
endif()
