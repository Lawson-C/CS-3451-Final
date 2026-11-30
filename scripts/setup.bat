@echo off
setlocal

set "ROOT_DIR=%~dp0.."
set "MODE=%~1"
if "%MODE%"=="" set "MODE=vs"

if /i "%MODE%"=="vscode" (
    set "PRESET=default"
) else (
    set "PRESET=vs-x64"
)

cmake --preset "%PRESET%" -S "%ROOT_DIR%"
if errorlevel 1 (
    echo CMake configuration failed for preset "%PRESET%".
    exit /b 1
)

echo Configured preset "%PRESET%" successfully.
exit /b 0