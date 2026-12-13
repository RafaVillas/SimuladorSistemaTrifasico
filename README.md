# Simulador de sistemas trifásicos

Editor unifilar y motor de cálculo por fase en C++20 para redes radiales. Funciona localmente en Windows. El ejemplo de inicio es un parque industrial sintético con cinco alimentadores, 26 barras, 20 líneas, cinco transformadores de 12 kV a 400 V, quince consumos y dos bancos. El caso anterior sigue en **Casos → Subestación MT / BT**.

![Esquema de cinco alimentadores con los parámetros de la línea Norte](docs/alimentadores.png)

## Versión 3.3 · diagnóstico por fase

En **Casos → Desbalance · carga solo en C**, observa L1 y B1. A está a 0 A y AB se mantiene en 1,000 pu. C y el neutro conducen 52,49 A y la carga recibe 209,95 V entre C y N. El ejemplo asigna 60 A a cada fase y 40 A al neutro para provocar un aviso de sobrecarga. Son datos sintéticos.

### Leer los dos diagramas

- En **Operación**, el selector junto al tipo de diagrama cambia los rótulos sin recalcular ni mover símbolos. **Extremos** muestra la corriente de fase más alta de cada línea o secundario, y la menor tensión de cada barra entre las mediciones disponibles. Las letras identifican la magnitud, con desempate en orden A, B, C y luego AB, BC, CA. Cada barra se evalúa en su nivel nominal, con base LL para pares y LL/√3 para fase-neutro.
- **A, B, C** usan el neutro local para las tensiones. **AB, BC, CA** muestran la tensión del par y la corriente de su primera fase. **Neutro** muestra IN de línea y el desplazamiento del neutro de barra respecto de B0 en V. Si falta una referencia se indica con un guion o «Sin N». Las corrientes de secundario corresponden a los devanados, sin inferir un neutro de línea.
- Las potencias de consumos y bancos y las capas de flujo y pérdidas son totales. En **Flujos y fasores** el conductor se preselecciona desde Operación, cuando existe en la línea. Su tabla inferior sigue mostrando totales.
- Pulsa los indicadores superiores de mínima tensión, máxima corriente de fase y máxima corriente de neutro para centrar sus equipos. Las advertencias se evalúan en todas las fases independientemente del selector. El color del alimentador se conserva. Los avisos se identifican con una marca de exclamación en Alimentadores y un borde rojo en el unifilar.

### Diagnóstico de toda la red · Ctrl+K

Se pueden buscar equipos por nombre, identificador, salida o aviso, ordenar numéricamente y filtrar filas. Un doble clic revela la salida correspondiente sin quitar los demás filtros. El diagnóstico incluye barras, líneas, transformadores y fallas conectadas. El número mostrado cuenta equipos con al menos un aviso.

Los valores iniciales de exploración son 0,95–1,05 pu, 10 % de desbalance de corriente y 20 % de IN respecto de la mayor corriente de fase. Pueden cambiarse durante la sesión. El desbalance se calcula como 100 × máx |Ik − media| / media, con las tres magnitudes RMS. Se omite el cociente cerca de corriente nula. Esta medida no equivale al cociente de componentes de secuencia. Los umbrales son orientativos y no certifican cumplimiento normativo.

En **Editar propiedades** de una línea, introduce solo las corrientes admisibles que conozcas. En JSON son opcionales, por ejemplo `"ampacity_a": {"a": 60, "b": 60, "c": 60, "n": 40}`. El uso es el mayor porcentaje de los conductores presentes con límite declarado. La falta de límites aparece explícitamente en el panel. Para T1 y otros transformadores se compara la corriente de cada fase secundaria con Sn / (√3 VLL secundaria), además de la relación de potencias del inspector.

### Ejecución y exportación

La solución de red y los indicadores se preparan fuera del hilo gráfico. Qt conserva el dibujo y la aplicación del resultado. Durante los cálculos largos se puede cancelar y descartar el resultado. El caso previo se conserva. Un cambio de fase solo actualiza los rótulos.

