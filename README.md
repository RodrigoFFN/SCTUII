# SimTrrafic

Simulador de tráfico para Tecnología de Objetos II (SCTUII), con motor C++17 e interfaz Qt Quick/QML. En la versión **1.14.0**, los accidentes se presentan como **choques entre vehículos**: se detecta el contacto, se resaltan ambos vehículos y desaparecen tras el retiro automático. Los accidentados no suman a viajes completados ni quedan pendientes, pero el total previsto se conserva. La interfaz incorpora paneles plegables, herramientas junto al mapa, capas, filtros y pausa real de la red vial. Se conservan los experimentos, las avenidas, las rotondas, el editor y los semáforos independientes.

![Editor con herramientas junto al mapa](docs/captura_editor.png)

Consulta el [rediseño y su lista de verificación IHC](docs/REDISENO_IHC.md).

**Nuevo en 1.14.0:** las rotondas despejan solo su entorno y conservan las demás manzanas. La simulación incorpora velocidad ajustable de **0,25× a 4×** en ambos motores.

**Corrección 1.13.1:** las curvas conservan el ancho completo de las rectas, sin estrechamientos ni escalones en las uniones. Se aplica también a avenidas y doble sentido, tanto en el editor como en la simulación. Los mapas guardados se corrigen al abrirlos; no hace falta redibujarlos.

En **Editor de mapas**, abre **Cargar plantilla… → Avenida** o **Rotonda** para cargar una plantilla. Antes de dibujar elige el sentido y la cantidad de carriles; para cambiar una calle existente, selecciónala y usa el panel derecho. Selecciona el centro de un cruce y cambia **Tipo de intersección → Rotonda · ceda el paso**. Si falta espacio, el editor explica qué tramo debes alargar.

Para probarlo, pulsa **Continuar a simulación → Iniciar simulación**. Selecciona un vehículo para ver su carril, ruta y motivo real de espera. La cantidad de vehículos se aplica por entrada, no por carril.

| Ejemplo | Qué muestra |
|---|---|
| `maps/red-curvas-rotonda.json` | Red con cuatro curvas, un cruce en T y una rotonda inferior; reproduce el caso corregido. |
| `maps/alcances-recta.json` | Recta larga para provocar y observar alcances controlados. |
| `maps/avenida-tres-carriles.json` | Seis carriles en total y un cruce con semáforos. |
| `maps/rotonda-avenidas.json` | Rotonda de un carril con cuatro avenidas de dos carriles por sentido. |
| `maps/avenida-rotonda-semaforos.json` | Una rotonda conectada a un cruce semaforizado y calles de distinto ancho. |

Los mapas anteriores conservan sus sentidos y ajustes al abrirlos. Esta versión guarda JSON 5 y lee los formatos 1–5. Consulta [la guía del editor](docs/EDITOR_MAPAS.md) para dibujar curvas, configurar semáforos y guardar el mapa.

## Velocidad de simulación

En el panel izquierdo, encima de **Iniciar / Pausar**, usa **−**, el selector o **+**. Las opciones son **0,25×, 0,5×, 1×, 2× y 4×**. Puedes cambiarlas antes de iniciar o durante la ejecución, tanto en los mapas del editor como en la intersección original.

El factor se aplica conjuntamente al reloj, vehículos, llegadas, semáforos y duración de los incidentes. Los tiempos configurados y las estadísticas se expresan en tiempo simulado: a 4× transcurren cuatro segundos simulados por cada segundo real. Cambiar la velocidad en pausa conserva la pausa. El factor elegido se mantiene al reiniciar durante la sesión; el mapa continúa usando JSON 5. Las comparaciones automáticas ejecutan su propio modo acelerado y deshabilitan este control mientras trabajan.

![Rotonda y control de velocidad](docs/captura_rotonda_red.png)

## Probar un choque

