@echo off
setlocal
if not defined UE_ROOT set "UE_ROOT=D:\ue\UE_5.9"
set "EDITOR=%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%EDITOR%" (
  echo Unreal Editor 5.9 not found. Set UE_ROOT to the engine installation directory.
  exit /b 1
)
"%EDITOR%" "%~dp0JiangAn.uproject" -game -windowed -ResX=1280 -ResY=720 -culture=zh-Hans
