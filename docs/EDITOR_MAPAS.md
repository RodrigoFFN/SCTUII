# Editor y semáforos — SimTrrafic 1.14.0

El editor incorpora calles de uno o dos sentidos, avenidas de hasta tres carriles por sentido, rotondas, curvas de 90°, cruces en T y giros de vehículos, conservando la paleta, los paneles y el entorno urbano. La creación de calles ahora se hace directamente sobre el mapa; cada cruce puede guardar tiempos y comportamiento propios.

## Crear un mapa en tres pasos

1. **Dibuja las calles.** Abre Editor de mapas y pulsa Nuevo. Elige **Dibujar: un sentido** o **Dibujar: doble sentido** y de uno a tres carriles por sentido. Con **Calle**, en la barra sobre el mapa, arrastra desde el inicio hasta el final, o haz dos clics. En un sentido, el editor crea una entrada y una salida; en doble sentido crea dos accesos E/S. Para añadir un cruce, atraviesa la primera calle con otra y prolonga el trazo al menos tres celdas a cada lado. El cruce, las conexiones y los semáforos aparecen automáticamente. Las flechas muestran los sentidos de circulación; la vista previa indica si el trazo es válido.
2. **Ajusta los semáforos.** Pulsa **Semáforos** en la barra del mapa y selecciona un cruce o una de sus luces. Modifica los tiempos en el panel derecho. Los cambios se aplican inmediatamente al documento; usa Guardar para conservarlos en el archivo.
3. **Prueba el mapa.** Pulsa Continuar a simulación. Configura los vehículos por entrada e inicia. El botón Detener permite terminar la prueba y regresar al editor.

También puedes abrir **Cargar plantilla…** y elegir Avenida, Rotonda, Doble sentido, Curva de 90°, Cruce en T, Un cruce, Dos cruces o Cuatro cruces. El botón **?** de la cabecera reúne la guía y los atajos. Las instrucciones de la franja superior cambian según la herramienta elegida.

Una calle recta sin intersecciones ya se puede simular. Al cruzarla con otra se crean los semáforos. No hace falta colocar puntos y conectar cada tramo manualmente.

En Simulación, el control **Velocidad de simulación**, junto a los botones de ejecución, permite ir de **0,25× a 4×**. También se puede ajustar mientras corre la simulación.

## Calles de doble sentido

El selector **Dibujar: doble sentido**, situado en el panel izquierdo, crea calles de ida y vuelta con la cantidad elegida en el selector de carriles. También se aplica a las curvas de tres clics. Las flechas sobre el asfalto indican por dónde circula cada carril.

Para convertir una calle existente, pulsa **Seleccionar**, elige la calzada y cambia **Circulación → Doble sentido** en el panel derecho. La operación abarca toda la calle: sigue sus curvas y sus continuaciones rectas en los cruces. Las ramificaciones conservan su circulación. Puedes volver a **Un sentido**; las flechas mostrarán la orientación conservada, y **Invertir dirección** permitirá cambiarla. Deshacer recupera el estado anterior. Una conversión que deje una conexión inválida se rechaza sin modificar el mapa.

Los extremos **E/S** son accesos de entrada y salida. Cada uno genera la cantidad configurada en **Vehíc. / entrada**; el viaje termina en otro acceso o salida. No hay retornos en U. Por ejemplo, el cruce de doble sentido tiene cuatro accesos: seis vehículos por entrada producen veinticuatro viajes.

Las colas son independientes para cada dirección y los vehículos circulan por su derecha. Una curva de doble sentido permite paso en todos sus carriles. Una calle de un sentido puede conectarse con otra de doble sentido en una T o un cruce; en una curva, ambos tramos deben tener el mismo tipo de circulación y cantidad de carriles.

Prueba **maps/doble-sentido.json**, **maps/curva-doble-sentido.json** o **maps/barrio-doble-sentido.json**. El último combina cinco accesos, una curva, una T y un cruce de cuatro brazos; la T conserva un plan semafórico propio.

