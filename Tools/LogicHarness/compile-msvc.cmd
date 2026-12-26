@echo off
setlocal
if defined VCToolsInstallDir goto build
for /f "usebackq delims=" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT exit /b 1
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
:build
cl /nologo /std:c++17 /utf-8 /EHsc /D_CRT_SECURE_NO_WARNINGS /Fe:life_test.exe @sources.rsp
