#pragma once
#include "GeometriaVial.hpp"
#include <vector>

// Una curva no es un cruce: sus dos calles y la trayectoria intermedia
// forman un carril continuo. La distancia se mide sobre ese recorrido común
// para seguir al vehículo delantero incluso a través de varias esquinas.
struct ParteCarril {
  int tramo = 0, curva = 0, siguiente = 0;
  double inicio = 0, longitud = 0, inicioTramo = 0;
  TrayectoriaVial trayectoria;
};
struct CarrilContinuo {
  std::vector<ParteCarril> partes;
  int destino = 0;
  double longitud = 0;
  bool tieneCurvas = false;
  const ParteCarril &parte(double distancia) const {
    for (const auto &p : partes)
      if (distancia < p.inicio + p.longitud)
        return p;
    return partes.back();
  }
  double velocidadRelativa(double distancia) const {
    // Desaceleración antes de la curva y recuperación gradual después.
    double factor = 1;
    for (const auto &p : partes)
      if (p.curva) {
        double fuera = std::max(
            {p.inicio - distancia, distancia - p.inicio - p.longitud, 0.0});
        factor =
            std::min(factor, .65 + .35 * std::clamp(fuera / 80.0, 0.0, 1.0));
      }
    return factor;
  }
};
// El mapa dirigido ya fue validado: cada carril continúa sin girar en U y
// cada calle es alcanzable desde una entrada (no hay anillos aislados).
inline std::vector<CarrilContinuo> carrilesContinuos(const MapaVial &mapa) {
  std::vector<CarrilContinuo> result;
  for (const auto &first : mapa.tramos) {
    if (mapa.nodo(first.desde)->tipo == TipoNodo::Curva)
      continue;
    CarrilContinuo lane;
    const TramoVial *road = &first;
    double start = 0;
    while (true) {
      auto a = centro(*mapa.nodo(road->desde)),
           b = centro(*mapa.nodo(road->hasta));
      bool corner = mapa.nodo(road->hasta)->tipo == TipoNodo::Curva;
      // Una geometría común para autos y buses permite comparar distancias.
      double end = std::hypot(b.x - a.x, b.y - a.y) -
                   (corner ? mapa.radioNodo(road->hasta) + 23 : 0);
      lane.partes.push_back(
          {road->id, 0, 0, lane.longitud, end - start, start, {}});
      lane.longitud += end - start;
      lane.destino = road->hasta;
      if (!corner)
        break;
      const TramoVial *next = nullptr;
      for (const auto &r : mapa.tramos)
        if (r.desde == road->hasta && r.hasta != road->desde &&
            r.indiceCarril == road->indiceCarril) {
          next = &r;
          break;
        }
      TrayectoriaVial turn(mapa, road->id, next->id, 23);
      lane.partes.push_back({road->id, road->hasta, next->id, lane.longitud,
                             turn.longitud, 0, turn});
      lane.longitud += turn.longitud;
      lane.tieneCurvas = true;
      road = next;
      start = mapa.radioNodo(road->desde) + 23;
    }
    result.push_back(std::move(lane));
  }
  return result;
}
