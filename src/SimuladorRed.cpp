#include "SimuladorRed.hpp"
#include "CarrilContinuo.hpp"
#include "ContactoVial.hpp"
#include "FabricaVehiculos.hpp"
#include "MovimientosCruce.hpp"
#include "PasoRotonda.hpp"
#include "PoliticaSemaforo.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>

SimuladorRed::SimuladorRed(MapaVial m, ConfiguracionSimulacion c,
                           ExperimentoVial experimento)
    : documento_(m), mapa_(m.carrilesDirigidos()), config_(c),
      experimento_(experimento), azar_(experimento.semilla) {
  experimento_.validar();
  c.validar();
  auto errors = m.validar();
  if (!errors.empty())
    throw std::invalid_argument(errors.front());
  if (c.vehiculosPorEje * mapa_.entradas() > 240)
    throw std::invalid_argument("La red admite hasta 240 vehículos por "
                                "ejecución. Reduce los vehículos por entrada.");
  snapshot_.programa = experimento_.programa;
  if (experimento_.aleatorios)
    for (int i = 0; i < experimento_.cantidad; ++i) {
      SucesoProgramado p;
      p.instanteMs = experimento_.inicioMs + i * experimento_.intervaloMs +
                     int(siguienteAzar(azar_) %
                         unsigned(std::max(1, experimento_.intervaloMs / 2)));
      p.duracionMs = experimento_.duracionMs;
      p.tipo = experimento_.tipoAleatorio;
      snapshot_.programa.push_back(p);
    }
  int eventId = 1;
  for (auto &p : snapshot_.programa) {
    p.id = eventId++;
    p.estado = p.incidente = p.vehiculo = p.aplicadoMs = 0;
  }
  std::stable_sort(snapshot_.programa.begin(), snapshot_.programa.end(),
                   [](auto a, auto b) { return a.instanteMs < b.instanteMs; });
  snapshot_.previstos = c.vehiculosPorEje * mapa_.entradas();
  snapshot_.ejecutando = true;
  for (const auto &n : mapa_.nodos)
    if (!esTerminal(n.tipo)) {
      EstadoCruceRed estado;
      estado.id = n.id;
      estado.curva = n.tipo == TipoNodo::Curva;
      estado.rotonda = n.tipo == TipoNodo::Rotonda;
      snapshot_.intersecciones.push_back(estado);
    }
}
InstantaneaRed SimuladorRed::instantanea() const {
  std::lock_guard<std::mutex> l(mutex_);
  return snapshot_;
}
// La interfaz y el trabajador comparten este registro bajo el mismo mutex.
// El bloqueo se aplica antes del siguiente avance, en la posición publicada.
int SimuladorRed::crearIncidente(int vehiculo, bool todoSentido, int duracionMs,
                                 std::string *error) {
  std::lock_guard<std::mutex> lock(mutex_);
  return crearIncidenteSinBloqueo(vehiculo, todoSentido, duracionMs, error);
}
int SimuladorRed::crearIncidenteSinBloqueo(int vehiculo, bool todoSentido,
                                           int duracionMs, std::string *error) {
  auto reject = [&](const char *message) {
    if (error)
      *error = message;
    return 0;
  };
  if (!snapshot_.ejecutando || parar_.load() || pausa_.load())
    return reject("Inicia una simulación de red para crear un incidente.");
  if (imprudencia_.vehiculo)
    return reject("Espera a que termine la maniobra imprudente antes de crear "
                  "otro incidente.");
  if (duracionMs < 0 || duracionMs > 120000 ||
      (duracionMs > 0 && duracionMs < 100))
    return reject("La duración automática debe estar entre 100 ms y 120 s.");
  auto it = std::find_if(snapshot_.vehiculos.begin(), snapshot_.vehiculos.end(),
                         [&](const auto &v) { return v.id == vehiculo; });
  if (it == snapshot_.vehiculos.end() || !it->admiteIncidente)
    return reject("Elige un vehículo disponible, fuera de una maniobra y de "
                  "los extremos.");
  const auto &v = *it;
  if (v.cambiandoCarril || v.imprudente)
    return reject("Espera a que termine la maniobra del vehículo.");
  auto road = mapa_.tramo(v.carril);
  int active = 0;
  for (const auto &incident : snapshot_.incidentes)
    if (incident.activo) {
      ++active;
      if ((v.cruce && incident.nodo == v.cruce) ||
          (!v.cruce && incident.tramo == v.tramo &&
           (incident.carril > 0) == (v.carril > 0) &&
           (todoSentido || incident.todoSentido ||
            incident.carril == v.carril)))
        return reject("Ese carril ya está afectado por un incidente activo.");
    }
  if (active >= 8 || snapshot_.incidentes.size() >= 64)
    return reject(
        "Límite: ocho incidentes activos y sesenta y cuatro por ejecución.");
  IncidenteVial incident;
  incident.id = int(snapshot_.incidentes.size()) + 1;
  incident.vehiculo = v.id;
  incident.tramo = v.tramo;
  incident.carril = v.carril;
  incident.numeroCarril = v.numeroCarril;
  incident.nodo = v.cruce;
  incident.implicados = {v.id};
  incident.todoSentido = todoSentido;
  incident.duracionMs = duracionMs;
  incident.inicioMs = snapshot_.tiempoMs;
  incident.x = v.x;
  incident.y = v.y;
  incident.angulo = v.angulo;
  // La barrera queda por delante del vehículo inmovilizado. Quienes ya la
  // estaban atravesando en otro carril pueden terminar de despejarla.
  incident.posicion = v.posicionTramo + (v.bus ? 23 : 20) + 15;
  auto direction = direccion(mapa_, v.carril);
  double offset = MapaVial::desplazamiento(*road);
  int sign = v.carril > 0 ? 1 : -1;
  if (!incident.nodo) {
    if (todoSentido) {
      offset = 0;
      for (int i = 0; i < road->carriles; ++i) {
        int lane = MapaVial::idCarril(sign * v.tramo, i);
        incident.carriles.push_back(lane);
        offset += MapaVial::desplazamiento(*mapa_.tramo(lane));
      }
      offset /= road->carriles;
      incident.ancho = 50 * road->carriles;
    } else
      incident.carriles.push_back(v.carril);
    auto gate = centro(*mapa_.nodo(road->desde)) +
                direction * incident.posicion +
                PuntoVial{-direction.y, direction.x} * offset;
    incident.barreraX = gate.x;
    incident.barreraY = gate.y;
  } else {
    auto center = centro(*mapa_.nodo(incident.nodo));
    incident.barreraX = center.x;
    incident.barreraY = center.y;
    incident.ancho = 2 * mapa_.radioNodo(incident.nodo);
  }
  snapshot_.incidentes.push_back(incident);
  it->admiteIncidente = false;
  EventoSimulacion e{
      "incidente", v.eje, v.id,
      "[INCIDENTE #" + std::to_string(incident.id) + "] Calle #" +
          std::to_string(v.tramo) +
          (incident.nodo
               ? " · punto #" + std::to_string(incident.nodo) + " bloqueado"
           : todoSentido ? " · todos los carriles de este sentido"
                         : " · carril " + std::to_string(v.numeroCarril)) +
          (duracionMs ? " · despeje automático en " +
                            std::to_string(duracionMs) + " ms"
                      : " · despeje manual"),
      int(snapshot_.tiempoMs)};
  e.tramoId = v.tramo;
  e.carrilId = v.carril;
  e.incidenteId = incident.id;
  snapshot_.eventos.push_back(std::move(e));
  return incident.id;
}
bool SimuladorRed::provocarColision(int id, int duracion, std::string *error) {
  std::lock_guard<std::mutex> lock(mutex_);
  return provocarColisionSinBloqueo(id, duracion, error);
}
bool SimuladorRed::provocarColisionSinBloqueo(int id, int duracion,
                                              std::string *error) {
  auto reject = [&](const char *m) {
    if (error)
      *error = m;
    return false;
  };
  if (!snapshot_.ejecutando || parar_.load() || pausa_.load() ||
      duracion < 100 || duracion > 120000)
    return reject("La colisión necesita una simulación activa y un despeje de "
                  "100 ms a 120 s.");
  if (imprudencia_.vehiculo)
    return reject("Ya hay una maniobra imprudente en curso.");
  if (snapshot_.incidentes.size() >= 64 ||
      std::count_if(snapshot_.incidentes.begin(), snapshot_.incidentes.end(),
                    [](const auto &i) { return i.activo; }) >= 8)
    return reject("Se alcanzó el límite de incidentes de esta ejecución.");
  for (auto &v : snapshot_.vehiculos)
    if (v.id == id && v.admiteColision) {
      imprudencia_ = {id, duracion, snapshot_.tiempoMs};
      v.imprudente = true;
      v.admiteColision = v.admiteIncidente = false;
      EventoSimulacion e{"imprudencia", v.eje, id,
                         "[IMPRUDENCIA] Acelera y omite la distancia con el "
                         "vehículo delantero.",
                         int(snapshot_.tiempoMs)};
      e.tramoId = v.tramo;
      e.carrilId = v.carril;
      snapshot_.eventos.push_back(e);
      return true;
    }
  return reject("Elige un vehículo con otro delante en la misma recta y "
                "espacio antes del cruce.");
}
void SimuladorRed::terminarIncidente(IncidenteVial &incident, long long ahora,
                                     bool cancelado) {
  incident.activo = false;
  incident.cancelado = cancelado;
  incident.finMs = ahora;
  incident.colaActual = 0;
  auto d = direccion(mapa_, incident.carril);
  EventoSimulacion e{
      cancelado ? "incidente_cancelado" : "incidente_resuelto",
      d.x == 0 ? Eje::NorteSur : Eje::EsteOeste, incident.vehiculo,
      "[INCIDENTE #" + std::to_string(incident.id) + "] " +
          (cancelado ? "Cancelado al detener" : "Vía despejada") +
          " · duración " + std::to_string(ahora - incident.inicioMs) +
          " ms · afectados " + std::to_string(incident.afectados) +
          " · cola máxima " + std::to_string(incident.colaMaxima),
      int(ahora)};
  e.tramoId = incident.tramo;
  e.carrilId = incident.carril;
  e.incidenteId = incident.id;
  snapshot_.eventos.push_back(std::move(e));
}
bool SimuladorRed::resolverIncidente(int id) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!snapshot_.ejecutando || parar_.load() || pausa_.load())
    return false;
  for (auto &incident : snapshot_.incidentes)
    if (incident.id == id && incident.activo) {
      terminarIncidente(incident, snapshot_.tiempoMs, false);
      return true;
    }
  return false;
}
void SimuladorRed::solicitarDetencion() {
  parar_.store(true);
  reloj_.detener();
}
void SimuladorRed::fallar(const std::string &e) {
  reloj_.detener();
  std::lock_guard<std::mutex> l(mutex_);
  for (auto &incident : snapshot_.incidentes)
    if (incident.activo)
      terminarIncidente(incident, snapshot_.tiempoMs, true);
  for (auto &v : snapshot_.vehiculos) {
    if (v.accidentado && !v.retirado) {
      v.visible = false;
      v.etapa = 6;
      v.retirado = true;
      ++snapshot_.retirados;
    }
    v.admiteIncidente = false;
    v.admiteColision = false;
    v.imprudente = false;
    v.cambiandoCarril = false;
    v.enPausa = false;
    v.incidente = 0;
    v.implicado = false;
  }
  snapshot_.error = e;
  snapshot_.ejecutando = false;
  snapshot_.pausado = false;
  snapshot_.terminado = true;
}
void SimuladorRed::establecerPausa(bool pausado) {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!snapshot_.ejecutando || parar_.load())
      return;
    pausa_.store(pausado);
    snapshot_.pausado = pausado;
    reloj_.establecerPausa(pausado);
  }
}
void SimuladorRed::ejecutar(bool tiempoReal) {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    reloj_.iniciar();
    reloj_.establecerPausa(pausa_.load());
  }
  long long tick = 0;
  struct Source {
    std::vector<std::vector<int>> paths;
    int made = 0, index = 0;
    long long next = 0;
  };
  struct Live {
    VehiculoRed visual;
    std::vector<int> path;
    size_t step = 0;
    double position = 0, distance = 0, wait = 0;
    long long crossStart = 0;
    Eje origen = Eje::NorteSur;
    TrayectoriaVial curva;
    double half() const { return visual.bus ? 23 : 20; }
  };
  const auto lanes = carrilesContinuos(mapa_);
  std::map<int, size_t> laneFor;
  std::map<int, double> roadOffset;
  for (size_t i = 0; i < lanes.size(); ++i)
    for (const auto &part : lanes[i].partes)
      if (!part.curva) {
        laneFor[part.tramo] = i;
        roadOffset[part.tramo] = part.inicio - part.inicioTramo;
      }
  auto isCrossing = [&](const Live &v) {
    return v.visual.etapa == 3 && v.visual.cruce &&
           (mapa_.nodo(v.visual.cruce)->tipo == TipoNodo::Cruce ||
            mapa_.nodo(v.visual.cruce)->tipo == TipoNodo::Rotonda);
  };
  auto extent = [&](const Live &v, size_t lane) {
    // En una curva la cuerda es menor que el arco. Este margen conserva
    // separación entre carrocerías orientadas, incluidos buses.
    return lanes[lane].tieneCurvas
               ? 1.2 * (std::hypot(v.half(), v.visual.bus ? 13 : 11.5) + 4)
               : v.half() + 4;
  };
  ConflictosCruce conflictos(mapa_);
  std::vector<Source> sources;
  std::vector<Live> cars;
  struct Impacto {
    std::set<int> permitidos, afectados;
  };
  std::map<int, Impacto> impactos;
  struct Cambio {
    int desde = 0, hasta = 0;
    double inicio = 0, largo = 80;
    long long comienzo = 0;
    int duracion = 400;
  };
  std::map<int, Cambio> cambios;
  std::map<int, long long> deadlines;
  std::map<int, PlanSemaforico> plans;
  std::map<int, std::pair<bool, bool>> axes;
  for (const auto &r : mapa_.tramos) {
    auto d = direccion(mapa_, r.id);
    if (d.x == 0)
      axes[r.hasta].first = true;
    else
      axes[r.hasta].second = true;
  }
  for (const auto &n : mapa_.nodos)
    if (n.tipo == TipoNodo::Cruce) {
      auto plan = n.semaforos;
      if (!plan.personalizado) {
        plan.verdeNSms = plan.verdeEOms = config_.duracionVerdeMs;
        plan.todoRojoms = config_.duracionTodoRojoMs;
        plan.demoraInicialMs = 0;
        plan.primeroNS = true;
        plan.adaptativo = config_.adaptativo;
      }
      plans[n.id] = plan;
    }
  {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto &c : snapshot_.intersecciones)
      if (!c.curva && !c.rotonda)
        c.fase = (axes[c.id].first &&
                  (plans.at(c.id).primeroNS || !axes[c.id].second))
                     ? 0
                     : 2;
  }
  for (const auto &n : documento_.nodos)
    if (admiteEntrada(n.tipo))
      sources.push_back(
          {documento_.variarDestinos
               ? documento_.rutas(n.id)
               : std::vector<std::vector<int>>{documento_.ruta(n.id)},
           0, int(sources.size()), 0});
  for (const auto &n : mapa_.nodos)
    if (n.tipo == TipoNodo::Cruce)
      deadlines[n.id] =
          plans.at(n.id).todoRojoms + plans.at(n.id).demoraInicialMs;

  auto physical = [&](int id) {
    return id ? mapa_.tramo(id)->calleOriginal : 0;
  };
  auto length = [&](int id) {
    const auto *t = mapa_.tramo(id);
    const auto *a = mapa_.nodo(t->desde);
    const auto *b = mapa_.nodo(t->hasta);
    return std::hypot(b->columna - a->columna, b->fila - a->fila) * 80;
  };
  auto locate = [&](Live &v) {
    const auto *t = mapa_.tramo(v.path[v.step]);
    const auto *a = mapa_.nodo(t->desde);
    const auto *b = mapa_.nodo(t->hasta);
    const double len = length(t->id), dx = (b->columna - a->columna) * 80 / len,
                 dy = (b->fila - a->fila) * 80 / len;
    v.visual.x = (a->columna + .5) * 80 + dx * v.position -
                 dy * MapaVial::desplazamiento(*t);
    v.visual.y = (a->fila + .5) * 80 + dy * v.position +
                 dx * MapaVial::desplazamiento(*t);
    v.visual.angulo = std::atan2(dy, dx) * 180 / 3.141592653589793 + 90;
    v.visual.tramo = physical(t->id);
    v.visual.numeroCarril = t->indiceCarril + 1;
    v.visual.enRotonda = false;
    v.visual.carril = t->id;
    v.visual.eje = dx == 0 ? Eje::NorteSur : Eje::EsteOeste;
  };
  auto locateLane = [&](Live &v, const CarrilContinuo &lane) {
    const auto &part = lane.parte(v.distance);
    auto found = std::find(v.path.begin(), v.path.end(), part.tramo);
    v.step = static_cast<size_t>(found - v.path.begin());
    v.visual.cruce = part.curva;
    v.visual.girando = part.curva != 0;
    if (part.curva) {
      double t = part.trayectoria.parametro((v.distance - part.inicio) /
                                            part.longitud);
      auto point = part.trayectoria.punto(t);
      v.visual.x = point.x;
      v.visual.y = point.y;
      v.visual.angulo = part.trayectoria.angulo(t);
      v.position =
          producto(point - centro(*mapa_.nodo(mapa_.tramo(part.tramo)->desde)),
                   part.trayectoria.entrada);
      v.visual.tramo = physical(part.tramo);
      v.visual.numeroCarril = mapa_.tramo(part.tramo)->indiceCarril + 1;
      v.visual.carril = part.tramo;
      v.visual.eje =
          part.trayectoria.entrada.x == 0 ? Eje::NorteSur : Eje::EsteOeste;
    } else {
      v.position = part.inicioTramo + v.distance - part.inicio;
      locate(v);
    }
  };
  auto event = [&](const std::string &type, Eje axis, int id,
                   const std::string &text, int now, int node = 0,
                   int road = 0) {
    EventoSimulacion e{type, axis, id, text, now};
    e.interseccionId = node;
    e.tramoId = physical(road);
    e.carrilId = road;
    snapshot_.eventos.push_back(std::move(e));
  };
  {
    std::lock_guard<std::mutex> l(mutex_);
    event("inicio", Eje::NorteSur, 0, "Red iniciada: " + mapa_.nombre, 0);
  }
  while (!parar_.load()) {
    if ((tiempoReal || pausa_.load()) && reloj_.esperarHasta(tiempoReal ? tick : 0))
      break;
    if (parar_.load())
      break;
    const long long now = tick;
    const double dt = tick ? 0.01 : 0.0;
    {
      std::lock_guard<std::mutex> l(mutex_);
      if (pausa_.load())
        continue;
      tick += 10;
      auto &s = snapshot_;
      s.tiempoMs = now;
      if (!tiempoReal && now >= experimento_.limiteMs) {
        s.limiteAlcanzado = true;
        break;
      }
      for (auto &scheduled : s.programa)
        if (!scheduled.estado && now >= scheduled.instanteMs) {
          std::vector<int> candidates;
          for (const auto &v : s.vehiculos) {
            bool eligible = scheduled.tipo == TipoSuceso::Colision
                                ? v.admiteColision
                                : v.admiteIncidente;
            if (!eligible)
              continue;
            auto node = v.cruce ? mapa_.nodo(v.cruce) : nullptr;
            bool match =
                scheduled.lugar == LugarSuceso::Cualquiera ||
                (scheduled.lugar == LugarSuceso::Calle && !v.cruce &&
                 (!scheduled.objetivo || scheduled.objetivo == v.tramo)) ||
                (scheduled.lugar == LugarSuceso::Interseccion && node &&
                 node->tipo != TipoNodo::Curva &&
                 (!scheduled.objetivo || scheduled.objetivo == v.cruce)) ||
                (scheduled.lugar == LugarSuceso::Curva && node &&
                 node->tipo == TipoNodo::Curva &&
                 (!scheduled.objetivo || scheduled.objetivo == v.cruce));
            if (match)
              candidates.push_back(v.id);
          }
          if (!candidates.empty()) {
            int chosen = candidates[siguienteAzar(azar_) % candidates.size()];
            int created =
                scheduled.tipo == TipoSuceso::Colision
                    ? (provocarColisionSinBloqueo(chosen, scheduled.duracionMs)
                           ? -1
                           : 0)
                    : crearIncidenteSinBloqueo(chosen, scheduled.todoSentido,
                                               scheduled.duracionMs);
            if (created) {
              scheduled.estado = 1;
              scheduled.vehiculo = chosen;
              scheduled.incidente = std::max(0, created);
              scheduled.aplicadoMs = int(now);
            }
          }
          if (!scheduled.estado && now >= scheduled.instanteMs + 2000) {
            scheduled.estado = 2;
            scheduled.aplicadoMs = int(now);
            event("suceso_omitido", Eje::NorteSur, 0,
                  "[PROGRAMA #" + std::to_string(scheduled.id) +
                      "] Sin vehículo elegible durante la ventana de 2 s.",
                  int(now));
          }
        }
      auto incidenteNodo = [&](int node) {
        if (node)
          for (const auto &incident : s.incidentes)
            if (incident.activo && incident.nodo == node)
              return incident.id;
        return 0;
      };
      for (auto &incident : s.incidentes)
        if (incident.activo) {
          if (!impactos.count(incident.id)) {
            auto &impact = impactos[incident.id];
            impact.afectados.insert(incident.implicados.begin(),
                                    incident.implicados.end());
            for (const auto &car : cars)
              for (int lane : incident.carriles)
                if (car.visual.id != incident.vehiculo &&
                    laneFor.at(car.path[car.step]) == laneFor.at(lane) &&
                    car.distance + car.half() >=
                        roadOffset.at(lane) + incident.posicion)
                  impact.permitidos.insert(car.visual.id);
          }
          if (incident.duracionMs &&
              now - incident.inicioMs >= incident.duracionMs)
            terminarIncidente(incident, now, false);
        }
      for (const auto &incident : s.incidentes)
        if (!incident.activo && !incident.cancelado && incident.colision)
          for (auto &v : cars)
            if (std::find(incident.implicados.begin(),
                          incident.implicados.end(),
                          v.visual.id) != incident.implicados.end() &&
                v.visual.etapa < 4) {
              v.visual.etapa = 6;
              v.visual.visible = false;
              v.visual.retirado = true;
              ++s.retirados;
              event("retirado", v.visual.eje, v.visual.id,
                    "[RETIRADO] Vehículo accidentado; no se cuenta como viaje "
                    "completado.",
                    int(now), 0, v.path[v.step]);
              s.eventos.back().incidenteId = incident.id;
            }
      if (imprudencia_.vehiculo && now - imprudencia_.inicioMs > 3000) {
        event("imprudencia_fin", Eje::NorteSur, imprudencia_.vehiculo,
              "La maniobra terminó sin contacto.", int(now));
        imprudencia_ = {};
      }
      for (auto &v : cars) {
        v.visual.incidente = 0;
        v.visual.implicado = false;
        v.visual.enPausa = false;
        v.visual.imprudente = v.visual.id == imprudencia_.vehiculo;
      }
      for (const auto &incident : s.incidentes)
        if (incident.activo)
          for (auto &v : cars)
            if (std::find(incident.implicados.begin(),
                          incident.implicados.end(),
                          v.visual.id) != incident.implicados.end()) {
              v.visual.incidente = incident.id;
              v.visual.implicado = true;
            }
      // Finalizar reservas antes de admitir nuevos cruces.
      for (auto &v : cars)
        if (isCrossing(v)) {
          if (int blocked = incidenteNodo(v.visual.cruce)) {
            v.crossStart += tick > 10 ? 10 : 0;
            v.wait += dt * 1000;
            v.visual.enPausa = true;
            v.visual.incidente = blocked;
            v.visual.motivo = MotivoEspera::Incidente;
            continue;
          }
          double duration =
              std::max(20.0, v.curva.longitud * config_.tiempoCruceMs / 160.0);
          double t =
              std::clamp(double(now - v.crossStart) / duration, 0.0, 1.0);
          double parameter = v.curva.parametro(t);
          auto point = v.curva.punto(parameter);
          v.visual.x = point.x;
          v.visual.y = point.y;
          v.visual.angulo = v.curva.angulo(parameter);
          // La cola usa la proyección real, también mientras la cabeza gira.
          auto origin = centro(*mapa_.nodo(mapa_.tramo(v.path[v.step])->desde));
          v.position = producto(point - origin, v.curva.entrada);
          v.distance = roadOffset.at(v.path[v.step]) + v.position;
          if (t >= 1) {
            int node = v.visual.cruce;
            for (auto &c : s.intersecciones)
              if (c.id == node) {
                ++c.pasos;
              }
            ++s.cruces;
            if (v.curva.giro) {
              ++s.giros;
              event("giro", v.visual.eje, v.visual.id,
                    std::string("[GIRO] ") +
                        (v.curva.rotonda ? "Recorrido de rotonda"
                         : cruz(v.curva.entrada, v.curva.salida) > 0
                             ? "Derecha"
                             : "Izquierda") +
                        " hacia calle #" +
                        std::to_string(physical(v.path[v.step + 1])),
                    now, node, v.path[v.step]);
            }
            event("paso", v.visual.eje, v.visual.id,
                  "[PASO] Cruce #" + std::to_string(node), now, node,
                  v.path[v.step]);
            ++v.step;
            v.position = mapa_.radioNodo(node) + v.half();
            v.distance = roadOffset.at(v.path[v.step]) + v.position;
            v.visual.etapa = 1;
            v.visual.cruce = 0;
            event("tramo", v.visual.eje, v.visual.id,
                  "[TRAMO] Calle #" + std::to_string(physical(v.path[v.step])),
                  now, 0, v.path[v.step]);
            locate(v);
          }
        }
      for (auto &source : sources)
        if (source.made < config_.vehiculosPorEje && now >= source.next) {
          int tripId = source.index + source.made * int(sources.size()) + 1;
          const auto vehicle = FabricaVehiculos::crear(tripId);
          const double half = vehicle.tipo == "Bus" ? 23 : 20;
          std::vector<int> path;
          const auto &base = source.paths[source.made % source.paths.size()];
          int options = documento_.tramo(std::abs(base.front()))->carriles;
          bool room = false;
          for (int attempt = 0; attempt < options && !room; ++attempt) {
            int lane = (source.made + attempt) % options;
            path.clear();
            for (int road : base) {
              lane = std::min(lane,
                              documento_.tramo(std::abs(road))->carriles - 1);
              path.push_back(MapaVial::idCarril(road, lane));
            }
            room = true;
            for (const auto &v : cars)
              if (v.visual.etapa < 4 &&
                  laneFor.at(v.path[v.step]) == laneFor.at(path.front()) &&
                  v.distance - extent(v, laneFor.at(v.path[v.step])) <
                      half + (lanes[laneFor.at(path.front())].tieneCurvas
                                  ? 1.2 * (std::hypot(half,
                                                      half == 23 ? 13 : 11.5) +
                                           4)
                                  : half + 4)) {
                room = false;
                break;
              }
          }
          if (room) {
            Live v;
            v.visual.id = tripId;
            v.visual.bus = vehicle.tipo == "Bus";
            v.visual.etapa = 1;
            v.path = path;
            v.visual.ruta = v.path;
            v.visual.origen = mapa_.tramo(v.path.front())->desde;
            v.visual.destino = mapa_.tramo(v.path.back())->hasta;
            const auto *t = mapa_.tramo(v.path[0]);
            v.visual.eje =
                mapa_.nodo(t->desde)->columna == mapa_.nodo(t->hasta)->columna
                    ? Eje::NorteSur
                    : Eje::EsteOeste;
            v.origen = v.visual.eje;
            v.position = half;
            v.distance = roadOffset.at(v.path.front()) + half;
            locate(v);
            if (v.visual.eje == Eje::NorteSur)
              ++s.resumen.generadosNS;
            else
              ++s.resumen.generadosEO;
            event("llegada", v.visual.eje, v.visual.id,
                  "[LLEGADA] " + vehicle.tipo + " #" +
                      std::to_string(v.visual.id) + " · entrada #" +
                      std::to_string(t->desde) + " → salida #" +
                      std::to_string(mapa_.tramo(v.path.back())->hasta),
                  now, 0, t->id);
            s.eventos.back().tipoVehiculo = vehicle.tipo;
            cars.push_back(std::move(v));
            ++source.made;
            source.next = now + config_.intervaloLlegadaMs;
          }
        }
      const double speed = 160000.0 / config_.tiempoCruceMs;
      // Una maniobra reserva el corredor completo en ambos carriles hasta
      // finalizar. Solo se propone antes del obstáculo y lejos de los nodos.
      if (experimento_.cambiosCarril && !imprudencia_.vehiculo)
        for (auto &v : cars) {
          if (v.visual.etapa >= 4 || v.visual.cruce || v.visual.implicado ||
              v.visual.cambiandoCarril || v.visual.imprudente)
            continue;
          int from = v.path[v.step];
          auto road = mapa_.tramo(from);
          if (road->carriles < 2 ||
              v.position < mapa_.radioNodo(road->desde) + v.half() + 80)
            continue;
          const IncidenteVial *obstacle = nullptr;
          for (const auto &incident : s.incidentes)
            if (incident.activo && !incident.nodo &&
                std::find(incident.carriles.begin(), incident.carriles.end(),
                          from) != incident.carriles.end() &&
                incident.posicion > v.position &&
                incident.posicion - v.position < 350 &&
                (!obstacle || incident.posicion < obstacle->posicion))
              obstacle = &incident;
          if (!obstacle)
            continue;
          double lengthChange = 80;
          for (const auto &owner : cars)
            if (owner.visual.id == obstacle->vehiculo)
              lengthChange =
                  std::min(lengthChange, owner.position - v.position -
                                             owner.half() - v.half() - 14);
          if (lengthChange < 40 ||
              v.position + lengthChange + v.half() + 30 >
                  length(from) - mapa_.radioNodo(road->hasta))
            continue;
          for (int step : {1, -1}) {
            int index = road->indiceCarril + step;
            if (index < 0 || index >= road->carriles)
              continue;
            int target = MapaVial::idCarril(
                (from > 0 ? 1 : -1) * road->calleOriginal, index);
            bool room = true;
            double low = v.position - v.half() - 12,
                   high = v.position + lengthChange + v.half() + 12;
            for (const auto &other : cars)
              if (other.visual.id != v.visual.id && other.visual.etapa < 4 &&
                  (other.path[other.step] == from ||
                   other.path[other.step] == target) &&
                  other.position + other.half() > low &&
                  other.position - other.half() < high)
                room = false;
            for (const auto &entry : cambios)
              if (entry.second.desde == from || entry.second.hasta == from ||
                  entry.second.desde == target ||
                  entry.second.hasta == target) {
                auto &change = entry.second;
                if (change.inicio - 40 < high &&
                    change.inicio + change.largo + 40 > low)
                  room = false;
              }
            for (const auto &incident : s.incidentes)
              if (incident.activo &&
                  std::find(incident.carriles.begin(), incident.carriles.end(),
                            target) != incident.carriles.end())
                room = false;
            if (!room)
              continue;
            cambios[v.visual.id] = {from,         target, v.position,
                                    lengthChange, now,    400};
            v.visual.cambiandoCarril = true;
            v.visual.carrilAnterior = from;
            v.visual.etapa = 1;
            for (size_t i = v.step; i < v.path.size(); ++i) {
              auto old = mapa_.tramo(v.path[i]);
              index = std::min(index, old->carriles - 1);
              v.path[i] = MapaVial::idCarril(
                  (v.path[i] > 0 ? 1 : -1) * old->calleOriginal, index);
            }
            v.visual.ruta = v.path;
            v.visual.carril = target;
            v.visual.numeroCarril = mapa_.tramo(target)->indiceCarril + 1;
            ++s.cambiosCarril;
            event("cambio_carril", v.visual.eje, v.visual.id,
                  "[MANIOBRA] Carril " +
                      std::to_string(road->indiceCarril + 1) + " → " +
                      std::to_string(v.visual.numeroCarril) +
                      " para evitar incidente #" + std::to_string(obstacle->id),
                  int(now), 0, target);
            s.eventos.back().incidenteId = obstacle->id;
            break;
          }
        }
      for (auto &v : cars)
        if (v.visual.cambiandoCarril) {
          const auto change = cambios.at(v.visual.id);
          double t = std::clamp(double(now - change.comienzo) / change.duracion,
                                0., 1.);
          double smooth = t * t * (3 - 2 * t),
                 offA = MapaVial::desplazamiento(*mapa_.tramo(change.desde)),
                 offB = MapaVial::desplazamiento(*mapa_.tramo(change.hasta));
          auto d = direccion(mapa_, change.hasta),
               normal = PuntoVial{-d.y, d.x};
          v.position = change.inicio + change.largo * t;
          auto point = centro(*mapa_.nodo(mapa_.tramo(change.hasta)->desde)) +
                       d * v.position +
                       normal * (offA + (offB - offA) * smooth);
          auto tangent =
              d * change.largo + normal * ((offB - offA) * 6 * t * (1 - t));
          v.visual.x = point.x;
          v.visual.y = point.y;
          v.visual.angulo =
              std::atan2(tangent.y, tangent.x) * 180 / 3.141592653589793 + 90;
          v.distance = roadOffset.at(change.hasta) + v.position;
          if (t >= 1) {
            v.visual.cambiandoCarril = false;
            v.visual.carrilAnterior = 0;
            cambios.erase(v.visual.id);
          }
        }

      for (size_t laneId = 0; laneId < lanes.size(); ++laneId) {
        const auto &lane = lanes[laneId];
        std::vector<Live *> traffic;
        for (auto &v : cars)
          if (v.visual.etapa < 4 && laneFor.at(v.path[v.step]) == laneId)
            traffic.push_back(&v);
        std::sort(traffic.begin(), traffic.end(),
                  [](auto a, auto b) { return a->distance > b->distance; });
        double rear = 1e9;
        int rearIncident = 0;
        for (auto *v : traffic) {
          if (isCrossing(*v)) {
            rearIncident = 0;
            rear = v->distance - std::max(extent(*v, laneId),
                                          std::hypot(v->half(), 13.0) + 4);
            continue;
          }
          int curveBlocked = incidenteNodo(v->visual.cruce);
          if (v->visual.cambiandoCarril) {
            const auto &change = cambios.at(v->visual.id);
            rear = roadOffset.at(change.hasta) + change.inicio -
                   extent(*v, laneId) - 12;
            rearIncident = 0;
            continue;
          }
          if (v->visual.implicado || curveBlocked) {
            if (curveBlocked) {
              v->visual.incidente = curveBlocked;
              v->visual.enPausa = true;
            }
            v->visual.etapa = 2;
            v->visual.motivo = MotivoEspera::Incidente;
            v->wait += dt * 1000;
            rear = v->distance - extent(*v, laneId);
            rearIncident = v->visual.incidente;
            continue;
          }
          const bool exit = admiteSalida(mapa_.nodo(lane.destino)->tipo);
          const double stop =
              lane.longitud -
              (exit ? 0 : mapa_.radioNodo(lane.destino) + v->half());
          Live *leader = nullptr;
          if (v->visual.imprudente && !v->visual.cruce)
            for (auto *ahead : traffic)
              if (ahead != v && ahead->path[ahead->step] == v->path[v->step] &&
                  !ahead->visual.cruce && ahead->distance > v->distance &&
                  (!leader || ahead->distance < leader->distance))
                leader = ahead;
          double contactLimit =
              leader ? leader->distance - leader->half() - v->half() : 1e9;
          double target =
              std::min(stop, leader ? contactLimit : rear - extent(*v, laneId));
          int cause = rear - extent(*v, laneId) <= stop + .1 ? rearIncident : 0;
          for (const auto &incident : s.incidentes)
            if (incident.activo &&
                !impactos.at(incident.id).permitidos.count(v->visual.id))
              for (int blocked : incident.carriles)
                if (laneFor.at(blocked) == laneId) {
                  double barrier = roadOffset.at(blocked) + incident.posicion -
                                   v->half() - 4;
                  if (barrier <= target + .1) {
                    target = std::min(target, barrier);
                    cause = incident.id;
                  }
                }
          for (const auto &part : lane.partes)
            if (part.curva && v->distance < part.inicio &&
                incidenteNodo(part.curva)) {
              double barrier = part.inicio - v->half() - 4;
              if (barrier <= target + .1) {
                target = std::min(target, barrier);
                cause = incidenteNodo(part.curva);
              }
            }
          for (const auto &entry : cambios)
            if (entry.first != v->visual.id)
              for (int reserved : {entry.second.desde, entry.second.hasta})
                if (laneFor.at(reserved) == laneId) {
                  double start = roadOffset.at(reserved) + entry.second.inicio;
                  if (v->distance < start)
                    target = std::min(target, start - 40 - extent(*v, laneId));
                }
          const double before = v->distance;
          const double advance =
              std::max(0.0, std::min(target - before,
                                     speed * (leader ? 1.5 : 1.0) *
                                         lane.velocidadRelativa(before) * dt));
          v->distance += advance;
          v->visual.etapa = advance < .05 ? 2 : 1;
          v->visual.motivo =
              v->visual.etapa == 2 ? MotivoEspera::Cola : MotivoEspera::Ninguno;
          if (v->visual.etapa == 2) {
            v->wait += dt * 1000;
            if (cause) {
              v->visual.motivo = MotivoEspera::Incidente;
              v->visual.incidente = cause;
            }
          }
          // Registrar cada frontera atravesada, incluso si un tick cruza
          // más de una. Los eventos de curva no conceden ninguna reserva.
          for (const auto &part : lane.partes)
            if (part.curva) {
              auto axis = part.trayectoria.entrada.x == 0 ? Eje::NorteSur
                                                          : Eje::EsteOeste;
              if (before < part.inicio && v->distance >= part.inicio)
                event("curva", axis, v->visual.id,
                      "[CURVA] Esquina #" + std::to_string(part.curva), now,
                      part.curva, part.tramo);
              if (before < part.inicio + part.longitud &&
                  v->distance >= part.inicio + part.longitud) {
                ++s.giros;
                for (auto &node : s.intersecciones)
                  if (node.id == part.curva)
                    ++node.pasos;
                event("giro", axis, v->visual.id,
                      std::string("[GIRO] ") +
                          (cruz(part.trayectoria.entrada,
                                part.trayectoria.salida) > 0
                               ? "Derecha"
                               : "Izquierda") +
                          " hacia calle #" +
                          std::to_string(physical(part.siguiente)),
                      now, part.curva, part.tramo);
                event("fin_curva", axis, v->visual.id,
                      "[CURVA] Fin #" + std::to_string(part.curva), now,
                      part.curva, part.tramo);
                event("tramo",
                      part.trayectoria.salida.x == 0 ? Eje::NorteSur
                                                     : Eje::EsteOeste,
                      v->visual.id,
                      "[TRAMO] Calle #" +
                          std::to_string(physical(part.siguiente)),
                      now, 0, part.siguiente);
              }
            }
          locateLane(*v, lane);
          // Barrido longitudinal exacto en la recta: limita el avance al primer
          // contacto. SAT confirma las carrocerías; no se atraviesa al líder.
          if (leader && v->distance >= contactLimit - .001 &&
              contacto(
                  {{v->visual.x, v->visual.y}, v->visual.angulo, v->visual.bus},
                  {{leader->visual.x, leader->visual.y},
                   leader->visual.angulo,
                   leader->visual.bus},
                  .001)) {
            auto old = std::find_if(
                s.vehiculos.begin(), s.vehiculos.end(),
                [&](const auto &q) { return q.id == leader->visual.id; });
            if (old != s.vehiculos.end()) {
              *old = leader->visual;
              old->posicionTramo = leader->position;
              old->admiteIncidente = true;
              int clearance = imprudencia_.duracionMs;
              imprudencia_ = {};
              int id =
                  crearIncidenteSinBloqueo(leader->visual.id, false, clearance);
              if (id) {
                auto &incident = s.incidentes.back();
                incident.colision = true;
                incident.implicados = {leader->visual.id, v->visual.id};
                impactos[id].afectados.insert(incident.implicados.begin(),
                                              incident.implicados.end());
                for (const auto &other : cars)
                  if (other.distance > leader->distance &&
                      other.path[other.step] == leader->path[leader->step])
                    impactos[id].permitidos.insert(other.visual.id);
                for (auto *q : {v, leader}) {
                  q->visual.incidente = id;
                  q->visual.implicado = true;
                  if (!q->visual.accidentado) {
                    q->visual.accidentado = true;
                    if (q->origen == Eje::NorteSur)
                      ++s.accidentadosNS;
                    else
                      ++s.accidentadosEO;
                  }
                  q->visual.etapa = 2;
                  q->visual.motivo = MotivoEspera::Incidente;
                  q->visual.imprudente = false;
                }
                ++s.colisiones;
                event("colision", v->visual.eje, v->visual.id,
                      "[COLISIÓN] Alcance entre #" +
                          std::to_string(v->visual.id) + " y #" +
                          std::to_string(leader->visual.id) +
                          ". Ambos dejan de avanzar sin sumar a completados y "
                          "desaparecerán "
                          "tras el retiro.",
                      int(now), 0, v->path[v->step]);
                s.eventos.back().incidenteId = id;
                for (auto &program : s.programa)
                  if (program.tipo == TipoSuceso::Colision &&
                      program.estado == 1 && program.vehiculo == v->visual.id &&
                      !program.incidente)
                    program.incidente = id;
                imprudencia_ = {};
              }
            }
          }
          if (v->visual.cruce && v->visual.etapa == 1)
            v->visual.etapa = 3;
          if (exit && v->distance >= lane.longitud - .01) {
            v->visual.etapa = 4;
            v->visual.visible = false;
            if (v->origen == Eje::NorteSur) {
              ++s.resumen.atendidosNS;
              s.resumen.esperaNSms += static_cast<long long>(v->wait);
            } else {
              ++s.resumen.atendidosEO;
              s.resumen.esperaEOms += static_cast<long long>(v->wait);
            }
            event("salida", v->visual.eje, v->visual.id,
                  "[SALIDA] Viaje completado por la salida #" +
                      std::to_string(lane.destino),
                  now, 0, v->path[v->step]);
          } else {
            rear = v->distance - extent(*v, laneId);
            rearIncident = v->visual.incidente;
          }
        }
      }
      for (auto &c : s.intersecciones) {
        c.activos = 0;
        for (const auto &v : cars)
          c.activos += isCrossing(v) && v.visual.cruce == c.id;
        c.ocupado = c.activos > 0;
        if (c.curva) {
          c.ocupado = false;
          c.colaNS = c.colaEO = 0;
          for (const auto &v : cars)
            if (v.visual.visible && v.visual.cruce == c.id) {
              c.ocupado = true;
              if (v.visual.etapa == 2) {
                if (v.visual.eje == Eje::NorteSur)
                  ++c.colaNS;
                else
                  ++c.colaEO;
              }
            }
          continue;
        }
        c.colaNS = c.colaEO = 0;
        for (const auto &v : cars)
          if (v.visual.etapa == 2 &&
              mapa_.tramo(v.path[v.step])->hasta == c.id) {
            if (v.visual.eje == Eje::NorteSur)
              ++c.colaNS;
            else
              ++c.colaEO;
          }
        if (!c.rotonda) {
          const auto &plan = plans.at(c.id);
          if (now >= deadlines[c.id]) {
            if (c.fase == 1 || c.fase == 3) {
              c.fase = (c.fase + 1) % 4;
              deadlines[c.id] = now + plan.todoRojoms;
              event("fase", Eje::NorteSur, 0,
                    "[SEMAFOROS] Cruce #" + std::to_string(c.id) +
                        ": ambos ROJO",
                    now, c.id);
            } else if (!c.ocupado) {
              bool ns = axes[c.id].first && (c.fase == 0 || !axes[c.id].second);
              c.fase = ns ? 1 : 3;
              auto localConfig = config_;
              localConfig.duracionVerdeMs =
                  ns ? plan.verdeNSms : plan.verdeEOms;
              localConfig.adaptativo = plan.adaptativo;
              deadlines[c.id] = now + PoliticaSemaforo::duracionVerde(
                                          localConfig, ns ? c.colaNS : c.colaEO,
                                          ns ? c.colaEO : c.colaNS);
              event("fase", ns ? Eje::NorteSur : Eje::EsteOeste, 0,
                    "[SEMAFOROS] Cruce #" + std::to_string(c.id) +
                        (ns ? ": N–S VERDE" : ": E–O VERDE"),
                    now, c.id);
            }
          }
        }
        // Solo la cabeza de cada carril llega a la línea de detención.
        // Directos y giros a la derecha tienen prioridad sobre la izquierda.
        std::vector<Live *> candidatos;
        for (auto &v : cars) {
          if (v.visual.etapa >= 4 || v.visual.incidente ||
              v.visual.cambiandoCarril || isCrossing(v) ||
              mapa_.tramo(v.path[v.step])->hasta != c.id)
            continue;
          const double stop =
              length(v.path[v.step]) - mapa_.radioNodo(c.id) - v.half();
          if (v.position < stop - .1)
            continue;
          if (int blocked = incidenteNodo(c.id)) {
            v.visual.incidente = blocked;
            v.visual.motivo = MotivoEspera::Incidente;
            continue;
          }
          if (!c.rotonda &&
              ((c.fase != 1 && c.fase != 3) ||
               ((v.visual.eje == Eje::NorteSur) != (c.fase == 1)))) {
            v.visual.motivo = MotivoEspera::Semaforo;
            continue;
          }
          candidatos.push_back(&v);
        }
        auto izquierda = [&](const Live *v) {
          return cruz(direccion(mapa_, v->path[v->step]),
                      direccion(mapa_, v->path[v->step + 1])) < -.5;
        };
        if (!c.rotonda)
          std::stable_sort(
              candidatos.begin(), candidatos.end(),
              [&](auto a, auto b) { return izquierda(a) < izquierda(b); });
        for (auto *v : candidatos) {
          const int from = v->path[v->step], next = v->path[v->step + 1];
          bool room = true;
          int downstreamIncident = 0;
          for (const auto &ahead : cars)
            if (ahead.visual.etapa < 4 &&
                laneFor.at(ahead.path[ahead.step]) == laneFor.at(next) &&
                ahead.distance - extent(ahead, laneFor.at(next)) <
                    mapa_.radioNodo(c.id) + v->half() +
                        extent(*v, laneFor.at(next))) {
              room = false;
              downstreamIncident = ahead.visual.incidente;
              break;
            }
          for (const auto &entry : cambios)
            for (int reserved : {entry.second.desde, entry.second.hasta})
              if (laneFor.at(reserved) == laneFor.at(next) &&
                  entry.second.inicio - 40 < mapa_.radioNodo(c.id) + v->half() +
                                                 extent(*v, laneFor.at(next)))
                room = false;
          if (!room) {
            v->visual.motivo = downstreamIncident
                                   ? MotivoEspera::Incidente
                                   : MotivoEspera::SalidaBloqueada;
            v->visual.incidente = downstreamIncident;
            continue;
          }
          TrayectoriaVial proposed(mapa_, from, next, v->half());
          bool compatible = true;
          for (const auto &other : cars)
            if (isCrossing(other) && other.visual.cruce == c.id) {
              bool ok;
              if (c.rotonda) {
                ok = other.path[other.step + 1] != next &&
                     pasoRotondaCompatible(
                         proposed,
                         std::max(20., proposed.longitud *
                                           config_.tiempoCruceMs / 160.),
                         v->visual.bus, other.curva,
                         std::max(20., other.curva.longitud *
                                           config_.tiempoCruceMs / 160.),
                         now - other.crossStart, other.visual.bus);
              } else
                ok = conflictos.compatibles(from, next, other.path[other.step],
                                            other.path[other.step + 1]);
              if (!ok) {
                compatible = false;
                break;
              }
            }
          if (!compatible) {
            v->visual.motivo = c.rotonda      ? MotivoEspera::CederRotonda
                               : izquierda(v) ? MotivoEspera::Prioridad
                                              : MotivoEspera::Trayectoria;
            continue;
          }
          c.ocupado = true;
          ++c.activos;
          v->visual.etapa = 3;
          v->visual.motivo = MotivoEspera::Ninguno;
          v->visual.cruce = c.id;
          v->crossStart = now;
          v->curva = proposed;
          v->visual.enRotonda = c.rotonda;
          v->visual.girando = v->curva.giro;
          event("cruce", v->visual.eje, v->visual.id,
                "[CRUCE] Intersección #" + std::to_string(c.id), now, c.id,
                from);
        }
      }
      // Propaga el motivo a la cola que quedó detrás de una salida bloqueada.
      // La reserva del cruce ya se evaluó: no se atribuye una espera por rojo
      // al incidente ni se cambia el movimiento del vehículo.
      if (!s.incidentes.empty())
        for (size_t laneId = 0; laneId < lanes.size(); ++laneId) {
          std::vector<Live *> traffic;
          for (auto &v : cars)
            if (v.visual.etapa < 4 && laneFor.at(v.path[v.step]) == laneId)
              traffic.push_back(&v);
          std::sort(traffic.begin(), traffic.end(),
                    [](auto a, auto b) { return a->distance > b->distance; });
          int cause = 0;
          for (auto *v : traffic) {
            if (v->visual.etapa == 2 &&
                v->visual.motivo == MotivoEspera::Cola && cause) {
              v->visual.incidente = cause;
              v->visual.motivo = MotivoEspera::Incidente;
            }
            cause = v->visual.incidente;
          }
        }
      // Métricas por incidente: vehículos distintos no se vuelven a
      // contar en cada tick. La cola excluye al vehículo inmovilizado.
      for (auto &incident : s.incidentes)
        if (incident.activo) {
          int queue = 0;
          auto &impact = impactos.at(incident.id);
          for (const auto &v : cars)
            if (v.visual.incidente == incident.id) {
              impact.afectados.insert(v.visual.id);
              queue += !v.visual.implicado;
            }
          incident.afectados = int(impact.afectados.size());
          incident.colaActual = queue;
          incident.colaMaxima = std::max(incident.colaMaxima, queue);
        }
      s.vehiculos.clear();
      for (auto &v : cars) {
        v.visual.esperaMs = static_cast<long long>(v.wait);
        v.visual.posicionTramo = v.position;
        auto road = mapa_.tramo(v.path[v.step]);
        v.visual.admiteIncidente =
            v.visual.visible && v.visual.etapa < 4 && !v.visual.incidente &&
            !v.visual.cambiandoCarril && !v.visual.imprudente &&
            (v.visual.cruce ||
             (v.position >= mapa_.radioNodo(road->desde) + v.half() + 25 &&
              v.position + v.half() + 25 <=
                  length(road->id) - mapa_.radioNodo(road->hasta)));
        v.visual.admiteColision = false;
        if (v.visual.admiteIncidente && !v.visual.cruce &&
            !imprudencia_.vehiculo && cambios.empty()) {
          const Live *leader = nullptr;
          for (const auto &other : cars)
            if (other.visual.etapa < 4 &&
                other.path[other.step] == v.path[v.step] &&
                !other.visual.cruce && !other.visual.incidente &&
                other.position > v.position &&
                (!leader || other.position < leader->position))
              leader = &other;
          if (leader) {
            double gap =
                leader->position - v.position - leader->half() - v.half();
            double impact =
                v.position + (leader->visual.etapa == 2 ? gap : 3 * gap);
            v.visual.admiteColision =
                gap >= 0 && gap < 150 && gap < 1.4 * speed &&
                impact + v.half() + 30 <
                    length(road->id) - mapa_.radioNodo(road->hasta);
          }
          for (const auto &incident : s.incidentes)
            if (incident.activo && incident.tramo == v.visual.tramo)
              v.visual.admiteColision = false;
        }
        for (const auto &incident : s.incidentes)
          if (incident.activo &&
              ((v.visual.cruce && incident.nodo == v.visual.cruce) ||
               std::find(incident.carriles.begin(), incident.carriles.end(),
                         v.visual.carril) != incident.carriles.end()))
            v.visual.admiteIncidente = false;
        if (v.visual.etapa != 2 && !v.visual.enPausa)
          v.visual.motivo = MotivoEspera::Ninguno;
        s.vehiculos.push_back(v.visual);
      }
      int queued = 0;
      for (const auto &v : cars)
        queued += v.visual.etapa == 2 || v.visual.enPausa;
      s.colaMaxima = std::max(s.colaMaxima, queued);
      if (s.resumen.totalAtendidos() + s.retirados == s.previstos)
        break;
    }
  }
  reloj_.detener();
  std::lock_guard<std::mutex> l(mutex_);
  auto &s = snapshot_;
  s.ejecutando = false;
  s.pausado = false;
  s.terminado = true;
  s.detenido = parar_.load();
  for (auto &scheduled : s.programa)
    if (!scheduled.estado) {
      scheduled.estado = s.detenido || s.limiteAlcanzado ? 3 : 2;
      scheduled.aplicadoMs = int(s.tiempoMs);
      event("suceso_omitido", Eje::NorteSur, 0,
            "[PROGRAMA #" + std::to_string(scheduled.id) +
                "] La ejecución terminó antes de aplicarlo.",
            int(s.tiempoMs));
    }
  for (auto &incident : s.incidentes)
    if (incident.activo)
      terminarIncidente(incident, s.tiempoMs, true);
  for (auto &v : s.vehiculos) {
    if (v.accidentado && !v.retirado) {
      v.visible = false;
      v.etapa = 6;
      v.retirado = true;
      ++s.retirados;
      event(
          "retirado", v.eje, v.id,
          "[RETIRADO] Accidentado eliminado al cerrar la ejecución; sin sumar "
          "a completados.",
          int(s.tiempoMs), 0, v.carril);
    }
    v.admiteIncidente = false;
    v.admiteColision = false;
    v.imprudente = false;
    v.cambiandoCarril = false;
    v.enPausa = false;
    v.incidente = 0;
    v.implicado = false;
  }
  for (auto &c : s.intersecciones) {
    c.fase = 0;
    c.ocupado = false;
    c.activos = 0;
  }
  if (s.detenido)
    for (auto &v : s.vehiculos)
      if (v.etapa == 3)
        v.visible = false;
  event(s.limiteAlcanzado ? "limite"
        : s.detenido      ? "detenido"
                          : "fin",
        Eje::NorteSur, 0,
        s.limiteAlcanzado
            ? "Límite de tiempo alcanzado; comparación incompleta."
        : s.detenido
            ? "Red detenida; los vehículos pendientes no se cuentan "
              "como completados."
            : "Simulación finalizada: " +
                  std::to_string(s.resumen.totalAtendidos()) +
                  " viajes completados de " + std::to_string(s.previstos) +
                  "; " + std::to_string(s.accidentados()) +
                  " accidentados sin completar.",
        s.tiempoMs);
}
