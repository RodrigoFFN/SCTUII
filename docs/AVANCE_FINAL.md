# Actualización 1.14.0

Se corrige la desaparición del entorno al convertir un cruce en rotonda: el radio del anillo se aplicaba como margen global y descartaba manzanas en todo el mapa. Ahora se conserva su distribución y se despeja únicamente el área de cada rotonda. El anillo usa círculos y flechas nativos de Qt Quick, con actualización inmediata al editar, deshacer, recargar o cambiar de vista. Se incluye una red basada en el caso reportado, con cuatro curvas, un cruce en T y una rotonda en la parte inferior.

La velocidad de simulación se elige mediante **− / selector / +**, sobre los botones de ejecución: **0,25×, 0,5×, 1×, 2× y 4×**. Un reloj virtual compartido ajusta las esperas del motor clásico y el ritmo de los pasos de la red sin cambiar su paso lógico de 10 ms. Las llegadas, cruces, semáforos, incidentes y estadísticas usan el mismo tiempo simulado; cambiar el factor conserva el instante actual. La pausa de red sigue congelando el estado y la detención interrumpe las esperas. Las comparaciones conservan su ejecución automática.

![Red conservada después de convertir el cruce](captura_rotonda_red.png)

![Control de velocidad junto a Pausar](captura_velocidad.png)

Se añadieron pruebas del reloj, conservación de eventos de red, tiempos del motor clásico y controles reales de interfaz. La regresión de manzanas falla con el cálculo anterior. La ejecución completa final aprobó **47/47 pruebas**; véase [VALIDACION.md](VALIDACION.md).

Commits sugeridos:

- `fix(editor): conservar el entorno al convertir cruces en rotondas`
- `feat(simulacion): añadir control de velocidad con reloj virtual`
- `test(simulacion): validar rotondas y velocidad en ambos motores`

# Corrección 1.13.1

Se corrige el estrechamiento visual de las curvas. El asfalto se rellena entre los bordes interior y exterior, con el ancho de las rectas conectadas; las aceras usan esos mismos bordes. Un pequeño solapamiento en las uniones evita costuras al aplicar zoom. Las líneas de carril y las trayectorias de los vehículos se conservan.

Se aplica a ambos sentidos de giro, las ocho orientaciones y calles de uno a tres carriles por sentido, en editor y simulación. Los mapas existentes no requieren conversión ni redibujado. El cambio está en `MapCanvas.qml`; no modifica el motor, los tiempos ni el conteo de los choques.

![Curvas con uniones continuas](captura_curva.png)

Se añade una regresión visual que falla con el dibujo anterior y comprueba el asfalto completo, las uniones y los límites de la vía en 48 configuraciones, a escala normal y 150 %. Consulta los resultados en [VALIDACION.md](VALIDACION.md).

Commit sugerido: `fix(mapa): mantener el ancho completo y las uniones de las curvas`

# Actualización 1.13.0

Se conserva el total original después de los choques: veinte vehículos con dos accidentados terminan en **18/20 completados (90 %), 2 accidentados y 0 pendientes**. Los accidentados desaparecen y no se incorporan a completados. El total por eje tampoco se reduce.

La interfaz incorpora paneles plegables, configuración por secciones, controles de ejecución fijos, resultados agrupados y filtros de bitácora. El editor reúne las herramientas sobre el mapa, las ocho plantillas en un menú y las propiedades en un inspector contextual. Capas permite alternar etiquetas, cuadrícula y ruta; la ayuda se reúne en la cabecera. Se añaden atajos protegidos durante la escritura, contraste reforzado y explicaciones de acciones deshabilitadas.

La pausa de la red detiene realmente tiempo, vehículos y semáforos. Se mantiene la detención de la intersección original y de las comparaciones. El CSV completo no se altera al filtrar la bitácora. Consulta [la lista de comprobación IHC y sus pruebas](REDISENO_IHC.md).

Commits sugeridos:

- `fix(simulacion): conservar el total previsto después de los choques`
- `feat(interfaz): reorganizar simulación y editor con criterios IHC`
- `test(interfaz): verificar pausa, atajos, contraste y resoluciones`

# Actualización 1.11.0

Se completan las extensiones del sistema de incidentes: cambios de carril con reserva de espacio, programación por instante y ubicación, sucesos aleatorios con semilla y comparación automática sin/con incidentes. El nuevo diálogo Experimentos conserva el estilo Qt Quick y permite exportar resultados junto con el mapa y sus parámetros.

