@echo off
rem Runs install.ps1 beside it, for a double-click.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" %*
exit /b %errorlevel%
