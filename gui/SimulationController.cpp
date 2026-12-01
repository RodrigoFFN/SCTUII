#include "SimulationController.hpp"
#include "GeometriaVial.hpp"
#include <QSaveFile>
#include <QStringConverter>
#include <QTextStream>
#include <algorithm>

namespace {
QString axisName(Eje axis) {
  return axis == Eje::NorteSur ? QStringLiteral("N–S") : QStringLiteral("E–O");
}
QString csv(QString value) {
  value.replace('"', QStringLiteral("\"\""));
  return QStringLiteral("\"") + value + QStringLiteral("\"");
}
} // namespace
int EventLogModel::rowCount(const QModelIndex &parent) const {
  return parent.isValid() ? 0 : static_cast<int>(events_.size());
}
QVariant EventLogModel::data(const QModelIndex &index, int role) const {
  if (!index.isValid() || index.row() < 0 || index.row() >= rowCount())
    return {};
  const auto &event =
      events_[events_.size() - 1 - static_cast<size_t>(index.row())];
  switch (role) {
  case Time:
    return event.transcurridosMs;
  case Type:
    return QString::fromStdString(event.tipo);
  case Axis:
    return event.vehiculoId ||
                   (event.tipo == "fase" &&
                    event.descripcion.find("VERDE") != std::string::npos)
               ? axisName(event.eje)
               : QStringLiteral("—");
  case Id:
    return event.vehiculoId;
  case Description:
    return QString::fromStdString(event.descripcion);
  default:
    return {};
  }
}
QHash<int, QByteArray> EventLogModel::roleNames() const {
  return {{Time, "eventTime"},
          {Type, "eventType"},
          {Axis, "eventAxis"},
          {Id, "eventId"},
          {Description, "eventDescription"}};
}
void EventLogModel::append(const std::vector<EventoSimulacion> &events) {
  if (events.size() <= events_.size())
    return;
  const size_t first = events_.size();
  beginInsertRows({}, 0, static_cast<int>(events.size() - first) - 1);
  events_.insert(events_.end(), events.begin() + first, events.end());
  endInsertRows();
}
void EventLogModel::clear() {
  if (events_.empty())
    return;
  beginResetModel();
  events_.clear();
  endResetModel();
}
SimulationController::SimulationController(QObject *parent) : QObject(parent) {
  eventProxy_.setSourceModel(&eventModel_);
  eventProxy_.setFilterRole(EventLogModel::Type);
  clock_.start();
  snapshotClock_.start();
  connect(&mapEditor_, &MapController::activeChanged, this,
          &SimulationController::reset);
  connect(&mapEditor_, &MapController::documentChanged, this, [this] {
    if ((network_ || comparison_) && !status_.value("running").toBool())
      reset();
  });
  connect(&pollTimer_, &QTimer::timeout, this, &SimulationController::poll);
  connect(&frameTimer_, &QTimer::timeout, this, &SimulationController::animate);
  pollTimer_.setTimerType(Qt::PreciseTimer);
  frameTimer_.setTimerType(Qt::PreciseTimer);
  pollTimer_.setInterval(35);
  frameTimer_.setInterval(16);
  poll();
}
SimulationController::~SimulationController() {
  pollTimer_.stop();
  frameTimer_.stop();
  if (simulator_ && monitor_.ejecutando()) {
    cancel_.store(true);
    simulator_->solicitarDetencion();
  }
  if (network_)
    network_->solicitarDetencion();
  if (comparison_)
    comparison_->detener();
  join();
}
void SimulationController::join() {
  if (worker_.joinable())
    worker_.join();
}
void SimulationController::setMessage(const QString &text, bool error) {
  if (message_ == text && messageIsError_ == error)
    return;
  message_ = text;
  messageIsError_ = error;
  emit messageChanged();
}
void SimulationController::clearMessage() { setMessage({}); }
bool SimulationController::start(int count, int arrival, int crossing,
                                 int green, int red, bool adaptive) {
  if (status_.value("running").toBool())
    return false;
  join();
  comparison_.reset();
  comparisonView_.clear();
  emit comparisonChanged();
  clearMessage();
  try {
    ConfiguracionSimulacion c;
    c.vehiculosPorEje = count;
    c.intervaloLlegadaMs = arrival;
    c.tiempoCruceMs = crossing;
    c.duracionVerdeMs = green;
    c.duracionTodoRojoMs = red;
    c.adaptativo = adaptive;
    c.mostrarConsola = false;
    c.validar();
    if (mapEditor_.active()) {
      auto next =
          std::make_shared<SimuladorRed>(mapEditor_.map(), c, experiment_);
      next->establecerVelocidad(playbackSpeed());
      clearVehicleSelection();
      clearIncidents();
      networkCars_.clear();
      network_ = next;
      simulator_.reset();
      networkAdaptive_ = adaptive;
      stopping_ = false;
      frameTimer_.stop();
      vehicles_.clear();
      eventModel_.clear();
      history_.clear();
      eventCount_ = 0;
      ++run_;
      emit eventsChanged();
      emit historyChanged();
      mapEditor_.setLocked(true);
      worker_ = std::thread([next] {
        try {
          next->ejecutar();
        } catch (const std::exception &e) {
          next->fallar(e.what());
        } catch (...) {
          next->fallar("Error desconocido en la red");
        }
      });
      pollNetwork();
      if (status_.value("running").toBool())
        pollTimer_.start();
      return true;
    }
    clearVehicleSelection();
    clearIncidents();
    networkCars_.clear();
    network_.reset();
    junctions_.clear();
    simulator_ = std::make_shared<Simulador>(
        c, [this](const auto &e, const auto &stats, const auto &state) {
          monitor_.registrar(e, stats, state);
        });
    cancel_.store(false);
    stopping_ = false;
    simulator_->establecerVelocidad(playbackSpeed());
    monitor_.iniciar(c, simulator_->reloj());
    mapEditor_.setLocked(true);
    auto simulator = simulator_;
    worker_ = std::thread([this, simulator] {
      try {
        auto result = simulator->ejecutar();
        monitor_.finalizar(result, cancel_.load());
      } catch (const std::exception &e) {
        monitor_.fallar(e.what());
      } catch (...) {
        monitor_.fallar("Error desconocido del simulador");
      }
    });
    poll();
    if (snapshot_.ejecutando)
      pollTimer_.start();
    if (snapshot_.ejecutando || snapshot_.terminado) {
      previousFrame_ = clock_.elapsed();
      frameTimer_.start();
    }
    return true;
  } catch (const std::exception &e) {
    if (monitor_.ejecutando())
      monitor_.fallar(e.what());
    setMessage(QString::fromUtf8(e.what()), true);
    mapEditor_.setLocked(false);
    poll();
    return false;
  }
}
void SimulationController::setEventFilter(int filter) {
  if (filter < 0 || filter > 2 || eventFilter_ == filter)
    return;
  eventFilter_ = filter;
  eventProxy_.setFilterRegularExpression(
      filter == 1 ? "^(colision|incidente.*|retirado|imprudencia.*|suceso_.*)$"
      : filter == 2 ? "^fase$"
                    : "");
  emit eventsChanged();
}
void SimulationController::togglePause() {
  if (!network_ || comparison_ || stopping_ ||
      !status_.value("running").toBool())
    return;
  network_->establecerPausa(!status_.value("paused").toBool());
  pollNetwork();
}
double SimulationController::playbackSpeed() const {
  static constexpr double factors[] = {.25, .5, 1., 2., 4.};
  return factors[playbackSpeedIndex_];
}
void SimulationController::setPlaybackSpeedIndex(int index) {
  if (index < 0 || index > 4 || index == playbackSpeedIndex_ || stopping_ ||
      (comparison_ && status_.value("running").toBool()))
    return;
  playbackSpeedIndex_ = index;
  if (network_) network_->establecerVelocidad(playbackSpeed());
  if (simulator_) simulator_->establecerVelocidad(playbackSpeed());
  emit playbackSpeedChanged();
  // Refrescar el reloj y su interpolación al cambiar el factor en marcha.
  poll();
}
void SimulationController::stop() {
  if (comparison_ && status_.value("running").toBool()) {
    stopping_ = true;
    comparison_->detener();
    emit statusChanged();
    return;
  }
  if (network_) {
    if (!status_.value("running").toBool() || stopping_)
      return;
    stopping_ = true;
    network_->solicitarDetencion();
    emit statusChanged();
    return;
  }
  if (!simulator_ || !monitor_.ejecutando() || stopping_)
    return;
  stopping_ = true;
  cancel_.store(true);
  simulator_->solicitarDetencion();
  emit statusChanged();
}
void SimulationController::reset() {
  if (status_.value("running").toBool())
    return;
  join();
  clearVehicleSelection();
  clearIncidents();
  networkCars_.clear();
  network_.reset();
  comparison_.reset();
  comparisonView_.clear();
  schedule_.clear();
  emit comparisonChanged();
  emit scheduleChanged();
  simulator_.reset();
  junctions_.clear();
  vehicles_.clear();
  eventModel_.clear();
  history_.clear();
  eventCount_ = 0;
  emit eventsChanged();
  emit historyChanged();
  stopping_ = false;
  clearMessage();
  monitor_.reiniciarVista();
  poll();
}
void SimulationController::setSceneExtent(double horizontal, double vertical) {
  vehicles_.setExtent(horizontal, vertical);
  if (!network_ && !frameTimer_.isActive())
    animate();
}
void SimulationController::setReducedMotion(bool reduced) {
  vehicles_.setReducedMotion(reduced);
  if (!network_ && !frameTimer_.isActive())
    animate();
}
void SimulationController::poll() {
  if (comparison_) {
    pollComparison();
    return;
  }
  if (network_) {
    pollNetwork();
    return;
  }
  auto s = monitor_.instantanea();
  if (run_ != s.ejecucion) {
    run_ = s.ejecucion;
    eventCount_ = 0;
    eventModel_.clear();
    history_.clear();
    emit eventsChanged();
    emit historyChanged();
  }
  if (!s.ejecutando) {
    mapEditor_.setLocked(false);
    stopping_ = false;
    pollTimer_.stop();
    if (!s.terminado)
      frameTimer_.stop();
  }
  const auto &r = s.resumen;
  const QString phase = s.estado.norteSur == Luz::Verde    ? "ns"
                        : s.estado.esteOeste == Luz::Verde ? "eo"
                                                           : "rojo";
  QVariantMap next{{"runId", QVariant::fromValue<qulonglong>(s.ejecucion)},
                   {"running", s.ejecutando},
                   {"finished", s.terminado},
                   {"stopped", s.detenido},
                   {"phase", phase},
                   {"occupied", s.estado.ocupado},
                   {"elapsed", QVariant::fromValue<qlonglong>(s.tiempoMs)},
                   {"generated", r.totalGenerados()},
                   {"served", r.totalAtendidos()},
                   {"pending", r.pendientes()},
                   {"wait", r.esperaPromedio()},
                   {"nsGenerated", r.generadosNS},
                   {"nsServed", r.atendidosNS},
                   {"eoGenerated", r.generadosEO},
                   {"eoServed", r.atendidosEO},
                   {"nsWait", r.esperaPromedioNS()},
                   {"eoWait", r.esperaPromedioEO()},
                   {"expected", 2 * s.config.vehiculosPorEje},
                   {"network", false},
                   {"crossings", 0},
                   {"adaptive", s.config.adaptativo},
                   {"error", QString::fromStdString(s.error)}};
  if (next != status_) {
    status_ = next;
    emit statusChanged();
  }
  if (!s.error.empty())
    setMessage(QString::fromStdString(s.error), true);
  if (s.historial.size() != eventCount_) {
    eventModel_.append(s.historial);
    for (size_t i = eventCount_; i < s.historial.size(); ++i) {
      const auto &e = s.historial[i];
      if (e.tipo == "paso") {
        history_.append(
            QVariantMap{{"time", e.transcurridosMs},
                        {"total", static_cast<int>(history_.size()) + 1}});
      }
    }
    eventCount_ = s.historial.size();
    emit eventsChanged();
    emit historyChanged();
  }
  // El reloj visual interpola entre instantaneas; conserva el tiempo al
  // terminar.
  const bool clockChanged = s.ejecutando || snapshot_.ejecutando ||
                            s.ejecucion != snapshot_.ejecucion;
  snapshot_ = std::move(s);
  if (clockChanged)
    snapshotClock_.restart();
  const int ns = hiddenNS(), eo = hiddenEO();
  vehicles_.sync(snapshot_);
  if (ns != hiddenNS() || eo != hiddenEO())
    emit queuesChanged();
}
void SimulationController::animate() {
  if (network_)
    return;
  const qint64 now = clock_.elapsed();
  const double dt = std::clamp((now - previousFrame_) / 1000.0, 0.0, 0.05);
  previousFrame_ = now;
  const int ns = hiddenNS(), eo = hiddenEO();
  const double factor = snapshot_.ejecutando ? playbackSpeed() : 1.;
  const double elapsed = snapshot_.tiempoMs +
      std::min<qint64>(snapshotClock_.elapsed(), snapshot_.ejecutando ? 50 : 3000) * factor;
  vehicles_.frame(dt * factor, elapsed);
  if (ns != hiddenNS() || eo != hiddenEO())
    emit queuesChanged();
  if (!snapshot_.ejecutando &&
      (!snapshot_.terminado || snapshotClock_.elapsed() > 3100))
    frameTimer_.stop();
}
bool SimulationController::exportCsv(const QUrl &file) {
  if (!file.isLocalFile() || eventCount() == 0)
    return false;
  QSaveFile output(file.toLocalFile());
  if (!output.open(QIODevice::WriteOnly | QIODevice::Text)) {
    setMessage(output.errorString(), true);
    return false;
  }
  QTextStream out(&output);
  out.setEncoding(QStringConverter::Utf8);
  out << "tipo,eje,id,tiempo_ms,descripcion";
  if (network_)
    out << ",interseccion,tramo,carril,incidente";
  out << '\n';
  const auto history = network_ ? network_->instantanea().eventos
                                : monitor_.instantanea().historial;
  for (const auto &e : history) {
    out << csv(QString::fromStdString(e.tipo)) << ','
        << csv(e.vehiculoId ||
                       (e.tipo == "fase" &&
                        e.descripcion.find("VERDE") != std::string::npos)
                   ? axisName(e.eje)
                   : QStringLiteral("—"))
        << ',' << e.vehiculoId << ',' << e.transcurridosMs << ','
        << csv(QString::fromStdString(e.descripcion));
    if (network_)
      out << ',' << e.interseccionId << ',' << e.tramoId << ',' << e.carrilId
          << ',' << e.incidenteId;
    out << '\n';
  }
  out.flush();
  if (out.status() != QTextStream::Ok || !output.commit()) {
    setMessage("No se pudo guardar el CSV.", true);
    return false;
  }
  setMessage("Bitácora exportada correctamente.");
  return true;
}

