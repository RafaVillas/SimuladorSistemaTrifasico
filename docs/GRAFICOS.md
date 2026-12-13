# Lectura de los diagramas

Los gráficos se construyen en C++ desde los números complejos de `Solution`. No resuelven otro circuito ni reconstruyen fasores a partir de sus magnitudes. El mismo objeto `Scene` alimenta el dibujado nativo de Windows y la exportación SVG. El esquema lee las ramas de `Topology`, que son las estampadas por el motor.

## Tensiones y caídas punta–cola

Los vectores `Va0`, `Va1`, etc. parten del origen del plano y representan la tensión de la misma fase en diferentes barras. Las flechas naranjas **unen sus puntas**: parten de la tensión receptora y terminan en la tensión de la barra anterior.

`Vorigen = Vdestino + ΔVlínea`.

Con referencia fija al neutro de la fuente, la caída es `ΔVfase = Zfase Ifase`. Con referencia al neutro local, la diferencia correcta es `ΔUfase−N = Zfase Ifase − ZN IN`, pues el potencial del neutro también cambia. La orientación de las corrientes de línea es desde la fuente hacia el final; el neutro suele tener sentido de retorno.

El detalle de la caída usa una escala propia para distinguir `RI`, `jXI` y la contribución del neutro. Esa ampliación no puede compararse en longitud de pantalla con el plano principal. Las cantidades siguen expresadas en voltios.

Si no existe un neutro local común, se informa la ausencia de esa referencia. Una estrella flotante particular puede elegirse mediante `load:ID` o `bank:ID`; todas las tensiones de esa vista se restan de ese centro específico.

## Fase–neutro y fase–fase

Las tres tensiones fase–neutro parten del origen común de la referencia seleccionada. La flecha `Vab` va desde la punta de `VbN` hasta la de `VaN`, porque `Vab=VaN−VbN`. Lo mismo ocurre con `Vbc` y `Vca`. Se añade una copia trasladada de `Vab` desde cero para comparar su dirección con `VaN`.

El programa comprueba el balance de los tres fasores calculados antes de informar la relación `√3` y el adelanto/atraso de 30°. En secuencia positiva abc, `Vab=√3 VaN ∠(+30°)`; en negativa acb, el signo es −30°. Bajo desbalance se muestran las diferencias complejas calculadas y no se impone esa relación.

Los ejes real e imaginario tienen la misma escala. El giro común es sólo una transformación de la vista: conserva magnitudes, desfases, corriente y factor de potencia.

## Corrientes

Las corrientes de conductores y las de ramas de carga se distinguen por sus identificadores y trazos. Las corrientes delta provienen de sus ramas reales. En redes desbalanceadas no se divide la corriente de línea por raíz de tres para obtener una rama.

Los vectores de tensión de referencia se normalizan con una escala independiente, declarada en el gráfico, para comparar ángulos con las corrientes. El eje está en amperes; no deben compararse las longitudes de V e I como si compartieran unidades.

## Potencia compleja

El plano P–Q muestra potencia activa en kW y reactiva en kvar. Los aportes se suman **punta–cola**, en este orden:

`ΣScargas + ΣSbancos + ΣSlíneas + ΣSfallas + Sretorno = Sorigen`.

El vector de los capacitores parte de la punta de la carga y se dirige hacia Q negativa. Las pérdidas y otros elementos se añaden desde la punta resultante. El vector de origen y su triángulo permiten comprobar visualmente el cierre. El ángulo φ y el factor de potencia corresponden a la barra 0, identificada en el título.

Si existe impedancia interna de la fuente, su potencia se informa aparte: `Sfuente ideal = Sorigen + SZfuente`. Esa distinción evita sumar dos veces las pérdidas de fuente. Una comparación usa la solución guardada y conserva su propio resultado de potencia.

## Perfil longitudinal

La distancia acumula los kilómetros de los tramos. Dentro de un tramo se interpola `V(t)=Vorigen+t(Vdestino−Vorigen)` y **después** se calcula el módulo RMS. Para fase–neutro local se resta el fasor interpolado del conductor neutro. No se interpola entre potenciales de neutro separados por un corte: allí se muestran únicamente valores nodales.

Se ofrece también tensión fase–fase por diferencia de fasores. No se impone que las curvas desciendan. Las curvas de comparación conservan sus propias distancias, aunque la longitud haya cambiado.

## Circuito, fallas y tierra

Los puertos con el mismo identificador son el mismo nodo eléctrico, como las etiquetas de red en un esquema convencional. Los puntos sólidos marcan uniones. Los dispositivos tienen sus ramas y terminales reales, con polaridades y flechas de corriente.

`n₀` es el neutro de la fuente y la referencia cero. El nodo `earth` representa la tierra local del modelo y se conecta a n₀ mediante la impedancia explícita `earth:return`. Con retorno finito, `Vearth` no tiene por qué ser cero. Una falla franca a tierra impone `Vfase=Vearth`, no necesariamente `Vfase=0` respecto de n₀.

Las fallas tienen su propio esquema, separado del desbalance de carga. Una impedancia de contacto cero se dibuja como conexión ideal; la corriente la limitan las impedancias de fuente, conductores y retorno declaradas en el circuito.

## Archivos para continuar el desarrollo

- `include/radial/visual.hpp`: primitivas, opciones y contrato de dibujo.
- `src/visual/scene.cpp`: flechas, primitivas y exportación SVG.
- `src/visual/charts.cpp`: diagramas y muestreo complejo del perfil.
- `src/visual/schematic.cpp`: esquema desde nodos y ramas.
- `tests/visual_tests.cpp`: contrastes de geometría física y referencias, además de comprobación de escenas exportables.

Cada `Scene::vectors` conserva el origen y el incremento complejos **sin giro**, sus unidades y su identificador. Esta información permite comprobar relaciones físicas y añadir cursores informativos sin introducir fórmulas eléctricas en el dibujador de Windows.