## Avenidas y rotondas

El selector de carriles se aplica al siguiente trazo recto o curvo. En doble sentido, **3 carriles por sentido** significa seis carriles en total. Las líneas separan los carriles y las flechas indican su dirección. Para cambiar una vía ya dibujada, pulsa **Seleccionar**, elige la calzada y cambia la cantidad en el panel derecho. Se actualiza toda la calle, siguiendo sus curvas y continuaciones rectas. Sus ramificaciones conservan su ancho. Deshacer recupera el cambio completo.

Cada carril tiene su cola. Los vehículos se distribuyen entre los carriles al entrar, usando otro disponible si el primero está lleno. Normalmente conservan su carril en rectas y curvas; si el siguiente tramo tiene menos carriles, el recorrido los conduce a uno válido dentro del cruce. Ante un incidente pueden cambiar a un carril vecino del mismo sentido si está habilitado y hay espacio seguro. La demanda sigue siendo **por entrada**: seis vehículos por entrada y cuatro accesos generan veinticuatro viajes, independientemente de cuántos carriles tenga la avenida.

Desde 1.14.0, convertir un cruce en rotonda despeja solo la zona del anillo. Las otras manzanas y la posición de la vista se conservan, incluso en redes con varias curvas. El anillo se dibuja con elementos nativos de Qt Quick. Puedes comprobarlo abriendo `maps/red-curvas-rotonda.json`.

Para crear una rotonda:

1. Usa la plantilla **Rotonda**, o dibuja un cruce de tres o cuatro brazos dejando espacio alrededor.
2. Con **Seleccionar**, pulsa el centro del cruce.
3. Cambia **Tipo de intersección → Rotonda · ceda el paso** en el panel derecho.
4. Si aparece un aviso de espacio, alarga los tramos o aleja las calles cercanas y vuelve a intentarlo.

El anillo tiene **un solo carril** y se recorre en sentido antihorario. Los accesos pueden tener uno, dos o tres carriles. Los vehículos ceden a quienes ya circulan: entran cuando su recorrido previsto mantiene separación y existe espacio en el carril de salida. Varios pueden circular al mismo tiempo. La salida se determina por su ruta; no hay retornos en U. Pulsa un vehículo para ver **Circulando en rotonda** o **Cediendo el paso en la rotonda** y su ruta resaltada.

Las rotondas no usan semáforos. Al convertir un cruce se conserva su plan, incluso al guardar: si vuelves a **Cruce con semáforos**, recuperas sus tiempos. Los demás cruces mantienen sus ajustes y funcionamiento.

El tamaño del anillo aumenta con la avenida más ancha que se conecta. La validación comprueba separación, bordes y superposición con calles cercanas; no basta con que las líneas centrales no se crucen. El mínimo general sigue siendo tres celdas, pero una rotonda o avenida puede necesitar más: el mensaje indica el mínimo del tramo afectado.

Prueba **avenida-tres-carriles.json**, **rotonda-avenidas.json** y **avenida-rotonda-semaforos.json** en `maps/`. El último combina una rotonda, un cruce con tiempos propios y vías de uno y dos carriles por sentido.

## Curvas, cruces en T y destinos

Desde 1.13.1, la superficie de las curvas mantiene todo el ancho de las rectas y sus bordes se unen sin escalones. La corrección se aplica al dibujar y al abrir mapas anteriores, tanto con uno como con varios carriles.

| Quieres crear | Cómo hacerlo |
|---|---|
| Rotonda | Selecciona el centro de un cruce y cambia **Tipo de intersección**. |
| Avenida | Elige dos o tres carriles antes de dibujar, o cambia una calle seleccionada. |
| Calle recta | **Dibujar calle**: arrastra o haz clic en inicio y final. |
| Curva de 90° | **Dibujar curva de 90°**: haz clic en inicio, esquina y final. El segundo tramo se ajusta perpendicularmente al primero. |
| Cruce en T | Termina una calle sobre otra, o empieza sobre ella y dibuja una ramificación saliente. |
| Cruce de cuatro brazos | Atraviesa una calle existente con otra. |

