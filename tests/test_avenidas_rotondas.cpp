#include "GeometriaVial.hpp"
#include "SimuladorRed.hpp"
#include <chrono>
#include <iostream>
#include <set>
#include <thread>
#define CHECK(e)                                                               \
  do {                                                                         \
    if (!(e)) {                                                                \
      std::cerr << "Fallo: " #e << " línea " << __LINE__ << '\n';              \
      return 1;                                                                \
    }                                                                          \
  } while (false)
using Clock = std::chrono::steady_clock;
bool overlaps(const VehiculoRed &a, const VehiculoRed &b) {
  auto axis = [](double degrees) {
    double r = (degrees - 90) * 3.141592653589793 / 180;
    return PuntoVial{std::cos(r), std::sin(r)};
  };
  auto u = axis(a.angulo), v = axis(b.angulo), un = PuntoVial{-u.y, u.x},
       vn = PuntoVial{-v.y, v.x};
  PuntoVial delta{a.x - b.x, a.y - b.y};
  for (auto n : {u, un, v, vn}) {
    double ra = (a.bus ? 23 : 20) * std::abs(producto(n, u)) +
                (a.bus ? 13 : 11.5) * std::abs(producto(n, un));
    double rb = (b.bus ? 23 : 20) * std::abs(producto(n, v)) +
                (b.bus ? 13 : 11.5) * std::abs(producto(n, vn));
    if (std::abs(producto(n, delta)) >= ra + rb - .01)
      return false;
  }
  return true;
}

