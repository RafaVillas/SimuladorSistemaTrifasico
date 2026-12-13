# Cómo se calcula el circuito

El núcleo está escrito en C++20 y utiliza `std::complex<double>`. La interfaz, el dibujo y la exportación no resuelven circuitos: consumen los mismos nodos, ramas y fasores del motor. Todos los fasores son RMS. Las impedancias son las declaradas a la frecuencia de estudio, en Ω, o se obtienen multiplicando Ω/km por longitud.

## Ruta de lectura del código

1. `include/radial/core.hpp`: contratos públicos `Node`, `Branch`, `Topology`, `Solution`, `Diagnostics` y `Suggestion`.
2. `src/core/model.cpp`: valida y normaliza el JSON sin cambiar el objeto recibido. Acepta el formato 1 de la versión Python y el formato 2 con impedancias de fuente, tierra y fallas.
3. `src/core/topology.cpp`: transforma la configuración en un grafo eléctrico explícito. Una carga Δ aporta ramas ab, bc y ca; una Y flotante aporta su propio centro estrella. No se transforma automáticamente una red desbalanceada mediante √3.
4. `src/core/solver.cpp`: estampa la matriz nodal modificada compleja, impone los potenciales conocidos, equilibra la matriz y la resuelve mediante LU con pivoteo parcial.
5. `src/core/results.cpp`: recupera corrientes, potencias y verificaciones independientes.
6. `src/core/compensation.cpp`: calcula una primera propuesta de C y resuelve de nuevo el circuito completo.

Estas capas se pueden ampliar sin introducir fórmulas eléctricas en los botones o en las primitivas de dibujo.

## Convenciones de tensión, corriente y potencia

Cada rama tiene identificador, nodo inicial u, nodo final v e impedancia Z. Su corriente positiva va de u hacia v y su tensión positiva es `Uuv = Vu−Vv`.

```text
Iuv = (Vu−Vv)/Z
Sabsorbida = (Vu−Vv)·conj(Iuv) = P+jQ
Sabsorbida = |Iuv|² Z
```

El conjugado es esencial. Para R≥0, la potencia activa absorbida es no negativa; para X>0, Q es inductiva positiva; para un capacitor, Q es negativa. Una corriente con ángulo opuesto al sentido gráfico no se cambia de signo arbitrariamente: se conserva el fasor orientado.

Las corrientes de los conductores se orientan desde la fuente hacia el final del alimentador. Por tanto, el retorno por el neutro normalmente aparece con el fasor opuesto a la suma de las corrientes de fase.

## Fuente, secuencia y referencia

El nodo `0:n` es la referencia ideal de potencial cero. En modo balanceado:

```text
Ea = VLL/√3 ∠θ
abc: Eb=VLL/√3 ∠(θ−120°), Ec=VLL/√3 ∠(θ+120°)
acb: Eb=VLL/√3 ∠(θ+120°), Ec=VLL/√3 ∠(θ−120°)
```

En modo desbalanceado se usan las tres magnitudes fase–neutro y sus ángulos absolutos declarados. VLL nominal queda como referencia de estudio y no fuerza identidades sobre esos fasores.

Cada fase puede incluir una impedancia Thevenin `source.z`. Si es cero, `0:a`, `0:b` o `0:c` es directamente un nodo de potencial conocido. Si no es cero, el potencial conocido está en el nodo interno `E:a`, `E:b` o `E:c`; una rama `source:a`, etc., conecta esa fuente con la barra 0.

La impedancia de fuente permite representar la limitación de corriente previa al alimentador. No se calcula a partir de una potencia de cortocircuito supuesta ni de datos de una instalación real.

## Matriz nodal de una rama finita

Para `y=1/Z`, una rama entre dos nodos desconocidos estampa:

```text
Yuu += y;  Yvv += y
Yuv -= y;  Yvu -= y
```

Si v es un nodo de potencial conocido, su contribución pasa al segundo miembro:

```text
Yuu += y
bu  += y·Vv_conocido
```