Cada tramo necesita al menos tres celdas entre puntos. La franja superior indica el paso del dibujo y la vista previa marca los trazos inválidos. **Esc** cancela sin modificar el mapa; una curva completa cuenta como un solo cambio para Deshacer. También puedes prolongar una calle existente doblando desde su extremo, siempre que el sentido permita entrar y salir.

Las curvas no tienen semáforo ni una reserva exclusiva de paso. Pueden circular varios vehículos a la vez: reducen gradualmente la velocidad antes de girar y mantienen distancia también al entrar y salir. Si la calle siguiente se congestiona, la cola puede detenerse dentro de la curva y reanudar al despejarse. Los vehículos siguen una trayectoria suave dentro de la calzada, conservan distancia y giran su carrocería. En una T o un cruce de cuatro brazos pueden continuar recto, doblar a izquierda o doblar a derecha, según las conexiones y el destino elegido. No hay giros en U.

**Variar destinos**, disponible en el editor y en Configuración, reparte sucesivamente los vehículos de cada entrada entre las salidas alcanzables. Se calcula un recorrido mínimo por salida, favoreciendo menos giros cuando las distancias empatan. La selección es reproducible: no depende de una decisión aleatoria durante el cruce. Si desactivas la opción, cada entrada prioriza una salida en línea recta; cuando no existe, usa una ruta con giros. Las plantillas antiguas y los mapas de formatos 1 y 2 conservan esa prioridad. Los mapas nuevos y ejemplos de curva/T activan destinos variados.

Para ver todo junto, abre **maps/barrio-con-giros.json**. Incluye una curva, un cruce de cuatro brazos, una T, tres entradas y dos salidas. También se incluyen **curva-90.json** y **cruce-t.json**.

## Configurar cada semáforo

Cada aproximación entrante tiene su luz: un cruce de cuatro calles de doble sentido muestra cuatro cabezales. Al elegir una luz del mapa, el panel resalta su eje. Las luces opuestas comparten el verde N–S o E–O. Dos vehículos pueden pasar a la vez si sus trayectorias son compatibles, como dos recorridos rectos en sentidos opuestos. Los movimientos que se cruzan, comparten entrada o desembocan en el mismo carril esperan a que se libere la reserva. Los verdes de Norte–Sur y Este–Oeste se editan por separado. Cada cruce mantiene su configuración, aunque otro cruce tenga valores distintos.

| Control | Efecto |
|---|---|
| Verde Norte–Sur | Duración del verde de ese eje, entre 100 y 10000 ms. |
| Verde Este–Oeste | Duración independiente del verde del otro eje, entre 100 y 10000 ms. |
| Ambos en rojo | Intervalo de despeje entre verdes, entre 20 y 5000 ms. |
| Comportamiento | Tiempos fijos o ajuste de los verdes según las colas de este cruce. |
| Empieza en verde | Eje que recibe el primer verde: N–S o E–O. |
| Retraso inicial | Espera adicional de 0 a 30000 ms antes de comenzar el primer verde. Permite desincronizar cruces. |
| Usar ajustes generales | Vuelve a tomar el verde, el intervalo en rojo y la política definidos en Configuración. |

**1000 ms equivalen a un segundo.** Por ejemplo, puedes dar 3000 ms al verde N–S y 1000 ms al E–O del primer cruce, y hacer lo contrario en el segundo. Un retraso inicial de 800 ms en el segundo cambia el momento en que empieza a funcionar.

Al modificar cualquier campo se activan los tiempos propios para ese cruce. El resto conserva sus valores. Activar Usar ajustes generales deja de aplicar el plan personalizado y devuelve ese cruce a los valores generales, sin retraso y empezando por N–S si hay tráfico entrante por ese eje. Los ajustes generales de la pantalla de simulación solo afectan a los cruces que los heredan; se indica cuántos usan tiempos propios.

