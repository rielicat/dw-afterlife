@echo off
rem Starts the playable test in a window. Build it first with tools\build.bat.
if "%UE_ROOT%"=="" for /f "tokens=2,*" %%a in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.3" /v InstalledDirectory 2^>nul') do set "UE_ROOT=%%b"
start "" "%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0DWAfterlife.uproject" -game -windowed -ResX=1600 -ResY=900 %*