void SimulationController::clearIncidents() {
  incidentIds_.clear();
  incidentStates_.clear();
  emit incidentListChanged();
  emit incidentsChanged();
}
bool SimulationController::createIncident(int vehicle, bool allLanes,
                                          int seconds) {
  if (!network_ || !status_.value("running").toBool() || stopping_) {
    setMessage("Inicia un mapa del editor para crear incidentes.", true);
    return false;
  }
  if (seconds < 0 || seconds > 120) {
    setMessage("Elige de 1 a 120 segundos, o despeje manual.", true);
    return false;
  }
  std::string error;
  int id = network_->crearIncidente(vehicle, allLanes, seconds * 1000, &error);
  if (!id) {
    setMessage(QString::fromStdString(error), true);
    return false;
  }
  pollNetwork();
  setMessage(
      QString("Incidente #%1 creado. Puedes despejarlo desde el panel derecho.")
          .arg(id));
  return true;
}
bool SimulationController::resolveIncident(int id) {
  if (!network_ || !network_->resolverIncidente(id)) {
    setMessage("Ese incidente ya no está activo.", true);
    return false;
  }
  pollNetwork();
  setMessage(
      QString("Incidente #%1 resuelto. La circulación se reanuda.").arg(id));
  return true;
}
void SimulationController::pollNetwork() {
  const auto s = network_->instantanea();
  const auto &r = s.resumen;
  QVariantList ids;
  QVariantMap incidents;
  int active = 0;
  for (const auto &incident : s.incidentes) {
    ids.append(incident.id);
    active += incident.activo;
    long long elapsed =
        (incident.activo ? s.tiempoMs : incident.finMs) - incident.inicioMs;
    incidents.insert(
        QString::number(incident.id),
        QVariantMap{
            {"id", incident.id},
            {"node", incident.nodo},
            {"collision", incident.colision},
            {"involvedCount", int(incident.implicados.size())},
            {"vehicle", incident.vehiculo},
            {"road", incident.tramo},
            {"laneNumber", incident.numeroCarril},
            {"allLanes", incident.todoSentido},
            {"active", incident.activo},
            {"cancelled", incident.cancelado},
            {"elapsed", QVariant::fromValue<qlonglong>(elapsed)},
            {"duration", incident.duracionMs},
            {"remaining", QVariant::fromValue<qlonglong>(
                              incident.activo && incident.duracionMs
                                  ? std::max(0LL, incident.duracionMs - elapsed)
                                  : 0)},
            {"affected", incident.afectados},
            {"queue", incident.colaActual},
            {"maxQueue", incident.colaMaxima},
            {"x", incident.x},
            {"y", incident.y},
            {"heading", incident.angulo},
            {"barrierX", incident.barreraX},
            {"barrierY", incident.barreraY},
            {"width", incident.ancho}});
  }
  incidentStates_ = incidents;
  if (ids != incidentIds_) {
    incidentIds_ = ids;
    emit incidentListChanged();
  }
  emit incidentsChanged();
  QVariantMap junctions;
  bool occupied = false;
  for (const auto &c : s.intersecciones) {
    junctions.insert(QString::number(c.id),
                     QVariantMap{{"phase", c.rotonda     ? "ceda"
                                           : c.curva     ? "libre"
                                           : c.fase == 1 ? "ns"
                                           : c.fase == 3 ? "eo"
                                                         : "rojo"},
                                 {"occupied", c.ocupado},
                                 {"active", c.activos},
                                 {"passed", c.pasos},
                                 {"queueNS", c.colaNS},
                                 {"queueEO", c.colaEO}});
    occupied |= c.ocupado;
  }
  junctions_ = junctions;
  status_ = {{"runId", QVariant::fromValue<qulonglong>(run_)},
             {"running", s.ejecutando},
             {"paused", s.pausado},
             {"canPause", s.ejecutando},
             {"finished", s.terminado},
             {"stopped", s.detenido},
             {"phase", "rojo"},
             {"occupied", occupied},
             {"elapsed", QVariant::fromValue<qlonglong>(s.tiempoMs)},
             {"generated", r.totalGenerados()},
             {"served", r.totalAtendidos()},
             {"pending", s.pendientesValidos()},
             {"retired", s.retirados},
             {"laneChanges", s.cambiosCarril},
             {"collisions", s.colisiones},
             {"wait", r.esperaPromedio()},
             {"nsGenerated", r.generadosNS},
             {"nsServed", r.atendidosNS},
             {"eoGenerated", r.generadosEO},
             {"eoServed", r.atendidosEO},
             {"nsWait", r.esperaPromedioNS()},
             {"eoWait", r.esperaPromedioEO()},
             {"expected", s.previstos},
             {"planned", s.previstos},
             {"excluded", s.accidentados()},
             {"nsExcluded", s.accidentadosNS},
             {"eoExcluded", s.accidentadosEO},
             {"canCrash",
              s.ejecutando && !s.pausado &&
                  std::any_of(s.vehiculos.begin(), s.vehiculos.end(),
                              [](const auto &v) { return v.admiteColision; })},
             {"adaptive", networkAdaptive_},
             {"error", QString::fromStdString(s.error)},
             {"network", true},
             {"crossings", s.cruces},
             {"turns", s.giros},
             {"activeIncidents", active},
             {"incidentCount", int(s.incidentes.size())}};
  emit statusChanged();
  QVariantList program;
  for (const auto &p : s.programa)
    program.append(QVariantMap{{"id", p.id},
                               {"time", p.instanteMs},
                               {"applied", p.aplicadoMs},
                               {"state", p.estado},
                               {"vehicle", p.vehiculo},
                               {"incident", p.incidente},
                               {"type", int(p.tipo)}});
  if (program != schedule_) {
    schedule_ = program;
    emit scheduleChanged();
  }
  vehicles_.syncNetwork(s.vehiculos);
  networkCars_ = s.vehiculos;
  refreshVehicleSelection();
  if (s.eventos.size() != eventCount_) {
    eventModel_.append(s.eventos);
    for (size_t i = eventCount_; i < s.eventos.size(); ++i)
      if (s.eventos[i].tipo == "salida")
        history_.append(QVariantMap{{"time", s.eventos[i].transcurridosMs},
                                    {"total", history_.size() + 1}});
    eventCount_ = s.eventos.size();
    emit eventsChanged();
    emit historyChanged();
  }
  if (!s.error.empty())
    setMessage(QString::fromStdString(s.error), true);
  if (!s.ejecutando) {
    stopping_ = false;
    pollTimer_.stop();
    mapEditor_.setLocked(false);
  }
}