Si una T solo recibe vehículos por un eje, el campo del otro aparece deshabilitado y el motor omite su fase verde. La coordinación sigue siendo por eje dentro de cada cruce; no incluye fases exclusivas para cada movimiento de giro.

La vista del ciclo muestra el orden y la proporción de los intervalos. Con política adaptativa representa los tiempos base: el motor los ajusta según las colas del cruce, respetando los límites de la política.

Los dos ejes de un mismo cruce alternan de forma coordinada. El rojo de un semáforo depende del verde del otro y de los intervalos de despeje; no se permite habilitar ambos ejes simultáneamente. Si todavía hay vehículos cruzando, el eje opuesto espera a que todos despejen la intersección. El retraso inicial se suma al primer intervalo de ambos en rojo y solo se aplica una vez al comenzar la ejecución.

La edición se bloquea mientras corre el motor. Detén la ejecución para cambiar un plan y vuelve a iniciar para probarlo. Editar el documento limpia los resultados de la ejecución anterior.

## Paso simultáneo e inspección de vehículos

Abre **maps/cruces-compatibles.json** o la plantilla **Doble**. Después de iniciar, pulsa un auto o bus: el panel derecho muestra su origen, destino, estado y espera acumulada. La línea amarilla sigue todo su recorrido, también en curvas y giros. Pulsa otro vehículo para cambiar la selección, el fondo para quitarla, o usa **×** o **Esc**. Arrastrar y usar la rueda conserva la selección. Al terminar su viaje, el detalle queda disponible hasta que lo cierres o reinicies.

| Estado o motivo | Qué significa |
|---|---|
| Circulando / Girando / Cruzando | El vehículo avanza según su etapa real. |
| Circulando en rotonda | Recorre el anillo hasta la salida de su ruta. |
| Cediendo el paso en la rotonda | Su incorporación necesita esperar a un circulante. |
| Vehículo detenido por incidente | El vehículo seleccionado está inmovilizado hasta el despeje. |
| Cambiando de carril | Maniobra reservada para esquivar un bloqueo. |
| Conducción imprudente | Maniobra controlada que puede producir un alcance. |
| Retirado tras el choque | El vehículo dejó la red sin completar el viaje. |
| Esperando por incidente #… | Un bloqueo o su cola impide continuar. |
| Semáforo rojo | Llegó a la línea de detención y su eje todavía no tiene paso. |
| Cola delante | Debe conservar distancia respecto al vehículo delantero. |
| Salida del cruce bloqueada | Hay verde, pero falta espacio para incorporarse al carril de salida. |
| Trayectoria ocupada | Otro vehículo mantiene una reserva incompatible dentro del cruce. |
| Esperando para girar a la izquierda | Su giro entraría en conflicto con un movimiento ya admitido. |
| Viaje completado / Simulación detenida | El viaje terminó o se canceló la ejecución. |

En los cruces con semáforos, los vehículos que esperan en la línea de detención se evalúan dando prioridad a los recorridos rectos y giros a la derecha sobre los giros a la izquierda. Siempre deben tener verde y espacio en la salida. Una reserva nueva se compara con todas las reservas activas del cruce; la reserva se mantiene hasta salir completamente. La transición a rojo cierra las nuevas admisiones y el verde del otro eje espera a que el cruce quede vacío.

La comprobación de compatibilidad es conservadora: no se calcula una sincronización exacta para que dos trayectorias que se cruzan pasen por el mismo punto en momentos distintos. Esos movimientos se atienden sucesivamente. Las curvas de paso continuo conservan sus colas por carril y no usan reservas de cruce.

## Accidentes durante la simulación

