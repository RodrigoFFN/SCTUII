# Choques y experimentos — SimTrrafic 1.13.0

## Empezar en la interfaz

Para probar el accidente, carga `maps/alcances-recta.json` desde **Editor de mapas → Abrir → Continuar a simulación**. Usa diez vehículos por entrada, llegada de 140 ms y cruce de 500 ms. El botón **Provocar choque** de Configuración selecciona automáticamente una pareja elegible. A los dos segundos del contacto ambos desaparecen. Al final: 20 generados, 2 accidentados y 18/20 viajes completados. En el panel Configuración, abre **Programar / comparar…**. Los campos explican sus unidades y se bloquean mientras está en marcha una simulación o comparación. Los paneles y el diálogo se desplazan verticalmente cuando falta altura.

| Modo | Cómo usarlo |
|---|---|
| Manual | Inicia, pulsa un vehículo y elige Provocar choque. |
| Programado | Añade hasta 16 sucesos con instante, duración, tipo y ubicación. Puedes elegir una calle o un nodo por su identificador. |
| Aleatorio | Fija semilla, cantidad (1–8), primer instante, intervalo y duración; el motor elige un vehículo elegible. |

**Aplicar y cerrar** prepara la siguiente ejecución. **Cerrar** descarta los cambios del formulario que no se aplicaron. La configuración se mantiene durante la sesión, incluso al reiniciar. El JSON 5 guarda solamente el mapa; el CSV comparativo incluye la configuración usada y el mapa completo. No existe importador de experimentos ni reanudación de una ejecución guardada en esta versión.

![Programa de incidentes](captura_programa.png)

## Bloqueos opcionales y cambios de carril

El accidente principal es un choque, no una inmovilización arbitraria. Los cierres de vías se conservan como herramienta secundaria bajo **Mostrar bloqueos sin choque** en el detalle de un vehículo. Su botón se llama **Crear bloqueo**.

En una recta, el bloqueo puede afectar un carril o todos los carriles del sentido. El vehículo implicado permanece inmóvil y reanuda su viaje cuando se despeja. Los autos que ya atravesaban una barrera de varios carriles pueden terminar de salir de ella. La dirección contraria sigue circulando.

Con **Permitir cambios de carril** activado, un vehículo puede esquivar un bloqueo hacia un carril vecino del mismo sentido. Se requiere espacio libre delante y detrás, distancia al obstáculo y separación de los extremos. El motor reserva ambos carriles durante los 400 ms de maniobra; interpola posición y orientación, actualiza el recorrido y registra `cambio_carril`. Si no hay espacio, espera. No hay adelantamientos generales, invasión del sentido contrario ni cambios de carril dentro de nodos.

Un bloqueo en **cruce, curva o rotonda** pausa todo ese punto. Se conservan las reservas existentes y se impiden nuevas entradas; quienes ya están dentro permanecen inmóviles. Al despejarlo continúan desde la misma posición. La zona cerrada se resalta en rojo. Es un cierre conservador: no calcula qué subtrayectorias podrían mantenerse abiertas.

La duración manual puede ser de 1–120 s o **Manual**, que espera el botón **Despejar**. Los programas requieren un despeje automático. Hay como máximo ocho incidentes activos y sesenta y cuatro registros por ejecución; no se aceptan bloqueos superpuestos. Un nuevo incidente espera si hay una maniobra imprudente activa.

## Colisiones por alcance

**Provocar choque** activa una conducción imprudente controlada: el vehículo acelera a 1,5 veces la velocidad base y omite la distancia de seguimiento. Para habilitarlo debe existir un vehículo delante en la misma recta y espacio antes del nodo. Solo puede existir una maniobra imprudente simultánea; no se inicia durante cambios de carril o sobre una calle con incidente activo.

El motor limita el avance al contacto longitudinal con la carrocería delantera y lo confirma mediante rectángulos orientados. No permite atravesar al otro vehículo. Al detectar el alcance crea un incidente con ambos identificadores y registra `colision`. Ambos quedan inmovilizados y resaltados; al terminar el tiempo de retiro se eliminan del mapa y se registran dos eventos `retirado`. Desde el contacto se registran como accidentados, incluso durante esos segundos visibles. **Los accidentados no suman viajes completados, ni pendientes; el denominador de progreso se mantiene**. Si la maniobra no llega a producir contacto en 3 s, termina y queda registrada como imprudencia sin colisión.

Para una demostración sencilla, abre `maps/alcances-recta.json`, usa 10 vehículos por entrada, llegada de 140 ms y cruce de 500 ms. Inicia y selecciona un vehículo que tenga otro delante; cuando se habilite **Provocar choque**, pulsa el botón.

![Choque detectado](captura_choque.png)

![Resultado con total original](captura_conteo_choques.png)

Este es un modelo cinemático didáctico de alcance en rectas. Los incidentes dentro de intersecciones representan bloqueos, no detección física de choques laterales. No se simulan masas, fuerzas, deformación, rebote ni daño a personas; tampoco se emplean probabilidades de accidente calibradas con datos reales.

## Programación y semilla

Los instantes se miden desde el inicio de la simulación. Un suceso busca un vehículo elegible durante una ventana de 2 s; si no aparece, se marca **Omitido** y se registra el motivo. Si termina antes la simulación, también se indica la omisión; si se detiene o alcanza el límite de comparación, se marca **Cancelado**. Aplicado significa que se creó el bloqueo o se inició la imprudencia, no que necesariamente ocurrió un choque. El identificador de incidente se incorpora cuando se detecta el contacto.

