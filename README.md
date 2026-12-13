# Simulador de sistemas trifásicos

Editor unifilar y motor de cálculo por fase en C++20 para redes de distribución radiales. Funciona localmente en Windows. El ejemplo de inicio incluye una subestación de 12 kV a 400 V, dos alimentadores, una carga de potencia constante, otra ZIP desbalanceada y un banco de condensadores.

![Editor con la subestación seleccionada](docs/unifilar.png)

## Versión 3.1 · edición y análisis de líneas

- **Conexiones (Ctrl+F)** abre una tabla con filtro por tipo. Busca varias palabras en cualquier orden, con o sin tilde. En el ejemplo, escribe `linea oficinas` para localizar L3 a través de la carga conectada a B30. Un doble clic centra la selección. Los formularios de conexión admiten un número de barra, un identificador como B10 o la selección por nombre y tensión.
- **Edición guiada** reserva un espacio por alimentador y una franja por nivel del árbol. El cuerpo del símbolo se desplaza dentro de sus límites. El terminal circular reasigna la conexión. Al arrastrarlo, la guía verde indica un destino admisible y la roja indica el motivo del rechazo en la barra de estado. Esc cancela. El cálculo posterior conserva la última red válida si no converge. Al abrir un archivo con posiciones superpuestas se corrige la presentación en memoria. Para conservarla, guarda el estudio.
- **Flujo P y Q** muestra el envío por línea y la salida secundaria de cada transformador. La flecha indica el sentido de la potencia activa. Selecciona una línea para identificar sus extremos.
- **Flujos (Ctrl+L)** o **Flujos y fasores** abre el análisis de líneas. Elige la línea, el total o un conductor y alterna entre potencia compleja, fasores de envío y fasores de recepción. La tabla inferior siempre muestra los totales por línea. Pulsa un encabezado para ordenar y una fila para cambiar de línea.
- **Demanda de prueba** cambia temporalmente el multiplicador de las cargas del caso entre 0 y 250 %. El 100 % recupera el punto original. Los bancos conservan su configuración. La exportación CSV de esta ventana usa la demanda de prueba. Cerrar el análisis conserva la red original.

![Flujo de potencia de L3](docs/flujos.png)

### Lectura de los diagramas

El plano P–Q representa potencia compleja. Los fasores RMS de tensión y corriente aparecen en vistas separadas. Para cada conductor se conserva la dirección de corriente desde la barra de origen hasta la de destino. Se utiliza el neutro de la fuente como referencia común, incluso si se desplaza un neutro local. Por ello la contribución de un conductor aislado no equivale necesariamente a la potencia de una carga fase-neutro. El total incluye el neutro si está presente.

`S_env = Σ V_origen · conj(I)`, `S_rec = Σ V_destino · conj(I)` y `ΔS = Σ Z · |I|²`. El motor verifica el cierre complejo en cada línea. El gráfico de ΔS tiene escala propia en W y var. ΔP es la pérdida activa y ΔQ representa el intercambio reactivo de la impedancia serie. El FP mostrado es |P|/|S| de la potencia compleja seleccionada. Un guion indica que el ángulo o FP no está definido.

Los resultados JSON incluyen `line_flows` con `sending`, `receiving` y `loss` en VA por línea y conductor. El análisis utiliza el solucionador radial por fase con cargas Z, I, CP y ZIP. Se mantiene una sola fuente.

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

