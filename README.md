# Simulador de sistemas trifásicos

Editor unifilar y motor de cálculo por fase en C++20 para redes de distribución radiales. Funciona localmente en Windows. El ejemplo de inicio incluye una subestación de 12 kV a 400 V, dos alimentadores, una carga de potencia constante, otra ZIP desbalanceada y un banco de condensadores.

![Editor con la subestación seleccionada](docs/unifilar.png)

## Inicio rápido

1. Instala los [requisitos de compilación](REQUISITOS.md) y clona este repositorio.
2. Abre **INICIAR.cmd**. La primera ejecución compila el proyecto y ejecuta las pruebas. Después abre directamente el editor Qt.
3. Selecciona **T1** para ver potencia de salida, pérdidas y corrientes secundarias. Prueba un tap de +2,5 % y revisa el cambio en **Barras**. Usa Ctrl+Z para restaurar el caso anterior.
4. Selecciona la línea L3 y elige **Derivar en línea**. Al dividirla conservas la longitud y la impedancia total. Añade una carga a la barra intermedia.
5. Guarda el estudio como JSON para conservar el circuito y las posiciones. **Exportar** ofrece PDF del unifilar, CSV de ramas o resultados JSON. En redes grandes el PDF usa una sola hoja y puede requerir ampliación.

**LABORATORIO.cmd** conserva la interfaz clásica con los gráficos fasoriales, compensación y comparaciones de los casos lineales originales. Los estudios nuevos de formato 3 se abren en el editor Qt.

## Edición

- Para empezar desde cero, usa **Nueva** y edita B0. La frecuencia inicial es 50 Hz. Las sugerencias de tensión son editables y no representan una verificación normativa.
- Arrastra una línea o un transformador desde la lista hasta una barra, o pulsa **Añadir por barra** e ingresa el número de origen. Cada enlace crea una barra de destino nueva. Un alimentador independiente nace como otra salida de la misma barra.
- Un clic selecciona. Un doble clic abre los parámetros. Arrastrar el cuerpo mueve el símbolo. Arrastrar el pequeño terminal circular a otra barra reasigna la alimentación y recalcula. El editor rechaza ciclos, huérfanos y líneas entre tensiones distintas.
- Usa la rueda para acercar y alejar, arrastra el fondo para desplazarte y pulsa **Ordenar** para recuperar la distribución automática. **Ajustar** conserva las posiciones. Los cambios pueden deshacerse o rehacerse.
- Desconecta o duplica consumos, bancos y fallas desde el inspector. Para quitar un alimentador, reasigna primero los equipos que dependen de él.
- La vista de operación muestra tensión AB y corriente de fase A en las líneas. La capa de flujo usa potencia de envío. El inspector presenta las demás fases. La tabla de barras muestra valores reales y por unidad respecto de cada tensión nominal local.
- Para cambiar de forma simultánea varios niveles de tensión, usa **Red JSON** y actualiza las barras del mismo nivel y las tensiones nominales de los equipos que corresponda. La tensión de placa de una carga existente se conserva al reconectarla.

## Modelos

| Código | Significado |
|---|---|
| Z | Impedancia compleja por rama en Ω |
| PQ | P y Q nominales convertidas en Z, conservadas por compatibilidad |
| CP | Potencia compleja constante |
| I | Corriente de magnitud constante con factor de potencia fijo |
| ZIP | Pesos separados para P y Q en orden Z, I, P. Cada terna suma 1 |

En Y, Δ, fase-neutro o fase-fase puedes introducir valores por rama. El ingreso de potencia total equilibrada divide P y Q entre tres y fija los factores de rama en uno. La interfaz usa kW y kvar para las cargas. El JSON guarda W y var por rama. Las potencias usan fasores RMS y la convención de consumo positivo.

Los transformadores de dos devanados admiten **Dyn11, Dyn1 y YNyn0**. Los parámetros se obtienen de los ensayos a condiciones nominales, con uk e I₀ porcentuales y pérdidas trifásicas en W. El tap manual modifica la relación del primario. Para un equipo ideal fija uk, Pcc, P₀ e I₀ en cero. El neutro secundario retorna a la referencia común mediante una resistencia configurable. El modelo y sus límites están en [Motor de red](docs/RED.md).

## Cálculo reproducible

En PowerShell desde la carpeta del repositorio, con UCRT64 disponible:

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;' + $env:PATH
.\bin\radial_cli.exe --solve scenarios\subestacion.json --output estudio.json
.\bin\radial_cli.exe --solve scenarios\subestacion.json --export-all artifacts\estudio
ctest --preset mingw
```

Los siete grupos de CTest incluyen compatibilidad con los ejemplos históricos, topología, transformadores, consumos, una red sintética de 1.000 barras y acciones del editor fuera de pantalla. **PRUEBAS.cmd** incluye además la comprobación nativa de la ventana clásica. La prueba de tamaño valida un caso concreto del motor. La fluidez de la interfaz depende de la red y del equipo.

## Alcance

Simulación sinusoidal estacionaria para estudio. Se utiliza una fuente y topología radial. Quedan fuera el flujo mallado, generación múltiple, saturación, transitorios, actuación de protecciones y verificación normativa. Los datos de ejemplo son ilustrativos.

La documentación anterior de [cálculos](docs/CALCULOS.md), [gráficos](docs/GRAFICOS.md) y [experimentos](docs/EXPERIMENTOS.md) corresponde al laboratorio clásico. Para el editor actual consulta [RED.md](docs/RED.md).

