@echo off
rem Starts the sample in its own window.
setlocal
cd /d "%~dp0"
call "%~dp0Tools\find_engine.cmd"
if not exist "Content\Jade\Maps\Lot.umap" set "ENGINE="
if not defined ENGINE (
  echo Run "Build sample.bat" first.
  pause
  exit /b 1
)
start "" "%ENGINE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0JadeSample.uproject" -game -windowed -ResX=1920 -ResY=1080
