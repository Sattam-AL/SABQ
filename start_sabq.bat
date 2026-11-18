@echo off
chcp 65001 >nul
title SABQ API
if not exist "%~dp0ai\requirements.txt" (
  echo.
  echo The ai folder was not found next to this file.
  echo Right-click SABQ_PC.zip - Extract All - then open the SABQ folder and run start_sabq.bat from there.
  pause
  exit /b
)
cd /d "%~dp0ai"
echo ============================================
echo   SABQ - starting the AI server
echo ============================================
echo [1/3] Installing Python packages (first time only takes a few minutes)...
python -m pip install -q -r requirements.txt
if errorlevel 1 (
  echo.
  echo Python is not installed or not in PATH.
  echo Install it from https://www.python.org/downloads/  and tick "Add python.exe to PATH".
  pause
  exit /b
)
echo [2/3] Preparing the risk model on this PC...
python train_model.py >nul 2>&1
echo [3/3] Server is starting. Put this address in station.ino as API_BASE:
for /f "tokens=2 delims=:" %%a in ('ipconfig ^| findstr /c:"IPv4"') do for /f "tokens=*" %%b in ("%%a") do echo        http://%%b:8000
echo.
echo Opening the live site plan...
start "" "%~dp0app\site.html"
echo Keep this window open. Close it to stop the server.
python -m uvicorn app:app --host 0.0.0.0 --port 8000
pause