Los sucesos aleatorios se separan por el intervalo configurado más una variación entre cero y la mitad del intervalo. La semilla controla esa variación y la elección de vehículos. El reloj del motor de red avanza en pasos de 10 ms; la ejecución visual usa ese mismo reloj con espera de tiempo real. Las dos muestras comparativas ejecutan los mismos pasos sin esperas de pared. La flota, tipos, orígenes y destinos se identifican por entrada y número de viaje, para que la congestión no cambie la población comparada.

La repetibilidad se verificó en el mismo motor y entorno. Cambiar la demanda, mapa, planes semafóricos, rutas, configuración o introducir acciones manuales puede cambiar el resultado. No se garantiza igualdad binaria de geometría en todas las arquitecturas o compiladores.

## Comparar y exportar

**Comparar escenarios** ejecuta una referencia sin sucesos y otra con el programa o modo aleatorio elegido. Comparten mapa, demanda, flota, semáforos y política de cambios de carril. No son dos muestras simultáneas: se ejecutan consecutivamente en un trabajador. Puedes cancelar con **Detener comparación**.

El límite por muestra (1–300 s simulados, 120 por defecto) evita esperar indefinidamente en redes con bloqueo circular. Si se alcanza, el resultado dice **Comparación incompleta**. La ejecución visual se puede detener manualmente y no usa este límite.

| Resultado | Interpretación |
|---|---|
| Completados | Llegaron a su salida. |
| Accidentados | Vehículos que chocaron; no completan el viaje, pero conservan su lugar en el total previsto. |
| Total previsto | Demanda original de la corrida; se mantiene después de los choques. |
| Eliminados del mapa | Accidentados que ya desaparecieron tras el tiempo de retiro. |
| Pendientes previstos | Previsto menos accidentados menos completados; incluye demanda que no llegó a entrar. |
| Tiempo | Tiempo simulado hasta terminar o alcanzar el límite. |
| Espera media | Tiempo detenido acumulado, solo entre viajes completados. |
| Cola máxima | Máximo de vehículos detenidos o pausados a la vez en toda la red. |
| Cambios de carril / colisiones | Maniobras iniciadas y contactos detectados. |
| Sucesos aplicados / omitidos | Se informa también si un programa no encontró vehículo elegible. |

No interpretes una media menor como mejora cuando hubo retiros: la población completada es distinta. Tampoco compares como completas muestras que agotaron el límite. Un incidente puede no alterar el tiempo final si coincide con una espera que ya existía; consulta también las colas y el programa.

**Exportar CSV** guarda versión, mapa completo, demanda, semáforos generales, semilla, programa, métricas de ambas muestras, diferencias y ejecución de cada suceso. Es independiente del CSV de bitácora, que conserva su columna `incidente`. Las unidades temporales exportadas son milisegundos; los nombres de métricas son `served`, `crashed`, `planned`, `eligible`, `retired`, `pending`, `elapsed`, `wait`, `queue`, `changes`, `incidents`, `collisions`, `applied` y `omitted`.

![Comparación](captura_experimentos.png)

## Detener y conservar resultados

Detener cancela incidentes activos y libera reservas. Si se detiene durante un choque, también se eliminan sus vehículos. No pasan a ser viajes completados. Si todos chocan, se mantiene el total original, con cero completados y cero pendientes; la ejecución finaliza al retirarlos y el porcentaje completado es 0 %. Reiniciar, editar el mapa o iniciar otra simulación limpia los resultados. Cambiar la configuración del experimento invalida la comparación anterior; aplicar exactamente la misma configuración conserva sus resultados.

El panel normal cuenta **pendientes generados**: generados menos completados menos accidentados. La comparación muestra **pendientes previstos**, incluyendo demanda aún no generada y excluyendo los accidentados. La métrica Generados conserva el total histórico; no es el denominador de progreso. Los incidentes contabilizan afectados únicos y cola máxima excluyendo a sus implicados; esa cola no es la misma medida que la cola máxima global.

## Implementación

El trabajador de red mantiene vehículos, programa, maniobras e incidentes bajo el mutex de la instantánea. No existe un hilo por accidente ni una espera bloqueante de despeje. `ExperimentoVial` valida parámetros, `ComparadorVial` coordina las dos ejecuciones y su cancelación, `ContactoVial` comprueba carrocerías, y `Experiments.cpp` conecta configuración/resultados con QML y exportación. El motor concurrente clásico permanece sin cambios.


## Conteo y pausa en 1.13

Con 20 previstos y un choque de dos vehículos, el resultado es **18/20 completados (90 %), 2 accidentados y 0 pendientes**. Finalizada significa que ya se resolvieron todos los vehículos, no que todos llegaron a su destino. El progreso expresa viajes completados, por lo que no se fuerza al 100 % después de un accidente.

En el CSV se conserva `eligible` por compatibilidad: expresa el subconjunto sin accidente, nunca el denominador visible. `planned` es el total previsto original. En la interfaz comparativa se presenta **Total previsto**.

La pausa de la red congela el tiempo y, por tanto, los plazos de sucesos y retiros. Durante ella no se admiten nuevas provocaciones ni despejes manuales. Reanudar continúa desde el mismo instante; Detener también funciona estando pausado.
