@echo off
rem ZeroHour-Refit test helper: hides the EA registry keys so you can check that
rem generalszh.exe finds the game without them. Run restore-registry.bat afterwards.
rem
rem For each key that exists: export it to a .reg backup next to this script, then
rem delete it. A key is only deleted if its backup was written. Needs admin rights.

net session >nul 2>&1
if errorlevel 1 (
	echo Please right-click this file and choose "Run as administrator".
	pause
	exit /b 1
)

set "DIR=%~dp0"
call :hide "HKLM\SOFTWARE\WOW6432Node\Electronic Arts\EA Games\Generals" "backup-hklm-generals.reg"
call :hide "HKLM\SOFTWARE\WOW6432Node\Electronic Arts\EA Games\Command and Conquer Generals Zero Hour" "backup-hklm-zerohour.reg"
call :hide "HKCU\SOFTWARE\Electronic Arts\EA Games\Generals" "backup-hkcu-generals.reg"
call :hide "HKCU\SOFTWARE\Electronic Arts\EA Games\Command and Conquer Generals Zero Hour" "backup-hkcu-zerohour.reg"

echo.
echo Done. Backups are in %DIR%
echo Now test generalszh.exe, then run restore-registry.bat as administrator.
pause
exit /b 0

:hide
reg query "%~1" >nul 2>&1
if errorlevel 1 (
	echo [skip] not present: %~1
	exit /b 0
)
reg export "%~1" "%DIR%%~2" /y >nul
if errorlevel 1 (
	echo [FAIL] could not back up %~1 - left untouched
	exit /b 0
)
reg delete "%~1" /f >nul
if errorlevel 1 (
	echo [FAIL] could not delete %~1 - backup is in %~2
	exit /b 0
)
echo [hidden] %~1  ^(backup: %~2^)
exit /b 0
