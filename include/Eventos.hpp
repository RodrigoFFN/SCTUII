#pragma once

#include "Estadisticas.hpp"
#include "Interseccion.hpp"

#include <functional>
#include <string>

struct EventoSimulacion {
  std::string tipo; // inicio, llegada, fase, cruce, paso, fin, detenido
  Eje eje = Eje::NorteSur;
  int vehiculoId = 0;
  std::string descripcion;
  int transcurridosMs = 0;
  std::string tipoVehiculo; // Tipo real, informado al registrar la llegada.
  int interseccionId = 0;
  int tramoId = 0;
  int carrilId = 0;
  int incidenteId = 0;
};

// La vista escucha al motor sin que el motor dependa de HTTP o JavaScript.
using ObservadorSimulacion =
    std::function<void(const EventoSimulacion &, const ResumenEstadisticas &,
                       const EstadoInterseccion &)>;
