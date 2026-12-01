#pragma once
#include "GeometriaVial.hpp"
#include <map>
#include <vector>

// Reserva conservadora de todo el recorrido, incluida la entrada y salida.
// Se usa la carrocería máxima (bus) y un margen de 7 unidades que cubre el
// muestreo, la rotación y la diferencia de trayectoria de los autos.
class ConflictosCruce {
public:
  explicit ConflictosCruce(const MapaVial &mapa) : mapa_(mapa) {}
  bool compatibles(int entradaA, int salidaA, int entradaB, int salidaB) {
    if (entradaA == entradaB || salidaA == salidaB)
      return false;
    std::array<int, 4> key{entradaA, salidaA, entradaB, salidaB};
    if (auto it = resultados_.find(key); it != resultados_.end())
      return it->second;
    const auto &a = corredor(entradaA, salidaA);
    const auto &b = corredor(entradaB, salidaB);
    bool compatible = true;
    for (const auto &p : a) {
      for (const auto &q : b)
        if (solapan(p, q)) {
          compatible = false;
          break;
        }
      if (!compatible)
        break;
    }
    resultados_[key] = compatible;
    resultados_[{entradaB, salidaB, entradaA, salidaA}] = compatible;
    return compatible;
  }

private:
  struct Huella {
    PuntoVial centro, u, v;
  };
  const MapaVial &mapa_;
  std::map<std::pair<int, int>, std::vector<Huella>> corredores_;
  std::map<std::array<int, 4>, bool> resultados_;
  const std::vector<Huella> &corredor(int entrada, int salida) {
    auto key = std::make_pair(entrada, salida);
    auto [it, fresh] = corredores_.try_emplace(key);
    if (fresh) {
      TrayectoriaVial t(mapa_, entrada, salida, 23);
      for (int i = 0; i <= 64; ++i) {
        double p = t.parametro(i / 64.0);
        double angle = (t.angulo(p) - 90) * 3.141592653589793 / 180;
        PuntoVial u{std::cos(angle), std::sin(angle)};
        it->second.push_back({t.punto(p), u, {-u.y, u.x}});
      }
    }
    return it->second;
  }
  static bool solapan(const Huella &a, const Huella &b) {
    auto delta = a.centro - b.centro;
    if (std::hypot(delta.x, delta.y) > 2 * std::hypot(30., 20.))
      return false;
    for (auto axis : {a.u, a.v, b.u, b.v}) {
      double ra = 30 * std::abs(producto(axis, a.u)) +
                  20 * std::abs(producto(axis, a.v));
      double rb = 30 * std::abs(producto(axis, b.u)) +
                  20 * std::abs(producto(axis, b.v));
      if (std::abs(producto(axis, delta)) >= ra + rb)
        return false;
    }
    return true;
  }
};
