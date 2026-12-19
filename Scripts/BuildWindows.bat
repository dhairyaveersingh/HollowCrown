@echo off
setlocal
if "%UNREAL_ENGINE_ROOT%"=="" (
  echo Set UNREAL_ENGINE_ROOT to your Unreal Engine 5.8 installation, e.g. C:\Program Files\Epic Games\UE_5.8
  exit /b 1
)
set PROJECT=%~dp0..\HollowCrown.uproject
call "%UNREAL_ENGINE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%PROJECT%" -noP4 -platform=Win64 -clientconfig=Development -build -cook -allmaps -stage -pak -archive -archivedirectory="%~dp0..\Packaged\Windows" -utf8output
exit /b %errorlevel%
