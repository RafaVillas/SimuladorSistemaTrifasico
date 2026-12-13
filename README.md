# Laboratorio trifásico C++ · IEE2123

Proyecto independiente C++20 para Windows. El ejecutable utiliza una ventana nativa y dibuja los gráficos directamente; sus cálculos y gráficos funcionan sin Python, servidor ni conexión a Internet.

## Ejecutar

Haz doble clic en **INICIAR.cmd**, o abre **bin/app/LaboratorioTrifasico.exe**. La carpeta `bin/app` incluye el ejecutable compilado en Windows con GCC/MinGW. Los escenarios están incorporados al programa; sus copias JSON también se entregan en `scenarios/`.

## Recorrido de uso

1. Elige un caso del selector superior y pulsa **Cargar caso**.
2. **+ Carga** abre un formulario: nombre, barra y conexión **Y, Δ o fase–neutro**. Para una carga balanceada basta una fila. Marca **Desbalance** para editar cada rama y su multiplicador de admitancia; un factor 0 abre esa rama. También se conserva la conexión fase–fase.
3. **+ Falla** permite elegir barra, fase(s), tipo LG/LL/LLG/3LG y Zf. Marca **Franca** para imponer Zf=0 exactamente. **Fuente / tierra** configura las impedancias de fuente y el retorno por tierra.
4. **Tramos de línea** edita cada fase y neutro; permite agregar o quitar el tramo final, hasta cinco.
5. **+ Banco** conecta capacitores Y/Δ. **Proponer compensación de FP** calcula la capacidad y vuelve a resolver: muestra el FP alcanzado antes de instalar.
6. Los controles de demanda y capacidad actualizan el cálculo completo. **Guardar antes** conserva una comparación; **Comparar sin bancos** resuelve una referencia con los bancos desconectados.
7. Selecciona una barra, tramo, fase y referencia para estudiar el gráfico. La rueda amplía con escala uniforme alrededor del cursor. La vista completa queda fija; sólo al ampliar se permite arrastrar, con topes que impiden desplazar el dibujo más allá de su contenido. No se puede alejar por debajo de la vista ajustada. **Ajustar vista** restablece el encuadre. **Animar giro** sólo rota la representación fasorial; **Tres fases** muestra las tres cadenas de tensión en la vista de caídas.
8. **Guardar** exporta la red efectiva a JSON. **Abrir** admite configuraciones de la versión Python y de esta versión. **Exportar SVG** guarda también un CSV de ramas, un JSON de resultados y la red reproducible.

## Qué ecuación muestra cada gráfico

- **Caídas:** los voltajes de barra parten del origen, y las caídas conectan sus puntas. Se comprueba `Vorigen = Vdestino + ΔV`; en fase–neutro local, `ΔV = Zfase·Ifase − Zn·In`.
- **Fase / línea:** la flecha de la punta de Vb a la de Va representa `Vab=Va−Vb`. Se distingue de su copia trasladada al origen. Las relaciones √3 y ±30° se interpretan en el caso balanceado.
- **Corrientes:** corrientes de conductores y ramas reales Y/Δ; las tensiones de referencia usan una escala independiente declarada.
- **Potencias:** suma punta–cola de cargas, bancos, conductores, fallas y retorno de tierra. La contribución capacitiva apunta hacia Q negativa. Se distingue el origen de la red de la fuente interna detrás de Zs.
- **Perfil:** interpola fasores complejos dentro de cada tramo antes de calcular magnitudes. Permite referencia n₀, neutro local o fase–fase.
- **Circuito:** usa los mismos nodos y ramas del motor, incluidos puntos estrella flotantes y conexiones de falla. Los puertos con igual identificador son el mismo nodo.

Todos los fasores son RMS y se usa `S=U·conj(I)`. P/Q nominales o VA/FP definen **impedancias constantes equivalentes**, no cargas de potencia constante. Los valores nominales de las cargas se ingresan **por rama**. Los ejemplos son didácticos.