1. En **Editor de mapas → Abrir**, carga `maps/alcances-recta.json` (**Choques en una recta**).
2. Continúa a simulación y usa **10 vehículos por entrada**, llegada de **140 ms** y cruce de **500 ms**. Se generan 20 vehículos en total.
3. Inicia y pulsa **Provocar choque** en Configuración cuando se habilite. Se elige automáticamente un vehículo que tenga otro delante en la misma recta y espacio antes de la intersección.
4. Observa el contacto: ambos vehículos se resaltan y desaparecen automáticamente **2 segundos después del choque**. Los que vienen detrás continúan cuando se libera el carril.
5. Al terminar, verás **18 / 20 viajes completados**, **2 accidentados** y **0 pendientes**. Los 20 generados se conservan como dato histórico, y el denominador final sigue siendo 20: 90 % de viajes completados.

También puedes seleccionar un vehículo y usar **Provocar choque** desde su detalle; allí puedes elegir cuánto tarda en desaparecer. Los accidentados nunca reanudan el viaje ni generan un evento de llegada a destino.

**Programar / comparar…** permite programar choques o generarlos aleatoriamente con una semilla. El choque es el tipo predeterminado. La opción secundaria **Mostrar bloqueos sin choque** permite estudiar cierres de vías, pero no se presenta como un accidente. Consulta [la guía](docs/INCIDENTES.md).

La detección actual corresponde a choques por alcance en rectas. No calcula fuerzas ni deformaciones. Los programas se conservan durante la sesión y se documentan en el CSV de comparación; el JSON 5 sigue guardando el mapa.

## Abrir en Qt Creator

1. Descomprime el ZIP y abre `CMakeLists.txt`.
2. Selecciona un kit de escritorio **Qt 6.2 o superior**, con Qt Quick, QML, Quick Controls, Layouts y Dialogs. Las pruebas gráficas usan también Qt Test.
3. Configura el proyecto con `BUILD_QT_QUICK=ON`, compila y elige **simtrrafic_qt** como ejecutable.
4. Ejecuta. Todos los componentes visuales están incluidos en los recursos del programa.

Se requiere CMake 3.16 o superior y un compilador C++17. En Windows, usa el compilador correspondiente a tu kit de Qt: MinGW con MinGW, o MSVC con MSVC. Qt Creator configura normalmente las rutas del kit.

Si CMake no encuentra Qt, añade `CMAKE_PREFIX_PATH` apuntando a tu instalación; por ejemplo `C:/Qt/6.8.3/mingw_64`. La ruta es ilustrativa.

## Compilar en Linux

En Debian/Ubuntu, instala los módulos de desarrollo y ejecución:

```bash
sudo apt install build-essential cmake qt6-base-dev qt6-declarative-dev \
  qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts \
  qml6-module-qtquick-window qml6-module-qtquick-dialogs \
  qml6-module-qtquick-templates qml6-module-qtqml-workerscript

cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j4
ctest --test-dir build --output-on-failure
./build/simtrrafic_qt
```

## Compilar en Windows

Desde la terminal del kit Qt, o usando Qt Creator:

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/mingw_64"
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

Con MinGW, el ejecutable suele ser `build/simtrrafic_qt.exe`; con Visual Studio, `build/Debug/simtrrafic_qt.exe`. Para distribuirlo fuera de Qt Creator, usa `windeployqt --qmldir gui/qml` del mismo kit y pasa la ruta del ejecutable.

## Uso

Selecciona el mapa desde Configuración, o abre la pestaña **Editor de mapas**. En una red personalizada, la cantidad se aplica por entrada y cada cruce puede tener verdes N–S/E–O, política y arranque propios. Modifica sus campos en el panel derecho del editor; los cruces que heredan ajustes generales siguen los controles de Configuración. La edición se bloquea mientras el motor está activo.


