# Entorno reproducible para Windows x64

El editor se ha probado con MSYS2 UCRT64 en C:\msys64. En la terminal UCRT64 se necesitan estos paquetes.

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-qt6-base mingw-w64-ucrt-x86_64-suitesparse
```

Se usaron GCC 16.1, CMake 4.3.3, Ninja 1.13.2, Qt 6.11.1 (Widgets y Test) y SuiteSparse 7.12.2 (KLU). El código requiere C++20. La copia incluida de nlohmann/json conserva su licencia en vendor/LICENSE-json.MIT. El motor no depende de Qt. La compilación del editor y sus pruebas sí lo requiere.

En la raíz del repositorio, COMPILAR.cmd configura, compila y ejecuta CTest. INICIAR.cmd añade los DLL de UCRT64 al PATH solo durante esa sesión. Si MSYS2 está en otra ubicación, ajusta las rutas de los lanzadores. Los objetivos usan bibliotecas dinámicas, por lo que copiar un .exe aislado a otro equipo no basta.

Para actualizar una copia de Git con el árbol limpio usa `git pull --ff-only` y después COMPILAR.cmd. El preset de Visual Studio heredado no se ha verificado con las nuevas dependencias.

