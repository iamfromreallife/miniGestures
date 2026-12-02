@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0"
if errorlevel 1 goto failed
rem Optional first argument: path to the portable MSVC folder.
rem Optional --no-pause as either the first or second argument.
set "MG_MSVC=C:\Users\florianoferreira\Portable\Compiler"
set "MG_NO_PAUSE="
if /I "%~1"=="--no-pause" set "MG_NO_PAUSE=1"
if /I "%~2"=="--no-pause" set "MG_NO_PAUSE=1"
if not "%~1"=="" if /I not "%~1"=="--no-pause" set "MG_MSVC=%~f1"
if not exist "%MG_MSVC%\setup_x64.bat" if exist "%MG_MSVC%\msvc\setup_x64.bat" set "MG_MSVC=%MG_MSVC%\msvc"
if not exist "%MG_MSVC%\setup_x64.bat" if exist "%~dp0msvc\setup_x64.bat" set "MG_MSVC=%~dp0msvc"
if not exist "%MG_MSVC%\setup_x64.bat" goto missing
if not exist "src\main.cpp" goto wrongfolder
if not exist "compile.bat" goto wrongfolder
call "%MG_MSVC%\setup_x64.bat"
if errorlevel 1 goto failed
if /I not "%VSCMD_ARG_TGT_ARCH%"=="x64" goto failed
cd /d "%~dp0"
if errorlevel 1 goto failed
rem Reuse the same compilation, hardening, resources and regression checks.
call "%~dp0compile.bat" --no-pause
set "MG_BUILD_EXIT=%errorlevel%"
goto finish
:missing
echo Portable MSVC not found: "%MG_MSVC%"
echo The portable compiler must contain setup_x64.bat and a Windows SDK.
goto failed
:wrongfolder
echo Place this script beside compile.bat in the miniGestures source folder.
:failed
echo BUILD FAILED. See errors above.
set "MG_BUILD_EXIT=1"
:finish
echo.
if not defined MG_NO_PAUSE pause
endlocal & exit /b %MG_BUILD_EXIT%