Esta regla se aplica a todas las ramas finitas: línea, carga, banco, impedancia de fuente, contacto de falla y retorno de tierra. De ahí que el motor admita varias cargas por barra y desbalance sin programar una ecuación independiente para cada circuito.

## Conductores y fallas de impedancia exactamente cero

Una impedancia nula no se reemplaza por una resistencia pequeña. Se introduce una incógnita adicional de corriente J y una restricción `Vu−Vv=0`:

```text
[ Y   A ] [ V ] = [ b ]
[ Aᵀ  0 ] [ J ]   [ c ]
```

La columna de A contiene +1 en u y −1 en v. La fila correspondiente impone igualdad de potencial. Para nodos conocidos, el término de la restricción pasa a c. `Aᵀ` es transposición, sin conjugación: se están imponiendo tensiones orientadas, no formando una matriz de productos hermíticos.

Las corrientes de neutros ideales y de fallas francas se recuperan de J. No se asignan a cero por ser cero su caída.

Un cortocircuito franco directamente entre terminales de una fuente ideal de tensión distinta de cero es incompatible. Una combinación de restricciones ideales puede también dejar corrientes individuales indeterminadas. El programa informa singularidad/incompatibilidad en esos casos en vez de mostrar infinito, recurrir a una pseudoinversa o inventar una impedancia de fuente.

## Algoritmo lineal y tolerancias

Antes de resolver se comprueba que todos los nodos estén conectados, a través de alguna rama, con al menos un potencial conocido. Una isla sin referencia no obtiene una tierra ficticia. Esta comprobación topológica no sustituye la prueba de rango: una resonancia ideal o restricciones redundantes también pueden producir una matriz singular.

La matriz MNA puede mezclar filas de KCL y filas de restricciones de tensión. Se equilibra simétricamente mediante una matriz diagonal D, con `Dii=1/sqrt(maxj|Mij|)`:

```text
M x = b
(D M D) y = D b
x = D y
```

Sobre esa matriz se usa factorización Doolittle con pivoteo parcial por el mayor módulo complejo en la columna. Los intercambios de filas se aplican también al segundo miembro. Se resuelve por sustitución hacia delante y hacia atrás y se aplica un paso de refinamiento del residual. No se conjugan los coeficientes al eliminar.

El número de condición informado es `κ∞ = ||DMD||∞ ||(DMD)⁻¹||∞`. Para obtener la segunda norma se resuelve una columna de la identidad cada vez con la misma LU y se acumulan las sumas por fila. La inversa no se utiliza para resolver la red. Es un cálculo numérico de condición, no una garantía de cifras significativas para entradas físicas inciertas.

Se rechaza:

- Pivote menor o igual a `1e−14 · ||DMD||∞`.
- `κ∞ > 1e13`, o valores no finitos.
- Residual matricial normalizado mayor que `1e−10`.
- Residual relativo de LCK, balance de potencia o caída de rama mayor que `1e−8`.

El residual de LCK se normaliza por `max(1 A, máxima corriente de rama)`. El de caída se normaliza por `max(1 V, máxima tensión nodal)`. El de potencia se calcula por separado para la fuente interna y la barra 0, cada uno dividido por `max(1 VA, |Sentrante del ámbito|, Σ|Srama del ámbito|)`, y se informa el mayor. Así las pérdidas internas de una fuente no ocultan un error relativo del balance aguas abajo. Se conservan los residuales absolutos para no confundir una cantidad adimensional con A, V o VA.

El solucionador denso se limita a 300 incógnitas de tensiones/corrientes ideales para mantener una respuesta interactiva en esta primera versión. La red sigue siendo una cadena de uno a cinco tramos. La interfaz puede agregar varios dispositivos por barra; el límite de incógnitas se informa mediante un error explícito.

## Cargas y desbalance localizado

Una carga Y al neutro físico usa el nodo `barra:n`. Una Y aislada posee su propio nodo `load:ID:n`; dos estrellas flotantes distintas no se conectan entre sí por compartir la misma barra. Una carga fase–neutro activa necesita cuatro conductores. Una Δ se representa mediante ramas entre fases; sus corrientes de línea surgen de KCL, por ejemplo `Ia=Iab−Ica`, también bajo desbalance.

