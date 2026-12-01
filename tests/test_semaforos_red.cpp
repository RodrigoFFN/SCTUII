#include "SimuladorRed.hpp"
#include <chrono>
#include <iostream>
#include <map>
#include <thread>
#define CHECK(e)                                                               \
  do {                                                                         \
    if (!(e)) {                                                                \
      std::cerr << "Fallo: " #e << " línea " << __LINE__ << '\n';              \
      return 1;                                                                \
    }                                                                          \
  } while (false)
int main() {
  auto map = MapaVial::ejemplo(4);
  map.nodos[0].semaforos = {true, 180, 420, 60, 0, true, false};
  map.nodos[1].semaforos = {true, 330, 110, 40, 260, false, false};
  map.nodos[2].semaforos = {false, 100, 100, 20, 30000, false, true};
  map.nodos[3].semaforos = {true, 200, 200, 40, 0, true, true};
  ConfiguracionSimulacion c;
  c.vehiculosPorEje = 30;
  c.intervaloLlegadaMs = 10;
  c.tiempoCruceMs = 50;
  c.duracionVerdeMs = 700;
  c.duracionTodoRojoMs = 40;
  c.mostrarConsola = false;
  SimuladorRed sim(map, c);
  std::thread worker([&] { sim.ejecutar(); });
  std::this_thread::sleep_for(std::chrono::milliseconds(1900));
  sim.solicitarDetencion();
  worker.join();
  auto snap = sim.instantanea();
  std::map<int, long long> firstGreen, greenStart;
  std::map<int, Eje> firstAxis, activeAxis;
  std::map<int, int> reserved;
  std::map<std::pair<int, Eje>, int> measured;
  for (const auto &e : snap.eventos) {
    if (e.tipo == "fase") {
      bool green = e.descripcion.find("VERDE") != std::string::npos;
      if (green) {
        if (!firstGreen.count(e.interseccionId)) {
          firstGreen[e.interseccionId] = e.transcurridosMs;
          firstAxis[e.interseccionId] = e.eje;
        }
        greenStart[e.interseccionId] = e.transcurridosMs;
        activeAxis[e.interseccionId] = e.eje;
      } else if (greenStart.count(e.interseccionId)) {
        int node = e.interseccionId;
        auto axis = activeAxis[node];
        const auto &p = map.nodo(node)->semaforos;
        int expected = p.personalizado
                           ? (axis == Eje::NorteSur ? p.verdeNSms : p.verdeEOms)
                           : c.duracionVerdeMs;
        auto duration = e.transcurridosMs - greenStart[node];
        if (p.personalizado && p.adaptativo) {
          CHECK(duration >= 100);
          CHECK(duration < 600);
        } else {
          CHECK(duration >= expected);
          CHECK(duration < expected + 200);
        }
        ++measured[{node, axis}];
        greenStart.erase(node);
      }
    }
    if (e.tipo == "cruce") {
      CHECK(greenStart.count(e.interseccionId));
      CHECK(activeAxis[e.interseccionId] == e.eje);
      CHECK(reserved[e.interseccionId] == 0);
      reserved[e.interseccionId] = e.vehiculoId;
    }
    if (e.tipo == "paso") {
      CHECK(reserved[e.interseccionId] == e.vehiculoId);
      reserved[e.interseccionId] = 0;
    }
  }
  CHECK(firstAxis[1] == Eje::NorteSur);
  CHECK(firstGreen[1] >= 60 && firstGreen[1] < 220);
  CHECK(firstAxis[2] == Eje::EsteOeste);
  CHECK(firstGreen[2] >= 300 && firstGreen[2] < 500);
  CHECK(firstAxis[3] == Eje::NorteSur);
  CHECK(firstGreen[3] >= 40 && firstGreen[3] < 200);
  for (int node : {1, 2, 3, 4})
    for (auto axis : {Eje::NorteSur, Eje::EsteOeste}) {
      CHECK((measured[{node, axis}] > 0));
    }
  CHECK(snap.detenido);
  for (auto &j : snap.intersecciones)
    CHECK(j.fase == 0 && !j.ocupado);
  std::cout
      << "Verdes por eje, retraso, fase inicial, herencia y exclusión: OK\n";
}
