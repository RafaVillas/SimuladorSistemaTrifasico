# Requisitos y dependencias

## Para utilizar el ejecutable entregado

- Windows de 64 bits con las bibliotecas de escritorio Win32/GDI+ del sistema.
- Ventana redimensionable; se recomienda una pantalla de al menos 1120×720 píxeles.
- No necesita Python, navegador, servidor local, Qt ni bibliotecas numéricas instaladas.
- El ejecutable MinGW entregado enlaza estáticamente los runtimes de GCC y C++; no depende de la carpeta MSYS2 para ejecutarse.

## Para compilar y desarrollar

- Compilador C++20: GCC/MinGW UCRT64 o MSVC de Visual Studio 2022 con desarrollo de escritorio C++ y Windows SDK.
- CMake 3.21 o posterior (se utilizan presets de formato 3).
- Ninja para el preset MinGW; Visual Studio utiliza su propio generador.
- La única biblioteca de terceros es **nlohmann/json 3.12.0**, incluida en `vendor/json.hpp`, con licencia MIT en `vendor/LICENSE-json.MIT`. Compilar no descarga dependencias.

En MSYS2 UCRT64, los paquetes correspondientes son `mingw-w64-ucrt-x86_64-gcc`, `mingw-w64-ucrt-x86_64-cmake` y `mingw-w64-ucrt-x86_64-ninja`. El proyecto incluye CMakePresets.json y un iniciador de compilación.

El núcleo usa `std::complex<double>` y un solucionador denso con LU y pivoteo, documentado en CALCULOS.md. La interfaz enlaza bibliotecas del sistema: user32, gdi32, gdiplus, comctl32, comdlg32 y shell32. La validación del ejecutable entregado se realizó en Windows con GCC 16.1.0; los requisitos de otras cadenas se ofrecen para desarrollar el proyecto, no como plataformas ya verificadas.

## Procedencia de JSON

Fuente oficial fijada a la versión 3.12.0:

`https://raw.githubusercontent.com/nlohmann/json/v3.12.0/single_include/nlohmann/json.hpp`

SHA-256 del archivo incluido:

`AAF127C04CB31C406E5B04A63F1AE89369FCCDE6D8FA7CDDA1ED4F32DFC5DE63`

Documentación oficial: [integración de JSON](https://json.nlohmann.me/integration/index.html), [CMake](https://cmake.org/documentation/) y [controles Win32](https://learn.microsoft.com/en-us/windows/win32/controls/window-controls).
