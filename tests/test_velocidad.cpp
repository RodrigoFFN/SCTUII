#include "Simulador.hpp"
#include "SimuladorRed.hpp"
#include <cmath>
#include <iostream>
#include <limits>
#include <map>
#include <thread>

#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      std::cerr << "Fallo velocidad: " #x << " línea " << __LINE__ << '\n';    \
      return 1;                                                                \
    }                                                                          \
  } while (false)
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

int main() {
  RelojVirtual reloj;
  for (double invalid : {0., .1, 5., std::numeric_limits<double>::infinity(),
                         std::numeric_limits<double>::quiet_NaN()}) {
    bool rejected = false;
    try {
      reloj.establecerVelocidad(invalid);
    } catch (const std::invalid_argument &) {
      rejected = true;
    }
    CHECK(rejected && reloj.velocidad() == 1.);
  }
  reloj.iniciar();
  const auto begin = Clock::now();
  std::thread espera([&] { reloj.esperarHasta(600); });
  std::this_thread::sleep_for(100ms);
  const auto before = reloj.tiempoMs();
  reloj.establecerVelocidad(4);
  const auto after = reloj.tiempoMs();
  espera.join();
  CHECK(after >= before && after - before < 40);
  CHECK(Clock::now() - begin < 450ms);
  CHECK(reloj.tiempoMs() >= 600);
  reloj.establecerPausa(true);
  auto frozen = reloj.tiempoMs();
  reloj.establecerVelocidad(.25);
  std::this_thread::sleep_for(80ms);
  CHECK(reloj.tiempoMs() == frozen);
  reloj.detener();
  CHECK(reloj.esperarHasta(100000));

  ConfiguracionSimulacion c;
  c.vehiculosPorEje = 2;
  c.intervaloLlegadaMs = 30;
  c.tiempoCruceMs = 60;
  c.duracionVerdeMs = 250;
  c.duracionTodoRojoMs = 40;
  c.mostrarConsola = false;
  SimuladorRed reference(MapaVial::ejemplo(), c);
  reference.ejecutar(false);
  auto expected = reference.instantanea();
  SimuladorRed sim(MapaVial::ejemplo(), c);
  sim.establecerVelocidad(.5);
  std::thread worker([&] { sim.ejecutar(); });
  struct Join {
    SimuladorRed &sim;
    std::thread &thread;
    ~Join() {
      sim.solicitarDetencion();
      if (thread.joinable())
        thread.join();
    }
  } cleanup{sim, worker};
  std::this_thread::sleep_for(160ms);
  auto slow = sim.instantanea();
  CHECK(slow.tiempoMs >= 40 && slow.tiempoMs <= 180);
  sim.establecerPausa(true);
  auto paused = sim.instantanea();
  sim.establecerVelocidad(4);
  std::this_thread::sleep_for(100ms);
  CHECK(sim.instantanea().tiempoMs == paused.tiempoMs);
  CHECK(sim.instantanea().eventos.size() == paused.eventos.size());
  sim.establecerPausa(false);
  auto deadline = Clock::now() + 8s;
  while (sim.instantanea().ejecutando && Clock::now() < deadline)
    std::this_thread::sleep_for(10ms);
  auto done = sim.instantanea();
  CHECK(done.terminado && !done.detenido);
  worker.join();
  CHECK(done.resumen.totalAtendidos() == expected.resumen.totalAtendidos());
  CHECK(done.tiempoMs == expected.tiempoMs &&
        done.eventos.size() == expected.eventos.size());
  for (size_t i = 0; i < done.eventos.size(); ++i) {
    CHECK(done.eventos[i].tipo == expected.eventos[i].tipo);
    CHECK(done.eventos[i].vehiculoId == expected.eventos[i].vehiculoId);
    CHECK(done.eventos[i].transcurridosMs ==
          expected.eventos[i].transcurridosMs);
  }

  // El motor clásico conserva los milisegundos simulados, incluso en sus cinco
  // hilos.
  for (double factor : {.5, 4.}) {
    std::vector<EventoSimulacion> events;
    Simulador classic(c, [&](const auto &e, const auto &, const auto &) {
      events.push_back(e);
    });
    classic.establecerVelocidad(factor);
    auto start = Clock::now();
    auto result = classic.ejecutar();
    const double realMs =
        std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    CHECK(result.totalGenerados() == 4 && result.totalAtendidos() == 4);
    CHECK(std::abs(classic.reloj()->tiempoMs() - realMs * factor) < 100);
    std::map<int, int> crossing;
    for (const auto &e : events) {
      if (e.tipo == "cruce")
        crossing[e.vehiculoId] = e.transcurridosMs;
      if (e.tipo == "paso")
        CHECK(e.transcurridosMs - crossing.at(e.vehiculoId) >=
              c.tiempoCruceMs - 2);
    }
  }
  std::cout << "Velocidad: reloj continuo, cambios en espera, pausa, parada, "
               "eventos de red idénticos y motor clásico: OK\n";
}