Se puede modificar la rama elegida, no sólo un valor global. La admitancia de cada rama es:

```text
Yef,rama = m_global · m_carga · m_rama · Ynom,rama
```

Con multiplicador cero se elimina esa rama eléctrica. No se simula una reducción de carga imponiendo directamente una corriente. Modificar una sola R, X o admitancia rompe el balance donde el usuario lo haya elegido.

Los ingresos por P/Q nominales definen **impedancias constantes**:

```text
Znom,rama = Vnom,rama² / conj(Pnom,rama+jQnom,rama)
```

P/Q y la tensión nominal se declaran por rama. Para Y balanceada la tensión nominal por rama suele ser VLL/√3; para Δ o LL suele ser VLL. Con P=Q=0 se elimina la rama. Al bajar la tensión real, una carga Z consume menos potencia según el cuadrado de su tensión, por lo que este modelo no representa potencia constante. Un ingreso VA necesita además FP y signo de Q; su conversión a P/Q no añade otro modelo físico.

## Fallas monofásicas, bifásicas y francas a tierra

Una carga desbalanceada conserva impedancia de utilización; una falla agrega un camino de contacto al circuito. Se representan como dispositivos diferentes, con barra, fases, estado y `z=[Rf,Xf]` elegidos.

| Tipo | Ramas explícitas |
|---|---|
| LG | Fase seleccionada → tierra local, con Zf |
| LL | Primera fase → segunda fase, con Zf; no conecta tierra |
| LLG | Ambas fases → punto común mediante conexiones ideales; punto común → tierra con Zf |
| 3LG | Las tres fases → punto común mediante conexiones ideales; punto común → tierra con Zf |

En LLG/3LG, Zf es la impedancia del **contacto común a tierra**, no una impedancia independiente idéntica en cada fase. Los brazos fase–punto común son ideales; por ello una LLG une también las dos fases entre sí.

Para una falla a tierra se crea un nodo `earth`. La rama `earth:return` lo conecta con `0:n` mediante `earth_return_z`. Así se distingue la tierra local del neutro de referencia de la fuente. La corriente del retorno y su potencia se calculan como las de cualquier otra rama.

Una falla **franca** tiene Zf=0, sin resistencia artificial. Si el retorno de tierra es finito, `Vfase=Vearth` en el contacto y `Vearth=Zearth·Iearth`; eso **no** obliga a que Vfase respecto de `0:n` sea cero. La corriente queda limitada por fuente, conductores y retorno. Sólo cuando la tierra local es idealmente equipotencial con `0:n` coincide esa tensión con cero.

Este modelo usa impedancias de fase independientes y un retorno de tierra concentrado común. No incorpora impedancias mutuas, redes de secuencia calculadas a partir de un sistema real, electrodos distribuidos, arco variable, componente continua de la corriente de cortocircuito, calentamiento ni actuación de protecciones. Las cifras son resultados del circuito declarado y sirven para estudiar relaciones fasoriales; no sustituyen un estudio de cortocircuito con parámetros reales.

### Contrastes analíticos independientes incluidos

Sin otras cargas y para una falla LG de una fase:

```text
If = Ea/(Zs,a + Zlinea,a + Zf + Zearth)
```

Para una LL sin otras cargas:

```text
Iab = (Ea−Eb)/(Zs,a+Zlinea,a+Zs,b+Zlinea,b+Zf)
Ia=Iab; Ib=−Iab; Ic=0
```

Para una LLG con punto común x y caminos Za/Zb desde las fuentes, si `Zf+Zearth` no es cero:

```text
Vx = (Ea/Za+Eb/Zb)/(1/Za+1/Zb+1/(Zf+Zearth))
Ia=(Ea−Vx)/Za; Ib=(Eb−Vx)/Zb
Iearth=Vx/(Zf+Zearth)
```

