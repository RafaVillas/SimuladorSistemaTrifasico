# Cómo está organizado el proyecto C++

El núcleo trabaja con `std::complex<double>` y una topología explícita. La ventana y los gráficos no contienen un solucionador diferente: leen las tensiones, corrientes y potencias que produce el mismo motor. El proyecto puede usarse como biblioteca o ejecutarse mediante su interfaz Windows. No necesita Python para calcular ni para dibujar.

## Ruta de un cálculo

1. La interfaz modifica una copia de la configuración `Json`.
2. `validateNetwork` comprueba tipos, conexiones, impedancias y unidades; devuelve una copia normalizada del formato de red 2.
3. `buildTopology` convierte cada conductor, carga, capacitor, impedancia de fuente y falla activa en nodos y ramas `Branch`.
4. `solveTopology` arma la matriz compleja de análisis nodal modificado, fija las fuentes ideales y recupera tanto tensiones desconocidas como corrientes de ramas ideales.
5. `solveNetwork` calcula `U=Vu−Vv`, `I` y `S=U·conj(I)`, agrupa potencias y comprueba los residuales.
6. Las escenas gráficas se construyen con esos complejos. La vista nativa y la exportación SVG usan la misma escena de dibujo.

La configuración permanece separada del resultado. Cambiar una vista o girar el plano fasorial no modifica las fuentes del circuito. Para cambiar eléctricamente la referencia angular de la fuente se edita `source.angle_deg`.

## Módulos

| Archivo | Responsabilidad |
|---|---|
| `include/radial/core.hpp` | Contratos `Node`, `Branch`, `Topology`, `Solution`, `Diagnostics` y funciones públicas |
| `src/core/model.cpp` | Validación y normalización de la configuración; conversiones complejas y claves de ramas |
| `src/core/topology.cpp` | Construcción de la red física, incluidos centros estrella, tierra, fallas y fuentes internas |
| `src/core/solver.cpp` | Matriz nodal modificada y solución numérica compleja |
| `src/core/results.cpp` | Corrientes, potencias, agrupaciones y balances independientes |
| `src/core/compensation.cpp` | Estimación de capacidad y nueva solución con el banco instalado |
| `src/core/io.cpp` | Archivos JSON, exportación de resultados completos y CSV de ramas |
| `src/core/scenarios.cpp` | Trece configuraciones reproducibles: ocho heredadas y cinco nuevas |
| `include/radial/visual.hpp`, `src/visual/` | Escenas, gráficos y esquema eléctrico |
| `src/app/` | Ventana nativa, controles, formularios y entrada de consola |
| `tests/` | Contrastes analíticos, paridad con el motor anterior, gráficos e integración |
| `vendor/json.hpp` | Biblioteca JSON de cabecera incluida; licencia en la misma carpeta |

Los archivos `docs/CALCULOS.md` y `docs/GRAFICOS.md` desarrollan, respectivamente, las ecuaciones del motor y la lectura geométrica de los diagramas.

## Contrato de una rama

Una `Branch` contiene:

```cpp
std::string id, u, v, kind, owner, phase;
std::complex<double> z;
```

Los terminales `u` y `v` son identificadores de nodos reales. La corriente positiva va de u a v, la tensión es `Vu−Vv` y la potencia es absorbida con esa convención pasiva. Una impedancia cero es una restricción ideal de tensión, cuya corriente también forma parte de las incógnitas; no se sustituye por una resistencia pequeña.

Ejemplos de identificadores:

- `2:a`, `2:b`, `2:c`, `2:n`: conductores de la barra 2.
- `load:l1:n`: centro estrella propio de una carga flotante.
- `E:a`: terminal de la fuente ideal interna cuando existe impedancia serie de fuente en esa fase.
- `earth`: nodo del retorno concentrado a tierra, referido a `0:n` a través de `earth_return_z`.
- `fault:f1:point`: punto común de una falla bifásica o trifásica a tierra.

Una Δ posee ramas a→b, b→c y c→a. No se transforma a Y para resolver un caso desbalanceado. Una estrella flotante no se conecta automáticamente a una barra de neutro ni al centro de otra estrella.

## Configuración JSON y unidades

El formato 2 admite las configuraciones del formato 1 de la aplicación anterior. La importación completa las nuevas impedancias de fuente y retorno con cero cuando no fueron declaradas y añade una lista vacía de fallas. Esas opciones reproducen el modelo anterior sin cambiar sus resultados.

| Campo | Significado |
|---|---|
| `source.v_ll` | Tensión nominal línea–línea, en V |
| `source.phases` | Fuentes individuales fase–n₀ RMS, en V y grados; se usan con `unbalanced=true` |
| `source.z.a/b/c` | Impedancias internas de Thévenin por fase, `[R,X]` en Ω |
| `segments[].z` | Impedancias por conductor en Ω totales o Ω/km según `impedance_unit` |
| `segments[].length_km` | Longitud del tramo en km |
| `loads[].z` | Impedancia por rama `[R,X]`, en Ω |
| `loads[].pq`, `v_nom` | P/Q nominales por rama, en W/var, y tensión nominal RMS de esa rama en V; definen Z constante |
| `loads[].multiplier` | Factor de admitancia de la carga completa |
| `loads[].branch_multipliers` | Factor adicional por rama; cero abre sólo esa rama |
| `banks[].value` | µF por rama o kvar trifásicos nominales según `mode` |
| `earth_return_z` | Impedancia concentrada de retorno a tierra hacia n₀, en Ω |
| `faults[].z` | Impedancia de contacto según el tipo de falla, en Ω |

