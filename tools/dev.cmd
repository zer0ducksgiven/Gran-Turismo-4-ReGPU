@echo off
rem tools\dev.py with whichever Python there is: tools\dev help
where py >nul 2>nul
if errorlevel 1 (python -B "%~dp0dev.py" %*) else (py -3 -B "%~dp0dev.py" %*)
exit /b %errorlevel%
