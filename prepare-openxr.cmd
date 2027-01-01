@echo off
setlocal
cd /d "%~dp0"
if not exist build\openxr mkdir build\openxr
if not exist build\openxr.zip (
  curl.exe -fsSL https://api.nuget.org/v3-flatcontainer/openxr/1.1.47/openxr.1.1.47.nupkg -o build\openxr.zip || exit /b 1
)
certutil.exe -hashfile build\openxr.zip SHA256 | findstr.exe /i "344C173E6FB3D4C4C2CE49562433BB4898781048C5EBA2BD25E9311CBFA087C8" >nul
if errorlevel 1 (
  echo OpenXR SDK checksum mismatch
  exit /b 1
)
tar.exe -xf build\openxr.zip -C build\openxr
exit /b %errorlevel%
