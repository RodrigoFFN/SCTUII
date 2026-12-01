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

int geometry() {
  auto graph = MapaVial::ejemploDoble().dirigida();
  ConflictosCruce conflicts(graph);
  CHECK(conflicts.compatibles(1, 2, -2, -1));
  CHECK(conflicts.compatibles(1, 4, -2, -3));
  CHECK(!conflicts.compatibles(1, -3, -2, -1));
  CHECK(!conflicts.compatibles(1, 2, 3, 4));
  CHECK(!conflicts.compatibles(1, 2, 1, 4));
  CHECK(!conflicts.compatibles(1, 2, 3, 2));
  std::vector<std::pair<int, int>> moves;
  for (auto a : graph.tramos)
    if (a.hasta == 1)
      for (auto b : graph.tramos)
        if (b.desde == 1 && b.hasta != a.desde)
          moves.push_back({a.id, b.id});
  int accepted = 0;
  for (auto a : moves)
    for (auto b : moves) {
      bool allowed =
          conflicts.compatibles(a.first, a.second, b.first, b.second);
      CHECK(allowed ==
            conflicts.compatibles(b.first, b.second, a.first, a.second));
      if (!allowed)
        continue;
      ++accepted;
      for (bool busA : {false, true})
        for (bool busB : {false, true}) {
          TrayectoriaVial ta(graph, a.first, a.second, busA ? 23 : 20),
              tb(graph, b.first, b.second, busB ? 23 : 20);
          for (int i = 0; i <= 100; ++i)
            for (int j = 0; j <= 100; ++j) {
              auto p = ta.punto(i / 100.), q = tb.punto(j / 100.);
              VehiculoRed va, vb;
              va.bus = busA;
              vb.bus = busB;
              va.x = p.x;
              va.y = p.y;
              vb.x = q.x;
              vb.y = q.y;
              va.angulo = ta.angulo(i / 100.);
              vb.angulo = tb.angulo(j / 100.);
              CHECK(!overlaps(va, vb));
            }
        }
    }
  CHECK(accepted >= 8);
  return 0;
}
int scenario(bool varied) {
  auto map = MapaVial::ejemploDoble();
  map.variarDestinos = varied;
  map.nodos[0].semaforos = {
      true, varied ? 1200 : 100, varied ? 1200 : 100, 20, 400, true, false};
  ConfiguracionSimulacion config;
  config.vehiculosPorEje = varied ? 6 : 2;
  config.intervaloLlegadaMs = 10;
  config.tiempoCruceMs = 200;
  config.mostrarConsola = false;
  SimuladorRed sim(map, config);
  std::thread worker([&] { sim.ejecutar(); });
  bool safe = true, parallel = false, clearing = false, priority = false,
       red = false, queue = false;
  auto begin = Clock::now();
  while (sim.instantanea().ejecutando &&
         Clock::now() - begin < std::chrono::seconds(14)) {
    auto s = sim.instantanea();
    int active = 0;
    for (size_t i = 0; i < s.vehiculos.size(); ++i) {
      auto &a = s.vehiculos[i];
      if (!a.visible)
        continue;
      active += a.cruce == 1 && a.etapa == 3;
      priority |= a.motivo == MotivoEspera::Prioridad;
      red |= a.motivo == MotivoEspera::Semaforo;
      queue |= a.motivo == MotivoEspera::Cola;
      safe &= a.ruta.size() == 2 && a.origen != a.destino;
      for (size_t j = i + 1; j < s.vehiculos.size(); ++j)
        if (s.vehiculos[j].visible)
          safe &= !overlaps(a, s.vehiculos[j]);
    }
    const auto &c = s.intersecciones.front();
    safe &= active == c.activos && c.ocupado == (active > 0);
    parallel |= active >= 2;
    clearing |= active && c.fase % 2 == 0;
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  bool timeout = sim.instantanea().ejecutando;
  if (timeout)
    sim.solicitarDetencion();
  worker.join();
  auto s = sim.instantanea();
  CHECK(!timeout);
  CHECK(safe);
  CHECK(parallel);
  CHECK(red);
  CHECK(queue);
  CHECK(s.resumen.totalAtendidos() == s.previstos);
  if (varied)
    CHECK(priority);
  else
    CHECK(clearing);
  std::set<int> reserved;
  int phase = 0;
  for (auto e : s.eventos) {
    if (e.tipo == "fase") {
      bool green = e.descripcion.find("VERDE") != std::string::npos;
      if (green)
        CHECK(reserved.empty());
      phase = green ? (e.eje == Eje::NorteSur ? 1 : 3) : 0;
    }
    if (e.tipo == "cruce") {
      CHECK(phase == (e.eje == Eje::NorteSur ? 1 : 3));
      CHECK(reserved.insert(e.vehiculoId).second);
    }
    if (e.tipo == "paso")
      CHECK(reserved.erase(e.vehiculoId) == 1);
  }
  CHECK(reserved.empty());
  return 0;
}
int blocked() {
  auto map = MapaVial::ejemplo(2);
  map.nodos[0].semaforos = {true, 10000, 10000, 20, 0, false, false};
  map.nodos[1].semaforos = {true, 10000, 10000, 20, 5000, false, false};
  ConfiguracionSimulacion config;
  config.vehiculosPorEje = 15;
  config.intervaloLlegadaMs = 10;
  config.tiempoCruceMs = 100;
  config.mostrarConsola = false;
  SimuladorRed sim(map, config);
  std::thread worker([&] { sim.ejecutar(); });
  auto start = Clock::now();
  bool blocked = false;
  while (sim.instantanea().ejecutando &&
         Clock::now() - start < std::chrono::seconds(4)) {
    for (auto v : sim.instantanea().vehiculos)
      blocked |= v.motivo == MotivoEspera::SalidaBloqueada;
    if (blocked)
      break;
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  start = Clock::now();
  sim.solicitarDetencion();
  worker.join();
  CHECK(Clock::now() - start < std::chrono::milliseconds(200));
  CHECK(blocked);
  for (auto c : sim.instantanea().intersecciones)
    CHECK(!c.ocupado && c.activos == 0 && c.fase == 0);
  return 0;
}
int main() {
  CHECK(geometry() == 0);
  CHECK(scenario(false) == 0);
  CHECK(scenario(true) == 0);
  CHECK(blocked() == 0);
  std::cout << "Cruces simultáneos, separación, prioridad, despeje, motivos y "
               "cancelación: OK\n";
}
