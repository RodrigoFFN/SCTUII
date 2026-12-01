#pragma once
#include "GeometriaVial.hpp"

struct CuerpoVial {
  PuntoVial centro;
  double angulo = 0;
  bool bus = false;
};
inline bool contacto(const CuerpoVial &a, const CuerpoVial &b,
                     double margen = 0) {
  auto axis = [](double d) {
    d = (d - 90) * 3.141592653589793 / 180;
    return PuntoVial{std::cos(d), std::sin(d)};
  };
  auto u = axis(a.angulo), v = axis(b.angulo), un = PuntoVial{-u.y, u.x},
       vn = PuntoVial{-v.y, v.x}, delta = a.centro - b.centro;
  for (auto n : {u, un, v, vn}) {
    double ra = ((a.bus ? 23 : 20) + margen) * std::abs(producto(n, u)) +
                ((a.bus ? 13 : 11.5) + margen) * std::abs(producto(n, un));
    double rb = ((b.bus ? 23 : 20) + margen) * std::abs(producto(n, v)) +
                ((b.bus ? 13 : 11.5) + margen) * std::abs(producto(n, vn));
    if (std::abs(producto(delta, n)) > ra + rb)
      return false;
  }
  return true;
}
