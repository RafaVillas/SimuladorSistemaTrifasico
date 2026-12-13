@echo off
cd /d "%~dp0"
for %%T in (core visual integration editing viewport) do (
  "bin\%%T_tests.exe"
  if errorlevel 1 goto fallo
)
"bin\app\LaboratorioTrifasico.exe" --ui-check
if errorlevel 1 goto fallo
echo Pruebas terminadas. Consulta artifacts\ui-check.json.
pause
exit /b 0
:fallo
echo Se encontro un fallo. Revisa el mensaje anterior.
pause
exit /b 1