void SimulationController::clearVehicleSelection() {
  selectedVehicleId_ = 0;
  selectedPath_.clear();
  selectedVehicle_.clear();
  selectedRoute_.clear();
  emit vehicleSelectionChanged();
  emit selectedRouteChanged();
}

bool SimulationController::selectVehicle(int id) {
  auto it = std::find_if(networkCars_.begin(), networkCars_.end(),
                         [&](const auto &v) { return v.id == id; });
  if (!network_ || it == networkCars_.end())
    return false;
  selectedVehicleId_ = id;
  selectedPath_ = it->ruta;
  selectedRoute_.clear();
  auto graph = mapEditor_.map().carrilesDirigidos();
  auto append = [&](PuntoVial p) {
    selectedRoute_.append(QVariantMap{{"x", p.x}, {"y", p.y}});
  };
  auto first = graph.tramo(it->ruta.front());
  auto direction = direccion(graph, first->id);
  append(centro(*graph.nodo(first->desde)) +
         PuntoVial{-direction.y, direction.x} *
             MapaVial::desplazamiento(*first));
  for (size_t i = 1; i < it->ruta.size(); ++i) {
    auto node = graph.nodo(graph.tramo(it->ruta[i - 1])->hasta);
    TrayectoriaVial turn(graph, it->ruta[i - 1], it->ruta[i],
                         node->tipo == TipoNodo::Curva || it->bus ? 23 : 20);
    append(turn.inicio);
    for (int j = 1; j <= 32; ++j)
      append(turn.punto(j / 32.0));
  }
  auto last = graph.tramo(it->ruta.back());
  direction = direccion(graph, last->id);
  append(centro(*graph.nodo(last->hasta)) +
         PuntoVial{-direction.y, direction.x} *
             MapaVial::desplazamiento(*last));
  emit selectedRouteChanged();
  refreshVehicleSelection();
  return true;
}

