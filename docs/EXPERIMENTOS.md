# Experimentos para estudiar con el laboratorio C++

Hay trece configuraciones precargadas: siete experimentos originales, una variante Δ del segundo, una cadena monofásica y cuatro configuraciones de falla. Los JSON de `scenarios/` permiten volver a abrir y modificar cada circuito. Son casos didácticos, no instalaciones medidas.

## 1 · Estrella balanceada

Fuente de 380 V línea–línea, 50 Hz y secuencia abc. Un tramo de 0,2 km tiene impedancia **total** 0,15+j0,12 Ω por fase. La carga Y tiene 10+j6 Ω por rama y el neutro 0,2+j0,1 Ω. La fuente interna es ideal, sin impedancia serie adicional.

Comprueba `Ia=Ea/(Zlínea+ZY)`. La corriente de neutro es cero dentro de la precisión numérica. En el plano complejo, las puntas de las tensiones fuente y carga se unen con la caída de línea; no debe interpretarse esa caída sólo como una diferencia de módulos.

## 2 · Equivalencia Y y Δ

Dos configuraciones, con línea de 0,2+j0,1 Ω por fase y neutro ideal. La Y utiliza 20+j15 Ω por rama y la Δ 60+j45 Ω. Conserva una comparación del caso Y y cambia al caso Δ: coinciden tensiones de barras, corrientes de línea y potencia total.

En Δ verifica `Ia=Iab−Ica` y los análogos de b y c. Las corrientes de rama no son las corrientes de línea. Modifica después una rama Δ para observar cómo desaparecen las relaciones de magnitudes propias del sistema balanceado.

En el diagrama trifásico, Vab va desde la punta de Vb hasta la punta de Va. La diferencia vectorial se conserva con desbalance; las fórmulas de magnitudes √3 y de desplazamiento ±30° requieren condiciones de balance y la secuencia correspondiente.

## 3 · Demanda distribuida a 12 kV

Tres tramos de 0,6, 0,8 y 1 km, con 0,4+j0,35 Ω/km por fase. Sus cargas Y se declaran mediante potencias nominales por rama de 80+j35, 110+j60 y 140+j70 kVA, a 12000/√3 V por rama.

Aumenta demanda y observa las cinco consecuencias juntas: corriente aguas arriba, fasores receptores, perfil, pérdidas y potencia de origen. Las cargas mantienen impedancia constante: el consumo real cambia con la tensión. La geometría longitudinal interpola complejos dentro de cada tramo y después toma sus módulos.

## 4 · Compensación capacitiva

Carga Y de 10+j7,5 Ω por rama, línea de 0,08+j0,06 Ω por fase y banco Δ de 4 kvar trifásicos nominales a 380 V.

Desactiva el banco y guarda una comparación. Actívalo y observa el vector Qc negativo desde la punta de la potencia de cargas. La suma gráfica de cargas, banco y absorciones serie debe cerrar en la potencia de origen. Prueba FP objetivo 0,95 o 0,98 y comprueba el FP **alcanzado** tras resolver nuevamente.

Aumenta luego la capacidad para sobrecompensar. La corriente y las pérdidas pueden volver a subir: el programa no impone una mejora monótona. Cambiar Y por Δ con la misma C por rama tampoco mantiene la Q; en balance, la Δ absorbe tres veces la magnitud de Q capacitiva de la Y.

## 5 · Desbalance de carga y neutro finito

Línea 0,12+j0,08 Ω por fase, neutro 0,3+j0,15 Ω y carga Y con Za=8+j4, Zb=18+j8 y Zc=30+j12 Ω.

El desbalance se localiza en esas ramas de la carga, no en un multiplicador de toda la red. Compara neutro ideal, finito y abierto sin cambiar las cargas. La tensión aplicada a una rama es fase menos neutro local. La caída fase–neutro completa incluye `Zfase Ifase−ZN IN`, usando las orientaciones indicadas por el esquema.

## 6 · Tres conductores y centro estrella flotante

Mismas impedancias de carga y de fase del caso 5, con tres conductores y centro estrella propio de la Y. Comprueba `Ia+Ib+Ic=0` y selecciona la referencia de esa estrella en los fasores.

En este caso de una sola Y, la referencia analítica es:

