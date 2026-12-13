@echo off
setlocal
cd /d "%~dp0"
set "PATH=C:\msys64\ucrt64\bin;%PATH%"
for %%T in (core visual integration editing viewport network) do (
  "bin\%%T_tests.exe"
  if errorlevel 1 goto fallo
)
"bin\app\LaboratorioTrifasico.exe" --ui-check
if errorlevel 1 goto fallo
set "QT_QPA_PLATFORM=offscreen"
if not exist artifacts mkdir artifacts
pushd artifacts
"..\bin\SimuladorTrifasico.exe" --check
if errorlevel 1 goto fallo
popd
echo Todas las pruebas pasaron.
pause
exit /b 0
:fallo
echo Fallo en las pruebas.
pause
exit /b 1
