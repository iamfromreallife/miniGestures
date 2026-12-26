@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0"
if errorlevel 1 goto fail
rem Build using the x64 Microsoft Visual C++ toolchain and installed Windows SDK.
rem Works from a normal cmd.exe or the x64 Native Tools Command Prompt.
if /I "%VSCMD_ARG_TGT_ARCH%"=="x64" goto tools
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto missing
set "VSROOT="
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT goto missing
if not exist "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" goto missing
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 goto fail
:tools
where cl.exe >nul 2>&1 || goto missing
where link.exe >nul 2>&1 || goto missing
where rc.exe >nul 2>&1 || goto missing
if not exist build mkdir build
if errorlevel 1 goto fail
rem Ignore externally injected compiler/linker flags; keep this build reproducible.
set "CL="
set "_CL_="
set "LINK="
set "_LINK_="
rem Read version components from the same header used by C++ and the resource compiler.
set "MG_VERSION_MAJOR="
set "MG_VERSION_MINOR="
set "MG_VERSION_PATCH="
for /f "tokens=2,3" %%A in ('findstr /b /c:"#define MG_VERSION_MAJOR " /c:"#define MG_VERSION_MINOR " /c:"#define MG_VERSION_PATCH " "src\app_version.h"') do set "%%A=%%B"
if not defined MG_VERSION_MAJOR goto versionfailed
if not defined MG_VERSION_MINOR goto versionfailed
if not defined MG_VERSION_PATCH goto versionfailed
echo Building miniGestures %MG_VERSION_MAJOR%.%MG_VERSION_MINOR%.%MG_VERSION_PATCH% (native C++ x64)...
cl.exe /nologo /c /std:c++17 /utf-8 /O2 /Gy /Gw /MT /EHsc /GS /guard:cf /W3 /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 /Fo"build\core.obj" "src\main.cpp"
if errorlevel 1 goto fail
cl.exe /nologo /c /std:c++17 /utf-8 /O1 /Gy /Gw /MT /EHsc /GS /guard:cf /W3 /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 /Fo"build\native_host.obj" "src\native_host.cpp"
if errorlevel 1 goto fail
rc.exe /nologo /I "src" /fo "build\miniGestures.res" "assets\app.rc"
if errorlevel 1 goto fail
rem The resource already embeds the original PerMonitorV2/asInvoker manifest.
link.exe /nologo /MACHINE:X64 /SUBSYSTEM:WINDOWS /OUT:"build\miniGestures.exe" /STACK:8388608 /INCREMENTAL:NO /OPT:REF /OPT:ICF /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /GUARD:CF /MANIFEST:NO "build\core.obj" "build\native_host.obj" "build\miniGestures.res" kernel32.lib user32.lib gdi32.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib taskschd.lib uuid.lib
if errorlevel 1 goto fail
echo Running headless performance regression checks...
start "" /wait "build\miniGestures.exe" --performance-self-test
set "MG_TEST_RESULT=%ERRORLEVEL%"
if not "%MG_TEST_RESULT%"=="0" goto testfailed
echo All performance regression checks passed.
copy /Y "build\miniGestures.exe" "miniGestures.exe" >nul
if errorlevel 1 goto fail
echo.
echo BUILD SUCCEEDED: "%CD%\miniGestures.exe"
echo No Go, Python, CMake or separately installed VC redistributable is required.
if /I not "%~1"=="--no-pause" pause
exit /b 0
:testfailed
echo ERROR: Performance self-test returned %MG_TEST_RESULT%.
if "%MG_TEST_RESULT%"=="3" echo Failed: Windows API initialization.
if "%MG_TEST_RESULT%"=="21" echo Failed: manyShapes - allocation or normalization.
if "%MG_TEST_RESULT%"=="22" echo Failed: manyShapes - editor copy comparison.
if "%MG_TEST_RESULT%"=="23" echo Failed: manyShapes - copy-on-write isolation.
if "%MG_TEST_RESULT%"=="24" echo Failed: manyShapes - runtime snapshot or recognition.
if "%MG_TEST_RESULT%"=="25" echo Failed: manyShapes - JSON round trip.
if "%MG_TEST_RESULT%"=="26" echo Failed: manyShapes - scrollable card grid.
if "%MG_TEST_RESULT%"=="27" echo Failed: manyShapes - multi-selection.
if "%MG_TEST_RESULT%"=="31" echo Failed: animatedListSlots.
if "%MG_TEST_RESULT%"=="32" echo Failed: incompleteGestureInput.
if "%MG_TEST_RESULT%"=="33" echo Failed: centeredShapePreview.
if "%MG_TEST_RESULT%"=="34" echo Failed: normalization.
if "%MG_TEST_RESULT%"=="35" echo Failed: regex.
if "%MG_TEST_RESULT%"=="36" echo Failed: runtime snapshot equivalence.
if "%MG_TEST_RESULT%"=="37" echo Failed: raster.
if "%MG_TEST_RESULT%"=="38" echo Failed: trailGrowth.
if "%MG_TEST_RESULT%"=="39" echo Failed: JSON escaping.
if "%MG_TEST_RESULT%"=="40" echo Failed: nativeExplorerActions.
if "%MG_TEST_RESULT%"=="41" echo Failed: localGesturePriority.
if "%MG_TEST_RESULT%"=="42" echo Failed: angularPruning equivalence.
if "%MG_TEST_RESULT%"=="43" echo Failed: directCardHit equivalence.
if "%MG_TEST_RESULT%"=="44" echo Failed: repeatedAngularCache equivalence.
goto fail
:versionfailed
echo ERROR: Cannot read version components from src\app_version.h.
goto fail
:missing
echo ERROR: Microsoft C++ x64 tools or Windows SDK not found.
echo Install Visual Studio Build Tools with Desktop development with C++ and Windows SDK.
echo https://visualstudio.microsoft.com/downloads/
:fail
echo BUILD FAILED. See errors above. Existing miniGestures.exe was not intentionally replaced before a successful link.
if /I not "%~1"=="--no-pause" pause
exit /b 1