Los incidentes ya pueden cerrar temporalmente cruces, curvas y rotondas, manteniendo las reservas para reanudar con seguridad. La conducción imprudente controlada produce alcances mediante detección geométrica en rectas. Al despejar una colisión se retiran ambos vehículos y se contabilizan por separado de los completados. La ruta seleccionada se actualiza al cambiar de carril.

El reloj de red usa pasos fijos de 10 ms y las identidades de viajes se fijan por entrada, para comparar la misma demanda. El modo acelerado y el visual comparten motor; las muestras incluyen límite y cancelación. La media solo considera viajes completados y las muestras incompletas o con retiros se identifican explícitamente. Se conserva JSON 5 y el motor clásico.

La detección es cinemática, no un cálculo de fuerzas o deformaciones. No se incorporan choques laterales físicos dentro de nodos ni importación de experimentos. Consulta [INCIDENTES.md](INCIDENTES.md) y [VALIDACION.md](VALIDACION.md).

Commit sugerido: `feat(simulacion): incorporar experimentos, cambios de carril y colisiones por alcance`

# Actualización 1.10.0

Se incorporan incidentes manuales sobre vehículos que circulan por tramos rectos. Cada incidente inmoviliza su vehículo y bloquea un carril o todos los carriles de ese sentido. El motor conserva las distancias, forma las colas y mantiene el avance de los carriles libres. El despeje puede ser manual o automático; el vehículo reanuda su viaje y no se registra como completado hasta llegar a su salida.

La interfaz muestra la barrera, el identificador, los motivos de espera, la duración, los afectados y la cola máxima. Los eventos y el CSV incluyen el identificador del incidente. La cancelación y el reinicio limpian el estado correctamente; no se crean hilos adicionales por incidente. Se conserva JSON 5 y toda la edición de mapas. Esta etapa representa un bloqueo provocado y no calcula choques físicos ni cambios de carril.

Consulta [la guía de incidentes](INCIDENTES.md) y [la validación](VALIDACION.md).

# Actualización 1.9.0

Se añaden avenidas de uno a tres carriles por sentido y rotondas de un carril circular. Las colas son independientes por carril; la geometría, los giros, las curvas, la selección y la ruta visual usan el mismo carril que el motor. Los vehículos del anillo tienen prioridad: las nuevas incorporaciones esperan una trayectoria con separación y espacio en la salida.

El editor permite elegir carriles antes de dibujar, cambiar una calle completa y convertir un cruce en rotonda o restaurar sus semáforos. Las validaciones consideran el ancho, la longitud de las conexiones, los bordes y las calles cercanas. Se incluyen plantillas Avenida y Rotonda y tres mapas de ejemplo. JSON 5 añade `lanes` y `roundabout` y sigue leyendo los formatos 1–4.

No se incluyen adelantamientos ni cambios de carril durante una recta; el carril se asigna al entrar y se adapta en cruces con salidas más estrechas. La demanda sigue siendo por entrada, no por carril. Consulta [la guía](EDITOR_MAPAS.md) y [la validación](VALIDACION.md).

# Actualización 1.8.0

Los cruces reservan trayectorias en lugar de bloquear toda la intersección. Permiten pasos simultáneos cuando los recorridos completos, con el tamaño de un bus y un margen de separación, son compatibles. Se da prioridad a los recorridos rectos y giros a la derecha frente a la izquierda. La admisión exige verde y espacio de salida; los cambios de eje esperan a que terminen todas las reservas activas. El motor clásico permanece sin cambios.

Durante la simulación se puede seleccionar un auto o bus. El panel muestra su origen, destino, estado, espera acumulada y motivo de detención procedente del motor. La ruta completa aparece resaltada y el vehículo lleva un contorno de selección. El detalle se conserva al completar el viaje y se limpia al reiniciar o editar el mapa. Se añaden el ejemplo `cruces-compatibles.json` y pruebas de compatibilidad geométrica, circulación simultánea, prioridad, despeje, salida bloqueada, selección y ruta. Se conserva JSON 4 y la lectura de los formatos anteriores.

# Actualización 1.7.0

Se añaden calles de doble sentido con un carril por dirección y colas independientes. El editor ofrece el selector antes de dibujar y el campo Circulación al seleccionar una calle. La conversión sigue la calle física a través de curvas y continuaciones rectas, conserva los planes semafóricos y se puede deshacer. Los extremos E/S generan y reciben vehículos; cada viaje termina en otro acceso o salida.

El motor expande las calles físicas a carriles dirigidos, calcula rutas sin giros en U y mantiene la separación entre autos y buses en ambos sentidos. Las curvas conservan su paso continuo. Cada aproximación a un cruce muestra su semáforo, los sentidos opuestos comparten la fase de su eje y el cruce mantiene una sola reserva de paso. Se pueden combinar calles de uno y dos sentidos en cruces.

