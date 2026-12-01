#include "MapController.hpp"
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>

namespace {
using Cell = std::pair<int, int>;
Cell cell(const NodoVial &n) { return {n.columna, n.fila}; }
bool onSegment(Cell p, Cell a, Cell b) {
  return (a.first == b.first && p.first == a.first &&
          p.second >= std::min(a.second, b.second) &&
          p.second <= std::max(a.second, b.second)) ||
         (a.second == b.second && p.second == a.second &&
          p.first >= std::min(a.first, b.first) &&
          p.first <= std::max(a.first, b.first));
}
// Elimina puntos intermedios de una misma calle; conserva los otros cruces y
// sus tiempos.
void simplify(MapaVial &m, bool removeIsolated) {
  bool again = true;
  while (again) {
    again = false;
    for (auto &n : m.nodos) {
      std::vector<TramoVial> edges;
      for (const auto &r : m.tramos)
        if (r.desde == n.id || r.hasta == n.id)
          edges.push_back(r);
      if (edges.empty() && removeIsolated) {
        int id = n.id;
        m.nodos.erase(std::remove_if(m.nodos.begin(), m.nodos.end(),
                                     [&](auto &v) { return v.id == id; }),
                      m.nodos.end());
        again = true;
        break;
      }
      if (edges.size() == 1) {
        n.tipo = edges[0].dobleSentido    ? TipoNodo::Acceso
                 : edges[0].desde == n.id ? TipoNodo::Entrada
                                          : TipoNodo::Salida;
      } else if (edges.size() >= 3) {
        if (n.tipo != TipoNodo::Rotonda)
          n.tipo = TipoNodo::Cruce;
      } else if (edges.size() == 2) {
        auto first = edges[0], second = edges[1];
        int a = first.desde == n.id ? first.hasta : first.desde;
        int b = second.desde == n.id ? second.hasta : second.desde;
        bool compatible = first.carriles == second.carriles &&
                          first.dobleSentido == second.dobleSentido &&
                          (first.dobleSentido ||
                           (first.hasta == n.id) != (second.hasta == n.id));
        if (compatible &&
            onSegment(cell(n), cell(*m.nodo(a)), cell(*m.nodo(b)))) {
          int id = n.id;
          if (!first.dobleSentido && first.desde == n.id)
            std::swap(a, b);
          for (auto &r : m.tramos)
            if (r.id == first.id) {
              r.desde = a;
              r.hasta = b;
            }
          m.tramos.erase(
              std::remove_if(m.tramos.begin(), m.tramos.end(),
                             [&](auto &r) { return r.id == second.id; }),
              m.tramos.end());
          m.nodos.erase(std::remove_if(m.nodos.begin(), m.nodos.end(),
                                       [&](auto &v) { return v.id == id; }),
                        m.nodos.end());
          again = true;
          break;
        }
        n.tipo = TipoNodo::Curva;
      }
    }
  }
}
MapaVial street(const MapaVial &original, Cell a, Cell b, bool twoWay,
                int lanes) {
  if (a == b)
    throw std::runtime_error(
        "Arrastra hasta otra celda para dibujar la calle.");
  if (a.first != b.first && a.second != b.second)
    throw std::runtime_error("Dibuja una calle horizontal o vertical.");
  if (a.first < 0 || a.second < 0 || b.first < 0 || b.second < 0 ||
      a.first >= original.columnas || b.first >= original.columnas ||
      a.second >= original.filas || b.second >= original.filas)
    throw std::runtime_error("Termina la calle dentro del mapa.");
  if (std::abs(a.first - b.first) + std::abs(a.second - b.second) < 3)
    throw std::runtime_error("Alarga la calle: necesita al menos 3 celdas.");
  MapaVial next = original;
  int nodeId = 1, roadId = 1;
  for (const auto &n : next.nodos)
    nodeId = std::max(nodeId, n.id + 1);
  for (const auto &r : next.tramos)
    roadId = std::max(roadId, r.id + 1);
  std::set<Cell> points{a, b};
  for (const auto &n : next.nodos)
    if (onSegment(cell(n), a, b))
      points.insert(cell(n));
  const bool horizontal = a.second == b.second;
  for (const auto &road : original.tramos) {
    const auto c = cell(*original.nodo(road.desde)),
               d = cell(*original.nodo(road.hasta));
    const bool oldHorizontal = c.second == d.second;
    if (c.first != d.first && c.second != d.second)
      throw std::runtime_error(
          "Corrige primero las calles diagonales del borrador.");
    if (horizontal == oldHorizontal) {
      bool aligned = horizontal ? a.second == c.second : a.first == c.first;
      int low = horizontal ? std::max(std::min(a.first, b.first),
                                      std::min(c.first, d.first))
                           : std::max(std::min(a.second, b.second),
                                      std::min(c.second, d.second));
      int high = horizontal ? std::min(std::max(a.first, b.first),
                                       std::max(c.first, d.first))
                            : std::min(std::max(a.second, b.second),
                                       std::max(c.second, d.second));
      if (aligned && low < high)
        throw std::runtime_error("Ya hay una calle en ese tramo. Selecciónala "
                                 "para cambiar su sentido.");
    } else {
      Cell intersection =
          horizontal ? Cell{c.first, a.second} : Cell{a.first, c.second};
      if (onSegment(intersection, a, b) && onSegment(intersection, c, d)) {
        points.insert(intersection);
      }
    }
  }
  auto ensure = [&](Cell p) {
    for (const auto &n : next.nodos)
      if (cell(n) == p)
        return n.id;
    int id = nodeId++;
    next.nodos.push_back({id, p.first, p.second,
                          p == a   ? TipoNodo::Entrada
                          : p == b ? TipoNodo::Salida
                                   : TipoNodo::Cruce});
    return id;
  };
  for (auto p : points)
    ensure(p);
  next.tramos.clear();
  auto split = [&](Cell from, Cell to, int firstId, bool twoWay, int lanes) {
    std::vector<std::pair<int, int>> ordered;
    for (const auto &n : next.nodos)
      if (onSegment(cell(n), from, to))
        ordered.push_back(
            {std::abs(n.columna - from.first) + std::abs(n.fila - from.second),
             n.id});
    std::sort(ordered.begin(), ordered.end());
    for (size_t i = 1; i < ordered.size(); ++i) {
      if (ordered[i].first - ordered[i - 1].first < 3)
        throw std::runtime_error("El cruce queda demasiado cerca de otro "
                                 "punto. Sepáralos al menos 3 celdas.");
      next.tramos.push_back({i == 1 ? firstId : roadId++, ordered[i - 1].second,
                             ordered[i].second, twoWay, lanes});
    }
  };
  for (const auto &road : original.tramos)
    split(cell(*original.nodo(road.desde)), cell(*original.nodo(road.hasta)),
          road.id, road.dobleSentido, road.carriles);
  split(a, b, roadId++, twoWay, lanes);
  simplify(next, false);
  auto errors = next.validar();
  if (!errors.empty())
    throw std::runtime_error(errors.front());
  return next;
}
// Seleccionar una calle física no debe seleccionar una ruta de viaje que
// pueda desviarse en un cruce. Solo seguimos curvas y continuaciones rectas.
std::vector<int> routeFor(const MapaVial &m, int road) {
  if (!m.tramo(road))
    return {};
  std::vector<int> path{road};
  std::set<int> seen{road};
  const auto *chosen = m.tramo(road);
  for (bool forward : {false, true}) {
    int current = road, node = forward ? chosen->hasta : chosen->desde;
    while (true) {
      auto r = m.tramo(current);
      auto n = m.nodo(node);
      auto other = m.nodo(r->desde == node ? r->hasta : r->desde);
      int next = 0, nextNode = 0;
      for (const auto &candidate : m.tramos) {
        if (candidate.id == current ||
            (candidate.desde != node && candidate.hasta != node))
          continue;
        auto end =
            m.nodo(candidate.desde == node ? candidate.hasta : candidate.desde);
        if (n->tipo == TipoNodo::Curva ||
            onSegment(cell(*n), cell(*other), cell(*end))) {
          next = candidate.id;
          nextNode = end->id;
          break;
        }
      }
      if (!next || !seen.insert(next).second)
        break;
      if (forward)
        path.push_back(next);
      else
        path.insert(path.begin(), next);
      current = next;
      node = nextNode;
    }
  }
  return path;
}
MapaVial curve(const MapaVial &m, Cell a, Cell corner, Cell end, bool twoWay,
               int lanes) {
  if (a == corner || end == corner ||
      !((a.first == corner.first && end.second == corner.second &&
         a.second != corner.second && end.first != corner.first) ||
        (a.second == corner.second && end.first == corner.first &&
         a.first != corner.first && end.second != corner.second)))
    throw std::runtime_error(
        "Elige dos tramos perpendiculares de al menos 3 celdas.");
  return street(street(m, a, corner, twoWay, lanes), corner, end, twoWay,
                lanes);
}
} // namespace
QVariantMap MapController::previewStreet(int x1, int y1, int x2, int y2) const {
  try {
    const auto next =
        street(map_, {x1, y1}, {x2, y2}, drawingTwoWay_, drawingLanes_);
    int before = 0, after = 0;
    for (const auto &n : map_.nodos)
      before += n.tipo == TipoNodo::Cruce;
    for (const auto &n : next.nodos)
      after += n.tipo == TipoNodo::Cruce;
    return {
        {"valid", true},
        {"message",
         after > before
             ? QString(
                   "Suelta para crear la calle y %1 cruce(s) con semáforos.")
                   .arg(after - before)
             : QString(
                   "Suelta para crear la calle. Las flechas indican por dónde "
                   "avanzarán los vehículos.")}};
  } catch (const std::exception &e) {
    return {{"valid", false}, {"message", QString::fromUtf8(e.what())}};
  }
}
bool MapController::drawStreet(int x1, int y1, int x2, int y2) {
  if (locked_)
    return false;
  try {
    auto next = street(map_, {x1, y1}, {x2, y2}, drawingTwoWay_, drawingLanes_);
    int lastCross = 0;
    for (const auto &n : next.nodos)
      if (n.tipo == TipoNodo::Cruce && !map_.nodo(n.id))
        lastCross = n.id;
    if (!change(next))
      return false;
    if (lastCross)
      selectSignal(lastCross, "ns");
    else
      selectNode(0);
    notify(lastCross
               ? "Calle y cruce creados. Selecciona Semáforos para "
                 "ajustar sus tiempos."
               : "Calle conectada. Puedes añadir otra calle o una curva.");
    return true;
  } catch (const std::exception &e) {
    notify(QString::fromUtf8(e.what()), true);
    return false;
  }
}
bool MapController::reverseStreet() {
  auto path = routeFor(map_, selectedRoad_);
  if (path.empty()) {
    notify("Selecciona una calle con un recorrido completo.", true);
    return false;
  }
  auto next = map_;
  for (auto &road : next.tramos)
    if (std::find(path.begin(), path.end(), road.id) != path.end())
      std::swap(road.desde, road.hasta);
  simplify(next, false);
  auto errors = next.validar();
  if (!errors.empty()) {
    notify("No se puede invertir: " + QString::fromStdString(errors.front()),
           true);
    return false;
  }
  if (!change(next))
    return false;
  notify("Dirección invertida; las ramificaciones conservan su sentido.");
  return true;
}
bool MapController::deleteStreet() {
  auto path = routeFor(map_, selectedRoad_);
  if (path.empty()) {
    notify("Selecciona una calle completa para borrarla. En un borrador usa "
           "las opciones avanzadas.",
           true);
    return false;
  }
  auto next = map_;
  next.tramos.erase(std::remove_if(next.tramos.begin(), next.tramos.end(),
                                   [&](const auto &r) {
                                     return std::find(path.begin(), path.end(),
                                                      r.id) != path.end();
                                   }),
                    next.tramos.end());
  simplify(next, true);
  auto errors = next.validar();
  if (!next.tramos.empty() && !errors.empty()) {
    notify("No se puede borrar: " + QString::fromStdString(errors.front()),
           true);
    return false;
  }
  if (!change(next))
    return false;
  notify("Calle eliminada. Los tramos restantes se han vuelto a conectar.");
  return true;
}

