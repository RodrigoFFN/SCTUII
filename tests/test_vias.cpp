#include "CarrilContinuo.hpp"
#include "SimuladorRed.hpp"
#include <chrono>
#include <iostream>
#include <map>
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
int run(MapaVial m, int count, int expectedTurns = -1, bool onlyEO = false,
        bool congested = false) {
  CHECK(m.validar().empty());
  ConfiguracionSimulacion c;
  c.vehiculosPorEje = count;
  c.intervaloLlegadaMs = 10;
  c.tiempoCruceMs = 80;
  c.duracionVerdeMs = 180;
  c.duracionTodoRojoMs = 30;
  c.mostrarConsola = false;
  SimuladorRed sim(m, c);
  std::thread worker([&] { sim.ejecutar(); });
  auto start = Clock::now();
  bool safe = true, finite = true, turnSeen = false;
  int samples = 0, maxCorner = 0;
  bool resumed = false;
  std::set<int> waitingInCurve;
  bool curvesOnly =
      std::none_of(m.nodos.begin(), m.nodos.end(),
                   [](const auto &n) { return n.tipo == TipoNodo::Cruce; });
  while (sim.instantanea().ejecutando &&
         Clock::now() - start < std::chrono::seconds(7)) {
    auto s = sim.instantanea();
    ++samples;
    std::map<int, int> inCurve;
    for (const auto &v : s.vehiculos)
      if (v.visible && v.cruce && m.nodo(v.cruce)->tipo == TipoNodo::Curva) {
        maxCorner = std::max(maxCorner, ++inCurve[v.cruce]);
        if (v.etapa == 2)
          waitingInCurve.insert(v.id);
        else if (waitingInCurve.count(v.id))
          resumed = true;
      }
    for (size_t i = 0; i < s.vehiculos.size(); ++i) {
      const auto &a = s.vehiculos[i];
      if (!a.visible)
        continue;
      finite &=
          std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.angulo);
      turnSeen |= std::abs(std::remainder(a.angulo, 90.0)) > 1;
      for (size_t j = i + 1; j < s.vehiculos.size(); ++j)
        if (s.vehiculos[j].visible && overlaps(a, s.vehiculos[j]))
          safe = false;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  bool timeout = sim.instantanea().ejecutando;
  if (timeout)
    sim.solicitarDetencion();
  worker.join();
  auto s = sim.instantanea();
  CHECK(!timeout);
  CHECK(safe);
  CHECK(finite);
  CHECK(samples > 10);
  CHECK(turnSeen);
  if (curvesOnly) {
    CHECK(maxCorner >= 2);
    CHECK(waitingInCurve.empty());
    CHECK(s.resumen.esperaNSms + s.resumen.esperaEOms == 0);
  }
  if (congested) {
    CHECK(!waitingInCurve.empty());
    CHECK(resumed);
    CHECK(maxCorner >= 2);
  }
  CHECK(s.resumen.totalGenerados() == count * m.entradas());
  CHECK(s.resumen.totalAtendidos() == s.previstos);
  CHECK(s.resumen.generadosNS == s.resumen.atendidosNS);
  CHECK(s.resumen.generadosEO == s.resumen.atendidosEO);
  CHECK(s.giros > 0);
  if (expectedTurns >= 0)
    CHECK(s.giros == expectedTurns);
  std::map<int, int> reserves;
  std::map<int, std::set<int>> curves;
  std::set<int> exits;
  int counted = 0;
  for (const auto &e : s.eventos) {
    if (e.tipo == "cruce") {
      CHECK(reserves[e.interseccionId] == 0);
      reserves[e.interseccionId] = e.vehiculoId;
    }
    if (e.tipo == "paso") {
      CHECK(reserves[e.interseccionId] == e.vehiculoId);
      reserves[e.interseccionId] = 0;
    }
    if (e.tipo == "curva")
      CHECK(curves[e.interseccionId].insert(e.vehiculoId).second);
    if (e.tipo == "fin_curva")
      CHECK(curves[e.interseccionId].erase(e.vehiculoId) == 1);
    if (e.tipo == "giro")
      ++counted;
    if (e.tipo == "salida")
      CHECK(exits.insert(e.vehiculoId).second);
    if (onlyEO && e.tipo == "fase" &&
        e.descripcion.find("VERDE") != std::string::npos)
      CHECK(e.eje == Eje::EsteOeste);
  }
  for (const auto &entry : curves)
    CHECK(entry.second.empty());
  CHECK(counted == s.giros);
  CHECK(int(exits.size()) == s.previstos);
  for (auto [id, occupied] : reserves)
    CHECK(occupied == 0);
  if (curvesOnly)
    CHECK(s.cruces == 0);
  return 0;
}
int main() {
  for (auto in :
       {PuntoVial{1, 0}, PuntoVial{0, 1}, PuntoVial{-1, 0}, PuntoVial{0, -1}})
    for (int turn : {-1, 1}) {
      PuntoVial out{-in.y * turn, in.x * turn};
      MapaVial m;
      m.columnas = 14;
      m.filas = 14;
      m.nodos = {{1, int(6 - in.x * 4), int(6 - in.y * 4), TipoNodo::Entrada},
                 {2, 6, 6, TipoNodo::Curva},
                 {3, int(6 + out.x * 4), int(6 + out.y * 4), TipoNodo::Salida}};
      m.tramos = {{1, 1, 2}, {2, 2, 3}};
      CHECK(m.validar().empty());
      CHECK(m.ruta(1) == std::vector<int>({1, 2}));
      for (double half : {20., 23.}) {
        TrayectoriaVial curve(m, 1, 2, half);
        CHECK(curve.giro);
        CHECK(curve.longitud > 60);
        auto first = curve.punto(curve.parametro(0)),
             last = curve.punto(curve.parametro(1));
        CHECK(std::hypot(first.x - curve.inicio.x, first.y - curve.inicio.y) <
              1e-8);
        CHECK(std::hypot(last.x - curve.fin.x, last.y - curve.fin.y) < 1e-8);
        CHECK(std::abs(std::remainder(
                  curve.angulo(0) -
                      (std::atan2(in.y, in.x) * 180 / 3.141592653589793 + 90),
                  360)) < 1e-8);
        CHECK(std::abs(std::remainder(
                  curve.angulo(1) -
                      (std::atan2(out.y, out.x) * 180 / 3.141592653589793 + 90),
                  360)) < 1e-8);
        auto previous = first;
        for (int i = 1; i <= 100; ++i) {
          auto p = curve.punto(curve.parametro(i / 100.));
          double d = std::hypot(p.x - previous.x, p.y - previous.y);
          CHECK(std::abs(d - curve.longitud / 100) < .01);
          previous = p;
        }
      }
      CHECK(run(m, 6, 6) == 0);
    }
  auto tee = MapaVial::ejemploVia(false);
  CHECK(run(tee, 6, 6) == 0);
  // Una entrada E–O y dos salidas: no esperar una fase N–S inexistente.
  std::swap(tee.tramos[2].desde, tee.tramos[2].hasta);
  tee.nodos[3].tipo = TipoNodo::Salida;
  CHECK(tee.rutas(2).size() == 2);
  CHECK(run(tee, 6, 3, true) == 0);
  auto grid = MapaVial::ejemplo(4);
  grid.variarDestinos = true;
  for (const auto &n : grid.nodos)
    if (n.tipo == TipoNodo::Entrada) {
      auto routes = grid.rutas(n.id);
      CHECK(routes.size() >= 2);
      for (auto path : routes) {
        std::set<int> nodes{n.id};
        for (int id : path)
          CHECK(nodes.insert(grid.tramo(id)->hasta).second);
      }
    }
  CHECK(run(grid, 6) == 0);
  // Dos curvas consecutivas antes de un semáforo en rojo: la cola debe
  // propagarse hacia atrás, también dentro de la curva, y reanudar después.
  MapaVial queued;
  queued.columnas = 14;
  queued.filas = 16;
  queued.nodos = {{1, 1, 10, TipoNodo::Entrada}, {2, 4, 10, TipoNodo::Curva},
                  {3, 4, 7, TipoNodo::Curva},    {4, 7, 7, TipoNodo::Cruce},
                  {5, 10, 7, TipoNodo::Salida},  {6, 7, 1, TipoNodo::Entrada},
                  {7, 7, 13, TipoNodo::Salida}};
  queued.tramos = {{1, 1, 2}, {2, 2, 3}, {3, 3, 4},
                   {4, 4, 5}, {5, 6, 4}, {6, 4, 7}};
  queued.nodos[3].semaforos = {true, 1400, 1400, 30, 1000, false, false};
  CHECK(run(queued, 12, 24, false, true) == 0);
  // El orden de almacenamiento no impone un orden de circulación.
  std::reverse(queued.tramos.begin(), queued.tramos.end());
  CHECK(run(queued, 12, 24, false, true) == 0);
  // Detener con varios vehículos dentro de una curva sigue siendo inmediato.
  auto cancelMap = MapaVial::ejemploVia(true);
  ConfiguracionSimulacion config;
  config.vehiculosPorEje = 12;
  config.intervaloLlegadaMs = 10;
  config.tiempoCruceMs = 180;
  config.mostrarConsola = false;
  SimuladorRed cancel(cancelMap, config);
  std::thread worker([&] { cancel.ejecutar(); });
  auto start = Clock::now();
  bool multiple = false;
  while (Clock::now() - start < std::chrono::seconds(3) &&
         cancel.instantanea().ejecutando) {
    int active = 0;
    for (const auto &v : cancel.instantanea().vehiculos)
      active += v.visible && v.cruce == 2;
    if (active >= 2) {
      multiple = true;
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  auto stopping = Clock::now();
  cancel.solicitarDetencion();
  worker.join();
  CHECK(multiple);
  CHECK(Clock::now() - stopping < std::chrono::milliseconds(200));
  CHECK(cancel.instantanea().detenido);
  CHECK(cancel.instantanea().resumen.totalAtendidos() <
        cancel.instantanea().previstos);
  for (const auto &n : cancel.instantanea().intersecciones)
    CHECK(!n.ocupado);
  auto invalid = MapaVial::ejemploVia(true);
  invalid.nodos[2].fila = 7;
  CHECK(!invalid.validar().empty());
  std::cout << "Curvas en ocho orientaciones, rutas, T, giros, reservas y "
               "flujo continuo, colas y cuerpos sin solapamiento: OK\n";
}
