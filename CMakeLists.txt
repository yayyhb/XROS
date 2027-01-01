cmake_minimum_required(VERSION 3.20)
project(Lumen LANGUAGES CXX)
add_library(xoros INTERFACE)
target_include_directories(xoros INTERFACE include)
target_compile_features(xoros INTERFACE cxx_std_20)

enable_testing()
add_executable(svggen tools/svggen.cpp)
target_compile_features(svggen PRIVATE cxx_std_20)
set(generated "${CMAKE_CURRENT_BINARY_DIR}/generated")
foreach(template Volume Sign)
    string(TOLOWER "${template}" stem)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/examples/${stem}")
    set(outputs "${generated}/${stem}.hpp" "${generated}/${stem}.generated.js")
    add_custom_command(
        OUTPUT ${outputs}
        COMMAND ${CMAKE_COMMAND} -E make_directory "${generated}"
        COMMAND svggen ${template} "${source}.svg" "${source}.schema" ${outputs}
        DEPENDS svggen "${source}.svg" "${source}.schema"
        VERBATIM)
    list(APPEND svg_outputs ${outputs})
endforeach()
add_custom_target(svg_assets ALL DEPENDS ${svg_outputs})
add_test(NAME svg_generator COMMAND ${CMAKE_COMMAND}
    "-DGEN=$<TARGET_FILE:svggen>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/svg-tests"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/svggen.cmake")
add_executable(workspace_test tests/workspace.cpp)
target_link_libraries(workspace_test PRIVATE xoros)
add_test(NAME workspace COMMAND workspace_test)

if(WIN32)
    add_executable(xoros_demo WIN32 src/demo.cpp)
    target_link_libraries(xoros_demo PRIVATE xoros user32 gdi32)
endif()

if(WIN32)
    set(WEBVIEW2_ROOT "${CMAKE_SOURCE_DIR}/build/webview2" CACHE PATH "Extracted WebView2 NuGet package")
    option(XOROS_WEB_HOST "Build the Windows WebView2 host" ON)
    if(XOROS_WEB_HOST)
        set(native "${WEBVIEW2_ROOT}/build/native")
        if(NOT EXISTS "${native}/include/WebView2.h")
            message(FATAL_ERROR "Run prepare-webview.cmd or use -DXOROS_WEB_HOST=OFF")
        endif()
        if(CMAKE_SYSTEM_PROCESSOR MATCHES "ARM64|arm64|aarch64" OR CMAKE_VS_PLATFORM_NAME STREQUAL "ARM64")
            set(arch arm64)
        elseif(CMAKE_SIZEOF_VOID_P EQUAL 8)
            set(arch x64)
        else()
            set(arch x86)
        endif()
        set(OPENXR_ROOT "${CMAKE_SOURCE_DIR}/build/openxr" CACHE PATH "Extracted OpenXR NuGet package")
        set(xr_arch "${arch}")
        if(arch STREQUAL "x86")
            set(xr_arch win32)
        endif()
        set(xr_native "${OPENXR_ROOT}/native/${xr_arch}")
        if(NOT EXISTS "${xr_native}/lib/openxr_loader.lib")
            message(FATAL_ERROR "Run prepare-openxr.cmd or use -DXOROS_WEB_HOST=OFF")
        endif()
        add_executable(xoros_host WIN32 src/host.cpp src/preview.cpp src/xr_session.cpp)
        target_include_directories(xoros_host SYSTEM PRIVATE "${OPENXR_ROOT}/include")
        target_link_libraries(xoros_host PRIVATE "${xr_native}/lib/openxr_loader.lib")
        add_executable(xr_test tests/xr_runtime.cpp src/xr_session.cpp)
        target_include_directories(xr_test SYSTEM PRIVATE "${OPENXR_ROOT}/include")
        target_link_libraries(xr_test PRIVATE xoros d3d11 dxgi uuid)
        add_test(NAME xr_session COMMAND xr_test)
        set_target_properties(xoros_host PROPERTIES OUTPUT_NAME xoros)
        target_include_directories(xoros_host PRIVATE "${generated}")
        target_include_directories(xoros_host SYSTEM PRIVATE "${native}/include")
        if(MINGW)
            target_include_directories(xoros_host PRIVATE src/compat)
        endif()
        target_link_libraries(xoros_host PRIVATE xoros d3d11 $<IF:$<BOOL:${MINGW}>,d3dcompiler_47,d3dcompiler> dxgi crypt32 shlwapi psapi ole32 uuid user32
            "${native}/${arch}/WebView2Loader.dll.lib")
        add_custom_target(xoros_assets ALL
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${xr_native}/bin/openxr_loader.dll" "$<TARGET_FILE_DIR:xoros_host>"
            COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/web" "$<TARGET_FILE_DIR:xoros_host>/web"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${generated}/volume.generated.js" "$<TARGET_FILE_DIR:xoros_host>/web/volume.generated.js"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${generated}/sign.generated.js" "$<TARGET_FILE_DIR:xoros_host>/web/sign.generated.js"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${native}/${arch}/WebView2Loader.dll" "$<TARGET_FILE_DIR:xoros_host>"
            VERBATIM)
        add_dependencies(xoros_assets svg_assets)
        add_dependencies(xoros_host xoros_assets)
        add_test(NAME web_bridge COMMAND xoros_host --self-test)
        set_tests_properties(web_bridge PROPERTIES TIMEOUT 40)
    endif()
endif()
