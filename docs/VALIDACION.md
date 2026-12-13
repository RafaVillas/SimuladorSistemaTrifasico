# Validación de la versión C++

Comprobada en Windows el 4 de noviembre de 2026 con GCC/MinGW UCRT64 16.1.0, CMake 4.3.3 y Ninja. Se entregan los ejecutables compilados. El preset de Visual Studio se incluye para desarrollo; no se ejecutó en este equipo.

## Núcleo y conservación

Los cinco ejecutables de prueba de CTest terminaron sin fallos:

| Grupo | Qué comprueba |
|---|---|
| `core_tests` | 713 comprobaciones analíticas: serie, RMS, secuencias, Y/Δ, ramas delta, neutros, fuentes individuales, cargas nominales, capacitores y fallas |
| `integration_tests` | 601 comprobaciones: paridad con ocho casos reales del motor Python/SciPy anterior, trece escenarios, fallas con soluciones independientes e intercambio JSON/CSV |
| `visual_tests` | Geometría y relaciones físicas de los vectores, caída fase y neutro, triángulos fase–línea, interpolación compleja, suma P–Q y cobertura de las ramas del esquema |
| `editing_tests` | 15 comprobaciones de creación de dispositivos, conversión VA/FP, factores de demanda y capacitancia, referencias nominales y conservación de la red base |
| `viewport_tests` | 489 comprobaciones de encuadre: vista ajustada inmóvil, zoom mínimo/máximo y topes de desplazamiento en diferentes tamaños de gráfico y ventana |

El grupo gráfico realiza muchas comprobaciones de coordenadas y valores finitos sobre todas las figuras, además de los contrastes físicos. Su número de aserciones no representa ese mismo número de soluciones analíticas independientes. Los resultados detallados se conservan en `docs/qa/ctest.xml` y `docs/qa/verificacion.json`.

Los ocho casos originales se resolvieron realmente con Python/SciPy para guardar `tests/reference_python.json`. Las pruebas C++ comparan sus tensiones, corrientes y potencias con esa referencia. Python **no es una dependencia de ejecución ni de compilación** del proyecto entregado.

Los contrastes de falla sin cargas usan fórmulas independientes de la MNA: lazo fase–tierra para LG, lazo entre fases para LL y cálculo por admitancias del punto de falla en LLG/3LG. También se comprueban contactos francos con Zf=0, desactivación y cortocircuitos incompatibles con una fuente ideal.

## Interfaz nativa y límites de la cámara

`LaboratorioTrifasico.exe --ui-check` completó **23 comprobaciones**, sin fallos. Crea los 36 controles principales, abre y aplica los formularios de carga, banco, fuente, línea, falla y compensación, verifica el recálculo de demanda y construye las siete vistas.

La comprobación también envía eventos de rueda y arrastre al control gráfico real. Verifica que:

- En el encuadre completo no se puede arrastrar la escena.
- La rueda permite ampliar alrededor del cursor.
- El arrastre queda limitado a los bordes del contenido ampliado.
- Alejar vuelve al encuadre completo y no permite reducir más la escena.

La lógica independiente de estos límites está en `include/radial/viewport.hpp`; no modifica cálculos eléctricos. Redimensionar la ventana vuelve a restringir los desplazamientos a su nuevo tamaño.

Se revisaron capturas del render nativo de caídas monofásicas, fasores trifásicos, potencia, perfil y circuito con falla a tierra. Las listas y selecciones de la ventana se inspeccionaron mediante accesibilidad de Windows. La captura oculta de Windows puede omitir el texto cerrado de algunos cuadros combinados; su selección no está vacía en la aplicación.

## Ejecutable y alcance

Se inspeccionó la tabla de importaciones del ejecutable MinGW: depende de las bibliotecas de escritorio y del runtime C de Windows. Los runtimes C++/GCC se enlazan estáticamente; no requiere DLL de MSYS2, Python, navegador ni servidor.

El motor verifica LCK, `Vu−Vv=ZI`, residuales de la matriz y balance complejo, con los umbrales documentados en CALCULOS.md. Distingue potencia de barra 0, potencia de la fuente ideal, absorción de Zs y retorno por tierra. La GUI no muestra resultados anteriores cuando una configuración no puede resolverse.

La verificación corresponde al modelo académico lineal implementado: cadena radial, impedancias de fase independientes, cargas Z y retorno de tierra concentrado. No extiende esos resultados a transitorios, arcos, parámetros de secuencia medidos ni coordinación de protecciones.
