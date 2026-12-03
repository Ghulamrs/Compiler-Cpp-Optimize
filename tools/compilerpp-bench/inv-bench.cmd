@echo off
rem  Visual Studio's environment for cl, then the PowerShell half does the rest - see inv-bench.ps1.
cd /d %~dp0
call "%~dp0..\windows\vcvars.cmd" >nul
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0inv-bench.ps1"