Para un accidente, pulsa **Provocar choque** en Configuración: dos vehículos entran en contacto y desaparecen automáticamente tras dos segundos. No suman a completados ni quedan pendientes; el total original se conserva. Si prefieres un cierre sin choque, selecciona un vehículo, activa **Mostrar bloqueos sin choque** y pulsa **Crear bloqueo**. En rectas se bloquea un carril o sentido; dentro de un cruce, curva o rotonda se pausa todo el punto hasta despejar. La opción de cambios de carril permite esquivar bloqueos cuando existe espacio. **Provocar choque** inicia una imprudencia controlada en rectas: los vehículos que colisionan se retiran al despejar y no se cuentan como viajes completados.

Abre **Programar / comparar…** para programar sucesos, usar una semilla reproducible o comparar automáticamente una referencia y un escenario. Consulta [INCIDENTES.md](INCIDENTES.md) para configurar y entender los resultados. Los sucesos no se guardan dentro del mapa; el CSV de comparación conserva su configuración y el mapa completo.

## Editar sin perder las conexiones

- **Seleccionar:** haz clic en una calle, punto o cruce. En un mapa válido, mover un cruce o una esquina desplaza las calles implicadas y conserva su alineación. Las entradas y salidas se arrastran a lo largo de su calle. Un movimiento que deje tramos demasiado cortos, cruces inválidos o puntos fuera del mapa se rechaza sin modificar el documento.
- **Invertir dirección:** con una calle seleccionada, invierte la cadena física siguiendo sus curvas y las continuaciones rectas en los cruces. Las ramificaciones conservan su sentido. Los extremos cambian de función cuando corresponde y los cruces conservan sus tiempos. Si la operación dejara una conexión sin salida o entrada, se rechaza con una explicación.
- **Borrar calle:** pulsa sobre la calzada, entre dos puntos. Se elimina esa calle completa, se retiran sus extremos y se vuelven a conectar los tramos que siguen rectos. Los cruces que ya no hacen falta se eliminan o se convierten en curvas. Una operación que deje conexiones inválidas se rechaza antes de aplicarse. Deshacer recupera también sus ajustes semafóricos.
- **Deshacer/Rehacer:** recupera hasta cincuenta cambios. Ctrl+Z y Ctrl+Mayús+Z funcionan cuando el foco está en el mapa.
- **Cámara:** usa la rueda para acercar o alejar, el botón derecho o central para desplazar la vista y Ajustar para volver a ver todo el mapa. Seleccionar también permite arrastrar el fondo. Esc cancela un trazo.

En **Nombre, tamaño y puntos…** se encuentran el nombre del mapa, las dimensiones de cuadrícula y las herramientas manuales de Cruce, Entrada, Salida, Conectar y Borrar punto. Estas herramientas conservan la posibilidad de trabajar con borradores incompletos. Conectar requiere elegir primero el punto de origen y después el de destino.

## Archivos y compatibilidad

Guardar y Abrir utilizan JSON; los atajos son Ctrl+S y Ctrl+O dentro del editor. Se puede guardar un borrador todavía incompleto. Antes de reemplazar cambios sin guardar o cerrar la ventana, el programa permite cancelar la operación para guardarlos.

La versión 1.13 lee los formatos 1–5 y guarda el formato **5**. Cada calle añade `lanes` (entero de 1 a 3, por sentido), y las rotondas usan `kind: "roundabout"`. Los mapas 1–4 se cargan con un carril por sentido; el formato 4 conserva `twoWay`, mientras que los formatos 1–3 conservan sus calles de un sentido. Se mantienen `variedRoutes`, los nodos `curve`, `access` y las T como `crossing` con tres brazos. También se mantiene `signal` en los cruces y, como configuración inactiva, en las rotondas:

```json
"signal": {
  "custom": true,
  "greenNS": 3000,
  "greenEO": 1000,
  "allRed": 200,
  "offset": 800,
  "first": "ns",
  "adaptive": false
}
```

