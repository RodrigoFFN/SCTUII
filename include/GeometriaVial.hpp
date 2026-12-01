#pragma once
#include "MapaVial.hpp"
#include <algorithm>
#include <array>
#include <cmath>

struct PuntoVial {
  double x = 0, y = 0;
  PuntoVial operator+(PuntoVial b) const { return {x + b.x, y + b.y}; }
  PuntoVial operator-(PuntoVial b) const { return {x - b.x, y - b.y}; }
  PuntoVial operator*(double k) const { return {x * k, y * k}; }
};
inline double producto(PuntoVial a, PuntoVial b) {
  return a.x * b.x + a.y * b.y;
}
inline double cruz(PuntoVial a, PuntoVial b) { return a.x * b.y - a.y * b.x; }
inline PuntoVial centro(const NodoVial &n) {
  return {(n.columna + .5) * 80, (n.fila + .5) * 80};
}
inline PuntoVial direccion(const MapaVial &m, int id) {
  const auto &r = *m.tramo(id);
  auto d = centro(*m.nodo(r.hasta)) - centro(*m.nodo(r.desde));
  return d * (1 / std::hypot(d.x, d.y));
}
// Unión tangente de carriles. Se parametriza por distancia para evitar que
// un vehículo acelere artificialmente en el centro del giro.
class TrayectoriaVial {
public:
  PuntoVial inicio, control, fin, entrada, salida;
  bool giro = false, rotonda = false;
  double longitud = 0;
  TrayectoriaVial() = default;
  TrayectoriaVial(const MapaVial &m, int from, int to, double mitad) {
    auto n = centro(*m.nodo(m.tramo(from)->hasta));
    entrada = direccion(m, from);
    salida = direccion(m, to);
    double radio = m.radioNodo(m.tramo(from)->hasta);
    inicio = n - entrada * (radio + mitad) +
             PuntoVial{-entrada.y, entrada.x} *
                 MapaVial::desplazamiento(*m.tramo(from));
    fin =
        n + salida * (radio + mitad) +
        PuntoVial{-salida.y, salida.x} * MapaVial::desplazamiento(*m.tramo(to));
    giro = std::abs(cruz(entrada, salida)) > .5;
    rotonda = m.nodo(m.tramo(from)->hasta)->tipo == TipoNodo::Rotonda;
    control = giro ? inicio + entrada * (cruz(fin - inicio, salida) /
                                         cruz(entrada, salida))
                   : (inicio + fin) * .5;
    if (rotonda) {
      centro_ = n;
      radio_ = m.radioRotonda(m.tramo(from)->hasta);
      const double delta = .4363323129985824, pi = 3.141592653589793;
      angInicio_ = std::atan2(-entrada.y, -entrada.x) - delta;
      double end = std::atan2(salida.y, salida.x) + delta;
      while (end >= angInicio_)
        end -= 2 * pi;
      barrido_ = end - angInicio_;
      unionEntrada_ =
          centro_ +
          PuntoVial{std::cos(angInicio_), std::sin(angInicio_)} * radio_;
      unionSalida_ = centro_ + PuntoVial{std::cos(end), std::sin(end)} * radio_;
      PuntoVial tangentIn{std::sin(angInicio_), -std::cos(angInicio_)},
          tangentOut{std::sin(end), -std::cos(end)};
      c1_ = inicio + entrada * 70;
      c2_ = unionEntrada_ - tangentIn * 45;
      c3_ = unionSalida_ + tangentOut * 45;
      c4_ = fin - salida * 70;
      giro = true;
    } else if (!giro && std::abs(cruz(fin - inicio, entrada)) > .1) {
      cubic_ = true;
      c1_ = inicio + entrada * (radio * .8);
      c2_ = fin - salida * (radio * .8);
    }
    PuntoVial previous = inicio;
    for (size_t i = 1; i < distancias.size(); ++i) {
      auto p = punto(double(i) / (distancias.size() - 1));
      longitud += std::hypot(p.x - previous.x, p.y - previous.y);
      distancias[i] = longitud;
      previous = p;
    }
  }
  double parametro(double avance) const {
    auto d = std::clamp(avance, 0.0, 1.0) * longitud;
    auto it = std::lower_bound(distancias.begin() + 1, distancias.end(), d);
    size_t i = std::min(size_t(it - distancias.begin()), distancias.size() - 1);
    double delta = distancias[i] - distancias[i - 1];
    return (i - 1 + (delta > 0 ? (d - distancias[i - 1]) / delta : 0)) /
           (distancias.size() - 1);
  }
  PuntoVial punto(double t) const {
    if (rotonda) {
      if (t < .25)
        return bezier(inicio, c1_, c2_, unionEntrada_, t * 4);
      if (t > .75)
        return bezier(unionSalida_, c3_, c4_, fin, (t - .75) * 4);
      double a = angInicio_ + barrido_ * (t - .25) * 2;
      return centro_ + PuntoVial{std::cos(a), std::sin(a)} * radio_;
    }
    if (cubic_)
      return bezier(inicio, c1_, c2_, fin, t);
    return inicio * ((1 - t) * (1 - t)) + control * (2 * t * (1 - t)) +
           fin * (t * t);
  }
  double angulo(double t) const {
    PuntoVial v;
    if (rotonda) {
      if (t < .25)
        v = derivada(inicio, c1_, c2_, unionEntrada_, t * 4);
      else if (t > .75)
        v = derivada(unionSalida_, c3_, c4_, fin, (t - .75) * 4);
      else {
        double a = angInicio_ + barrido_ * (t - .25) * 2;
        v = {std::sin(a), -std::cos(a)};
      }
    } else if (cubic_)
      v = derivada(inicio, c1_, c2_, fin, t);
    else
      v = (control - inicio) * (1 - t) + (fin - control) * t;
    return std::atan2(v.y, v.x) * 180 / 3.141592653589793 + 90;
  }

private:
  bool cubic_ = false;
  PuntoVial centro_, unionEntrada_, unionSalida_, c1_, c2_, c3_, c4_;
  double radio_ = 0, angInicio_ = 0, barrido_ = 0;
  static PuntoVial bezier(PuntoVial a, PuntoVial b, PuntoVial c, PuntoVial d,
                          double t) {
    return a * ((1 - t) * (1 - t) * (1 - t)) + b * (3 * t * (1 - t) * (1 - t)) +
           c * (3 * t * t * (1 - t)) + d * (t * t * t);
  }
  static PuntoVial derivada(PuntoVial a, PuntoVial b, PuntoVial c, PuntoVial d,
                            double t) {
    return (b - a) * ((1 - t) * (1 - t)) + (c - b) * (2 * t * (1 - t)) +
           (d - c) * (t * t);
  }
  std::array<double, 257> distancias{};
};