QVariantMap MapController::previewCurve(int ax, int ay, int cx, int cy, int bx,
                                        int by) const {
  try {
    curve(map_, {ax, ay}, {cx, cy}, {bx, by}, drawingTwoWay_, drawingLanes_);
    return {
        {"valid", true},
        {"message", "Haz clic para crear la curva. Esc cancela el dibujo."}};
  } catch (const std::exception &e) {
    return {{"valid", false}, {"message", QString::fromUtf8(e.what())}};
  }
}
bool MapController::drawCurve(int ax, int ay, int cx, int cy, int bx, int by) {
  if (locked_)
    return false;
  try {
    auto next = curve(map_, {ax, ay}, {cx, cy}, {bx, by}, drawingTwoWay_,
                      drawingLanes_);
    if (!change(next))
      return false;
    for (const auto &n : map_.nodos)
      if (n.columna == cx && n.fila == cy) {
        selectNode(n.id);
        break;
      }
    notify("Curva creada. Los vehículos girarán siguiendo el sentido de las "
           "flechas.");
    return true;
  } catch (const std::exception &e) {
    notify(QString::fromUtf8(e.what()), true);
    return false;
  }
}

bool MapController::setStreetTwoWay(bool value) {
  auto path = routeFor(map_, selectedRoad_);
  if (path.empty()) {
    notify("Selecciona una calle para cambiar su circulación.", true);
    return false;
  }
  auto next = map_;
  int from = map_.tramo(path.front())->desde;
  if (path.size() > 1) {
    auto first = map_.tramo(path[0]), second = map_.tramo(path[1]);
    bool shared =
        first->desde == second->desde || first->desde == second->hasta;
    from = shared ? first->hasta : first->desde;
  }
  for (int id : path)
    for (auto &r : next.tramos)
      if (r.id == id) {
        int to = r.desde == from ? r.hasta : r.desde;
        r.desde = from;
        r.hasta = to;
        r.dobleSentido = value;
        from = to;
        break;
      }
  simplify(next, false);
  auto errors = next.validar();
  if (!errors.empty()) {
    notify("No se puede cambiar el sentido: " +
               QString::fromStdString(errors.front()),
           true);
    return false;
  }
  if (!change(next))
    return false;
  notify(value ? "Doble sentido aplicado a toda la calle."
               : "Un sentido aplicado a toda la calle. Usa Invertir dirección "
                 "para cambiarlo.");
  return true;
}

