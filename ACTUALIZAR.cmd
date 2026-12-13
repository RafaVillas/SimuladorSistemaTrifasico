@echo off
setlocal
cd /d "%~dp0" || goto fallo
set "ramaActual="
for /f "delims=" %%b in ('git branch --show-current') do set "ramaActual=%%b"
if not "%ramaActual%"=="main" (
    echo Esta actualizacion requiere la rama main.
    goto fallo
)
tasklist /FI "IMAGENAME eq SimuladorTrifasico.exe" /NH | find /I "SimuladorTrifasico.exe" >nul
if not errorlevel 1 (
    echo Guarda tus estudios y cierra el simulador antes de actualizar.
    goto fallo
)
git diff --quiet || goto cambios
git diff --cached --quiet || goto cambios
git pull --ff-only origin main || goto fallo
call COMPILAR.cmd || exit /b 1
call INICIAR.cmd
exit /b %errorlevel%

:cambios
echo Hay cambios locales pendientes. Revisalos con git status antes de actualizar.
:fallo
echo No se pudo completar la actualizacion.
pause
exit /b 1