En el CSV de ramas, los puertos acoplados `tx_h` y `tx_l` tienen R y X vacías, coherentes con el valor nulo en JSON. Un conductor ideal conserva ceros. La consola indica la ruta y termina con error si falla la escritura. En una exportación por lotes pueden quedar archivos previos al fallo.

Para probar esta rama en Windows, ejecuta **COMPILAR.cmd** antes de **INICIAR.cmd** si ya existe un ejecutable anterior. El archivo ACTUALIZAR.cmd se reserva para main.

## Vista de alimentadores

1. Abre **Alimentadores** para recorrer la red en un esquema ortogonal. El color identifica cada salida de la primera barra que separa dos o más enlaces. Si la red es una cadena, se usa la salida de B0. Haz clic en un nombre de color para aislarlo o vuelve a pulsarlo para recuperar la red completa. El menú de alimentadores permite combinar salidas.
2. Cambia la capa de resultados y selecciona barras, dispositivos o líneas. La vista de operación permite alternar fases, pares, neutro y extremos. El inspector ofrece el detalle. La rueda acerca y aleja, el fondo permite desplazarse y el mapa pequeño permite saltar a otra zona.
3. Arrastra un equipo desde la izquierda a una barra o utiliza **Añadir por barra**. El menú contextual ofrece las acciones del elemento seleccionado. En **Editor unifilar** puedes mover los símbolos o arrastrar terminales para modificar las conexiones. Ambas vistas comparten selección, historial y solución.
4. Los filtros solo modifican el esquema visible. El PDF representa la vista activa. Las métricas, el análisis y las tablas de resultados conservan el alcance de la red completa. El esquema muestra conectividad lógica, sin coordenadas geográficas.

![Filtro de dos salidas con la capa de flujo activo](docs/salidas.png)

### Atajos

Con el foco en el diagrama, pulsa **F1** para ver la ayuda.

| Tecla | Acción |
|---|---|
| Supr | Quitar un dispositivo o un enlace terminal vacío junto con su barra. B0 y las ramas con equipos dependientes se conservan. |
| Ctrl+D | Duplicar el equipo en su origen. Copiar un enlace crea una nueva barra sin copiar el subárbol. |
| Ctrl+C y Ctrl+V | Copiar los parámetros y pegarlos en la barra seleccionada. Si eliges una línea, su extremo de llegada es la barra activa. |
| R y Alt+1 … Alt+5 | Repetir la última configuración o una de las cinco recientes. |
| L, T, C, B, A | Insertar línea, transformador, carga, banco o falla. |
| F2 o Intro | Abrir las propiedades. |
| Espacio | Conectar o desconectar una carga, banco o falla. |
| F, Ctrl+0 | Centrar la selección o ajustar la vista. |
| Ctrl+Z, Ctrl+Y | Deshacer o rehacer. |

**Recientes** registra configuraciones al insertar, editar, copiar o duplicar. Se guardan localmente, sin publicar los datos del usuario. Un clic las inserta en la barra activa y también se pueden arrastrar a otra barra. Solo se repiten en el mismo nivel nominal de origen. El nuevo equipo tiene identificador propio. Si el cálculo falla, la red conserva su estado anterior.

Para actualizar una instalación existente, cierra el simulador y ejecuta `ACTUALIZAR.cmd` desde la raíz del proyecto una vez disponible en tu copia. En la primera actualización desde 3.1, ejecuta `git pull --ff-only` seguido de `.\COMPILAR.cmd` y `.\INICIAR.cmd`.

### Laboratorio de dos alimentadores

![Editor con la subestación seleccionada](docs/unifilar.png)

## Versión 3.1 · edición y análisis de líneas