bool MapController::setStreetLanes(int lanes) {
  if (locked_ || lanes < 1 || lanes > 3)
    return false;
  auto path = routeFor(map_, selectedRoad_);
  if (path.empty())
    return false;
  auto next = map_;
  for (auto &r : next.tramos)
    if (std::find(path.begin(), path.end(), r.id) != path.end())
      r.carriles = lanes;
  auto errors = next.validar();
  if (!errors.empty()) {
    notify(QString::fromStdString(errors.front()), true);
    return false;
  }
  if (!change(next))
    return false;
  notify(QString("Calle actualizada: %1 carril(es) por sentido.").arg(lanes));
  return true;
}
bool MapController::setRoundabout(bool value) {
  if (locked_)
    return false;
  auto original = map_.nodo(selectedNode_);
  if (!original || (original->tipo != TipoNodo::Cruce &&
                    original->tipo != TipoNodo::Rotonda))
    return false;
  auto next = map_;
  for (auto &n : next.nodos)
    if (n.id == selectedNode_)
      n.tipo = value ? TipoNodo::Rotonda : TipoNodo::Cruce;
  auto errors = next.validar();
  if (!errors.empty()) {
    notify(QString::fromStdString(errors.front()), true);
    return false;
  }
  if (!change(next))
    return false;
  notify(value ? "Rotonda creada. Cede el paso al tráfico del anillo."
               : "Cruce con semáforos restaurado.");
  return true;
}