El documento mantiene `format: "SimTrrafic"`, `version`, `name`, `columns`, `rows`, `nodes` y `roads`. Cada punto usa `id`, `column`, `row` y `kind`; cada tramo, `id`, `from`, `to`, `twoWay` y `lanes`. Una calle de doble sentido se guarda una sola vez; `from` y `to` definen su orientación de referencia. Los mapas sin `signal` heredan los ajustes generales. Una configuración semafórica mal formada o fuera de rango se rechaza antes de reemplazar el documento abierto. Los archivos no guardan el estado de una ejecución.

La carga prepara y valida un documento temporal. Un archivo mal formado conserva el mapa actual. La escritura utiliza `QSaveFile` y solo confirma el resultado al terminar. Las versiones anteriores a la 1.9 no abren JSON 5. Conserva una copia anterior si necesitas intercambiar mapas con ellas.

## Límites del modelo

Los tramos son horizontales o verticales, de uno o dos sentidos y de uno a tres carriles por sentido. Una curva une dos tramos perpendiculares con el mismo ancho y circulación; un cruce o rotonda admite tres o cuatro brazos, con al menos una entrada y una salida. Las rotondas tienen un único carril de circulación. No hay adelantamientos generales, cambios de carril dentro de nodos, giros en U, curvas libres, prioridades peatonales ni importación de mapas geográficos reales. La admisión a rotondas reserva una trayectoria segura prevista; no representa un modelo calibrado de conducción humana.

| Límite | Valor |
|---|---:|
| Columnas / filas | 8–32 / 8–24 |
| Puntos / tramos | 64 / 96 |
| Carriles por sentido | 1–3; anillo de rotonda: 1 |
| Intersecciones | Hasta 16, incluidas las rotondas; también se permiten calles sin cruces |
| Puntos de entrada, incluidos los accesos E/S | 1–8 |
| Separación mínima entre puntos de un tramo | 3 celdas; mayor según el ancho y tamaño de la rotonda |
| Vehículos por entrada | 1–60 |
| Total previsto por ejecución | Máximo 240 |
| Archivo JSON | Máximo 256 KiB |

Una celda equivale a 80 unidades lógicas; no representa metros ni velocidades físicas. La vista previa evita trazos duplicados, intersecciones demasiado cercanas y conexiones sin un recorrido válido. Las operaciones automáticas se confirman como un solo cambio, por lo que un error no deja medio mapa modificado.

## Arquitectura

| Componente | Responsabilidad |
|---|---|
| `MapaVial` y `PlanSemaforico` | Documento, planes por cruce, validación, plantillas y rutas. No dependen de Qt. |
| `CarrilContinuo.hpp` | Continuidad entre tramos y curvas, coordenada de avance y transición gradual de velocidad. |
| `GeometriaVial.hpp` | Trayectorias cuadráticas, cúbicas y circulares, avance por distancia y orientación continua de autos y buses. |
| `PasoRotonda.hpp` | Separación temporal prevista frente a los circulantes, con margen de carrocería. |
| `MovimientosCruce.hpp` | Corredores de trayectorias con carrocería máxima, margen y caché de compatibilidad. |
| `SimuladorRed` | Movimiento, motivos de espera, prioridad, reservas compatibles y fases por cruce. |
| `MapController` | Selección, historial, configuración semafórica, JSON y propiedades QML. |
| `MapEditing.cpp` | Preparación de trazos, división automática en cruces, inversión y eliminación de calles completas. |
| `MapCanvas.qml` | Cámara, interacción con el ratón, vista previa, instrucciones contextuales y selección de luces. |
| `SignalSettings.qml` | Formulario por cruce, herencia de ajustes generales y vista del ciclo. |
| `VehicleInspector.qml` | Estado y espera real del vehículo seleccionado; explicación de la ruta resaltada. |
| `SimulationController` | Selección del motor y vehículo, ruta visual, trabajador, instantáneas, estadísticas y CSV. |