Se incluyen una plantilla y tres mapas nuevos, ayuda contextual y pruebas del motor, editor, interfaz y escala del 150 %. El JSON 4 guarda el tipo de circulación y sigue leyendo los formatos 1–3. El CSV de red añade el carril dirigido y conserva el número de calle física. Consulta [la guía](EDITOR_MAPAS.md) y [la validación](VALIDACION.md).

# Corrección 1.6.1

Las curvas dejan de usar la reserva exclusiva de los cruces. El motor conecta sus tramos en un carril continuo y mide la separación a lo largo de todo el recorrido. Varios autos y buses pueden girar simultáneamente, con reducción gradual de velocidad. Una cola después de la curva se propaga hacia atrás y vuelve a avanzar cuando se libera la salida. Los cruces mantienen su reserva y sus semáforos.

Se amplían las pruebas con circulación sin paradas en las ocho orientaciones, varias carrocerías dentro de una curva, dos curvas consecutivas con cola por un semáforo, reanudación y cancelación durante el giro. Los mapas existentes siguen usando JSON 3 y no requieren conversión.

# Actualización 1.6.0

Se incorporan curvas de 90° dibujadas con tres clics, cruces en T automáticos y rutas con giros a izquierda y derecha. El motor elige un recorrido por salida alcanzable, interpola la trayectoria y la orientación, y reserva cada cruce o curva para un solo vehículo. Los semáforos conservan sus planes individuales y omiten ejes sin tráfico entrante.

La opción Variar destinos permite observar diferentes viajes. Las estadísticas distinguen giros, pasos por cruces y viajes terminados, y conservan el eje de origen de cada viaje. El editor mantiene su estilo, instrucciones contextuales, vista previa y operaciones reversibles. El formato JSON 3 conserva la lectura de formatos 1 y 2. Se añaden tres mapas de ejemplo y pruebas del motor y la interfaz para las nuevas vías. Consulta [la guía](EDITOR_MAPAS.md) y [la validación](VALIDACION.md).

# Actualización 1.5.0

El editor incorpora dibujo automático con vista previa, guía contextual, movimiento que conserva las conexiones e inversión y borrado de calles completas. Cada cruce guarda verdes independientes para N–S/E–O, intervalo de despeje, política, eje inicial y retraso de arranque. Los archivos JSON de formato 1 siguen siendo compatibles; el guardado usa formato 2. Consulta [la guía actual](EDITOR_MAPAS.md) y [las pruebas](VALIDACION.md).

# Actualización 1.4.0

Se incorporaron el editor de mapas y el motor de red, conservando el modo clásico. Consulta [la guía del editor](EDITOR_MAPAS.md) y [la validación de la entrega](VALIDACION.md). El contenido siguiente documenta la entrega anterior.

# SimTrrafic 1.3.0 — resumen de la entrega

La interfaz anterior mezclaba una paleta clara con controles que heredaban fondos oscuros. Los campos numéricos apenas dejaban espacio para el valor completo y el mapa tenía cuatro manzanas prácticamente iguales. Esta entrega corrige esos problemas y reorganiza la aplicación alrededor de la intersección.

## Mejoras visuales y de uso

- Nueva barra superior oscura, superficies claras y acentos verdes, con estados y cifras legibles.
- Controles QML compartidos y personalizados, incluidos menús desplegables, campos numéricos, casillas, botones y barras de progreso.
- Campos que muestran hasta 10000 sin recortar el valor, con foco de teclado visible.
- Escena urbana con comercio, parque, plaza y viviendas; aceras, marcas viales, flechas y semáforos más claros.
- Autos y buses del dominio, colores por eje, detalles cenitales y separación de colas.
- Inicio del cruce desde la posición visual previa y separación también en la parte de la cola fuera de pantalla.
- Bitácora ajustable y plegable, seguimiento de eventos y exportación completa a CSV.
- Resultados compactos, total previsto actualizado al editar la cantidad y gráfico escalonado de eventos reales.
- Corrección de líneas finas del entorno que producían artefactos con renderizado de software al 150 %.

## Archivos nuevos

