#include "GeometriaVial.hpp"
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
struct Run {
  SimuladorRed sim;
  std::thread worker;
  Run(MapaVial m, ConfiguracionSimulacion c)
      : sim(m, c,
            [] {
              ExperimentoVial e;
              e.cambiosCarril = false;
              return e;
            }()),
        worker([&] { sim.ejecutar(); }) {}
  ~Run() {
    sim.solicitarDetencion();
    if (worker.joinable())
      worker.join();
  }
};
MapaVial straight(int count = 3) {
  MapaVial m;
  m.nombre = "Incidentes en avenida";
  m.columnas = 18;
  m.filas = 12;
  m.nodos = {{1, 1, 6, TipoNodo::Acceso}, {2, 16, 6, TipoNodo::Acceso}};
  m.tramos = {{1, 1, 2, true, count}};
  return m;
}
ConfiguracionSimulacion config() {
  ConfiguracionSimulacion c;
  c.vehiculosPorEje = 24;
  c.intervaloLlegadaMs = 15;
  c.tiempoCruceMs = 180;
  c.duracionVerdeMs = 700;
  c.duracionTodoRojoMs = 40;
  c.mostrarConsola = false;
  return c;
}
bool safe(const InstantaneaRed &s) {
  for (size_t i = 0; i < s.vehiculos.size(); ++i)
    for (size_t j = i + 1; j < s.vehiculos.size(); ++j) {
      auto &a = s.vehiculos[i], &b = s.vehiculos[j];
      if (!a.visible || !b.visible)
        continue;
      auto axis = [](double d) {
        d = (d - 90) * 3.141592653589793 / 180;
        return PuntoVial{std::cos(d), std::sin(d)};
      };
      auto u = axis(a.angulo), v = axis(b.angulo), un = PuntoVial{-u.y, u.x},
           vn = PuntoVial{-v.y, v.x}, delta = PuntoVial{a.x - b.x, a.y - b.y};
      bool separate = false;
      for (auto n : {u, un, v, vn}) {
        double ra = (a.bus ? 23 : 20) * std::abs(producto(n, u)) +
                    (a.bus ? 13 : 11.5) * std::abs(producto(n, un));
        double rb = (b.bus ? 23 : 20) * std::abs(producto(n, v)) +
                    (b.bus ? 13 : 11.5) * std::abs(producto(n, vn));
        if (std::abs(producto(delta, n)) >= ra + rb - .01) {
          separate = true;
          break;
        }
      }
      if (!separate) {
        std::cerr << "Solapamiento " << a.id << "/" << b.id << '\n';
        return false;
      }
    }
  return true;
}
int scenario(bool all, bool reverse, bool automatic) {
  Run run(straight(), config());
  auto &sim = run.sim;
  auto start = Clock::now();
  int id = 0;
  VehiculoRed selected;
  std::map<int, double> upstream;
  bool stopped = false, others = false, queue = false;
  while (Clock::now() - start < std::chrono::seconds(8)) {
    auto s = sim.instantanea();
    CHECK(safe(s));
    if (!id)
      for (auto v : s.vehiculos)
        if (v.admiteIncidente && (v.carril < 0) == reverse &&
            v.numeroCarril == 1 && v.posicionTramo > 300 &&
            v.posicionTramo < 500) {
          id = sim.crearIncidente(v.id, all, automatic ? 1100 : 0);
          if (!id)
            continue;
          selected = v;
          auto actual = sim.instantanea();
          auto inc = actual.incidentes.front();
          for (auto q : actual.vehiculos)
            if (q.carril == selected.carril ||
                (all && (q.carril < 0) == reverse))
              if (q.posicionTramo + (q.bus ? 23 : 20) < inc.posicion)
                upstream[q.id] = q.posicionTramo;
          CHECK(!sim.crearIncidente(v.id, all, 0));
          CHECK(!sim.crearIncidente(9999, false, 0));
          CHECK(!sim.crearIncidente(v.id, false, -1));
          break;
        }
    if (id) {
      const auto inc = s.incidentes.empty()
                           ? sim.instantanea().incidentes.front()
                           : s.incidentes.front();
      if (inc.activo) {
        queue |= inc.colaMaxima >= 2;
        for (auto v : s.vehiculos) {
          if (v.id == selected.id && v.implicado) {
            CHECK(v.etapa == 2);
            CHECK(v.motivo == MotivoEspera::Incidente);
            CHECK(std::hypot(v.x - selected.x, v.y - selected.y) < 15);
            stopped = true;
          }
          if (upstream.count(v.id)) {
            CHECK(v.posicionTramo + (v.bus ? 23 : 20) <= inc.posicion + .1);
            CHECK(v.etapa != 4);
          }
          if (v.etapa == 4 && ((!all && v.carril != selected.carril) ||
                               (v.carril < 0) != reverse))
            others = true;
        }
        if (!automatic && s.tiempoMs - inc.inicioMs >= 1500) {
          CHECK(sim.resolverIncidente(id));
          CHECK(!sim.resolverIncidente(id));
        }
      }
    }
    if (!s.ejecutando)
      break;
    std::this_thread::sleep_for(std::chrono::milliseconds(3));
  }
  auto s = sim.instantanea();
  CHECK(id);
  CHECK(stopped);
  CHECK(queue);
  CHECK(others);
  CHECK(!s.ejecutando);
  CHECK(s.resumen.totalAtendidos() == s.previstos);
  CHECK(s.incidentes.size() == 1);
  auto inc = s.incidentes.front();
  CHECK(!inc.activo && !inc.cancelado);
  CHECK(inc.afectados >= 3);
  CHECK(inc.colaMaxima >= 2);
  CHECK(inc.finMs - inc.inicioMs >= 1100);
  int created = 0, resolved = 0;
  for (auto e : s.eventos)
    if (e.incidenteId == id) {
      created += e.tipo == "incidente";
      resolved += e.tipo == "incidente_resuelto";
      CHECK(e.tramoId == 1);
      CHECK(e.carrilId == selected.carril);
    }
  CHECK(created == 1 && resolved == 1);
  CHECK(!sim.crearIncidente(selected.id, false, 0));
  CHECK(!sim.resolverIncidente(id));
  std::cout << "Incidente " << (all ? "sentido" : "carril")
            << " reverso=" << reverse << " automático=" << automatic
            << ": afectados=" << inc.afectados << " cola=" << inc.colaMaxima
            << '\n';
  return 0;
}
int cancelAndIndependent() {
  Run run(straight(), config());
  auto &sim = run.sim;
  int first = 0, second = 0;
  auto start = Clock::now();
  while (Clock::now() - start < std::chrono::seconds(3)) {
    auto s = sim.instantanea();
    for (auto v : s.vehiculos)
      if (v.admiteIncidente && v.posicionTramo > 150) {
        if (!first && v.numeroCarril == 1 && v.carril > 0)
          first = sim.crearIncidente(v.id, false, 0);
        else if (first && !second && v.numeroCarril == 2 && v.carril > 0) {
          CHECK(!sim.crearIncidente(v.id, true, 0));
          second = sim.crearIncidente(v.id, false, 0);
        }
      }
    if (second)
      break;
    std::this_thread::sleep_for(std::chrono::milliseconds(3));
  }
  CHECK(first && second);
  CHECK(sim.resolverIncidente(first));
  auto s = sim.instantanea();
  CHECK(!s.incidentes[0].activo && s.incidentes[1].activo);
  auto now = Clock::now();
  sim.solicitarDetencion();
  run.worker.join();
  CHECK(Clock::now() - now < std::chrono::seconds(1));
  s = sim.instantanea();
  CHECK(s.detenido);
  CHECK(s.incidentes[1].cancelado);
  CHECK(!s.incidentes[1].activo);
  CHECK(s.resumen.totalAtendidos() < s.previstos);
  for (auto v : s.vehiculos)
    CHECK(!v.admiteIncidente && !v.implicado && !v.incidente);
  return 0;
}
int networkScenario(bool round) {
  auto m = round ? MapaVial::ejemploAvenida(true) : MapaVial{};
  if (!round) {
    m.nombre = "Cola tras una curva";
    m.columnas = m.filas = 18;
    m.nodos = {{1, 1, 12, TipoNodo::Acceso},
               {2, 12, 12, TipoNodo::Curva},
               {3, 12, 1, TipoNodo::Acceso}};
    m.tramos = {{1, 1, 2, true, 3}, {2, 2, 3, true, 3}};
  }
  auto c = config();
  c.vehiculosPorEje = 12;
  Run run(m, c);
  auto &sim = run.sim;
  int incident = 0;
  bool rejected = false, queue = false;
  auto start = Clock::now();
  while (Clock::now() - start < std::chrono::seconds(14)) {
    auto s = sim.instantanea();
    CHECK(safe(s));
    for (auto v : s.vehiculos) {
      if (!rejected && v.cruce) {
        // Los incidentes dentro de nodos se prueban en test_experimentos.
        rejected = true;
      }
      if (!incident && v.admiteIncidente && !v.cruce && v.tramo == 2 &&
          v.carril > 0 && v.posicionTramo > m.radioNodo(m.tramo(2)->desde) + 65)
        incident = sim.crearIncidente(v.id, true, 1400);
    }
    if (!s.incidentes.empty())
      queue |= s.incidentes.front().colaMaxima > 0;
    if (!s.ejecutando)
      break;
    std::this_thread::sleep_for(std::chrono::milliseconds(3));
  }
  auto s = sim.instantanea();
  CHECK(incident);
  CHECK(rejected);
  CHECK(queue);
  CHECK(!s.ejecutando);
  CHECK(s.resumen.totalAtendidos() == s.previstos);
  CHECK(!s.incidentes.front().activo);
  return 0;
}
int main() {
  CHECK(scenario(false, false, true) == 0);
  CHECK(scenario(true, true, false) == 0);
  CHECK(cancelAndIndependent() == 0);
  CHECK(networkScenario(false) == 0);
  CHECK(networkScenario(true) == 0);
  std::cout << "Incidentes, colas, separación, recuperación, cancelación y "
               "concurrencia: OK\n";
}