bool SimulationController::selectVehicleAt(double x, double y,
                                           double tolerance) {
  if (!std::isfinite(x) || !std::isfinite(y))
    return false;
  tolerance = std::clamp(tolerance, 0.0, 25.0);
  double nearest = 1e20;
  int chosen = 0;
  for (const auto &v : networkCars_)
    if (v.visible) {
      double a = (v.angulo - 90) * 3.141592653589793 / 180;
      PuntoVial delta{x - v.x, y - v.y}, u{std::cos(a), std::sin(a)};
      if (std::abs(producto(delta, u)) <= (v.bus ? 23 : 20) + tolerance &&
          std::abs(producto(delta, {-u.y, u.x})) <=
              (v.bus ? 13 : 11.5) + tolerance) {
        double d = producto(delta, delta);
        if (d < nearest) {
          nearest = d;
          chosen = v.id;
        }
      }
    }
  return chosen && selectVehicle(chosen);
}

void SimulationController::refreshVehicleSelection() {
  if (!selectedVehicleId_)
    return;
  auto it =
      std::find_if(networkCars_.begin(), networkCars_.end(),
                   [&](const auto &v) { return v.id == selectedVehicleId_; });
  if (it == networkCars_.end()) {
    clearVehicleSelection();
    return;
  }
  const auto &v = *it;
  if (selectedPath_ != v.ruta) {
    selectVehicle(v.id);
    return;
  }
  QString reason;
  switch (v.motivo) {
  case MotivoEspera::Cola:
    reason = "Cola delante";
    break;
  case MotivoEspera::Semaforo:
    reason = "Semáforo rojo";
    break;
  case MotivoEspera::SalidaBloqueada:
    reason = "Salida del cruce bloqueada";
    break;
  case MotivoEspera::Trayectoria:
    reason = "Trayectoria ocupada";
    break;
  case MotivoEspera::CederRotonda:
    reason = "Cediendo el paso en la rotonda";
    break;
  case MotivoEspera::Incidente:
    reason = v.accidentado ? "Choque detectado · esperando retiro"
             : v.implicado
                 ? "Vehículo detenido por incidente"
                 : "Esperando por incidente #" + QString::number(v.incidente);
    break;
  case MotivoEspera::Prioridad:
    reason = "Esperando para girar a la izquierda";
    break;
  default:
    break;
  }
  bool completed = v.etapa == 4;
  bool stopped = status_.value("stopped").toBool() && !completed;
  QString state = v.retirado          ? "Retirado tras el choque"
                  : v.imprudente      ? "Conducción imprudente"
                  : v.cambiandoCarril ? "Cambiando de carril"
                  : v.enPausa         ? reason
                  : completed         ? "Viaje completado"
                  : stopped           ? "Simulación detenida"
                  : v.etapa == 2      ? reason
                  : v.etapa == 3      ? (v.enRotonda ? "Circulando en rotonda"
                                         : v.girando ? "Girando"
                                                     : "Cruzando")
                                      : "Circulando";
  selectedVehicle_ = {
      {"id", v.id},
      {"type", v.bus ? "Bus" : "Auto"},
      {"origin", v.origen},
      {"destination", v.destino},
      {"road", v.tramo},
      {"lane", v.carril},
      {"laneNumber", v.numeroCarril},
      {"incident", v.incidente},
      {"node", v.cruce},
      {"retired", v.retirado},
      {"crashed", v.accidentado},
      {"canCollide",
       v.admiteColision && status_.value("running").toBool() && !stopping_},
      {"involved", v.implicado},
      {"canCreateIncident",
       v.admiteIncidente && status_.value("running").toBool() && !stopping_},
      {"state", state},
      {"reason", reason},
      {"waiting", !stopped && v.etapa == 2},
      {"completed", completed},
      {"visible", v.visible},
      {"waitMs", QVariant::fromValue<qlonglong>(v.esperaMs)}};
  emit vehicleSelectionChanged();
}
