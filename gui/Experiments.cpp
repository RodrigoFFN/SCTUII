#include "SimulationController.hpp"
#include <QJsonDocument>
#include <QSaveFile>
#include <QStringConverter>
#include <QTextStream>
#include <cmath>

QVariantMap SimulationController::experiment() const {
  QVariantList program;
  for (const auto &p : experiment_.programa)
    program.append(QVariantMap{{"time", p.instanteMs},
                               {"duration", p.duracionMs},
                               {"allLanes", p.todoSentido},
                               {"type", int(p.tipo)},
                               {"location", int(p.lugar)},
                               {"target", p.objetivo}});
  return {{"laneChanges", experiment_.cambiosCarril},
          {"random", experiment_.aleatorios},
          {"seed", experiment_.semilla},
          {"count", experiment_.cantidad},
          {"start", experiment_.inicioMs},
          {"interval", experiment_.intervaloMs},
          {"duration", experiment_.duracionMs},
          {"type", int(experiment_.tipoAleatorio)},
          {"limit", experiment_.limiteMs},
          {"program", program}};
}
bool SimulationController::configureExperiment(const QVariantMap &settings) {
  if (status_.value("running").toBool())
    return false;
  try {
    auto next = experiment_;
    auto integer = [&](const char *key, int current) {
      if (!settings.contains(key))
        return current;
      bool ok = false;
      double d = settings.value(key).toDouble(&ok);
      if (!ok || !std::isfinite(d) || std::floor(d) != d || d < 0 ||
          d > 1000000)
        throw std::invalid_argument("Configuración numérica no válida.");
      return int(d);
    };
    if (settings.contains("laneChanges"))
      next.cambiosCarril = settings.value("laneChanges").toBool();
    if (settings.contains("random"))
      next.aleatorios = settings.value("random").toBool();
    next.semilla = integer("seed", next.semilla);
    next.cantidad = integer("count", next.cantidad);
    next.inicioMs = integer("start", next.inicioMs);
    next.intervaloMs = integer("interval", next.intervaloMs);
    next.duracionMs = integer("duration", next.duracionMs);
    next.tipoAleatorio = TipoSuceso(integer("type", int(next.tipoAleatorio)));
    next.limiteMs = integer("limit", next.limiteMs);
    if (settings.contains("program")) {
      next.programa.clear();
      for (const auto &item : settings.value("program").toList()) {
        const auto p = item.toMap();
        SucesoProgramado q;
        auto read = [&](const char *key) {
          bool ok = false;
          double n = p.value(key).toDouble(&ok);
          if (!ok || !std::isfinite(n) || std::floor(n) != n || n < 0 ||
              n > 1000000)
            throw std::invalid_argument(
                "Revisa los valores del evento programado.");
          return int(n);
        };
        q.instanteMs = read("time");
        q.duracionMs = read("duration");
        q.tipo = TipoSuceso(read("type"));
        q.lugar = LugarSuceso(read("location"));
        q.objetivo = read("target");
        q.todoSentido = p.value("allLanes").toBool();
        if (q.tipo == TipoSuceso::Colision && q.lugar != LugarSuceso::Calle &&
            q.lugar != LugarSuceso::Cualquiera)
          throw std::invalid_argument(
              "Los alcances controlados necesitan una recta.");
        next.programa.push_back(q);
      }
    }
    next.validar();
    auto previous = experiment();
    experiment_ = next;
    if (experiment() == previous)
      return true;
    comparison_.reset();
    comparisonView_.clear();
    schedule_.clear();
    emit experimentChanged();
    emit comparisonChanged();
    emit scheduleChanged();
    return true;
  } catch (const std::exception &e) {
    setMessage(QString::fromUtf8(e.what()), true);
    return false;
  }
}
bool SimulationController::provokeCrash() {
  if (!network_ || !status_.value("running").toBool() || stopping_)
    return false;
  for (const auto &v : network_->instantanea().vehiculos)
    if (v.admiteColision) {
      if (provokeCollision(v.id, 2)) {
        selectVehicle(v.id);
        return true;
      }
    }
  setMessage("Espera a que dos vehículos se sigan en una recta; el botón se "
             "habilita cuando pueden chocar.",
             true);
  return false;
}
bool SimulationController::provokeCollision(int vehicle, int seconds) {
  if (!network_ || stopping_ || seconds < 1 || seconds > 120)
    return false;
  std::string error;
  if (!network_->provocarColision(vehicle, seconds * 1000, &error)) {
    setMessage(QString::fromStdString(error), true);
    return false;
  }
  pollNetwork();
  setMessage("El vehículo alcanzará al de delante. Al chocar, ambos se "
             "registran sin completar y desaparecen tras el retiro.");
  return true;
}
bool SimulationController::startComparison(int count, int arrival, int crossing,
                                           int green, int red, bool adaptive) {
  if (status_.value("running").toBool() || !mapEditor_.active())
    return false;
  try {
    ConfiguracionSimulacion c;
    c.vehiculosPorEje = count;
    c.intervaloLlegadaMs = arrival;
    c.tiempoCruceMs = crossing;
    c.duracionVerdeMs = green;
    c.duracionTodoRojoMs = red;
    c.adaptativo = adaptive;
    c.mostrarConsola = false;
    auto next =
        std::make_shared<ComparadorVial>(mapEditor_.map(), c, experiment_);
    reset();
    comparison_ = next;
    comparisonMetadata_ = {
        {"version", "1.14.0"},
        {"map", QString::fromUtf8(mapEditor_.serializedMap())},
        {"experiment", experiment()},
        {"vehiclesPerEntry", count},
        {"arrivalMs", arrival},
        {"crossingMs", crossing},
        {"greenMs", green},
        {"redMs", red},
        {"adaptive", adaptive}};
    mapEditor_.setLocked(true);
    status_["running"] = true;
    status_["network"] = true;
    status_["expected"] = count * mapEditor_.entranceCount();
    emit statusChanged();
    comparisonView_ = {{"running", true},
                       {"label", "Ejecutando referencia sin incidentes…"}};
    emit comparisonChanged();
    worker_ = std::thread([next] { next->ejecutar(); });
    pollTimer_.start();
    return true;
  } catch (const std::exception &e) {
    setMessage(QString::fromUtf8(e.what()), true);
    return false;
  }
}
void SimulationController::pollComparison() {
  auto result = comparison_->resultado();
  if (result.fase < 3) {
    comparisonView_ = {{"running", true},
                       {"label", result.fase < 2
                                     ? "1 / 2 · Referencia sin incidentes"
                                     : "2 / 2 · Escenario con incidentes"}};
    emit comparisonChanged();
    return;
  }
  auto metrics = [](const InstantaneaRed &s) {
    int applied = 0, omitted = 0;
    for (const auto &p : s.programa) {
      applied += p.estado == 1;
      omitted += p.estado == 2 || p.estado == 3;
    }
    return QVariantMap{
        {"served", s.resumen.totalAtendidos()},
        {"retired", s.retirados},
        {"crashed", s.accidentados()},
        {"planned", s.previstos},
        {"eligible", s.previstosValidos()},
        {"pending", s.previstosValidos() - s.resumen.totalAtendidos()},
        {"elapsed", QVariant::fromValue<qlonglong>(s.tiempoMs)},
        {"wait", s.resumen.esperaPromedio()},
        {"queue", s.colaMaxima},
        {"changes", s.cambiosCarril},
        {"incidents", int(s.incidentes.size())},
        {"collisions", s.colisiones},
        {"applied", applied},
        {"omitted", omitted}};
  };
  bool complete =
      !result.cancelado && result.error.empty() &&
      !result.base.limiteAlcanzado && !result.escenario.limiteAlcanzado &&
      result.base.resumen.totalAtendidos() + result.base.retirados ==
          result.base.previstos &&
      result.escenario.resumen.totalAtendidos() + result.escenario.retirados ==
          result.escenario.previstos;
  comparisonView_ = {{"running", false},
                     {"complete", complete},
                     {"label", result.cancelado ? "Comparación cancelada"
                               : complete       ? "Comparación terminada"
                                                : "Comparación incompleta"},
                     {"base", metrics(result.base)},
                     {"scenario", metrics(result.escenario)}};
  schedule_.clear();
  for (const auto &p : result.escenario.programa)
    schedule_.append(QVariantMap{{"id", p.id},
                                 {"time", p.instanteMs},
                                 {"applied", p.aplicadoMs},
                                 {"state", p.estado},
                                 {"vehicle", p.vehiculo},
                                 {"incident", p.incidente},
                                 {"type", int(p.tipo)}});
  status_["running"] = false;
  status_["finished"] = true;
  status_["stopped"] = result.cancelado;
  stopping_ = false;
  mapEditor_.setLocked(false);
  pollTimer_.stop();
  emit statusChanged();
  emit comparisonChanged();
  emit scheduleChanged();
  setMessage(result.error.empty()
                 ? "Comparación lista en Experimentos. La espera media incluye "
                   "solo los viajes completados."
                 : QString::fromStdString(result.error),
             !result.error.empty());
}
bool SimulationController::exportComparison(const QUrl &url) {
  if (!comparison_ || status_.value("running").toBool() ||
      !comparisonView_.contains("base"))
    return false;
  if (!url.isLocalFile()) {
    setMessage("Elige un archivo local para exportar.", true);
    return false;
  }
  QSaveFile file(url.toLocalFile());
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
    setMessage(file.errorString(), true);
    return false;
  }
  QTextStream out(&file);
  out.setEncoding(QStringConverter::Utf8);
  auto quote = [](QString s) {
    s.replace('"', "\"\"");
    return '"' + s + '"';
  };
  out << "metadatos,"
      << quote(QString::fromUtf8(QJsonDocument::fromVariant(comparisonMetadata_)
                                     .toJson(QJsonDocument::Compact)))
      << '\n';
  out << "estado," << quote(comparisonView_.value("label").toString()) << '\n';
  out << "nota,\"Espera media solo de viajes completados; retirar vehículos "
         "cambia la muestra. No interpretar una ejecución incompleta como "
         "mejora.\"\n";
  out << "metrica,sin_incidentes,con_incidentes,diferencia\n";
  auto a = comparisonView_.value("base").toMap(),
       b = comparisonView_.value("scenario").toMap();
  for (auto it = a.begin(); it != a.end(); ++it)
    out << it.key() << ',' << it.value().toDouble() << ','
        << b.value(it.key()).toDouble() << ','
        << b.value(it.key()).toDouble() - it.value().toDouble() << '\n';
  out << "suceso,previsto_ms,aplicado_ms,estado,vehiculo,incidente\n";
  for (const auto &p : comparison_->resultado().escenario.programa)
    out << p.id << ',' << p.instanteMs << ',' << p.aplicadoMs << ',' << p.estado
        << ',' << p.vehiculo << ',' << p.incidente << '\n';
  out.flush();
  if (out.status() != QTextStream::Ok || !file.commit()) {
    setMessage("No se pudo guardar la comparación.", true);
    return false;
  }
  setMessage("Comparación y configuración exportadas.");
  return true;
}