- **Conexiones (Ctrl+F)** abre una tabla con filtro por tipo. Busca varias palabras en cualquier orden, con o sin tilde. En **Casos → Subestación MT / BT**, escribe `linea oficinas` para localizar L3 a través de la carga conectada a B30. Un doble clic centra la selección. Los formularios de conexión admiten un número de barra, un identificador como B10 o la selección por nombre y tensión.
- **Edición guiada** reserva un espacio por alimentador y una franja por nivel del árbol. El cuerpo del símbolo se desplaza dentro de sus límites. El terminal circular reasigna la conexión. Al arrastrarlo, la guía verde indica un destino admisible y la roja indica el motivo del rechazo en la barra de estado. Esc cancela. El cálculo posterior conserva la última red válida si no converge. Al abrir un archivo con posiciones superpuestas se corrige la presentación en memoria. Para conservarla, guarda el estudio.
- **Flujo P y Q** muestra el envío por línea y la salida secundaria de cada transformador. En Alimentadores, las etiquetas compactas muestran kW y el inspector de línea detalla P y Q. La flecha indica el sentido de la potencia activa. Selecciona una línea para identificar sus extremos.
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
3. Abre **Casos → Subestación MT / BT**. Selecciona **T1** para ver potencia de salida, pérdidas y corrientes secundarias. Prueba un tap de +2,5 % y revisa el cambio en **Barras**. Usa Ctrl+Z para deshacer la modificación del tap.
4. Selecciona la línea L3 y elige **Derivar en línea**. Al dividirla conservas la longitud y la impedancia total. Añade una carga a la barra intermedia.
5. Guarda el estudio como JSON para conservar el circuito y las posiciones. **Exportar** ofrece PDF del unifilar, CSV de ramas o resultados JSON. En redes grandes el PDF usa una sola hoja y puede requerir ampliación.

**LABORATORIO.cmd** conserva la interfaz clásica con los gráficos fasoriales, compensación y comparaciones de los casos lineales originales. Los estudios nuevos de formato 3 se abren en el editor Qt.

## Edición

- Para empezar desde cero, usa **Nueva** y edita B0. La frecuencia inicial es 50 Hz. Las sugerencias de tensión son editables y no representan una verificación normativa.
- Arrastra una línea o un transformador desde la lista hasta una barra, o pulsa **Añadir por barra** e ingresa el número de origen. Cada enlace crea una barra de destino nueva. Un alimentador independiente nace como otra salida de la misma barra.
- Un clic selecciona. Un doble clic abre los parámetros. Arrastrar el cuerpo mueve el símbolo. Arrastrar el pequeño terminal circular a otra barra reasigna la alimentación y recalcula. El editor rechaza ciclos, huérfanos y líneas entre tensiones distintas.
- Usa la rueda para acercar y alejar, arrastra el fondo para desplazarte y pulsa **Ordenar** para recuperar la distribución automática. **Ajustar** conserva las posiciones. Los cambios pueden deshacerse o rehacerse.
- Desconecta o duplica consumos, bancos y fallas desde el inspector. Para quitar un alimentador, reasigna primero los equipos que dependen de él.
- La vista de operación indica junto al valor qué fase o par representa. La capa de flujo usa potencia de envío. El inspector presenta las demás fases. La tabla de barras muestra valores reales y por unidad respecto de cada tensión nominal local.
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

Los ocho grupos de CTest incluyen exportaciones correctas y fallidas, compatibilidad con los ejemplos históricos, topología, transformadores, consumos, una red sintética de 1.000 barras y acciones del editor fuera de pantalla. **PRUEBAS.cmd** incluye además la comprobación nativa de la ventana clásica. El editor se comprueba con una red binaria de 1.000 barras a 12 kV y una carga monofásica en la última barra. Se verifica que las dos vistas contienen 2.000 elementos, se oculta el alimentador de esa carga y se localiza de nuevo. El refinamiento numérico calcula los residuos a partir de las corrientes de rama y conserva los controles de balance. La fluidez de la interfaz depende de la red y del equipo.

## Alcance

Simulación sinusoidal estacionaria para estudio. Se utiliza una fuente y topología radial. Quedan fuera el flujo mallado, generación múltiple, saturación, transitorios, actuación de protecciones y verificación normativa. Los datos de ejemplo son ilustrativos.

La documentación anterior de [cálculos](docs/CALCULOS.md), [gráficos](docs/GRAFICOS.md) y [experimentos](docs/EXPERIMENTOS.md) corresponde al laboratorio clásico. Para el editor actual consulta [RED.md](docs/RED.md).
