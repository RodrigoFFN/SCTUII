#include "ComparadorVial.hpp"
#include "ContactoVial.hpp"
#include <iostream>
#include <thread>
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      std::cerr << "Fallo " #x " línea " << __LINE__ << '\n';                  \
      return 1;                                                                \
    }                                                                          \
  } while (false)
MapaVial straight(int lanes = 2) {
  MapaVial m;
  m.nombre = "Experimento";
  m.columnas = 26;
  m.filas = 12;
  m.nodos = {{1, 1, 6, TipoNodo::Acceso}, {2, 24, 6, TipoNodo::Acceso}};
  m.tramos = {{1, 1, 2, true, lanes}};
  return m;
}
ConfiguracionSimulacion config() {
  ConfiguracionSimulacion c;
  c.vehiculosPorEje = 18;
  c.intervaloLlegadaMs = 140;
  c.tiempoCruceMs = 500;
  c.duracionVerdeMs = 800;
  c.duracionTodoRojoMs = 50;
  c.mostrarConsola = false;
  return c;
}
bool safe(const InstantaneaRed &s) {
  for (auto &a : s.vehiculos)
    for (auto &b : s.vehiculos)
      if (a.id < b.id && a.visible && b.visible &&
          contacto({{a.x, a.y}, a.angulo, a.bus}, {{b.x, b.y}, b.angulo, b.bus},
                   -.02)) {
        std::cerr << "Solapamiento " << a.id << '/' << b.id << '\n';
        return false;
      }
  return true;
}
int main() {
  std::cout.setf(std::ios::unitbuf);
  ExperimentoVial e;
  e.programa = {
      {1, 1300, 2500, false, TipoSuceso::Bloqueo, LugarSuceso::Calle, 1}};
  SimuladorRed first(straight(), config(), e), second(straight(), config(), e);
  first.ejecutar(false);
  second.ejecutar(false);
  auto a = first.instantanea(), b = second.instantanea();
  CHECK(a.resumen.totalAtendidos() == a.previstos);
  CHECK(a.incidentes.size() == 1);
  CHECK(a.eventos.size() == b.eventos.size());
  for (size_t i = 0; i < a.eventos.size(); ++i) {
    CHECK(a.eventos[i].transcurridosMs == b.eventos[i].transcurridosMs);
    CHECK(a.eventos[i].descripcion == b.eventos[i].descripcion);
  }
  std::cout << "Cambios " << a.cambiosCarril << "\n";
  e.programa[0].tipo = TipoSuceso::Colision;
  e.programa[0].instanteMs = 1000;
  SimuladorRed collision(straight(1), config(), e);
  collision.ejecutar(false);
  auto c = collision.instantanea();
  CHECK(c.colisiones == 1);
  CHECK(c.retirados == 2);
  CHECK(c.resumen.totalAtendidos() + c.retirados == c.previstos);
  CHECK(c.incidentes.front().implicados.size() == 2);
  CHECK(!c.incidentes.front().activo);
  CHECK(c.programa.front().incidente > 0);
  CHECK(c.accidentados() == 2);
  CHECK(c.previstosValidos() == 34);
  CHECK(c.previstos == 36);
  CHECK(c.eventos.back().descripcion.find("34 viajes completados de 36") !=
        std::string::npos);
  CHECK(c.resumen.totalAtendidos() == 34);
  CHECK(c.pendientesValidos() == 0);
  CHECK(c.accidentadosNS + c.accidentadosEO == 2);
  for (const auto &v : c.vehiculos)
    if (v.accidentado) {
      CHECK(v.retirado && !v.visible && v.etapa == 6);
      for (const auto &event : c.eventos)
        CHECK(event.vehiculoId != v.id || event.tipo != "salida");
    }
  // Incluso al detener una muestra durante el choque, no reaparecen ni se
  // incorporan al conteo los dos vehículos accidentados.
  auto interrupted = e;
  interrupted.limiteMs = 2000;
  interrupted.programa[0].duracionMs = 120000;
  SimuladorRed interruptedCrash(straight(1), config(), interrupted);
  interruptedCrash.ejecutar(false);
  auto stopped = interruptedCrash.instantanea();
  CHECK(stopped.limiteAlcanzado);
  CHECK(stopped.accidentados() == 2);
  CHECK(stopped.retirados == 2);
  CHECK(stopped.previstosValidos() == 34);
  for (const auto &v : stopped.vehiculos)
    if (v.accidentado)
      CHECK(!v.visible && v.retirado);

  auto allConfig = config();
  allConfig.vehiculosPorEje = 2;
  ExperimentoVial allPlan;
  allPlan.programa = {
      {1, 1000, 500, false, TipoSuceso::Colision, LugarSuceso::Calle, 1},
      {2, 3500, 500, false, TipoSuceso::Colision, LugarSuceso::Calle, 1}};
  SimuladorRed allCrash(straight(1), allConfig, allPlan);
  allCrash.ejecutar(false);
  auto all = allCrash.instantanea();
  CHECK(all.colisiones == 2);
  CHECK(all.accidentados() == 4);
  CHECK(all.retirados == 4);
  CHECK(all.previstosValidos() == 0);
  CHECK(all.previstos == 4);
  CHECK(all.eventos.back().descripcion.find("0 viajes completados de 4") !=
        std::string::npos);
  CHECK(all.pendientesValidos() == 0);
  CHECK(all.resumen.totalAtendidos() == 0);
  auto slowConfig = config();
  slowConfig.vehiculosPorEje = 2;
  slowConfig.tiempoCruceMs = 5000;
  ExperimentoVial slowPlan;
  slowPlan.programa = {
      {1, 5000, 500, false, TipoSuceso::Colision, LugarSuceso::Calle, 1}};
  SimuladorRed slowCrash(straight(1), slowConfig, slowPlan);
  slowCrash.ejecutar(false);
  CHECK(slowCrash.instantanea().accidentados() == 2);
  e.programa.clear();
  e.aleatorios = true;
  e.cantidad = 3;
  e.inicioMs = 600;
  e.intervaloMs = 1500;
  e.duracionMs = 800;
  SimuladorRed r1(straight(), config(), e), r2(straight(), config(), e);
  r1.ejecutar(false);
  r2.ejecutar(false);
  a = r1.instantanea();
  b = r2.instantanea();
  CHECK(a.eventos.size() == b.eventos.size());
  for (size_t i = 0; i < a.eventos.size(); ++i) {
    CHECK(a.eventos[i].transcurridosMs == b.eventos[i].transcurridosMs);
    CHECK(a.eventos[i].descripcion == b.eventos[i].descripcion);
  }
  ComparadorVial comparison(straight(), config(), e);
  comparison.ejecutar();
  auto result = comparison.resultado();
  CHECK(result.fase == 3);
  CHECK(result.error.empty());
  CHECK(result.base.incidentes.empty());
  CHECK(!result.escenario.incidentes.empty());
  CHECK(result.base.previstos == result.escenario.previstos);
  e.limiteMs = 1000;
  ComparadorVial cap(straight(), config(), e);
  cap.ejecutar();
  CHECK(cap.resultado().base.limiteAlcanzado);
  CHECK(cap.resultado().base.resumen.totalAtendidos() <
        cap.resultado().base.previstos);
  ComparadorVial cancel(straight(), config(), e);
  cancel.detener();
  cancel.ejecutar();
  CHECK(cancel.resultado().cancelado);
  // Muestreo de cada paso publicado: separación durante desvíos y bloqueo de
  // nodos.
  for (int mode = 0; mode < 4; ++mode) {
    auto m = mode == 0 ? straight() : MapaVial::ejemploAvenida(mode == 2);
    if (mode == 3) {
      m = MapaVial{};
      m.nombre = "Curva";
      m.columnas = m.filas = 20;
      m.nodos = {{1, 1, 14, TipoNodo::Acceso},
                 {2, 14, 14, TipoNodo::Curva},
                 {3, 14, 1, TipoNodo::Acceso}};
      m.tramos = {{1, 1, 2, true, 2}, {2, 2, 3, true, 2}};
    }
    auto cfg = config();
    cfg.vehiculosPorEje = 10;
    cfg.tiempoCruceMs = 200;
    cfg.intervaloLlegadaMs = 220;
    ExperimentoVial plan;
    plan.programa = {{1, mode ? 500 : 1200, 1200, false, TipoSuceso::Bloqueo,
                      mode == 0   ? LugarSuceso::Calle
                      : mode == 3 ? LugarSuceso::Curva
                                  : LugarSuceso::Interseccion,
                      0}};
    SimuladorRed live(m, cfg, plan);
    std::thread worker([&] { live.ejecutar(); });
    bool okay = true;
    int changes = 0;
    long long paused = 0;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (true) {
      auto s = live.instantanea();
      if (std::chrono::steady_clock::now() > deadline) {
        std::cerr << "Timeout modo " << mode
                  << " served=" << s.resumen.totalAtendidos() << "/"
                  << s.previstos << " changes=" << s.cambiosCarril << std::endl;
        live.solicitarDetencion();
        break;
      }
      okay &= safe(s);
      changes = s.cambiosCarril;
      for (auto &v : s.vehiculos)
        paused += v.enPausa;
      if (!s.ejecutando)
        break;
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    worker.join();
    a = live.instantanea();
    CHECK(okay);
    CHECK(a.resumen.totalAtendidos() == a.previstos);
    CHECK(!a.incidentes.empty());
    if (mode)
      CHECK(paused > 0);
    else
      CHECK(changes > 0);
    std::cout << "Modo " << mode << " cambios " << changes << " pausas "
              << paused << '\n';
  }
  std::cout << "Programas, semilla, contactos, retiro, comparación, límites y "
               "nodos: OK\n";
}
