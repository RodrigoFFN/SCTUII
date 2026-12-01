# Rediseño IHC — SimTrrafic 1.13.0

## Resultado

Los choques ya no reducen el total previsto. Una corrida de veinte vehículos con dos accidentados termina en **18/20 completados, 90 %, 2 accidentados y 0 pendientes**. Los accidentados desaparecen tras el retiro y nunca producen un evento de viaje completado. El estado **Finalizada** puede coexistir con un porcentaje inferior al 100 %.

La paleta, las vías, los vehículos y la arquitectura de la versión anterior se conservan. El trabajo reorganiza la interacción: reduce opciones permanentes, acerca las herramientas al mapa y hace visibles estado, acciones principales y resultados.

## Auditoría y plan por archivo

Se revisaron los componentes de `gui/qml`, los controladores y las pruebas de interfaz antes de modificar la distribución. Se mantuvieron los nombres de controles y señales consumidos por las pruebas. Los ocho nombres `template_*` corresponden ahora a opciones del menú de plantillas, y `editorHelpButton` se trasladó a la cabecera.

| Archivos | Cambio | Principio IHC |
|---|---|---|
| `Theme.qml` | Tokens semánticos, texto secundario más oscuro y escalas de espacio | Consistencia y contraste |
| `UiButton`, `UiSpinBox`, `UiComboBox`, `UiCheckBox` | Variantes, foco, Tab, ayuda contextual y unidades | Reconocimiento y accesibilidad |
| `UiDisabledHint.qml` | Ayuda sobre controles realmente deshabilitados; respeta el recorte de los paneles | Prevención de errores |
| `Main.qml` | Paneles plegables, atajos protegidos durante escritura y ayuda unificada | Control y libertad |
| `TopBar.qml` | Estado con símbolo, color y texto; reloj y controles de paneles | Visibilidad del estado |
| `ControlPanel.qml` | Escenario/Demanda/Semáforos plegables; acciones fijas; incidentes separados | Divulgación progresiva y prevención de errores |
| `StatisticsPanel.qml` | Progreso y espera, seguridad, cuadrícula de flujo, desglose plegable y gráfica | Proximidad y jerarquía |
| `EventLog.qml` | Inicio compacto, expansión al recibir eventos y filtros por tipo | Minimalismo y diagnóstico |
| `MapEditorPanel.qml` | Archivos, menú de ocho plantillas y propiedades secundarias | Ley de Hick-Hyman |
| `MapCanvas.qml` | Herramientas junto al mapa, instrucciones breves, capas y leyenda | Ley de Fitts y reconocimiento |
| `MapInspector.qml` | Inspector contextual y validación; acción fija al pie | Carga cognitiva y proximidad |
| `SignalSettings.qml` | Ayuda de segundos y textos más breves | Correspondencia con el usuario |
| `TrafficScene.qml` | Capas y leyenda en la intersección original | Consistencia entre vistas |
| `VehicleInspector`, `IncidentPanel`, `ExperimentDialog` | Advertencias coherentes y explicación correcta de accidentes y total | Prevención de errores |
| `SimulationController.*` | Total original, filtro mediante proxy y control de pausa | Compatibilidad y separación de responsabilidades |
| `SimuladorRed.*` | Pausa sincronizada del reloj y mensaje final con total original | Estado real y control del usuario |

`TrafficLight`, `Vehicle`, `UrbanBlock` y `UiProgressBar` se revisaron; se conserva su representación vial y no se introducen agentes o reglas nuevas. Las extensiones del motor no cambian las trayectorias, prioridades ni el modelo de contacto.

## Lista de verificación

- [x] Estado **Lista / En ejecución / Pausada / Finalizada / Incidente activo** con texto y símbolo.
- [x] Herramienta activa destacada, cursor contextual e instrucción de un paso.
- [x] Paneles laterales plegables y bitácora compacta al iniciar.
- [x] Barras visibles cuando el contenido desborda, con espacio reservado a su lado.
- [x] Botones primario, secundario, fantasma, advertencia y peligro, con foco visible.
- [x] Acciones de choque separadas de iniciar, pausar, detener y reiniciar.
- [x] Ayuda en controles deshabilitados y equivalencias de milisegundos a segundos.
- [x] Una sola entrada de ayuda; herramientas y zoom con descripciones y atajos.
- [x] Capas de etiquetas, cuadrícula y ruta; leyenda desplegable.
- [x] Ocho plantillas dentro de un selector compacto.
- [x] Una sola configuración editable de **Variar destinos**, en Simulación.
- [x] Resultados agrupados y desglose por eje desplegable.
- [x] Filtros de bitácora que no recortan la exportación.
- [x] Atajos protegidos para no interceptar letras o espacios al escribir.
- [x] Áreas de control de al menos 32 px; comprobación automática de la barra de herramientas.
- [x] Contraste de texto verificado contra las superficies principales: al menos 4,5:1.

## Atajos

