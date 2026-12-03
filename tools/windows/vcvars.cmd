@echo off
rem  Visual Studio's x64 build environment, from whichever edition is installed: vswhere's answer,
rem  else the four editions of 2022 by path. CALLED, never run, and no setlocal - its whole job is
rem  to set the caller's environment. Exits 1, saying so, when there is none.
set "CXX1_VCVARS="
set "CXX1_VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%CXX1_VSWHERE%" for /f "usebackq delims=" %%I in (`"%CXX1_VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "CXX1_VCVARS=%%I\VC\Auxiliary\Build\vcvars64.bat"
if defined CXX1_VCVARS if not exist "%CXX1_VCVARS%" set "CXX1_VCVARS="
if not defined CXX1_VCVARS if exist "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" set "CXX1_VCVARS=%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if not defined CXX1_VCVARS if exist "%ProgramFiles%\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat" set "CXX1_VCVARS=%ProgramFiles%\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat"
if not defined CXX1_VCVARS if exist "%ProgramFiles%\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat" set "CXX1_VCVARS=%ProgramFiles%\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
if not defined CXX1_VCVARS if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" set "CXX1_VCVARS=%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if not defined CXX1_VCVARS (echo vcvars.cmd: no Visual Studio with the x64 C++ tools & exit /b 1)
call "%CXX1_VCVARS%"
