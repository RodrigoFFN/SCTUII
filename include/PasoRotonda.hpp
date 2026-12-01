#pragma once
#include "GeometriaVial.hpp"

// Los circulantes conservan su avance. Una incorporación solo se concede
// si mantiene separación durante todo el tiempo compartido de circulación.
inline bool pasoRotondaCompatible(const TrayectoriaVial &nuevo, double duracion,
                                  bool busNuevo, const TrayectoriaVial &activo,
                                  double duracionActivo, double transcurrido,
                                  bool busActivo) {
  int steps =
      std::max(64, int(std::ceil((nuevo.longitud + activo.longitud) / 2.)));
  auto dot = [](PuntoVial a, PuntoVial b) { return producto(a, b); };
  for (int i = 0; i <= steps; ++i) {
    double time = duracion * i / steps;
    double a = nuevo.parametro(time / duracion),
           b = activo.parametro((transcurrido + time) / duracionActivo);
    auto delta = nuevo.punto(a) - activo.punto(b);
    if (std::hypot(delta.x, delta.y) > 75)
      continue;
    double aa = (nuevo.angulo(a) - 90) * 3.141592653589793 / 180,
           ab = (activo.angulo(b) - 90) * 3.141592653589793 / 180;
    PuntoVial u{std::cos(aa), std::sin(aa)}, v{std::cos(ab), std::sin(ab)},
        un{-u.y, u.x}, vn{-v.y, v.x};
    bool separate = false;
    for (auto axis : {u, un, v, vn}) {
      double ra = (busNuevo ? 28 : 25) * std::abs(dot(axis, u)) +
                  (busNuevo ? 18 : 16.5) * std::abs(dot(axis, un));
      double rb = (busActivo ? 28 : 25) * std::abs(dot(axis, v)) +
                  (busActivo ? 18 : 16.5) * std::abs(dot(axis, vn));
      if (std::abs(dot(delta, axis)) >= ra + rb) {
        separate = true;
        break;
      }
    }
    if (!separate)
      return false;
  }
  return true;
}
