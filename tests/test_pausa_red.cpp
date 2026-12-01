#include "SimuladorRed.hpp"
#include <chrono>
#include <iostream>
#include <thread>
using namespace std::chrono_literals;
int main() {
  ConfiguracionSimulacion c;
  c.vehiculosPorEje = 12;
  c.intervaloLlegadaMs = 200;
  c.tiempoCruceMs = 500;
  c.mostrarConsola = false;
  SimuladorRed sim(MapaVial::ejemplo(2), c);
  std::thread worker([&] { sim.ejecutar(); });
  auto fail = [&](const char *message) {
    std::cerr << message << '\n';
    sim.solicitarDetencion();
    worker.join();
    return 1;
  };
  std::this_thread::sleep_for(250ms);
  for (int repeat = 0; repeat < 3; ++repeat) {
    sim.establecerPausa(true);
    const auto a = sim.instantanea();
    if (!a.pausado || !a.ejecutando)
      return fail("No entró en pausa");
    std::this_thread::sleep_for(200ms);
    const auto b = sim.instantanea();
    if (a.tiempoMs != b.tiempoMs || a.eventos.size() != b.eventos.size() ||
        a.vehiculos.size() != b.vehiculos.size())
      return fail("El motor avanzó durante la pausa");
    for (size_t i = 0; i < a.vehiculos.size(); ++i)
      if (a.vehiculos[i].x != b.vehiculos[i].x ||
          a.vehiculos[i].y != b.vehiculos[i].y)
        return fail("Un vehículo avanzó durante la pausa");
    if (sim.provocarColision(a.vehiculos.front().id, 2000))
      return fail("Se admitió un choque en pausa");
    sim.establecerPausa(false);
    std::this_thread::sleep_for(100ms);
    const auto after = sim.instantanea();
    if (after.pausado || after.tiempoMs <= a.tiempoMs ||
        after.tiempoMs > a.tiempoMs + 160)
      return fail("Reanudar alteró el reloj");
  }
  sim.establecerPausa(true);
  auto stop = std::chrono::steady_clock::now();
  sim.solicitarDetencion();
  worker.join();
  auto end = sim.instantanea();
  if (!end.terminado || !end.detenido || end.pausado ||
      std::chrono::steady_clock::now() - stop > 500ms)
    return 1;
  std::cout << "Pausa: tiempo, posiciones y eventos congelados; reanudación "
               "sin salto y parada sin bloqueo: OK\n";
}
