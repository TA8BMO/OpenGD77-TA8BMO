@echo off
chcp 65001 >nul
cd /d "%~dp0"
rem TA8BMO Link: installs what the bridge needs, asks for the passwords and keeps the bridge running.
where python >nul 2>nul
if errorlevel 1 (
    echo Python was not found. Install Python 3 from https://www.python.org/downloads/
    echo and tick "Add python.exe to PATH" during setup, then run START.cmd again.
    pause
    exit /b 1
)
python -m pip install -q pyserial aiohttp numpy sounddevice
if errorlevel 1 (
    echo Installing the Python packages failed. Check the internet connection and run START.cmd again.
    pause
    exit /b 1
)
echo.
echo Full control password: PTT, keys, frequency. At least 10 characters, letters a-z A-Z and digits only.
set /p LINK_PASSWORD=Full control password:
echo.
echo Listen-only password: audio and screen, cannot transmit. Leave it empty if you do not want one.
set /p LINK_LISTEN_PASSWORD=Listen-only password (may be empty):
cls
echo The bridge is running. Close this window to stop it.
echo Log: %~dp0link_log.txt
echo.
echo IMPORTANT: use an outdoor (roof) antenna, away from the PC. RF from an antenna near the PC
echo can drop the USB connection while you transmit.
echo.
:loop
python bridge.py
if errorlevel 2 if not errorlevel 3 (
    rem exit code 2 = wrong settings (short password etc.): do not loop. Any other exit (a crash) restarts.
    pause
    exit /b 2
)
echo.
echo [%date% %time%] The bridge stopped, restarting in 3 seconds...
timeout /t 3 /nobreak >nul
goto loop
