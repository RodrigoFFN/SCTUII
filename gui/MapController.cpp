#include "MapController.hpp"
#include "GeometriaVial.hpp"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>

namespace {
QString kind(TipoNodo t) {
  return t == TipoNodo::Rotonda   ? "roundabout"
         : t == TipoNodo::Acceso  ? "access"
         : t == TipoNodo::Curva   ? "curve"
         : t == TipoNodo::Cruce   ? "crossing"
         : t == TipoNodo::Entrada ? "entry"
                                  : "exit";
}
QVariantMap nodeData(const NodoVial &n, const MapaVial &m) {
  int arms = 0, laneCount = 1;
  double half = 50, radius = m.radioNodo(n.id);
  bool ns = false, eo = false, twoWay = false;
  double ix = 0, iy = 0, ox = 0, oy = 0;
  std::vector<const TramoVial *> incident;
  for (const auto &r : m.tramos)
    if (r.desde == n.id || r.hasta == n.id) {
      ++arms;
      laneCount = std::max(laneCount, r.carriles);
      half = std::max(half, m.semiancho(r));
      incident.push_back(&r);
      twoWay |= r.dobleSentido;
    }
  if (n.tipo == TipoNodo::Curva && incident.size() == 2) {
    auto a = m.nodo(incident[0]->desde == n.id ? incident[0]->hasta
                                               : incident[0]->desde);
    auto b = m.nodo(incident[1]->desde == n.id ? incident[1]->hasta
                                               : incident[1]->desde);
    if (!incident[0]->dobleSentido && incident[0]->desde == n.id)
      std::swap(a, b);
    ix = (n.columna > a->columna) - (n.columna < a->columna);
    iy = (n.fila > a->fila) - (n.fila < a->fila);
    ox = (b->columna > n.columna) - (b->columna < n.columna);
    oy = (b->fila > n.fila) - (b->fila < n.fila);
  }
  QVariantList lights;
  for (const auto &r : m.dirigida().tramos)
    if (r.hasta == n.id) {
      auto a = m.nodo(r.desde);
      if (!a)
        continue;
      double dx = (n.columna > a->columna) - (n.columna < a->columna),
             dy = (n.fila > a->fila) - (n.fila < a->fila);
      ns |= dx == 0;
      eo |= dy == 0;
      lights.append(QVariantMap{{"axis", dx == 0 ? "ns" : "eo"},
                                {"x", -(radius + 5) * dx - (half + 15) * dy},
                                {"y", -(radius + 5) * dy + (half + 15) * dx}});
    }
  return {{"id", n.id},
          {"kind", kind(n.tipo)},
          {"arms", arms},
          {"laneCount", laneCount},
          {"halfWidth", half},
          {"radius", radius},
          {"ringRadius", m.radioRotonda(n.id)},
          {"lights", lights},
          {"twoWay", twoWay},
          {"hasNS", ns},
          {"hasEO", eo},
          {"inX", ix},
          {"inY", iy},
          {"outX", ox},
          {"outY", oy},
          {"column", n.columna},
          {"row", n.fila},
          {"x", (n.columna + 0.5) * 80},
          {"y", (n.fila + 0.5) * 80},
          {"signal", QVariantMap{{"custom", n.semaforos.personalizado},
                                 {"greenNS", n.semaforos.verdeNSms},
                                 {"greenEO", n.semaforos.verdeEOms},
                                 {"allRed", n.semaforos.todoRojoms},
                                 {"offset", n.semaforos.demoraInicialMs},
                                 {"first", n.semaforos.primeroNS ? "ns" : "eo"},
                                 {"adaptive", n.semaforos.adaptativo}}}};
}
int integer(const QJsonObject &o, const QString &key, int lo, int hi) {
  auto v = o[key];
  double d = v.toDouble();
  if (!v.isDouble() || !std::isfinite(d) || d != std::floor(d) || d < lo ||
      d > hi)
    throw std::runtime_error(("Campo inválido: " + key).toStdString());
  return static_cast<int>(d);
}
} // namespace
MapController::MapController(QObject *p)
    : QObject(p), map_(MapaVial::ejemplo()) {
  saved_ = json(map_);
}
void MapController::notify(const QString &s, bool e) {
  message_ = s;
  error_ = e;
  emit messageChanged();
}
void MapController::setLocked(bool v) {
  if (locked_ == v)
    return;
  locked_ = v;
  connectFrom_ = 0;
  emit lockedChanged();
  emit selectionChanged();
}
void MapController::setActive(bool v) {
  if (locked_ || active_ == v)
    return;
  active_ = v;
  emit activeChanged();
}
void MapController::setTool(const QString &v) {
  if (locked_ ||
      !QStringList{"select", "crossing", "entry", "exit", "road", "delete",
                   "draw", "curve", "signals", "eraseStreet"}
           .contains(v))
    return;
  tool_ = v;
  connectFrom_ = 0;
  emit selectionChanged();
}
QStringList MapController::errors() const {
  QStringList result;
  for (const auto &e : map_.validar())
    result << QString::fromStdString(e);
  return result;
}
bool MapController::dirty() const { return saved_ != json(map_); }
QVariantList MapController::nodes() const {
  QVariantList result;
  for (const auto &n : map_.nodos)
    result.append(nodeData(n, map_));
  return result;
}
QVariantList MapController::roads() const {
  QVariantList result;
  for (const auto &t : map_.tramos) {
    const auto *a = map_.nodo(t.desde);
    const auto *b = map_.nodo(t.hasta);
    if (!a || !b)
      continue;
    const double dx = b->columna - a->columna, dy = b->fila - a->fila;
    QVariantList arrows, dividers;
    for (int i = 0; i < t.carriles; ++i) {
      auto copy = t;
      copy.indiceCarril = i;
      arrows.append(QVariantMap{{"offset", MapaVial::desplazamiento(copy)},
                                {"reverse", false}});
      if (t.dobleSentido)
        arrows.append(QVariantMap{{"offset", -MapaVial::desplazamiento(copy)},
                                  {"reverse", true}});
    }
    if (t.dobleSentido || t.carriles == 1)
      dividers.append(QVariantMap{{"offset", 0}, {"center", true}});
    for (int i = 1; i < t.carriles; ++i) {
      double offset = t.dobleSentido ? i * 50. : (i - t.carriles / 2.) * 50;
      dividers.append(QVariantMap{{"offset", offset}, {"center", false}});
      if (t.dobleSentido)
        dividers.append(QVariantMap{{"offset", -offset}, {"center", false}});
    }
    auto trim = [&](const NodoVial *n) {
      return n->tipo == TipoNodo::Curva     ? map_.radioNodo(n->id) + 23
             : n->tipo == TipoNodo::Rotonda ? map_.radioRotonda(n->id) - 15
                                            : 0.;
    };
    result.append(
        QVariantMap{{"id", t.id},
                    {"from", t.desde},
                    {"to", t.hasta},
                    {"ax", (a->columna + 0.5) * 80},
                    {"ay", (a->fila + 0.5) * 80},
                    {"bx", (b->columna + 0.5) * 80},
                    {"by", (b->fila + 0.5) * 80},
                    {"length", std::hypot(dx, dy) * 80},
                    {"startTrim", trim(a)},
                    {"endTrim", trim(b)},
                    {"angle", std::atan2(dy, dx) * 180 / 3.141592653589793},
                    {"twoWay", t.dobleSentido},
                    {"lanes", t.carriles},
                    {"halfWidth", map_.semiancho(t)},
                    {"arrows", arrows},
                    {"dividers", dividers},
                    {"kind", "road"}});
  }
  return result;
}
QVariantList MapController::blocks() const {
  double margin = 56;
  for (auto r : map_.tramos)
    margin = std::max(margin, map_.semiancho(r) + 6);
  // La rotonda despeja solo su entorno en MapCanvas. Su radio no debe
  // reducir todas las manzanas, incluidas las que están lejos del cruce.
  std::set<double> xs{-margin, columns() * 80.0 + margin},
      ys{-margin, rows() * 80.0 + margin};
  for (const auto &t : map_.tramos) {
    const auto *a = map_.nodo(t.desde);
    const auto *b = map_.nodo(t.hasta);
    if (!a || !b)
      continue;
    if (a->columna == b->columna)
      xs.insert((a->columna + .5) * 80);
    if (a->fila == b->fila)
      ys.insert((a->fila + .5) * 80);
  }
  QVariantList out;
  int i = 0;
  for (auto x = std::next(xs.begin()); x != xs.end(); ++x)
    for (auto y = std::next(ys.begin()); y != ys.end(); ++y) {
      auto px = *std::prev(x), py = *std::prev(y);
      if (*x - px > 2 * margin + 100 && *y - py > 2 * margin + 100 &&
          out.size() < 40)
        out.append(QVariantMap{{"x", px + margin},
                               {"y", py + margin},
                               {"w", *x - px - 2 * margin},
                               {"h", *y - py - 2 * margin},
                               {"kind", i++ % 4}});
    }
  return out;
}
QVariantMap MapController::selected() const {
  if (auto *n = map_.nodo(selectedNode_))
    return nodeData(*n, map_);
  for (const auto &v : roads())
    if (v.toMap()["id"].toInt() == selectedRoad_)
      return v.toMap();
  return {};
}
bool MapController::change(MapaVial next) {
  if (locked_) {
    notify("Detén la simulación antes de editar el mapa.", true);
    return false;
  }
  auto errors = next.erroresEstructura();
  if (!errors.empty()) {
    notify(QString::fromStdString(errors.front()), true);
    return false;
  }
  if (json(next) == json(map_))
    return true;
  undo_.push_back(map_);
  if (undo_.size() > 50)
    undo_.erase(undo_.begin());
  redo_.clear();
  map_ = std::move(next);
  connectFrom_ = 0;
  if (!map_.nodo(selectedNode_))
    selectedNode_ = 0;
  if (!map_.tramo(selectedRoad_))
    selectedRoad_ = 0;
  clearMessage();
  emit documentChanged();
  emit mapChanged();
  emit selectionChanged();
  return true;
}
void MapController::setName(const QString &name) {
  auto s = name.trimmed();
  if (s.isEmpty() || s.size() > 80) {
    notify("Escribe un nombre de 1 a 80 caracteres.", true);
    return;
  }
  auto next = map_;
  next.nombre = s.toStdString();
  change(next);
}
bool MapController::newMap(int columns, int rows) {
  MapaVial next;
  next.nombre = "Mapa nuevo";
  next.variarDestinos = true;
  next.columnas = columns;
  next.filas = rows;
  return change(next);
}
bool MapController::useTemplate(int crosses) {
  if (crosses != 1 && crosses != 2 && crosses != 4)
    return false;
  return change(MapaVial::ejemplo(crosses));
}
bool MapController::resizeMap(int columns, int rows) {
  auto next = map_;
  next.columnas = columns;
  next.filas = rows;
  return change(next);
}
bool MapController::addNode(const QString &type, int col, int row) {
  if (type != "crossing" && type != "entry" && type != "exit")
    return false;
  auto next = map_;
  int id = 1;
  for (const auto &n : next.nodos)
    id = std::max(id, n.id + 1);
  next.nodos.push_back({id, col, row,
                        type == "crossing" ? TipoNodo::Cruce
                        : type == "entry"  ? TipoNodo::Entrada
                                           : TipoNodo::Salida});
  if (!change(next))
    return false;
  selectNode(id);
  return true;
}
bool MapController::moveNode(int id, int col, int row) {
  const auto *origin = map_.nodo(id);
  if (!origin)
    return false;
  if (col < 0 || col >= columns() || row < 0 || row >= rows()) {
    notify("Mueve el punto dentro del mapa.", true);
    return false;
  }
  auto next = map_;
  if (!valid()) {
    for (auto &n : next.nodos)
      if (n.id == id) {
        n.columna = col;
        n.fila = row;
      }
    return change(next);
  }
  if (origin->tipo != TipoNodo::Cruce && origin->tipo != TipoNodo::Curva &&
      origin->tipo != TipoNodo::Rotonda) {
    for (const auto &r : map_.tramos)
      if (r.desde == id || r.hasta == id) {
        auto *other = map_.nodo(r.desde == id ? r.hasta : r.desde);
        if (other->columna == origin->columna)
          col = origin->columna;
        else
          row = origin->fila;
      }
    for (auto &n : next.nodos)
      if (n.id == id) {
        n.columna = col;
        n.fila = row;
      }
  } else {
    auto component = [&](bool vertical) {
      std::set<int> ids{id};
      bool added = true;
      while (added) {
        added = false;
        for (const auto &r : map_.tramos) {
          const auto *a = map_.nodo(r.desde);
          const auto *b = map_.nodo(r.hasta);
          if ((vertical ? a->columna == b->columna : a->fila == b->fila) &&
              (ids.count(a->id) || ids.count(b->id))) {
            added |= ids.insert(a->id).second;
            added |= ids.insert(b->id).second;
          }
        }
      }
      return ids;
    };
    auto vertical = component(true), horizontal = component(false);
    for (auto &n : next.nodos) {
      if (vertical.count(n.id))
        n.columna += col - origin->columna;
      if (horizontal.count(n.id))
        n.fila += row - origin->fila;
    }
  }
  auto errors = next.validar();
  if (!errors.empty()) {
    notify("No se puede mover allí: " + QString::fromStdString(errors.front()),
           true);
    return false;
  }
  if (!change(next))
    return false;
  notify("Posición actualizada; las calles siguen conectadas.");
  return true;
}
bool MapController::connectNodes(int from, int to) {
  auto *a = map_.nodo(from);
  auto *b = map_.nodo(to);
  if (!a || !b || from == to)
    return false;
  if (a->columna != b->columna && a->fila != b->fila) {
    notify("Alinea ambos puntos en la misma fila o columna.", true);
    return false;
  }
  if (std::abs(a->columna - b->columna) + std::abs(a->fila - b->fila) < 3) {
    notify("La calle necesita al menos 3 celdas de longitud.", true);
    return false;
  }
  auto next = map_;
  int id = 1;
  for (const auto &t : next.tramos)
    id = std::max(id, t.id + 1);
  next.tramos.push_back({id, from, to});
  if (!change(next))
    return false;
  selectRoad(id);
  return true;
}
int MapController::hitNode(double x, double y) const {
  for (const auto &n : map_.nodos)
    if (std::hypot(x - (n.columna + .5) * 80, y - (n.fila + .5) * 80) < 42)
      return n.id;
  return 0;
}
void MapController::selectNode(int id) {
  selectedNode_ = map_.nodo(id) ? id : 0;
  selectedRoad_ = 0;
  emit selectionChanged();
}
void MapController::selectRoad(int id) {
  selectedRoad_ = map_.tramo(id) ? id : 0;
  selectedNode_ = 0;
  emit selectionChanged();
}
void MapController::clickAt(double x, double y) {
  if (locked_)
    return;
  const int id = hitNode(x, y);
  if (tool_ == "signals") {
    if (id && map_.nodo(id)->tipo == TipoNodo::Cruce)
      selectSignal(id, "ns");
    else
      notify("Haz clic en un cruce o en uno de sus semáforos.", true);
    return;
  }
  if (tool_ == "eraseStreet" && id) {
    notify("Haz clic sobre la calzada, entre dos puntos, para borrar esa calle "
           "completa.",
           true);
    return;
  }
  if (tool_ == "road") {
    if (!id) {
      notify("Selecciona primero el punto de origen y después el destino.",
             true);
      return;
    }
    if (!connectFrom_) {
      connectFrom_ = id;
      selectNode(id);
      notify("Ahora selecciona el destino de la calle.");
    } else {
      int from = connectFrom_;
      connectFrom_ = 0;
      connectNodes(from, id);
      emit selectionChanged();
    }
    return;
  }
  if (tool_ == "crossing" || tool_ == "entry" || tool_ == "exit") {
    addNode(tool_, static_cast<int>(std::floor(x / 80)),
            static_cast<int>(std::floor(y / 80)));
    return;
  }
  if (id)
    selectNode(id);
  else {
    int road = 0;
    for (const auto &t : map_.tramos) {
      const auto &a = *map_.nodo(t.desde);
      const auto &b = *map_.nodo(t.hasta);
      double ax = (a.columna + .5) * 80, ay = (a.fila + .5) * 80,
             dx = (b.columna - a.columna) * 80, dy = (b.fila - a.fila) * 80;
      double u = std::clamp(
          ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy), 0.0, 1.0);
      if (std::hypot(x - ax - u * dx, y - ay - u * dy) < map_.semiancho(t)) {
        road = t.id;
        break;
      }
    }
    selectRoad(road);
  }
  if (tool_ == "delete")
    deleteSelection();
  if (tool_ == "eraseStreet")
    deleteStreet();
}
bool MapController::deleteSelection() {
  auto next = map_;
  if (selectedNode_) {
    int id = selectedNode_;
    next.nodos.erase(std::remove_if(next.nodos.begin(), next.nodos.end(),
                                    [id](auto &n) { return n.id == id; }),
                     next.nodos.end());
    next.tramos.erase(std::remove_if(next.tramos.begin(), next.tramos.end(),
                                     [id](auto &t) {
                                       return t.desde == id || t.hasta == id;
                                     }),
                      next.tramos.end());
  } else if (selectedRoad_) {
    int id = selectedRoad_;
    next.tramos.erase(std::remove_if(next.tramos.begin(), next.tramos.end(),
                                     [id](auto &t) { return t.id == id; }),
                      next.tramos.end());
  } else
    return false;
  return change(next);
}
bool MapController::reverseRoad() {
  auto next = map_;
  for (auto &t : next.tramos)
    if (t.id == selectedRoad_) {
      std::swap(t.desde, t.hasta);
      return change(next);
    }
  return false;
}
void MapController::undo() {
  if (!canUndo())
    return;
  redo_.push_back(map_);
  map_ = undo_.back();
  undo_.pop_back();
  selectedNode_ = selectedRoad_ = connectFrom_ = 0;
  clearMessage();
  emit documentChanged();
  emit mapChanged();
  emit selectionChanged();
}
void MapController::redo() {
  if (!canRedo())
    return;
  undo_.push_back(map_);
  map_ = redo_.back();
  redo_.pop_back();
  selectedNode_ = selectedRoad_ = connectFrom_ = 0;
  clearMessage();
  emit documentChanged();
  emit mapChanged();
  emit selectionChanged();
}
QByteArray MapController::json(const MapaVial &m) const {
  QJsonArray nodes, roads;
  for (const auto &n : m.nodos) {
    QJsonObject node{{"id", n.id},
                     {"column", n.columna},
                     {"row", n.fila},
                     {"kind", kind(n.tipo)}};
    if (n.tipo == TipoNodo::Cruce || n.tipo == TipoNodo::Rotonda) {
      const auto &t = n.semaforos;
      node.insert("signal", QJsonObject{{"custom", t.personalizado},
                                        {"greenNS", t.verdeNSms},
                                        {"greenEO", t.verdeEOms},
                                        {"allRed", t.todoRojoms},
                                        {"offset", t.demoraInicialMs},
                                        {"first", t.primeroNS ? "ns" : "eo"},
                                        {"adaptive", t.adaptativo}});
    }
    nodes.append(node);
  }
  for (const auto &t : m.tramos)
    roads.append(QJsonObject{{"id", t.id},
                             {"from", t.desde},
                             {"to", t.hasta},
                             {"twoWay", t.dobleSentido},
                             {"lanes", t.carriles}});
  return QJsonDocument(QJsonObject{{"format", "SimTrrafic"},
                                   {"version", 5},
                                   {"variedRoutes", m.variarDestinos},
                                   {"name", QString::fromStdString(m.nombre)},
                                   {"columns", m.columnas},
                                   {"rows", m.filas},
                                   {"nodes", nodes},
                                   {"roads", roads}})
      .toJson(QJsonDocument::Indented);
}
bool MapController::save(const QUrl &path) {
  if (!path.isLocalFile()) {
    notify("Selecciona un archivo local.", true);
    return false;
  }
  QSaveFile f(path.toLocalFile());
  auto bytes = json(map_);
  if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size() ||
      !f.commit()) {
    notify("No se pudo guardar el mapa: " + f.errorString(), true);
    return false;
  }
  saved_ = bytes;
  file_ = path;
  notify("Mapa guardado.");
  emit mapChanged();
  return true;
}
bool MapController::load(const QUrl &path) {
  if (locked_)
    return false;
  try {
    QFile f(path.toLocalFile());
    if (!path.isLocalFile() || !f.open(QIODevice::ReadOnly))
      throw std::runtime_error("No se pudo abrir el mapa.");
    if (f.size() > 262144)
      throw std::runtime_error("El archivo supera el límite de 256 KiB.");
    QJsonParseError error;
    auto doc = QJsonDocument::fromJson(f.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
      throw std::runtime_error("El archivo no contiene un JSON válido.");
    const auto o = doc.object();
    if (o["format"].toString() != "SimTrrafic" ||
        integer(o, "version", 1, 5) < 1)
      throw std::runtime_error("Formato de mapa no compatible.");
    MapaVial next;
    next.nombre = o["name"].toString().trimmed().toStdString();
    next.columnas = integer(o, "columns", 8, 32);
    next.filas = integer(o, "rows", 8, 24);
    if (o["version"].toInt() >= 3) {
      if (!o["variedRoutes"].isBool())
        throw std::runtime_error("Política de destinos inválida.");
      next.variarDestinos = o["variedRoutes"].toBool();
    }
    if (!o["nodes"].isArray() || !o["roads"].isArray())
      throw std::runtime_error("Faltan los puntos o las calles.");
    for (const auto &v : o["nodes"].toArray()) {
      if (!v.isObject())
        throw std::runtime_error("Punto inválido.");
      auto n = v.toObject();
      auto k = n["kind"].toString();
      if (k != "crossing" && k != "entry" && k != "exit" && k != "curve" &&
          k != "access" && k != "roundabout")
        throw std::runtime_error("Tipo de punto desconocido.");
      next.nodos.push_back({integer(n, "id", 1, 1000000),
                            integer(n, "column", 0, 31),
                            integer(n, "row", 0, 23),
                            k == "roundabout" ? TipoNodo::Rotonda
                            : k == "access"   ? TipoNodo::Acceso
                            : k == "curve"    ? TipoNodo::Curva
                            : k == "crossing" ? TipoNodo::Cruce
                            : k == "entry"    ? TipoNodo::Entrada
                                              : TipoNodo::Salida});
      if (n.contains("signal")) {
        if ((k != "crossing" && k != "roundabout") || !n["signal"].isObject())
          throw std::runtime_error("Configuración semafórica inválida.");
        auto signal = n["signal"].toObject();
        auto &plan = next.nodos.back().semaforos;
        if (!signal["custom"].isBool() || !signal["adaptive"].isBool() ||
            (signal["first"] != "ns" && signal["first"] != "eo"))
          throw std::runtime_error("Política semafórica inválida.");
        plan.personalizado = signal["custom"].toBool();
        plan.adaptativo = signal["adaptive"].toBool();
        plan.primeroNS = signal["first"] == "ns";
        plan.verdeNSms = integer(signal, "greenNS", 100, 10000);
        plan.verdeEOms = integer(signal, "greenEO", 100, 10000);
        plan.todoRojoms = integer(signal, "allRed", 20, 5000);
        plan.demoraInicialMs = integer(signal, "offset", 0, 30000);
      }
    }
    for (const auto &v : o["roads"].toArray()) {
      if (!v.isObject())
        throw std::runtime_error("Calle inválida.");
      auto t = v.toObject();
      if (o["version"].toInt() >= 4 && !t["twoWay"].isBool())
        throw std::runtime_error("Sentido de calle inválido.");
      next.tramos.push_back(
          {integer(t, "id", 1, 1000000), integer(t, "from", 1, 1000000),
           integer(t, "to", 1, 1000000),
           o["version"].toInt() >= 4 && t["twoWay"].toBool(),
           o["version"].toInt() >= 5 ? integer(t, "lanes", 1, 3) : 1});
    }
    auto problems = next.erroresEstructura();
    if (!problems.empty())
      throw std::runtime_error(problems.front());
    if (!change(next))
      return false;
    saved_ = json(map_);
    file_ = path;
    notify(valid()
               ? "Mapa abierto."
               : "Borrador abierto. Revisa las conexiones antes de simular.");
    emit mapChanged();
    return true;
  } catch (const std::exception &e) {
    notify(QString::fromUtf8(e.what()), true);
    return false;
  }
}

int MapController::customSignalCount() const {
  return static_cast<int>(
      std::count_if(map_.nodos.begin(), map_.nodos.end(), [](const auto &n) {
        return n.tipo == TipoNodo::Cruce && n.semaforos.personalizado;
      }));
}
void MapController::selectSignal(int id, const QString &axis) {
  auto *node = map_.nodo(id);
  if (!node || node->tipo != TipoNodo::Cruce)
    return;
  signalAxis_ = axis == "eo" ? "eo" : "ns";
  selectNode(id);
}
bool MapController::setSignalPlan(int id, bool custom, int ns, int eo, int red,
                                  int delay, bool firstNS, bool adaptive) {
  auto next = map_;
  for (auto &n : next.nodos)
    if (n.id == id && n.tipo == TipoNodo::Cruce) {
      n.semaforos = {custom, ns, eo, red, delay, firstNS, adaptive};
      if (!change(next))
        return false;
      notify(custom
                 ? QString("Semáforos del cruce %1 actualizados.").arg(id)
                 : QString("El cruce %1 vuelve a usar los ajustes generales.")
                       .arg(id));
      return true;
    }
  return false;
}

void MapController::setVariedRoutes(bool value) {
  auto next = map_;
  next.variarDestinos = value;
  change(next);
}
bool MapController::useRoadTemplate(const QString &kind) {
  if (kind == "avenue" || kind == "roundabout") {
    if (!change(MapaVial::ejemploAvenida(kind == "roundabout")))
      return false;
    setDrawingTwoWay(true);
    setDrawingLanes(kind == "roundabout" ? 2 : 3);
    return true;
  }
  if (kind == "two-way")
    return change(MapaVial::ejemploDoble());
  if (kind != "curve" && kind != "t")
    return false;
  return change(MapaVial::ejemploVia(kind == "curve"));
}