- Selecciona **Flujo bajo**, **Flujo normal** u **Hora punta**. También puedes escribir valores en los campos numéricos o usar sus botones. Los parámetros se bloquean mientras el motor está activo.
- Selecciona ciclo fijo o política adaptativa e inicia. **Detener** solicita el cierre ordenado de los hilos; **Reiniciar** limpia los resultados cuando la ejecución ya terminó.
- Arrastra el separador situado sobre la bitácora para cambiar su altura. El botón **− / +** permite plegarla o recuperarla.
- Activa **Zona crítica** para mostrar su límite. Los estados de ocupación y semáforos proceden del motor.
- **Reducir movimiento** coloca las colas directamente y simplifica la representación del cruce y la salida.
- Desactiva **Seguir** para revisar eventos anteriores. **Exportar CSV** guarda el historial completo, no solo las filas visibles. Los fallos de escritura aparecen en la barra inferior.
- La configuración se divide en **Escenario, Demanda y Semáforos**; pulsa cada título para plegarlo. Los tiempos siguen en ms: su ayuda muestra la equivalencia en segundos.
- Los botones **◂ Panel / Panel ▸** de la cabecera ocultan o recuperan los paneles. **?** reúne ayuda y atajos. **Capas** controla etiquetas, cuadrícula, ruta y leyenda.
- **Pausar / Reanudar** congela tiempo, vehículos, semáforos e incidentes en los mapas de red. La intersección original y las comparaciones conservan **Detener**; su botón de pausa explica esta limitación.
- **Espacio** inicia o detiene; **R** reinicia; **V/L/C** seleccionan las herramientas; **Supr** borra la selección; **Ctrl+Z / Ctrl+Y** deshacen y rehacen; **Ctrl+0** ajusta la vista. **Ctrl+Return**, **Ctrl+Shift+Z** y **Ctrl+E** se conservan. Los atajos de letras no actúan mientras escribes en un campo.
- La bitácora comienza plegada y se abre al recibir eventos. Sus filtros son **Todos**, **Choques / incidentes** y **Semáforos**. El CSV siempre contiene el historial completo.
- Tab y Mayús+Tab recorren controles con foco visible. Los controles deshabilitados explican el motivo al pasar el puntero.

En el modo clásico, los autos usan tonos verdes o azules según el eje y los buses tonos arena. El tipo de vehículo es el que informa el dominio; no se deduce del color. Norte–Sur se dibuja de norte a sur y Este–Oeste de oeste a este. Las posiciones son ilustrativas: no representan distancias ni velocidades físicas. La escena no añade giros, agentes peatonales ni direcciones adicionales al motor.

| Parámetro | Predeterminado de consola | Rango |
|---|---:|---:|
| Vehículos por eje | 6 | 1–60 |
| Intervalo de llegada | 90 ms | 10–5000 ms |
| Tiempo de cruce | 130 ms | 20–5000 ms |
| Duración del verde | 1000 ms | 100–10000 ms |
| Transición en rojo | 220 ms | 20–5000 ms |

Los escenarios de la interfaz conservan los tiempos de la entrega anterior, más fáciles de observar que los valores de consola. Al editar la cantidad antes de iniciar, el total previsto se actualiza inmediatamente.

## Consola sin Qt

```bash
cmake -S . -B build-cli -DBUILD_QT_QUICK=OFF
cmake --build build-cli -j4
ctest --test-dir build-cli --output-on-failure
./build-cli/simtrrafic --vehiculos 10 --llegada-ms 70 --cruce-ms 120 --verde-ms 900 --rojo-ms 200
./build-cli/simtrrafic --adaptativo
./build-cli/simtrrafic --help
```

## Organización

