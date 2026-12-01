# Validación de SimTrrafic 1.14.0

Compilación con GCC 14.2 y Qt 6.8.2 en Linux. CTest completo: **47/47 pruebas aprobadas en 80.77 s**, incluidos motor clásico, red, choques, pausa, curvas y arranque del ejecutable con recursos QML. Registro: [pruebas_rotonda_velocidad.txt](pruebas_rotonda_velocidad.txt). Las capturas son nativas de Qt Quick, con plataforma `offscreen` y renderizado de software.

## Rotonda en una red con curvas

`test_rotonda_velocidad_interface` reproduce la geometría reportada: cuatro curvas, un cruce en T y otro cruce inferior que se convierte con el selector real. Comprueba que la lista de manzanas no cambia, que la cámara conserva su posición y que los píxeles de las manzanas lejanas siguen iguales. La prueba falló con el margen global anterior y pasó con el despeje local. También verifica el anillo, deshacer/rehacer, guardar y cargar JSON, zoom de 112 % y ambas vistas.

## Velocidad de simulación

`test_velocidad` verifica rechazo de factores inválidos, continuidad al cambiar de velocidad, actualización de esperas pendientes, pausa y detención. Una red ejecutada con cambios entre 0,5× y 4× conserva exactamente los vehículos, eventos y marcas de tiempo de la ejecución sin espera real. El motor clásico completa los viajes a 0,5× y 4×, conserva la duración simulada de los cruces y publica un reloj coherente con el factor.

La prueba de interfaz usa botones y selector entre 0,25× y 4× durante la ejecución de ambos motores. Comprueba el avance del reloj, límites de los botones, cambios mientras la red está pausada, reanudación y conservación del factor al reiniciar. Se ejecuta a escala normal y 150 %, con capturas de 1120 × 680, 1440 × 900 y 1920 × 1080, sin advertencias QML. Las nuevas pruebas de interfaz y motor también se ejecutaron por separado para generar las capturas.

## Superficie y uniones de las curvas

La prueba nueva detectó el defecto original: en una calle de un sentido y un carril faltaba asfalto en la unión. La corrección rellena toda la calzada entre sus bordes tangentes y prolonga solo el asfalto sobre las rectas para tapar el borde suavizado de las aceras.

`test_curvas_superficie` comprueba píxeles interiores, ambos extremos y límites exteriores de la calzada en **48 configuraciones**: uno a tres carriles, uno o dos sentidos, y ocho orientaciones de giro. Incluye zoom de 100 % y 112 %. Espera el primer repintado del Canvas antes de tomar la imagen. Las dos pruebas, a escala de pantalla normal y 150 %, pasaron también tres repeticiones consecutivas. Se revisaron capturas del editor, la simulación y una avenida de seis carriles en total. No se modifica la trayectoria de los vehículos ni el formato de los mapas.

En la revisión 1.13.1 con capturas se observó un fallo intermitente de la prueba previa de incidentes, al elegir y bloquear un vehículo en movimiento. La prueba anterior se conserva; las ejecuciones completas se realizan sin guardar capturas durante la marcha. Las pruebas nuevas de curvas sí comprueban los píxeles en memoria en ambas modalidades.

Las capturas proceden de Qt Quick real con plataforma `offscreen` y renderizado de software. La cobertura del motor y sus ampliaciones se conserva a continuación.