## Entender y modificar el proyecto

Empieza por [docs/ARQUITECTURA.md](docs/ARQUITECTURA.md), luego [docs/CALCULOS.md](docs/CALCULOS.md). El recorrido del código es:

```text
JSON → validateNetwork → buildTopology → solveTopology → solveNetwork → makeScene
       model.cpp         topology.cpp    solver.cpp      results.cpp     visual/
```

| Módulo | Responsabilidad |
|---|---|
| `include/radial/core.hpp` | Contratos de nodos, ramas y resultados |
| `src/core/model.cpp` | Validación, unidades y convenciones |
| `src/core/topology.cpp` | Conversión de dispositivos a ramas eléctricas |
| `src/core/solver.cpp` | Matriz nodal modificada compleja y LU con pivoteo |
| `src/core/results.cpp` | Corrientes, potencias y comprobaciones físicas |
| `src/core/compensation.cpp` | Banco sugerido y resolución posterior |
| `src/core/editing.cpp` | Creación de dispositivos y factores de demanda |
| `src/core/io.cpp`, `scenarios.cpp` | JSON, CSV y casos reproducibles |
| `src/visual/` | Escenas vectoriales compartidas por la ventana y el SVG |
| `src/app/` | Ventana, controles y formularios; no arma ecuaciones nodales |

También se incluyen [docs/GRAFICOS.md](docs/GRAFICOS.md), [docs/EXPERIMENTOS.md](docs/EXPERIMENTOS.md) y [docs/VALIDACION.md](docs/VALIDACION.md).

## Compilar y probar en Windows

Requisitos completos: [REQUISITOS.md](REQUISITOS.md). Con MSYS2 UCRT64 instalado en la ubicación predeterminada, abre **COMPILAR.cmd**. Detecta el compilador, configura CMake, compila y ejecuta CTest.

Desde PowerShell en esta carpeta:

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;' + $env:PATH
cmake --preset mingw
cmake --build --preset mingw --parallel 4
ctest --preset mingw
```

Hay un preset `vs2022` para Visual Studio 2022 x64 con las herramientas de C++ instaladas. La compilación entregada se verificó con MinGW; no se afirma que el preset MSVC haya sido ejecutado en este equipo.

La comprobación de los controles nativos se puede repetir con:

```powershell
.\bin\app\LaboratorioTrifasico.exe --ui-check
```

## Reproducir sin abrir la ventana

```powershell
.\bin\radial_cli.exe --list
.\bin\radial_cli.exe --scenario 9 --output resultado.json --export-all figuras
.\bin\radial_cli.exe --solve scenarios\01_estrella_balanceada.json --output resultado.json
```

Los índices de casos comienzan en 1. La exportación genera siete SVG y los resultados numéricos correspondientes. También se pueden guardar capturas de la ventana para inspección:

```powershell
.\bin\app\LaboratorioTrifasico.exe --scenario 9 --view drop --snapshot captura.bmp
```

## Alcance del modelo de fallas

Se trata de un circuito lineal sinusoidal posterior a conectar la falla, con impedancias de fase independientes, fuente Thevenin y un retorno por tierra concentrado explícito. Una falla franca impone una conexión ideal, sin sustituirla por una resistencia pequeña. Si se cortocircuita directamente una fuente ideal sin impedancia limitante, se informa una configuración incompatible.

La corriente obtenida depende de las impedancias declaradas. Este modelo no incluye acoplamiento mutuo, redes de secuencia obtenidas de instalaciones reales, transitorios/subtransitorios de máquinas, arcos ni actuación de protecciones. Desbalancear una carga y conectar una falla son operaciones físicas distintas, con representaciones distintas en la topología.

La red inicial sigue siendo una cadena radial de hasta cinco tramos. No incorpora todavía transformadores, ramificaciones, modelos π/distribuidos ni cargas de potencia constante. Los módulos permiten ampliar estos modelos sin introducir fórmulas eléctricas en la interfaz.