int run(MapaVial map, int count, bool round = false) {
  auto errors = map.validar();
  for (auto e : errors)
    std::cerr << e << '\n';
  CHECK(errors.empty());
  auto graph = map.carrilesDirigidos();
  ConfiguracionSimulacion c;
  c.vehiculosPorEje = count;
  c.intervaloLlegadaMs = 10;
  c.tiempoCruceMs = 100;
  c.duracionVerdeMs = 900;
  c.duracionTodoRojoMs = 40;
  c.mostrarConsola = false;
  SimuladorRed sim(map, c);
  std::thread worker([&] { sim.ejecutar(); });
  auto start = Clock::now();
  bool safe = true, yield = false, island = true;
  int maximum = 0;
  std::set<int> lanes;
  while (sim.instantanea().ejecutando &&
         Clock::now() - start < std::chrono::seconds(15)) {
    auto snap = sim.instantanea();
    for (auto n : snap.intersecciones)
      maximum = std::max(maximum, n.activos);
    for (size_t i = 0; i < snap.vehiculos.size(); ++i) {
      auto &v = snap.vehiculos[i];
      if (!v.visible)
        continue;
      lanes.insert(v.numeroCarril);
      yield |= v.motivo == MotivoEspera::CederRotonda;
      auto road = graph.tramo(v.carril);
      safe &= road && road->calleOriginal == v.tramo &&
              road->indiceCarril + 1 == v.numeroCarril;
      if (v.enRotonda) {
        auto center = centro(*map.nodo(v.cruce)),
             delta = center - PuntoVial{v.x, v.y};
        double a = (v.angulo - 90) * 3.141592653589793 / 180;
        PuntoVial u{std::cos(a), std::sin(a)}, n{-u.y, u.x};
        double x = std::max(0.,
                            std::abs(producto(delta, u)) - (v.bus ? 23 : 20)),
               y = std::max(0.,
                            std::abs(producto(delta, n)) - (v.bus ? 13 : 11.5));
        island &= std::hypot(x, y) > map.radioRotonda(v.cruce) - 35;
      }
      for (size_t j = i + 1; j < snap.vehiculos.size(); ++j)
        if (snap.vehiculos[j].visible && overlaps(v, snap.vehiculos[j])) {
          if (safe)
            std::cerr << "Solapamiento " << v.id << "/" << snap.vehiculos[j].id
                      << " en " << map.nombre << " t=" << snap.tiempoMs
                      << " carriles " << v.carril << "/"
                      << snap.vehiculos[j].carril << " etapas " << v.etapa
                      << "/" << snap.vehiculos[j].etapa << '\n';
          safe = false;
        }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  bool timeout = sim.instantanea().ejecutando;
  if (timeout)
    sim.solicitarDetencion();
  worker.join();
  auto snap = sim.instantanea();
  std::cout << map.nombre << ": " << snap.resumen.totalAtendidos() << "/"
            << snap.previstos << ", simultáneos=" << maximum
            << ", carriles=" << lanes.size() << ", ceder=" << yield << '\n';
  CHECK(!timeout);
  CHECK(safe);
  CHECK(island);
  CHECK(snap.resumen.totalAtendidos() == snap.previstos);
  CHECK(lanes.size() == size_t(map.tramos.front().carriles));
  if (round) {
    CHECK(maximum >= 2);
    CHECK(yield);
    for (auto e : snap.eventos)
      CHECK(e.tipo != "fase");
  }
  return 0;
}
int main() {
  for (int count : {2, 3})
    for (bool varied : {false, true}) {
      auto m = MapaVial::ejemploAvenida(false);
      for (auto &r : m.tramos)
        r.carriles = count;
      m.variarDestinos = varied;
      CHECK(run(m, 9) == 0);
    }
  for (int count : {1, 2, 3}) {
    auto m = MapaVial::ejemploAvenida(true);
    for (auto &r : m.tramos)
      r.carriles = count;
    CHECK(run(m, 6, true) == 0);
  }
  for (auto in :
       {PuntoVial{1, 0}, PuntoVial{0, 1}, PuntoVial{-1, 0}, PuntoVial{0, -1}})
    for (int turn : {-1, 1}) {
      PuntoVial out{-in.y * turn, in.x * turn};
      MapaVial m;
      m.nombre = "Curva de avenida";
      m.columnas = m.filas = 14;
      m.nodos = {{1, int(6 - in.x * 4), int(6 - in.y * 4), TipoNodo::Acceso},
                 {2, 6, 6, TipoNodo::Curva},
                 {3, int(6 + out.x * 4), int(6 + out.y * 4), TipoNodo::Acceso}};
      m.tramos = {{1, 1, 2, true, 3}, {2, 2, 3, true, 3}};
      CHECK(run(m, 9) == 0);
    }
  for (bool round : {false, true}) {
    auto mixed = MapaVial::ejemploAvenida(round);
    mixed.nombre = "Vías de distinto ancho";
    mixed.tramos[1].carriles = 1;
    mixed.tramos[2].carriles = 2;
    CHECK(run(mixed, 9) == 0);
    auto one = MapaVial::ejemploAvenida(round);
    one.nombre = "Avenidas de un sentido";
    one.nodos[1].tipo = one.nodos[3].tipo = TipoNodo::Entrada;
    one.nodos[2].tipo = one.nodos[4].tipo = TipoNodo::Salida;
    for (auto &r : one.tramos) {
      r.dobleSentido = false;
      r.carriles = 3;
    }
    CHECK(run(one, 9) == 0);
  }
  MapaVial mixed;
  mixed.nombre = "Rotonda y cruce semaforizado";
  mixed.columnas = 28;
  mixed.filas = 20;
  mixed.variarDestinos = true;
  mixed.nodos = {{1, 7, 9, TipoNodo::Rotonda}, {2, 19, 9, TipoNodo::Cruce},
                 {3, 1, 9, TipoNodo::Acceso},  {4, 25, 9, TipoNodo::Acceso},
                 {5, 7, 2, TipoNodo::Acceso},  {6, 7, 16, TipoNodo::Acceso},
                 {7, 19, 2, TipoNodo::Acceso}, {8, 19, 16, TipoNodo::Acceso}};
  mixed.tramos = {{1, 3, 1, true, 2}, {2, 1, 2, true, 2}, {3, 2, 4, true, 2},
                  {4, 5, 1, true, 2}, {5, 1, 6, true, 2}, {6, 7, 2, true, 1},
                  {7, 2, 8, true, 1}};
  CHECK(run(mixed, 9) == 0);
  ConfiguracionSimulacion config;
  config.vehiculosPorEje = 10;
  config.intervaloLlegadaMs = 10;
  config.tiempoCruceMs = 500;
  config.mostrarConsola = false;
  SimuladorRed stopped(MapaVial::ejemploAvenida(true), config);
  std::thread worker([&] { stopped.ejecutar(); });
  auto start = Clock::now();
  bool entered = false;
  while (Clock::now() - start < std::chrono::seconds(3)) {
    auto snap = stopped.instantanea();
    if (snap.intersecciones[0].activos) {
      entered = true;
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  auto cancel = Clock::now();
  stopped.solicitarDetencion();
  worker.join();
  auto snap = stopped.instantanea();
  CHECK(entered);
  CHECK(Clock::now() - cancel < std::chrono::seconds(1));
  CHECK(snap.detenido);
  CHECK(snap.intersecciones[0].activos == 0);
  CHECK(!snap.intersecciones[0].ocupado);
  CHECK(snap.resumen.totalAtendidos() < snap.previstos);
  auto overlap = MapaVial::ejemploAvenida(false);
  overlap.nodos.push_back({6, 1, 11, TipoNodo::Acceso});
  overlap.nodos.push_back({7, 15, 11, TipoNodo::Acceso});
  overlap.tramos.push_back({5, 6, 7, true, 3});
  CHECK(!overlap.validar().empty());
  auto island = MapaVial::ejemploAvenida(true);
  island.nodos.push_back({6, 3, 1, TipoNodo::Acceso});
  island.nodos.push_back({7, 3, 15, TipoNodo::Acceso});
  island.tramos.push_back({5, 6, 7, true, 3});
  CHECK(!island.validar().empty());
  auto bad = MapaVial::ejemploDoble();
  bad.nodos[0].tipo = TipoNodo::Rotonda;
  CHECK(!bad.validar().empty());
  std::cout
      << "Avenidas, curvas paralelas, rotondas, prioridad y separación: OK\n";
}
