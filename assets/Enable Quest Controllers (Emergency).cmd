@echo off
setlocal
title VBoyColorQOL VR - Emergency Quest Controller Enabler
cd /d "%~dp0"
echo.
echo ====================================================
echo   VBoyColorQOL VR - Emergency Quest Controller Enabler
echo ====================================================
echo.
echo This restores Meta Quest hand controllers and pointers.
echo Your gameplay buttons, controller mode and settings are preserved.
echo You do NOT need to connect the headset to run this recovery.
echo.
if not exist "VBoyColorVR.exe" (
    echo ERROR: Put this file next to VBoyColorVR.exe.
    pause
    exit /b 1
)
rem Don't change saved settings while the running app may still save them.
tasklist /FI "IMAGENAME eq VBoyColorVR.exe" 2>nul | findstr /I /C:"VBoyColorVR.exe" >nul
if not errorlevel 1 (
    echo Please close VBoyColorVR.exe before running recovery.
    pause
    exit /b 1
)
start "" /wait "%~dp0VBoyColorVR.exe" --enable-quest-controllers
if errorlevel 1 (
    echo.
    echo Recovery failed. See the error above; saved mappings were not deliberately reset.
    pause
    exit /b 1
)
echo.
echo You can now launch VBoyColorVR.exe normally.
pause
exit /b 0
