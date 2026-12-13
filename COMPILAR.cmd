@echo off
setlocal
cd /d "%~dp0"
set "PATH=C:\msys64\ucrt64\bin;%PATH%"
cmake --preset mingw || goto fallo
cmake --build --preset mingw --parallel 4 || goto fallo
ctest --preset mingw || goto fallo
exit /b 0
:fallo
echo Revisa REQUISITOS.md y el primer error.
pause
exit /b 1