| Prueba | Resultado |
|---|---|
| velocidad_reloj_y_motores | Aprobada |
| rotonda_velocidad_interfaz | Aprobada |
| rotonda_velocidad_hidpi | Aprobada |
| curvas_superficie_visual | Aprobada |
| curvas_superficie_hidpi | Aprobada |
| pausa_real_red | Aprobada |
| interfaz_ihc | Aprobada |
| interfaz_ihc_hidpi | Aprobada |
| avenidas_rotondas_motor | Aprobada |
| avenidas_rotondas_editor | Aprobada |
| avenidas_rotondas_interfaz | Aprobada |
| avenidas_rotondas_hidpi | Aprobada |
| experimentos_viales | Aprobada |
| experimentos_interfaz | Aprobada |
| experimentos_hidpi | Aprobada |
| incidentes_motor | Aprobada |
| incidentes_interfaz | Aprobada |
| incidentes_hidpi | Aprobada |
| concurrencia_basica | Aprobada |
| controlador_qt_quick | Aprobada |
| cruces_compatibles | Aprobada |
| curvas_giros_y_cruces_t | Aprobada |
| doble_sentido_editor | Aprobada |
| doble_sentido_hidpi | Aprobada |
| doble_sentido_interfaz | Aprobada |
| doble_sentido_motor | Aprobada |
| editor_dibujo_y_semaforos | Aprobada |
| editor_mapas_hidpi | Aprobada |
| editor_mapas_json_y_controlador | Aprobada |
| inspeccion_vehiculos | Aprobada |
| inspeccion_vehiculos_hidpi | Aprobada |
| interfaz_curvas_hidpi | Aprobada |
| interfaz_curvas_y_cruces_t | Aprobada |
| interfaz_editor_mapas | Aprobada |
| interfaz_qt_quick_hidpi | Aprobada |
| interfaz_qt_quick_integracion | Aprobada |
| interfaz_qt_quick_smoke | Aprobada |
| interseccion_segura | Aprobada |
| mapas_y_simulacion_red | Aprobada |
| monitor_json | Aprobada |
| politica_adaptativa | Aprobada |
| prueba_configuracion | Aprobada |
| prueba_cruce_seguro | Aprobada |
| prueba_fabrica | Aprobada |
| semaforos_independientes_red | Aprobada |
| simulacion_y_cancelacion | Aprobada |
| vehiculos_qt_quick | Aprobada |

## Choques, desaparición y conservación del total

Las comprobaciones del motor verifican que los accidentados se registran desde el contacto, que desaparecen tras el retiro, que no generan `salida` y que nunca se contabilizan como completados. Se prueban la interrupción durante un choque, la eliminación de todos los vehículos (cero completados y cero pendientes, manteniendo el total original) y una simulación lenta. La habilitación exige que el alcance pueda ocurrir dentro de la ventana de maniobra.

La prueba de interfaz completa un escenario de 20 vehículos con un choque de dos: verifica 18 completados, 20 previstos, 2 accidentados, 2 eliminados y 0 pendientes, además de la desaparición en el modelo visual. Comprueba también el botón de choque automático sobre una pareja elegible, parada durante el accidente y limpieza al reiniciar. Las capturas muestran el choque y su conteo final. Se conservan las pruebas de bloqueos, ahora accesibles mediante la opción secundaria explícita.

## Experimentos, cambios de carril y colisiones

`test_experimentos` ejecuta dos programas idénticos y compara sus eventos y marcas de tiempo. Repite también una secuencia aleatoria con igual semilla. Comprueba contacto por alcance, dos implicados, retiro sin sumar completados y finalización de la población prevista. La comparación automática debe tener una referencia sin incidentes y una muestra con sucesos, con igual demanda; se verifican límite temporal y cancelación.

En ejecución visual se muestrean carrocerías para buscar solapamientos durante cambios de carril y bloqueos de cruce, curva y rotonda. Se exige observar maniobras reales en una avenida, pausas dentro de los nodos y recuperación de todos los viajes. Los escenarios incluyen autos y buses; no constituyen una prueba exhaustiva de todos los mapas posibles.

`test_experimentos_interface` añade un suceso con controles QML, aplica la configuración, compara ambos escenarios y exporta CSV con metadatos y programa. Comprueba rechazo de semilla inválida, bloqueo de configuración durante una ejecución, conservación de resultados al reaplicar los mismos ajustes y limpieza al reiniciar. También pulsa **Provocar choque**, observa el incidente con dos implicados, espera el retiro, verifica sus contadores y conserva la selección como retirado. Se prueba a escala normal y 150 %, con capturas de 1120 × 680, 1440 × 900 y 1920 × 1080 y sin advertencias QML.

