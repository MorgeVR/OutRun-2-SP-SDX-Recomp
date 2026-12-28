@echo off
setlocal
echo Preparing the SDX offline tools. No game files are needed.
"%~dp0Start.exe" --download-tools
if errorlevel 1 (
  echo Download failed. See Local\setup.log and retry on a connection with working certificate checks.
  pause
  exit /b 1
)
echo Verified. Copy the Offline folder beside Start.exe on the gaming PC.
pause
exit /b 0
