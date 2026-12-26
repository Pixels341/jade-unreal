@echo off
rem Builds the Jade sample: finds Unreal, compiles the game code, brings in the models and makes the map.
setlocal
cd /d "%~dp0"
title Jade sample

call "%~dp0Tools\find_engine.cmd"
if not defined ENGINE (
  echo Unreal Engine 5 was not found on this computer.
  echo Install it with the Epic Games Launcher first. "Read me first.txt" says how.
  pause
  exit /b 1
)
echo Unreal: %ENGINE%
set "PROJECT=%~dp0JadeSample.uproject"

rem The project remembers which Unreal it belongs to, so that a double click on it works later.
powershell -NoProfile -Command "$v=(Get-Content '%ENGINE%\Engine\Build\Build.version' -Raw | ConvertFrom-Json); $a=''+$v.MajorVersion+'.'+$v.MinorVersion; $p='%PROJECT%'; $t=[IO.File]::ReadAllText($p); $t=$t -replace '\"EngineAssociation\": \"[^\"]*\"', ('\"EngineAssociation\": \"'+$a+'\"'); [IO.File]::WriteAllText($p,$t)"

echo.
echo 1 of 2  Compiling the game code. The first time takes a few minutes.
call "%ENGINE%\Engine\Build\BatchFiles\Build.bat" JadeSampleEditor Win64 Development -Project="%PROJECT%" -WaitMutex > "Compile log.txt" 2>&1
if errorlevel 1 (
  echo.
  echo The code did not compile. The reason is at the end of "Compile log.txt" in this folder.
  powershell -NoProfile -Command "Get-Content 'Compile log.txt' -Tail 25"
  pause
  exit /b 1
)

echo 2 of 2  Bringing in the models and making the map. Unreal opens, works by itself and closes again.
set "JADE_QUIT=1"
del "Build result.txt" 2>nul
start "" /wait "%ENGINE%\Engine\Binaries\Win64\UnrealEditor.exe" "%PROJECT%" -ExecutePythonScript="%~dp0Tools\build_sample.py" -nosplash
if not exist "Build result.txt" (
  echo.
  echo Unreal closed before it was finished. The newest file in Saved\Logs says why.
  pause
  exit /b 1
)
echo.
type "Build result.txt"
echo.
echo Done. "Play sample.bat" starts it.
pause