La comparación capturada usa Avenida, demanda predeterminada y bloqueo de cinco segundos dentro de un nodo a partir de los dos segundos: ambas muestras completan 24 viajes, con 24 090 ms sin incidentes y 28 930 ms con el bloqueo. Son resultados del escenario específico; no se presentan como una calibración de tráfico real.

## Accidentes e incidentes

Las pruebas del motor provocan bloqueos de un carril y de todos los carriles de un sentido, incluidos los carriles de regreso. Comprueban inmovilización, formación de cola, avance de los carriles libres, resolución automática y manual, separación de carrocerías y finalización de todos los viajes. Se utilizan comprobaciones independientes de rectángulos orientados para detectar solapamientos de autos y buses.

Se prueban incidentes simultáneos en carriles distintos y rechazo de duplicados o de un bloqueo que se superpondría a otro. Resolver uno conserva el otro. Detener cancela el incidente pendiente, libera su estado en menos de un segundo en la prueba y no convierte viajes incompletos en completados. También se prueban colas después de una curva y en una salida de rotonda; la creación dentro de curvas e intersecciones se prueba con cierre y reanudación en la nueva batería de experimentos.

La interfaz usa los controles reales para crear un incidente manual sobre un vehículo, elegir un bloqueo de todo el sentido con duración de un segundo, consultar sus métricas y despejarlo. Verifica exportación CSV con identificador y eventos de cierre, cancelación de un tercer incidente, reinicio y rechazo fuera del modo de red. Las pruebas pasan sin advertencias QML. Se inspeccionaron capturas de creación/resolución y ventanas de 1120 × 680, 1440 × 900 y 1920 × 1080, además de escala del 150 %.

Las pruebas anteriores de incidentes usan los cambios de carril desactivados para conservar sus comprobaciones de colas. Los desvíos y alcances se verifican por separado en experimentos. La espera atribuida y la cola máxima son resultados del modelo, no mediciones de tráfico real.

## Avenidas y rotondas

El motor se prueba con dos y tres carriles por sentido, destinos fijos y variados, las ocho orientaciones de curvas de tres carriles, rotondas conectadas a uno, dos y tres carriles por sentido, vías de un sentido, reducción de carriles y una red de rotonda más cruce semaforizado. Se comprueban identificadores de calle/carril y la finalización de todos los viajes. Una comprobación independiente mediante rectángulos orientados busca solapamientos entre carrocerías; otra verifica que autos y buses no invadan la isla central.

Las rotondas deben mostrar varios vehículos simultáneos y espera para ceder el paso. Una red formada solo por rotondas no genera cambios de fase semafórica. La cancelación durante la circulación en el anillo libera todas las reservas, conserva los pendientes y termina en menos de un segundo en la prueba. También se rechazan calles demasiado próximas y conversiones sin espacio suficiente.

Las pruebas del editor cubren cambio de carriles en toda la calle, deshacer, dibujo de curvas, creación de T, conversión a rotonda y ampliación a cuatro brazos, conservación de tiempos al convertir y guardar, carga JSON 5, rechazo de cuatro carriles y bloqueo durante la ejecución. La interfaz usa los selectores reales, muestra rutas y motivos de espera y completa veinticuatro viajes. Las plantillas ajustan los controles de dibujo a su cantidad de carriles. En mapas sin cruces semaforizados, los controles de tiempos quedan deshabilitados y se explica la prioridad de la rotonda.

## Paso simultáneo, prioridad y despeje

La prueba geométrica recorre los doce movimientos posibles de un cruce de doble sentido. Verifica que los recorridos rectos opuestos y los giros a la derecha opuestos son compatibles, y que los recorridos que se atraviesan, comparten entrada o desembocan en el mismo carril son incompatibles. Para cada pareja admitida comprueba por separado la ausencia de solapamiento de carrocerías en una cuadrícula de 101 × 101 posiciones, con las cuatro combinaciones de auto y bus. Esta comprobación usa rectángulos orientados de tamaño real, independientes de los corredores conservadores empleados por la admisión.