El motor clásico conserva su sincronización original. El de red usa un trabajador con actualizaciones aproximadas cada 10 ms y reservas independientes por cruce. Varios cruces y varios movimientos compatibles de un mismo cruce pueden estar ocupados simultáneamente. El contador de ocupación se deriva de todas sus reservas activas; liberar una no libera las demás. Antes de entrar se comprueba que haya espacio en la calle siguiente. El documento almacena una calle física; el motor la expande en tantos carriles dirigidos como sentidos y carriles contenga. Cada uno tiene su recorrido y cola. Las calles conectadas por curvas forman un carril continuo para cada sentido. Sus vehículos se ordenan por distancia recorrida, usando una trayectoria común para autos y buses y un margen que considera la orientación de sus carrocerías. Las curvas no bloquean el paso a un segundo vehículo; la distancia y la cola delantera limitan el avance. En redes con congestión circular puede aparecer un bloqueo de tráfico; Detener permite cancelar y corregir la red.

La GUI recibe instantáneas protegidas por mutex cada 35 ms. Las posiciones de la red pertenecen al motor; QML solo interpola su dibujo. La cancelación despierta al trabajador mediante una variable de condición y el controlador espera su finalización al cerrar.

## Resultados

Los viajes completados se cuentan al llegar a una salida, una vez por vehículo. Los pasos por cruces cuentan cada intersección atravesada. Con cinco vehículos por entrada en el ejemplo de cuatro cruces y destinos variados desactivados se completan veinte viajes y cuarenta pasos. **Giros realizados** cuenta cada cambio de dirección completado en curvas y cruces, y cada recorrido completo de una rotonda (también cuando origen y salida quedan alineados). Las rotondas cuentan como pasos por intersecciones. Una curva no incrementa los pasos por cruces. Las métricas N–S/E–O agrupan los viajes por el eje de entrada; los eventos muestran el eje actual. La curva de atención aumenta al recibir una salida, no en cada cruce.

Pendientes significa generados menos completados menos accidentados; no incluye los vehículos que aún esperan entrar. La espera media acumula el tiempo aproximadamente detenido en las calles y se calcula entre los viajes terminados. Los eventos de red y el CSV incluyen los identificadores de cruce, tramo y carril. `tramo` identifica siempre la calle física con un número positivo. `carril` es un identificador interno: `signo × (tramo + (númeroDeCarril − 1) × 1000000)`, con signo positivo para `from → to` y negativo para el regreso. El primer carril conserva el identificador de los mapas anteriores. El inspector muestra el número legible de carril (1–3). La versión 1.10 añade la columna `incidente` al CSV de red; cero indica un evento sin incidente asociado. El CSV del escenario clásico conserva su formato anterior.

## Pruebas

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

Consulta [VALIDACION.md](VALIDACION.md). Para obtener capturas de la aplicación:

```bash
SIMTRAFFIC_CAPTURE_DIR="$PWD/capturas" \
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
./build/test_avenidas_interface
```

La ejecución en Windows, en Qt 6.2 y con una GPU física requiere comprobar esos entornos. Las pruebas de esta entrega utilizan Linux, Qt 6.8.2 y renderizado de software.


## Cambios de manejo en 1.13

- Las herramientas **Seleccionar, Calle, Curva, Borrar, Semáforos, Deshacer y Rehacer** están sobre el mapa.
- **Cargar plantilla…** reúne los ocho ejemplos. Los archivos siguen en el panel izquierdo y **Propiedades del mapa** despliega nombre, tamaño y edición manual.
- El inspector muestra las propiedades de la selección y la validez del mapa. **Continuar a simulación** permanece fijo abajo.
- **Variar destinos** se modifica solamente en Configuración de Simulación. El editor muestra un resumen de su valor, sin un segundo control editable.
- **Capas** permite ocultar etiquetas, cuadrícula y ruta; también abre la leyenda. La cuadrícula solo se aplica en modo editor.
- **?**, en la cabecera, es la única entrada de ayuda. Consulta [atajos y criterios IHC](REDISENO_IHC.md).