En una falla 3LG balanceada y con impedancias de fase iguales, el punto común permanece a cero y `Iphase=Ephase/(Zs+Zlinea)`; la suma fasorial de corrientes por el retorno de tierra es cero. Estas fórmulas validan casos particulares. El solucionador general siempre utiliza la topología y la matriz MNA.

## Bancos y propuesta de compensación

Cada rama tiene `Yc=jωC` y absorbe `Qc=−ωC|Urama|²`. En Y, Urama es fase–centro estrella real; en Δ es fase–fase real. Se calcula cada rama incluso si sus tensiones son diferentes. Los µF son **por rama**.

Un banco definido por kvar trifásicos nominales se convierte a C usando la tensión nominal de línea declarada y la frecuencia actual:

```text
Y: Cporrama = |Qnom,total|/(ω VLL,nom²)
Δ: Cporrama = |Qnom,total|/(3ω VLL,nom²)
```

Cambiar frecuencia conservando un valor en kvar vuelve a definir la C equivalente de ese ingreso. Para estudiar un mismo capacitor físico a diferentes frecuencias, declara µF.

La propuesta de compensación toma la potencia **en barra 0**. Estima `Qc=Q−P tan(acos(FPobjetivo))` para un objetivo en atraso y convierte esa Q a capacitancia usando las tensiones previas de las ramas. Luego agrega el banco al JSON y llama a `solveNetwork` de nuevo. El FP alcanzado se calcula de la nueva potencia; no se fuerza al objetivo, porque cambian las tensiones, los consumos Z y las pérdidas. Un origen ya capacitivo no se corrige agregando más C.

## Qué balance de potencia se verifica

Se diferencian dos ámbitos si la fuente tiene impedancia interna:

```text
Sbarra0 = ΣScargas + ΣSbancos + ΣSlíneas + ΣSfallas + Sretorno_tierra
Sfuente_ideal = Sbarra0 + Simpedancias_fuente
```

La primera se presenta como `sourcePower`; la segunda como `idealSourcePower`. Las absorciones de las impedancias internas y del retorno se guardan en `sourceLossPower` y `earthPower`. Con Zs=0 ambas potencias de fuente coinciden. La reactiva serie de una rama capacitiva puede ser negativa; sólo `|I|²R` se interpreta como pérdida activa.

## Lectura de gráficos y datos internos

Los diagramas deben extraer los complejos de `Solution`, sin reconstruirlos a partir de magnitudes redondeadas. La suma punta–cola de línea usa `Vorigen=Vdestino+ZI` con referencia fija. Para fase–neutro local a ambos extremos de un tramo de cuatro conductores, se resta la caída del neutro: `ΔUfase−n = Zfase Ifase−Zn In`.

`Vab=Van−Vbn` siempre es una resta de vectores complejos, incluso bajo desbalance. Sólo en el caso balanceado se obtiene el factor √3 con ±30° según secuencia. En potencia, la suma compleja incluye Q del banco con signo negativo y las potencias serie con su signo propio. El perfil longitudinal debe interpolar el fasor de tensión y después tomar su módulo, no unir magnitudes como si fueran escalares independientes.

## Pruebas

`tests/core_tests.cpp` contrasta serie balanceada a 380 V y 12 kV, abc/acb y rotaciones, magnitudes/ángulos fase–línea, equivalencia Y/Δ, Δ desbalanceada, neutros ideal/finito/abierto y estrella flotante, LN con retorno, fuentes individuales, P/Q→Z, multiplicadores, bancos Y/Δ, desconexiones, compensación, LG/LL/LLG/3LG finitas y francas, potencial de tierra y rechazo de configuraciones incompatibles. Cada caso comprueba conservación y caídas de sus ramas.

Los contrastes usan `|actual−esperado|≤1e−8 + 1e−9|esperado|` en las unidades de la cantidad, además de los residuales normalizados del motor. Las soluciones analíticas de falla son independientes de la matriz nodal y no llaman al mismo algoritmo para obtener el valor esperado.
