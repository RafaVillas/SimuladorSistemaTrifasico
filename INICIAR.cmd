@echo off
cd /d "%~dp0"
if not exist "bin\app\LaboratorioTrifasico.exe" (
  echo Primero compila el proyecto con COMPILAR.cmd.
  pause
  exit /b 1
)
start "" "bin\app\LaboratorioTrifasico.exe"