| Archivos | Responsabilidad |
|---|---|
| `include/`, `src/Simulador.cpp` | Motor, colas concurrentes, exclusión mutua, políticas y telemetría. |
| `gui/main_quick.cpp` | Arranque del escritorio y carga de recursos QML. |
| `include/MapaVial.hpp`, `src/MapaVial.cpp` | Documento de red, validación, plantillas y rutas dirigidas hasta salidas. |
| `include/CarrilContinuo.hpp` | Recorrido continuo por calles y curvas, distancia compartida y velocidad de giro. |
| `include/ExperimentoVial.hpp`, `ComparadorVial.hpp`, `ContactoVial.hpp` | Programa, semilla, comparación y contacto entre carrocerías. |
| `gui/Experiments.cpp`, `gui/qml/components/ExperimentDialog.qml` | Configuración, resultados, ejecución comparada y CSV. |
| `include/IncidenteVial.hpp` | Estado, duración, alcance y métricas de incidentes por carril. |
| `include/PasoRotonda.hpp` | Admisión al anillo con prioridad para los circulantes y separación prevista. |
| `include/MovimientosCruce.hpp` | Compatibilidad entre trayectorias, incluida la carrocería y su margen. |
| `include/GeometriaVial.hpp` | Uniones tangentes entre calles, longitud de giro y orientación del vehículo. |
| `include/SimuladorRed.hpp`, `src/SimuladorRed.cpp` | Movimiento por calles, semáforos por cruce y viajes completos. |
| `gui/MapController.*`, `MapEditing.cpp` | Editor, dibujo automático, selección, historial y archivos JSON. |
| `gui/qml/components/VehicleInspector.qml`, `IncidentPanel.qml` | Inspección del vehículo y creación, consulta y resolución de incidentes. |
| `gui/qml/components/SignalSettings.qml` | Configuración independiente de los semáforos de cada cruce. |
| `gui/SimulationController.*` | Configuración, hilo de trabajo, estadísticas, bitácora y CSV. |
| `gui/VehicleModel.*` | Posiciones de presentación, separación de colas y etapas reales. |
| `gui/qml/Main.qml`, `Theme.qml` | Distribución y paleta compartida. |
| `gui/qml/components/` | Paneles, controles, entorno urbano, vehículos y semáforos. |
| `tests/` | Pruebas del motor, controlador, modelo visual e interacción QML. |

El controlador consulta instantáneas protegidas por mutex cada 35 ms. En el modo clásico actualiza posiciones de presentación aproximadamente cada 16 ms; el simulador y sus cinco hilos internos trabajan por separado. El motor de red usa un único trabajador con actualizaciones de unos 10 ms, reservas independientes por cruce y coordenadas reales del modelo, que la GUI interpola. Al cerrar, el controlador cancela y une el hilo de trabajo. El cierre despierta al trabajador de red sin esperar a que termine un giro.

Qt Quick es la única interfaz gráfica. Se retiraron el servidor HTTP, el frontend web y Qt Widgets después de comprobar las funciones migradas. Se conserva `MonitorSimulacion::json()` y su prueba para no eliminar cobertura del motor.

## Validación y límites

Las vías admiten uno o dos sentidos y de uno a tres carriles por sentido. Las curvas conservan la cantidad de carriles; los cruces y rotondas admiten tres o cuatro brazos y vías de distinto ancho. El carril se asigna al entrar; ante un bloqueo puede cambiarse a uno vecino del mismo sentido cuando la opción está habilitada y existe espacio seguro. No hay adelantamientos generales. Al entrar en una vía más estrecha se ajusta el carril de salida mediante la trayectoria del cruce. Las rotondas tienen un solo carril circular, sin semáforos, y comprueban separación y espacio en la salida antes de admitir un vehículo. Los cruces con semáforos conservan sus fases por eje y sus reservas de trayectorias compatibles. No hay giros en U ni fases peatonales.

Consulta [la guía y arquitectura del editor](docs/EDITOR_MAPAS.md), [las comprobaciones de Qt Quick](docs/GUI_QT6.md) y [el resumen de cambios](docs/AVANCE_FINAL.md).

La entrega se compiló y ejecutó en Linux con GCC 14.2 y Qt 6.8.2. Se verificaron los escenarios, las operaciones de ejecución, CSV, teclado, tamaños de ventana y escala del 150 %. Las capturas proceden de la aplicación ejecutada con el renderizador de software de Qt.

No se ejecutó en Windows ni con Qt 6.2; la versión mínima se mantiene usando sus APIs, pero esos kits requieren una comprobación local. Tampoco se midió el rendimiento de una GPU física. Con cruces de 20 ms, una etapa puede transcurrir entre dos lecturas del monitor; la interfaz conserva los datos reales y no inventa movimientos o eventos para rellenarla.
