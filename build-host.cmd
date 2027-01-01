@echo off
setlocal
cd /d "%~dp0"
call prepare-webview.cmd || exit /b 1
call prepare-openxr.cmd || exit /b 1
set "xr=build\openxr\native\x64"
set "sdk=build\webview2\build\native"
set "zig=zig.exe"
if exist build\zig-x86_64-windows-0.14.1\zig.exe set "zig=build\zig-x86_64-windows-0.14.1\zig.exe"
set "ZIG_GLOBAL_CACHE_DIR=%CD%\build\cache"
set "ZIG_LOCAL_CACHE_DIR=%CD%\build\local"
"%zig%" c++ -std=c++20 tools/svggen.cpp -o build/svggen.exe || exit /b 1
build\svggen.exe Volume examples/volume.svg examples/volume.schema build/volume.hpp web/volume.generated.js || exit /b 1
build\svggen.exe Sign examples/sign.svg examples/sign.schema build/sign.hpp web/sign.generated.js || exit /b 1
set "winrt=-lapi-ms-win-core-winrt-l1-1-0 -lapi-ms-win-core-winrt-string-l1-1-0"
"%zig%" c++ -std=c++20 -Iinclude -iquote build -isystem "%sdk%\include" -isystem build/openxr/include -fms-extensions -Isrc/compat src/host.cpp src/preview.cpp src/xr_session.cpp src/capture.cpp "%xr%\lib\openxr_loader.lib" -ld3d11 -ld3dcompiler_47 -ldxgi -lcrypt32 "%sdk%\x64\WebView2Loader.dll.lib" -lshlwapi -lpsapi -lole32 -luuid -luser32 -ldwmapi %winrt% -Wl,--subsystem,windows -o build/xoros.exe || exit /b 1
copy /y "%xr%\bin\openxr_loader.dll" build\ >nul || exit /b 1
copy /y "%sdk%\x64\WebView2Loader.dll" build\ >nul || exit /b 1
xcopy web build\web\ /E /I /Y >nul || exit /b 1
"%zig%" c++ -std=c++20 -Iinclude tests/workspace.cpp -o build/test.exe || exit /b 1
build\test.exe || exit /b 1
"%zig%" c++ -std=c++20 -Iinclude tests/gestures.cpp -o build/gesture-test.exe || exit /b 1
build\gesture-test.exe || exit /b 1
"%zig%" c++ -std=c++20 -Iinclude tests/pointer.cpp -o build/pointer-test.exe || exit /b 1
build\pointer-test.exe || exit /b 1
"%zig%" c++ -std=c++20 -Iinclude -isystem build/openxr/include -fms-extensions tests/xr_runtime.cpp src/xr_session.cpp -ld3d11 -ldxgi -luuid -o build/xr-test.exe || exit /b 1
build\xr-test.exe || exit /b 1
"%zig%" c++ -std=c++20 -Iinclude -isystem build/openxr/include -fms-extensions tests/capture.cpp src/capture.cpp src/preview.cpp src/xr_session.cpp "%xr%\lib\openxr_loader.lib" -ld3d11 -ldxgi -ld3dcompiler_47 -lcrypt32 -lole32 -luuid -luser32 -lgdi32 -ldwmapi %winrt% -o build/capture-test.exe
exit /b %errorlevel%