| Archivo | Propósito |
|---|---|
| `gui/qml/components/UiButton.qml` | Botones con estados explícitos de foco, pulsación y deshabilitado. |
| `gui/qml/components/UiSpinBox.qml` | Entrada numérica legible y editable. |
| `gui/qml/components/UiComboBox.qml` | Selector y menú con paleta propia. |
| `gui/qml/components/UiCheckBox.qml` | Casillas compactas y coherentes. |
| `gui/qml/components/UiProgressBar.qml` | Progreso sin fondos heredados del sistema. |
| `gui/qml/components/UrbanBlock.qml` | Manzanas urbanas reutilizables. |
| `tests/test_qt_interface.cpp` | Interacción con QML, escenarios, diálogos, tamaños y DPI. |
| `tests/test_vehicle_model.cpp` | Separación de colas, continuidad, tipos y reinicio. |
| `docs/captura_simulacion.png` | Captura real del escenario de tráfico normal. |

## Archivos modificados

| Archivos | Cambio |
|---|---|
| `gui/qml/Main.qml`, `Theme.qml` | Distribución, paleta completa, atajos y mensajes. |
| `gui/qml/components/ControlPanel.qml` | Agrupación de parámetros, controles y escenarios. |
| `gui/qml/components/TopBar.qml`, `StatisticsPanel.qml` | Jerarquía de información y resultados. |
| `gui/qml/components/EventLog.qml` | Plegado, navegación y exportación. |
| `gui/qml/components/TrafficScene.qml`, `TrafficLight.qml`, `Vehicle.qml` | Mapa, señalización y representación de vehículos. |
| `gui/VehicleModel.hpp`, `.cpp` | Dimensiones, continuidad y separación visual. |
| `gui/SimulationController.hpp`, `.cpp` | Mensajes de error, eje de eventos generales en CSV y tiempo de salida visual. |
| `CMakeLists.txt` | Nuevos recursos y pruebas; retirada de objetivos heredados. |
| `src/main.cpp` | Retirada de opciones del servidor HTTP. |
| `tests/test_qt_controller.cpp` | Carga máxima, rechazo de inicio simultáneo y fallo de escritura. |
| `README.md`, `docs/GUI_QT6.md`, `docs/AVANCE_FINAL.md` | Instrucciones, validación y cambios. |
| `docs/diagrama_clases.puml`, `docs/diseno_inicial.md` | Diagrama actual y referencia histórica actualizada. |

## Archivos eliminados

Después de verificar inicio, configuración, estadísticas, animación, parada, reinicio y exportación en Qt Quick:

- `gui/MainWindow.cpp`, `gui/MainWindow.hpp`, `gui/TrafficCanvas.cpp`, `gui/TrafficCanvas.hpp` y `gui/main_qt.cpp`.
- `include/ServidorWeb.hpp`, `src/ServidorWeb.cpp` y `tests/test_web_api.py`.
- `web/index.html`, `web/styles.css`, `web/app.js` y `docs/API_WEB.md`.

## Arquitectura

Se mantiene el motor C++17 y la comunicación directa mediante `SimulationController`, instantáneas tipadas y modelos de Qt. Qt Quick queda como única interfaz gráfica y la consola sigue compilando sin Qt. No se modificaron `src/Simulador.cpp` ni las clases del dominio: hilos, mutex, colas, políticas y exclusión mutua conservan su implementación original. Se mantuvieron las ocho pruebas del motor, incluida la serialización del monitor.

## Resultados de validación

- Compilación real en Debian 13, GCC 14.2, CMake 3.31.6 y Qt 6.8.2.
- **13/13 pruebas CTest aprobadas**: ocho del motor y cinco de Qt (modelo, controlador, integración, DPI y arranque).
- Configuración separada con `BUILD_QT_QUICK=OFF`: **8/8 pruebas aprobadas**, más una ejecución de consola con 4/4 vehículos atendidos.
- Escenarios exactos de la interfaz: flujo bajo **6/6**, flujo normal **12/12** y hora punta **32/32**, todos con cero pendientes.
- Carga máxima del controlador: **120/120** vehículos atendidos.
- Apertura y aceptación del diálogo QML de exportación, CSV con encabezado y todas las filas, y respuesta ante un destino inválido.
- Capturas inspeccionadas a 1280×720, 1366×768 y 1920×1080; comprobación adicional al 150 %.
- Pruebas gráficas repetidas después del ajuste final de trazos del mapa, sin errores QML.

Las capturas usan el renderizador de software de Qt. La animación está ligada a los tiempos y eventos del motor; los intervalos mínimos pueden ser más cortos que un ciclo de lectura. No se probó Windows, un kit Qt 6.2 ni el rendimiento de una GPU física. Esas verificaciones quedan pendientes y no se sustituyen por las pruebas de Linux.

## Commit recomendado

```text
feat(gui): rediseñar la interfaz Qt Quick y mejorar la visualización del tráfico
```
