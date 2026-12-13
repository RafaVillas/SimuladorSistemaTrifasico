@echo off
setlocal
cd /d "%~dp0"
set "PATH=C:\msys64\ucrt64\bin;%PATH%"
if not exist "bin\SimuladorTrifasico.exe" (
    call COMPILAR.cmd
    if errorlevel 1 exit /b 1
)
start "" "bin\SimuladorTrifasico.exe"
