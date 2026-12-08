@echo off
setlocal

set "ROOT_DIR=%~dp0.."
set "MODE=%~1"
set "CONFIG=%~2"
if "%MODE%"=="" set "MODE=vs"
if "%CONFIG%"=="" set "CONFIG=Release"

if /i "%MODE%"=="vscode" (
    set "BUILD_DIR=%ROOT_DIR%\build\default"
) else (
    set "BUILD_DIR=%ROOT_DIR%\build\vs-x64"
)
set "EXE_PATH=%BUILD_DIR%\app\%CONFIG%\app.exe"

echo BUILD_DIR: %BUILD_DIR%
echo EXE_PATH: %EXE_PATH%

cmake --build "%BUILD_DIR%" --config "%CONFIG%" --target app
if errorlevel 1 (
    echo Build failed.
    exit /b 1
)

if not exist "%EXE_PATH%" (
    echo Executable not found at "%EXE_PATH%". Check RUNTIME_OUTPUT_DIRECTORY in app\CMakeLists.txt.
    exit /b 1
)

pushd "%ROOT_DIR%\app"
"%EXE_PATH%"
set "EXIT_CODE=%ERRORLEVEL%"
popd

exit /b %EXIT_CODE%