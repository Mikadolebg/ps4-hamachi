@echo off
rem Builds THIS copy of ps4-hamachi through WSL (the build needs Linux).
rem Documentation: build\README.md.
rem
rem   build.bat           build
rem   build.bat /debug    loader built with -DDEBUG_PRINTS
rem
rem WSL distribution: Debian, or the one named in PS4HAMACHI_WSL_DISTRO.

setlocal
if not defined PS4HAMACHI_WSL_DISTRO set "PS4HAMACHI_WSL_DISTRO=Debian"

set "BUILD_ARGS="
if /I "%~1"=="/debug" set "BUILD_ARGS=--debug"

rem Linux path of this folder ("." avoids a trailing backslash escaping the
rem closing quote).
set "BUILD_WSL="
for /f "usebackq delims=" %%P in (`wsl.exe -d %PS4HAMACHI_WSL_DISTRO% -- wslpath -a "%~dp0."`) do set "BUILD_WSL=%%P"
if not defined BUILD_WSL (
    echo [build.bat] WSL distribution "%PS4HAMACHI_WSL_DISTRO%" is not available.
    pause
    exit /b 1
)

wsl.exe -d %PS4HAMACHI_WSL_DISTRO% -- bash "%BUILD_WSL%/build.sh" %BUILD_ARGS%
if errorlevel 1 (
    echo.
    echo [build.bat] *** BUILD FAILED ***
    pause
    exit /b 1
)

echo.
echo [build.bat] Build OK: %~dp0..\pkg\IV0000-BREW00179_00-LOGMEINHAMACHI00.pkg
pause
endlocal