```text
Vestrella = Σ[Eφ/(Zlínea,φ+Zcarga,φ)] / Σ[1/(Zlínea,φ+Zcarga,φ)]
Iφ = (Eφ−Vestrella)/(Zlínea,φ+Zcarga,φ)
```

Las tensiones fase–n₀ de la fuente no son automáticamente las tensiones de las ramas de esa carga. Dos estrellas flotantes distintas no comparten centro salvo que se conecten físicamente.

## 7 · Cargas en cuatro barras

Cuatro tramos con impedancias por km, cargas a–n, a–b, Y y Δ conectadas en barras sucesivas y un banco Y de 20 µF por rama en la barra 3. Una rama Δ tiene impedancia distinta.

Localiza un dispositivo por vez, cambia su barra y desactívalo. Observa qué tramos dejan de alimentar su corriente. Las cargas LL y Δ no conectan directamente sus ramas al neutro. Comprueba que el banco Y usa tensiones fase–neutro **locales**, no VLL como tensión de cada capacitor.

## 8 · Monofásico y caídas punta a punta

Cuatro cargas a–N conectadas sucesivamente. Cada tramo tiene 0,1+j0,06 Ω en cada fase y 0,15+j0,04 Ω en el neutro. Las impedancias de carga son 20+j9, 22+j9, 24+j9 y 26+j9 Ω.

Selecciona fase a y referencia de neutro local. Las puntas de U0, U1, …, U4 deben quedar conectadas mediante los vectores de caída de cada tramo. Con la orientación de corriente del programa:

```text
U0 = U4 + Σ(ΔVfase−ΔVneutro)
ΔVfase = Zfase Ifase
ΔVneutro = ZN IN
```

Elige después b o c para observar el efecto del potencial del neutro aunque esas fases no tengan cargas LN. El banco Y final está inicialmente apagado; actívalo para comprobar su efecto real sobre todas las fases y sobre la potencia.

## 9 a 12 · Fallas localizadas

Los cuatro casos tienen fuente interna por fase de 0,05+j0,10 Ω, dos tramos de 0,08+j0,06 Ω por fase, carga Y de 10+j6 Ω en la barra 1 y falla en la barra 2. El retorno concentrado a tierra es 0,10+j0,04 Ω. Los contactos de falla están inicialmente en Zf=0.

| Configuración | Fases | Conexión |
|---|---|---|
| 9 · Monofásica franca a tierra | a | a→tierra |
| 10 · Bifásica | ab | a→b, sin tierra |
| 11 · Bifásica a tierra | bc | b y c comparten punto de falla→tierra |
| 12 · Trifásica franca a tierra | abc | a, b y c comparten punto de falla→tierra |

Desactiva primero la falla para guardar el estado sano. Después elige tipo, barra, fase o par y Zf. Cambiar la fase o la ubicación cambia las ramas reales estampadas en la matriz, no sólo el nombre del gráfico.

Un contacto franco impone igualdad de potencial en sus terminales; la corriente se limita por las impedancias de fuente, línea y retorno. Como el retorno de tierra no es ideal en estos ejemplos, el nodo `earth` puede elevar su potencial. Para una falla LG franca, `Vfase−Vearth=0`, pero `Vfase−Vn₀` puede no ser cero.

En LLG y 3LG, las fases se unen idealmente a un mismo punto y Zf representa el contacto desde ese punto a tierra. En LL, Zf está directamente entre las dos fases. Observa en el balance por separado la absorción de la falla, del retorno de tierra y de las impedancias internas de fuente.

Las expresiones analíticas más simples, **sin cargas conectadas**, son:

```text
LG: Ia = Ea/(Zsa+ZLa+Zf+Ztierra)
LL: Iab = (Ea−Eb)/(Zsa+ZLa+Zsb+ZLb+Zf)
```

Las pruebas de integración usan estas expresiones independientes y un cálculo por admitancias del punto común de falla para LLG/3LG. Con cargas conectadas, el motor resuelve la red completa.

## Registro útil de una exploración

Guarda la configuración antes y después. Anota barra, fase, referencia de tensión y estado de neutro. Compara potencias en el mismo punto físico: origen después de Zs o fuente ideal interna antes de Zs. Revisa LCK, las sumas vectoriales y el balance complejo antes de sacar conclusiones de un cambio de magnitud.
