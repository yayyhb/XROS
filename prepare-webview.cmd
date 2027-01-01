@echo off
setlocal
cd /d "%~dp0"
if not exist build\webview2 mkdir build\webview2
if not exist build\webview2.zip (
  curl.exe -fsSL https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/1.0.3537.50/microsoft.web.webview2.1.0.3537.50.nupkg -o build\webview2.zip || exit /b 1
)
certutil.exe -hashfile build\webview2.zip SHA256 | findstr.exe /i "5EA526BBD728ADDA0DA4D31219267E96460494A427E4894C4E09D9F320F4B9AA" >nul
if errorlevel 1 (
  echo WebView2 SDK checksum mismatch
  exit /b 1
)
tar.exe -xf build\webview2.zip -C build\webview2
exit /b %errorlevel%