La fuente nominal, la tensión nominal de una carga y la tensión efectivamente resuelta son datos diferentes. Declarar P/Q no crea una carga de potencia constante: se utiliza `Z=Vnom²/conj(P+jQ)` y luego se calcula su consumo real con la tensión de operación. El multiplicador de demanda escala admitancia, nunca una corriente ya calculada.

## Desbalance y falla son dos modelos diferentes

El desbalance se localiza editando una carga concreta: se elige barra, conexión y valores o multiplicadores de cada rama. Por ejemplo, una Y con multiplicadores a=1, b=0,5 y c=1 representa menos admitancia en b. Un multiplicador cero abre esa rama de carga; no abre el conductor del alimentador completo.

Una falla añade nuevas ramas eléctricas. Sus tipos son:

| `kind` | Conexión estampada |
|---|---|
| `LG` | La fase elegida se conecta a `earth` mediante Zf |
| `LL` | El par de fases se une mediante Zf, sin rama de tierra |
| `LLG` | Las dos fases se unen a un punto común ideal, y éste a `earth` mediante Zf |
| `3LG` | Las tres fases se unen a un punto común ideal, y éste a `earth` mediante Zf |

En LLG y 3LG, Zf es la impedancia entre el punto común de falla y tierra; las fases se unen idealmente al punto común. Un contacto franco utiliza Zf=0. La corriente resultante depende de las impedancias de fuente, conductores y retorno que existan físicamente en el modelo.

`earth` es un retorno concentrado común. Si su impedancia hacia n₀ no es cero, su potencial puede elevarse: contacto franco fase–earth no implica necesariamente fase–n₀=0. Un corto directo de una fuente ideal sin impedancia limitante se rechaza como configuración incompatible, en lugar de presentar una corriente infinita o arbitraria.

## Potencias y referencias

`Solution::sourcePower` es la potencia entregada a la red en la barra 0, después de las impedancias internas de fuente. `idealSourcePower` es la potencia de las fuentes ideales internas y `sourceLossPower` la absorción de sus impedancias. Se comprueban ambas identidades:

```text
Sfuente_ideal = Sorigen + Simpedancias_fuente
Sorigen = ΣScargas + ΣSbancos + ΣSlíneas + ΣSfallas + Stierra
```

`earthPower` no se oculta dentro de las pérdidas de línea. Una rama capacitiva tiene Q negativa; una línea con reactancia positiva absorbe Q positiva. El factor de potencia no se define cuando no hay potencia aparente significativa, y se exporta como `null` en ese caso.

## Uso del núcleo desde otro proyecto

```cpp
#include "radial/io.hpp"
#include <iostream>

int main() {
    radial::Json red = radial::exampleNetwork(0);
    red["loads"][0]["z"]["a"] = {8.0, 4.0};
    auto solucion = radial::solveNetwork(red);
    std::cout << solucion.voltages.at("1:a") << '\n';
    std::cout << solucion.sourcePower << '\n';
    radial::saveNetwork(red, "mi_red.json");
}
```

El consumidor enlaza `radial_core` e incluye `include/` y `vendor/`. Los errores físicos se comunican mediante `radial::NetworkError`, de modo que una aplicación anfitriona puede mostrar el motivo sin reutilizar un resultado de otra red.

Para añadir un dispositivo futuro, primero se amplía su validación y construcción topológica; después se incorporan las reducciones de resultados y su representación visual. Un modelo no lineal de potencia constante requiere un solucionador específico con criterio de convergencia, y no se debe incorporar cambiando sólo el rótulo de una carga Z. Las líneas acopladas, transformadores y modelos distribuidos requieren también nuevos estampados físicos.

## Qué se ha contrastado de forma independiente

`tests/reference_python.json` contiene los fasores y potencias calculados realmente con NumPy/SciPy por la versión anterior para ocho configuraciones sin las nuevas impedancias de fuente ni fallas. `integration_tests.cpp` compara esos valores con C++ y contrasta además fallas sencillas contra soluciones de lazos y de admitancias obtenidas independientemente del armado nodal general.

Las fallas se resuelven en régimen sinusoidal permanente mediante impedancias lineales. El modelo no calcula la componente continua de cortocircuito, arco, contactos variables, transitorios de desconexión, selectividad ni tiempos de protección. Las impedancias de fuente y retorno de los ejemplos son supuestos didácticos; no incorporan automáticamente datos de secuencia positiva, negativa y cero de una red medida.