Las simulaciones observan varios vehículos dentro de un mismo cruce, verifican separación entre carrocerías, cantidad de reservas activas y conservación de los viajes. Se exige observar espera por giro a la izquierda, semáforo rojo y cola. Con verdes cortos se observa el intervalo en rojo mientras aún hay vehículos cruzando; los eventos verifican que no aparece un nuevo verde hasta terminar todas las reservas y que cada admisión tuvo el verde correcto.

Un escenario de dos cruces, con retraso en el segundo, obliga a que la salida del primero se congestione. Se comprueba que el motor informa salida bloqueada y que la cancelación libera las reservas, deja los semáforos en rojo y responde en menos de 200 ms en la ejecución medida.

## Doble sentido, curvas y mapas anteriores

Se conservan las pruebas de circulación en las ocho orientaciones de curva, rectas, T, redes de cuatro cruces y mezcla de calles de uno y dos sentidos. Comprueban carrocerías separadas, rutas sin retornos en U, viajes únicos y métricas por eje de origen. Los eventos de doble sentido verifican la compatibilidad de todas las reservas simultáneas de cada cruce.

Las curvas siguen siendo carriles continuos: varios autos y buses giran seguidos, sin parada obligatoria si la salida está libre. Las pruebas incluyen dos curvas consecutivas, una cola propagada por un semáforo, reanudación, orden distinto de los tramos y cancelación durante el giro. Las fases por cruce, herencia, política adaptativa y modo clásico conservan sus pruebas.

## Selección e interfaz

La prueba de inspección pulsa un vehículo que espera, comprueba el motivo, muestra la ruta y observa la actualización al cruzar. Captura un cruce con dos reservas activas. Completa dieciséis viajes y conserva el detalle del vehículo seleccionado como viaje completado. Verifica cerrar el panel, reiniciar, limpiar la selección, seleccionar una ruta con curva y cancelar mostrando simulación detenida.

Se inspeccionaron capturas a 1120 × 680, 1366 × 768, 1440 × 900 y 1920 × 1080 y a escala del 150 %. Los paneles tienen desplazamiento vertical cuando falta altura. Las pruebas gráficas fallan si reciben advertencias QML. El arranque del ejecutable comprueba también que los componentes nuevos estén incluidos en los recursos.

## Archivos y edición

Los mapas de ejemplo se cargan y validan. JSON 5 conserva el número de carriles y las rotondas; se sigue leyendo JSON 1–4 con un carril por sentido y sin alterar sus sentidos o ajustes. Siguen cubiertos dibujo, conversión del sentido, división, movimiento, borrado, deshacer/rehacer, planes semafóricos, rechazo atómico de archivos inválidos, bloqueos durante la ejecución y CSV.

## Alcance

Las comprobaciones cubren los escenarios descritos, no todas las redes posibles. En cruces semaforizados se reserva todo el corredor del movimiento hasta finalizar; en rotondas se comprueba la separación temporal de las trayectorias con un margen de carrocería. El anillo tiene un solo carril y los vehículos conservan su velocidad de recorrido una vez admitidos. Los cambios de carril solo evitan bloqueos en rectas con espacio reservado; no hay adelantamientos generales ni fases peatonales. La reducción de carriles se resuelve dentro del cruce. En redes con congestión circular puede aparecer un bloqueo de tráfico y la ejecución se puede detener. No es un modelo calibrado con datos de tráfico real.

No se ejecutó esta entrega en Windows, con Qt 6.2 ni con una GPU física. El ZIP incluye código fuente e instrucciones para Qt Creator, no un ejecutable Windows empaquetado. Los tiempos de pared dependen del planificador y no constituyen una garantía de rendimiento. El motor de red usa pasos simulados fijos de 10 ms.
