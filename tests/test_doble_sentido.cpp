#include "GeometriaVial.hpp"
#include "MovimientosCruce.hpp"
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

int run(MapaVial map, int count, bool expectOpposite) {
  auto errors = map.validar();
  for (auto &e : errors)
    std::cerr << e << '\n';
  CHECK(errors.empty());
  auto graph = map.dirigida();
  for (auto &n : map.nodos)
    if (admiteEntrada(n.tipo)) {
      auto routes = map.rutas(n.id);
      CHECK(!routes.empty());
      for (auto &path : routes) {
        int current = n.id;
        std::set<int> visited{current};
        for (int lane : path) {
          auto r = graph.tramo(lane);
          CHECK(r && r->desde == current);
          current = r->hasta;
          CHECK(visited.insert(current).second);
        }
        CHECK(current != n.id && admiteSalida(map.nodo(current)->tipo));
      }
    }
  ConfiguracionSimulacion c;
  c.vehiculosPorEje = count;
  c.intervaloLlegadaMs = 10;
  c.tiempoCruceMs = 100;
  c.duracionVerdeMs = 300;
  c.duracionTodoRojoMs = 30;
  c.mostrarConsola = false;
  SimuladorRed sim(map, c);
  std::thread worker([&] { sim.ejecutar(); });
  bool safe = true, opposite = false;
  int samples = 0;
  auto start = Clock::now();
  while (sim.instantanea().ejecutando &&
         Clock::now() - start < std::chrono::seconds(12)) {
    auto s = sim.instantanea();
    ++samples;
    for (size_t i = 0; i < s.vehiculos.size(); ++i) {
      auto &a = s.vehiculos[i];
      if (!a.visible)
        continue;
      safe &= a.tramo == std::abs(a.carril) && graph.tramo(a.carril);
      for (size_t j = i + 1; j < s.vehiculos.size(); ++j) {
        auto &b = s.vehiculos[j];
        if (!b.visible)
          continue;
        if (overlaps(a, b)) {
          safe = false;
        }
        opposite |= a.carril == -b.carril;
      }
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
  CHECK(samples > 10);
  if (expectOpposite)
    CHECK(opposite);
  CHECK(s.resumen.totalAtendidos() == count * map.entradas());
  CHECK(s.resumen.totalGenerados() == s.resumen.totalAtendidos());
  CHECK(s.resumen.generadosNS == s.resumen.atendidosNS);
  CHECK(s.resumen.generadosEO == s.resumen.atendidosEO);
  std::map<int, int> origin;
  std::map<int, std::map<int, std::pair<int, int>>> reservation;
  ConflictosCruce conflicts(graph);
  auto movement = [&](int id, int road) {
    for (const auto &v : s.vehiculos)
      if (v.id == id)
        for (size_t i = 0; i + 1 < v.ruta.size(); ++i)
          if (v.ruta[i] == road)
            return std::make_pair(road, v.ruta[i + 1]);
    return std::make_pair(0, 0);
  };
  std::set<int> completed;
  for (const auto &e : s.eventos) {
    CHECK(e.tramoId == std::abs(e.carrilId));
    if (e.tipo == "llegada")
      origin[e.vehiculoId] = graph.tramo(e.carrilId)->desde;
    if (e.tipo == "cruce") {
      auto m = movement(e.vehiculoId, e.carrilId);
      CHECK(m.first && m.second);
      for (auto active : reservation[e.interseccionId])
        CHECK(conflicts.compatibles(m.first, m.second, active.second.first,
                                    active.second.second));
      CHECK(reservation[e.interseccionId].emplace(e.vehiculoId, m).second);
    }
    if (e.tipo == "paso") {
      CHECK(reservation[e.interseccionId].erase(e.vehiculoId) == 1);
    }
    if (e.tipo == "salida") {
      CHECK(completed.insert(e.vehiculoId).second);
      CHECK(graph.tramo(e.carrilId)->hasta != origin[e.vehiculoId]);
    }
  }
  CHECK(int(completed.size()) == s.previstos);
  return 0;
}
int main() {
  MapaVial straight;
  straight.nodos = {{1, 1, 4, TipoNodo::Acceso}, {2, 13, 4, TipoNodo::Acceso}};
  straight.tramos = {{1, 1, 2, true}};
  CHECK(straight.entradas() == 2);
  CHECK(straight.ruta(1) == std::vector<int>{1});
  CHECK(straight.ruta(2) == std::vector<int>{-1});
  CHECK(run(straight, 6, true) == 0);
  for (auto in :
       {PuntoVial{1, 0}, PuntoVial{0, 1}, PuntoVial{-1, 0}, PuntoVial{0, -1}})
    for (int turn : {-1, 1}) {
      PuntoVial out{-in.y * turn, in.x * turn};
      MapaVial curve;
      curve.columnas = 14;
      curve.filas = 14;
      curve.nodos = {
          {1, int(6 - in.x * 4), int(6 - in.y * 4), TipoNodo::Acceso},
          {2, 6, 6, TipoNodo::Curva},
          {3, int(6 + out.x * 4), int(6 + out.y * 4), TipoNodo::Acceso}};
      curve.tramos = {{1, 1, 2, true}, {2, 2, 3, true}};
      CHECK(run(curve, 6, true) == 0);
      auto bad = curve;
      bad.tramos[1].dobleSentido = false;
      CHECK(!bad.validar().empty());
    }
  CHECK(run(MapaVial::ejemploDoble(), 6, true) == 0);
  auto tee = MapaVial::ejemploVia(false);
  for (auto &r : tee.tramos)
    r.dobleSentido = true;
  for (auto &n : tee.nodos)
    if (esTerminal(n.tipo))
      n.tipo = TipoNodo::Acceso;
  CHECK(run(tee, 6, true) == 0);
  // Mezcla de una calle de doble sentido con la vertical de sentido único.
  auto mixed = MapaVial::ejemplo(1);
  mixed.variarDestinos = true;
  for (auto &r : mixed.tramos)
    if (mixed.nodo(r.desde)->fila == mixed.nodo(r.hasta)->fila) {
      r.dobleSentido = true;
      for (auto &n : mixed.nodos)
        if (esTerminal(n.tipo) && (n.id == r.desde || n.id == r.hasta))
          n.tipo = TipoNodo::Acceso;
    }
  CHECK(run(mixed, 6, true) == 0);
  auto grid = MapaVial::ejemplo(4);
  grid.variarDestinos = true;
  for (auto &r : grid.tramos)
    r.dobleSentido = true;
  for (auto &n : grid.nodos)
    if (esTerminal(n.tipo))
      n.tipo = TipoNodo::Acceso;
  CHECK(grid.entradas() == 8);
  CHECK(run(grid, 2, true) == 0);
  std::cout << "Carriles de ida/vuelta, curvas, T, cruces, rutas sin U, "
               "métricas y separación: OK\n";
}
