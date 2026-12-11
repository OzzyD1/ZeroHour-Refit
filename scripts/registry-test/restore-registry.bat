@echo off
rem ZeroHour-Refit test helper: puts back the registry keys that hide-registry.bat
rem removed, from the .reg backups next to this script. Needs admin rights.

net session >nul 2>&1
if errorlevel 1 (
	echo Please right-click this file and choose "Run as administrator".
	pause
	exit /b 1
)

set "DIR=%~dp0"
for %%F in (backup-hklm-generals.reg backup-hklm-zerohour.reg backup-hkcu-generals.reg backup-hkcu-zerohour.reg) do (
	if exist "%DIR%%%F" (
		reg import "%DIR%%%F" >nul 2>&1
		if errorlevel 1 (echo [FAIL] could not import %%F) else (echo [restored] %%F)
	) else (
		echo [skip] no backup: %%F
	)
)

echo.
echo Done. Keep the backup files until you have checked the EA app version still starts.
pause