| Tecla | Acción |
|---|---|
| Espacio | Iniciar / detener en Simulación |
| R | Reiniciar resultados, cuando no está ejecutándose |
| V / L / C | Seleccionar / dibujar calle / dibujar curva |
| Supr | Borrar la selección |
| Ctrl+Z / Ctrl+Y | Deshacer / rehacer en el editor |
| Ctrl+0 | Ajustar el mapa a la vista |
| Ctrl+S / Ctrl+O | Guardar / abrir mapa |
| Ctrl+E | Exportar bitácora |
| Esc | Cerrar menú o cancelar trazo |
| Tab / Mayús+Tab | Recorrer los controles |

Se conservan Ctrl+Return para iniciar y Ctrl+Shift+Z para rehacer. La pausa se acciona con el botón **Pausar / Reanudar** para no confundirla con el atajo Espacio de detener.

## Compatibilidad y cambios en pruebas

- `tests/UiTestHelpers.hpp` abre los acordeones y el menú **Cargar plantilla…** mediante clics reales antes de acceder a sus opciones, y desplaza el panel cuando es necesario. No invoca directamente el manejador de la acción que se está comprobando. Los tests ahora reproducen la divulgación progresiva de la interfaz.
- `test_qt_interface.cpp` espera la bitácora inicialmente plegada y comprueba que se pueda abrir y volver a cerrar; el cambio corresponde al requisito de maximizar el mapa cuando no hay eventos.
- `test_experimentos_interface.cpp` espera 20 previstos después del choque, comprueba el denominador visible y 90 % al terminar con 18 completados. La exportación declara la versión 1.13.0.
- `test_experimentos.cpp` conserva la cobertura del subconjunto sin accidente y añade la comprobación del total y del mensaje final, incluido el caso en que todos chocan.
- `test_pausa_red.cpp` prueba tres ciclos de pausa/reanudación: tiempo, posiciones y eventos congelados, reanudación sin recuperar el tiempo de pared y detención durante pausa sin bloqueo.
- `test_ihc_interface.cpp` prueba las tres resoluciones, paneles, acordeones, capas, plantillas, atajos, escritura, ayuda, contraste, pausa y filtros; verifica que el CSV aún contiene eventos ocultos por el filtro. Se ejecuta también a escala 150 %.
- `editorVariedRoutes` conserva su nombre, pero ahora es un resumen de solo lectura. Ningún controlador ni test consumía su antiguo clic. El único checkbox editable es `variedRoutes`.
- `events` conserva su propiedad pública y roles; ahora presenta un proxy de filtrado. `eventCount` y la exportación conservan el historial completo. Los campos históricos `excluded` y `eligible` siguen disponibles por compatibilidad, sin reducir el denominador visible.

## Verificación por fases

| Fase | Compilación y suite completa |
|---|---|
| Auditoría de partida | 39/39, 277,49 s (secuencial) |
| Base visual, conteo y controlador | 39/39, 72,90 s |
| Vista de simulación y pausa | 40/40, 70,62 s |
| Editor y ampliación de interacción | 42/42, 80,29 s |
| Verificación final | 42/42, 77,98 s |
| Consola sin Qt | 17/17, 48,94 s (subconjunto de la suite completa) |

Entorno: C++17, GCC 14.2, CMake 3.31.6 y Qt 6.8.2, Linux; renderizado de software. No se ha compilado este ZIP en Windows durante esta entrega. Las instrucciones para el kit de Qt Creator se conservan en README.

## Capturas y revisión visual

Se comprobaron **1280×720, 1366×768 y 1920×1080**, además de los tamaños y DPI incluidos en las pruebas anteriores. Las imágenes muestran el programa real. Las acciones de ejecución y de continuar a simulación permanecen dentro de sus paneles; la barra de edición no trunca sus etiquetas. Cuando se abre el detalle de un vehículo o un incidente, el panel de resultados puede necesitar desplazamiento y muestra su barra.

![Editor a 1280×720](ihc_editor_1280x720.png)

![Simulación a 1366×768](ihc_simulacion_1366x768.png)

![Capas y leyenda](ihc_capas_leyenda.png)

![Pausa de la red vial](ihc_pausa.png)

![Total conservado después de un choque](captura_conteo_choques.png)

## Límites explícitos

La pausa real se aplica al **motor de red vial**. La intersección original de cinco hilos y las comparaciones aceleradas mantienen su operación de detener; su control de pausa está deshabilitado y explica el motivo. No se presenta una pausa visual mientras el motor siga avanzando.

La comprobación de contraste y teclado no constituye una certificación integral de WCAG ni una prueba con lectores de pantalla de Windows. La cuadrícula sirve al editor, las rutas muestran el vehículo seleccionado y las capas solo afectan la visualización. El motor clásico, los formatos JSON 1–5 y los algoritmos de tráfico mantienen su comportamiento previo.

## Contraste medido

| Texto | Fondo | Relación |
|---|---|---:|
| text | panel | 13.21:1 |
| muted | surface | 5.97:1 |
| disabledText | surface | 5.15:1 |
| headerText | header | 11.79:1 |
| headerMuted | header | 8.52:1 |
| red | dangerSurface | 4.67:1 |
| amber | warningSurface | 4.65:1 |
| ns | panel | 4.84:1 |
| eo | panel | 4.97:1 |
