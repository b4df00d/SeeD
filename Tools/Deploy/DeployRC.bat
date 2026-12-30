@echo off
rem Double-click: builds Deploy|x64 and assembles the RC game in Deploy\RC\ (Deploy.ps1, next to this file).
rem Change PROJECT / NAME to deploy another project.
set PROJECT=%~dp0..\..\..\..\RCProj\RC.seedproj
set NAME=RC

powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Deploy.ps1" -Project "%PROJECT%" -Name "%NAME%"
if errorlevel 1 (
    echo.
    echo DEPLOY FAILED
) else (
    echo.
    echo Done: %~dp0Deploy\%NAME%\%NAME%.exe
)
pause
