@echo off
setlocal
set "src=%~dp0."
if not defined PICOWARE_STUDIO_BUILD_DIR set "PICOWARE_STUDIO_BUILD_DIR=%src%\build"
set "out=%PICOWARE_STUDIO_BUILD_DIR%"
if exist "%out%\CMakeCache.txt" goto build
if not defined VCPKG_ROOT (
  echo Set VCPKG_ROOT to your vcpkg folder. See README.md.
  exit /b 1
)
cmake -S "%src%" -B "%out%" -DCMAKE_BUILD_TYPE=Release "-DCMAKE_TOOLCHAIN_FILE=%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake" || exit /b 1
:build
cmake --build "%out%" --config Release --target pico-scene-studio --parallel 4 || exit /b 1
set "app=%out%\Release\pico-scene-studio.exe"
if not exist "%app%" set "app=%out%\pico-scene-studio.exe"
"%app%" %*
exit /b %errorlevel%
