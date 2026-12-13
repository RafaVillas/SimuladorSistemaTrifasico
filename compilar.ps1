param([ValidateSet('auto','mingw','vs2022')][string]$Toolchain='auto')
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
if ($Toolchain -eq 'auto') {
    if (Test-Path -LiteralPath 'C:\msys64\ucrt64\bin\g++.exe') {
        $env:PATH = 'C:\msys64\ucrt64\bin;' + $env:PATH
        $Toolchain = 'mingw'
    } elseif (Get-Command g++ -ErrorAction SilentlyContinue) { $Toolchain = 'mingw' }
    else { $Toolchain = 'vs2022' }
}
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    throw 'Instala CMake 3.21 o posterior y un compilador C++20 (GCC/MinGW o Visual Studio con C++).'
}
& cmake --preset $Toolchain
if ($LASTEXITCODE -ne 0) { throw 'No se pudo configurar CMake.' }
& cmake --build --preset $Toolchain --parallel 4
if ($LASTEXITCODE -ne 0) { throw 'La compilacion fallo. Revisa el primer error mostrado.' }
& ctest --preset $Toolchain
if ($LASTEXITCODE -ne 0) { throw 'Alguna prueba no paso.' }
Write-Output 'Compilacion y pruebas listas. Abre INICIAR.cmd.'
