@echo off
rem Builds the game for the editor. Set UE_ROOT if Unreal 5.3 is somewhere else.
if "%UE_ROOT%"=="" for /f "tokens=2,*" %%a in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.3" /v InstalledDirectory 2^>nul') do set "UE_ROOT=%%b"
call "%UE_ROOT%\Engine\Build\BatchFiles\Build.bat" DWAfterlifeEditor Win64 Development -Project="%~dp0..\DWAfterlife.uproject" -WaitMutex
