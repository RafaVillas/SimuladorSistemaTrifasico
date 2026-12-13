# Motor radial de formato 3

## Ruta de cálculo

`validateNetwork` valida una raíz B0, identificadores y un solo padre por barra distinta de la raíz. Comprueba que cada camino termine en B0. Las líneas conservan el nivel nominal entre extremos. Un transformador introduce un nuevo nivel. El orden de los registros no define conectividad. Las coordenadas del unifilar se guardan en `layout` y se excluyen de las ecuaciones.

`buildTopology` crea los nodos por fase y los puntos estrella. `solveTopology` ensambla el MNA complejo en columnas dispersas con KLU. Impone las conexiones ideales por restricciones, refina la solución y comprueba el residuo matricial. `solveNetwork` reconstruye corrientes y potencias, comprueba las leyes de Kirchhoff y el balance complejo. Un fallo de cálculo al editar conserva el último estado válido.

El archivo [subestacion.json](../scenarios/subestacion.json) documenta el contrato mínimo con niveles múltiples. Los identificadores de barra son enteros, los de los equipos son cadenas. Las tensiones de barra son nominales línea a línea, en V. La tensión interna de fuente puede diferir de la base local. Los formatos 1 y 2 conservan los modelos previamente ingresados.

## Transformador de dos devanados

La excitación se representa por una admitancia en la entrada de cada bobina primaria. Se agrupan ambas impedancias de dispersión en el primario. Para potencia trifásica Sn y tensión de bobina primaria Vh, la impedancia base vale 3 Vh² / Sn. Vh es la tensión LL en Δ y LL / √3 en estrella.

- r = Pcc / Sn, z = uk / 100, x = √(z² − r²). Se multiplica r + jx por la impedancia base.
- g = P₀ / Sn, y = I₀ / 100. La admitancia de excitación vale (g − j√(y² − g²)) / Zbase.
- La relación por bobina a = (Vh / Vl) (1 + tap / 100) usa la tensión de bobina secundaria Vl. Para secuencia abc, la fase a secundaria queda asociada a AB en Dyn11, AC en Dyn1 o AN en YNyn0.
- Con corrientes entrantes al equipo, Vh interna = a Vl e Il = −a Ih. Una incógnita de corriente por par de bobinas permite imponer ambas relaciones sin resistencias ficticias.
- Pcc y P₀ son potencias trifásicas en W. Los datos de ensayo se ingresan ya reducidos a porcentajes y pérdidas nominales. Los cambios de tap mantienen constantes las impedancias referidas al primario.

El secundario tiene una resistencia a la referencia común B0:n y no un modelo geográfico de tierras. El primario YN requiere un camino de neutro. Las bobinas son independientes. No se considera el acoplamiento de núcleo para secuencia cero. La cargabilidad indicada es |S de salida| / Sn y no reemplaza la inspección de las corrientes individuales. Las fallas a tierra usan el retorno concentrado heredado. No es un cálculo certificado de cortocircuito.

## Cargas

Para v = |U| / Un se usa f(v) = kZ v² + kI v + kP con pesos no negativos. Se evalúan P y Q por separado con la tensión de cada rama. La iteración parte de la impedancia nominal y actualiza la admitancia con 65 % del nuevo valor y 35 % del anterior. Se exige un error de potencia por rama menor que 1e−9 relativo a máx(1 VA, |S objetivo|). Se rechaza el cálculo ante falta de convergencia en 100 iteraciones o tensión inferior a 1e−5 pu en una rama iterativa. Para una falla franca sobre una carga CP se requiere elegir un modelo válido a tensión nula o retirarla. Las ramas equivalentes de las cargas no lineales en resultados representan el punto de operación.

## Extensión y límites probados

Las conexiones acopladas se describen mediante `Coupling`. Nuevos transformadores con devanados adicionales o comunes requieren sus propias ecuaciones y pruebas. La validación radial excluye operación en paralelo, mallas y múltiples fuentes. El cálculo de potencia constante se basa en iteración de admitancias, sin barras PV ni control de tensión.

Las pruebas en tests/network_tests.cpp cubren 1.000 barras en árbol binario con una carga terminal, grupos horarios, tap, excitación, cargas a tensión reducida, neutro y errores de conectividad. La prueba integrada del editor simula selección, arrastre, cambio de conexión, historial, apertura de formularios, derivación, persistencia y carga de los trece casos originales. El tamaño de la red sintética no establece un límite garantizado para otras topologías.

