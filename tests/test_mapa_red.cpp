#include "MapaVial.hpp"
#include "SimuladorRed.hpp"
#include <chrono>
#include <cmath>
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
int main() {
  for (int n : {1, 2, 4}) {
    auto m = MapaVial::ejemplo(n);
    CHECK(m.validar().empty());
    for (const auto &node : m.nodos)
      if (node.tipo == TipoNodo::Entrada)
        CHECK(!m.ruta(node.id).empty());
  }
  auto m = MapaVial::ejemplo(2);
  auto bad = m;
  bad.tramos.pop_back();
  CHECK(!bad.validar().empty());
  bad = m;
  bad.tramos.push_back(bad.tramos[0]);
  CHECK(!bad.erroresEstructura().empty());
  bad = m;
  bad.tramos[0].hasta = 999;
  CHECK(!bad.erroresEstructura().empty());
  bad = m;
  bad.nodos[0].columna++;
  CHECK(!bad.validar().empty());
  bad = m;
  bad.nodos[0].columna = bad.columnas;
  CHECK(!bad.erroresEstructura().empty());
  // Una calle que atraviesa otro cruce sin dividirse debe ser rechazada.
  bad = m;
  bad.tramos[0].hasta = bad.tramos[1].hasta;
  CHECK(!bad.validar().empty());
  // La red debe funcionar también hacia el norte y el oeste.
  for (bool reverse : {false, true}) {
    auto map = MapaVial::ejemplo(4);
    if (reverse)
      for (auto &n : map.nodos) {
        n.columna = map.columnas - 1 - n.columna;
        n.fila = map.filas - 1 - n.fila;
      }
    CHECK(map.validar().empty());
    ConfiguracionSimulacion c;
    c.vehiculosPorEje = 4;
    c.intervaloLlegadaMs = 10;
    c.tiempoCruceMs = 70;
    c.duracionVerdeMs = 180;
    c.duracionTodoRojoMs = 30;
    c.adaptativo = reverse;
    c.mostrarConsola = false;
    SimuladorRed sim(map, c);
    std::thread worker([&] { sim.ejecutar(); });
    bool simultaneous = false, positions = true, gaps = true;
    auto start = std::chrono::steady_clock::now();
    while (sim.instantanea().ejecutando &&
           std::chrono::steady_clock::now() - start < std::chrono::seconds(8)) {
      auto s = sim.instantanea();
      int occupied = 0;
      for (const auto &j : s.intersecciones)
        occupied += j.ocupado;
      simultaneous |= occupied > 1;
      for (const auto &v : s.vehiculos)
        positions &= std::isfinite(v.x) && std::isfinite(v.y) && v.x >= 0 &&
                     v.x <= map.columnas * 80 && v.y >= 0 &&
                     v.y <= map.filas * 80;
      for (size_t i = 0; i < s.vehiculos.size(); ++i)
        for (size_t j = i + 1; j < s.vehiculos.size(); ++j) {
          auto a = s.vehiculos[i], b = s.vehiculos[j];
          if (a.visible && b.visible && a.tramo == b.tramo) {
            double distance = std::hypot(a.x - b.x, a.y - b.y);
            gaps &=
                distance + 0.01 >= (a.bus ? 23 : 20) + (b.bus ? 23 : 20) + 8;
          }
        }
      std::this_thread::sleep_for(std::chrono::milliseconds(3));
    }
    bool timedOut = sim.instantanea().ejecutando;
    if (timedOut)
      sim.solicitarDetencion();
    worker.join();
    auto s = sim.instantanea();
    CHECK(!timedOut);
    CHECK(simultaneous);
    CHECK(positions);
    CHECK(gaps);
    CHECK(!s.detenido);
    CHECK(s.resumen.totalGenerados() == 16);
    CHECK(s.resumen.totalAtendidos() == 16);
    CHECK(s.cruces == 32);
    std::map<int, int> reservations, passes;
    std::set<int> exits;
    for (const auto &e : s.eventos) {
      if (e.tipo == "cruce") {
        CHECK(reservations[e.interseccionId] == 0);
        reservations[e.interseccionId] = e.vehiculoId;
      }
      if (e.tipo == "paso") {
        CHECK(reservations[e.interseccionId] == e.vehiculoId);
        reservations[e.interseccionId] = 0;
        ++passes[e.vehiculoId];
      }
      if (e.tipo == "salida") {
        CHECK(exits.insert(e.vehiculoId).second);
        CHECK(passes[e.vehiculoId] == 2);
      }
    }
    CHECK(exits.size() == 16);
    for (const auto &v : s.vehiculos) {
      CHECK(v.etapa == 4 && !v.visible);
      CHECK(v.bus == (v.id % 3 == 0));
    }
  }
  ConfiguracionSimulacion c;
  c.vehiculosPorEje = 30;
  c.mostrarConsola = false;
  SimuladorRed sim(m, c);
  std::thread worker([&] { sim.ejecutar(); });
  std::this_thread::sleep_for(std::chrono::milliseconds(40));
  auto start = std::chrono::steady_clock::now();
  sim.solicitarDetencion();
  worker.join();
  CHECK(std::chrono::steady_clock::now() - start <
        std::chrono::milliseconds(200));
  CHECK(sim.instantanea().detenido);
  CHECK(sim.instantanea().resumen.totalAtendidos() == 0);
  bool rejected = false;
  try {
    SimuladorRed invalid(bad, c);
  } catch (const std::invalid_argument &) {
    rejected = true;
  }
  CHECK(rejected);
  std::cout << "Mapas, recorridos, reservas, separación de vehículos y "
               "cancelación: OK\n";
}
