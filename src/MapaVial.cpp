#include "MapaVial.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <queue>
#include <set>

const NodoVial *MapaVial::nodo(int id) const {
  for (const auto &n : nodos)
    if (n.id == id)
      return &n;
  return nullptr;
}
const TramoVial *MapaVial::tramo(int id) const {
  for (const auto &t : tramos)
    if (t.id == id)
      return &t;
  return nullptr;
}
int MapaVial::entradas() const {
  return static_cast<int>(
      std::count_if(nodos.begin(), nodos.end(),
                    [](const auto &n) { return admiteEntrada(n.tipo); }));
}
std::vector<std::string> MapaVial::erroresEstructura() const {
  std::vector<std::string> e;
  if (columnas < 8 || columnas > 32 || filas < 8 || filas > 24)
    e.push_back("Tamaño permitido: 8–32 columnas y 8–24 filas.");
  if (nombre.empty() || nombre.size() > 160)
    e.push_back("El nombre del mapa es obligatorio (máximo 80 caracteres).");
  if (nodos.size() > 64 || tramos.size() > 96)
    e.push_back("Límite del mapa: 64 puntos y 96 calles.");
  std::set<int> ids;
  std::set<std::pair<int, int>> cells;
  for (const auto &n : nodos) {
    const auto &plan = n.semaforos;
    if ((n.tipo == TipoNodo::Cruce || n.tipo == TipoNodo::Rotonda) &&
        (plan.verdeNSms < 100 || plan.verdeNSms > 10000 ||
         plan.verdeEOms < 100 || plan.verdeEOms > 10000 ||
         plan.todoRojoms < 20 || plan.todoRojoms > 5000 ||
         plan.demoraInicialMs < 0 || plan.demoraInicialMs > 30000))
      e.push_back("Cruce #" + std::to_string(n.id) +
                  ": revisa los tiempos de sus semáforos.");
    if (n.id <= 0 || n.id > 1000000 || !ids.insert(n.id).second)
      e.push_back("Identificador de punto inválido o repetido.");
    if (n.columna < 0 || n.columna >= columnas || n.fila < 0 || n.fila >= filas)
      e.push_back("Hay puntos fuera de los límites del mapa.");
    if (!cells.insert({n.columna, n.fila}).second)
      e.push_back("Dos puntos ocupan la misma celda.");
    if (n.tipo != TipoNodo::Cruce && n.tipo != TipoNodo::Entrada &&
        n.tipo != TipoNodo::Salida && n.tipo != TipoNodo::Curva &&
        n.tipo != TipoNodo::Rotonda && n.tipo != TipoNodo::Acceso)
      e.push_back("Tipo de punto desconocido.");
  }
  ids.clear();
  std::set<std::pair<int, int>> links;
  for (const auto &t : tramos) {
    if (t.carriles < 1 || t.carriles > 3)
      e.push_back("Cada calle admite entre uno y tres carriles por sentido.");
    if (t.id <= 0 || t.id > 1000000 || !ids.insert(t.id).second)
      e.push_back("Identificador de calle inválido o repetido.");
    if (!nodo(t.desde) || !nodo(t.hasta) || t.desde == t.hasta)
      e.push_back("Una calle referencia puntos inválidos.");
    if (!links.insert(std::minmax(t.desde, t.hasta)).second)
      e.push_back("Hay calles duplicadas sobre la misma conexión.");
  }
  return e;
}
MapaVial MapaVial::dirigida() const {
  auto graph = *this;
  graph.tramos.clear();
  for (auto r : tramos) {
    bool both = r.dobleSentido;
    r.contrario |= both;
    r.dobleSentido = false;
    if (!r.calleOriginal)
      r.calleOriginal = std::abs(r.id);
    graph.tramos.push_back(r);
    if (both) {
      r.id = -r.id;
      std::swap(r.desde, r.hasta);
      graph.tramos.push_back(r);
    }
  }
  return graph;
}
MapaVial MapaVial::carrilesDirigidos() const {
  if (!tramos.empty() && tramos.front().indiceCarril >= 0)
    return *this;
  auto graph = dirigida();
  auto roads = graph.tramos;
  graph.tramos.clear();
  for (auto r : roads)
    for (int i = 0; i < r.carriles; ++i) {
      auto lane = r;
      lane.id = idCarril(r.id, i);
      lane.indiceCarril = i;
      graph.tramos.push_back(lane);
    }
  return graph;
}
double MapaVial::semiancho(const TramoVial &r) const {
  return r.dobleSentido || r.contrario ? r.carriles * 50.
                                       : std::max(50., r.carriles * 25.);
}
double MapaVial::radioRotonda(int id) const {
  int lanes = 1;
  for (auto r : tramos)
    if (r.desde == id || r.hasta == id)
      lanes = std::max(lanes, r.carriles);
  return 110 + (lanes - 1) * 50.;
}
double MapaVial::radioNodo(int id) const {
  auto n = nodo(id);
  if (!n || esTerminal(n->tipo))
    return 0;
  if (n->tipo == TipoNodo::Rotonda)
    return radioRotonda(id) + 90;
  double half = 50;
  for (auto r : tramos)
    if (r.desde == id || r.hasta == id)
      half = std::max(half, semiancho(r));
  return half + 10;
}
// Un recorrido mínimo por salida. El estado incluye el tramo de llegada:
// así los empates favorecen seguir recto sin perder rutas que giran.
std::vector<std::vector<int>> MapaVial::rutas(int entrada) const {
  const auto graph = dirigida();
  const auto *origin = nodo(entrada);
  if (!origin || !admiteEntrada(origin->tipo))
    return {};
  using Item = std::pair<int, std::vector<int>>;
  std::priority_queue<Item, std::vector<Item>, std::greater<Item>> queue;
  auto cost = [&](const TramoVial &r) {
    auto a = nodo(r.desde), b = nodo(r.hasta);
    return a && b ? 100 * (std::abs(a->columna - b->columna) +
                           std::abs(a->fila - b->fila))
                  : 0;
  };
  auto turns = [&](const std::vector<int> &path) {
    int count = 0;
    for (size_t i = 1; i < path.size(); ++i) {
      auto a = nodo(graph.tramo(path[i - 1])->desde),
           b = nodo(graph.tramo(path[i])->hasta);
      count += a->columna != b->columna && a->fila != b->fila;
    }
    return count;
  };
  for (const auto &r : graph.tramos)
    if (r.desde == entrada && cost(r) > 0)
      queue.push({cost(r), {r.id}});
  std::set<int> visited, exits;
  std::vector<std::vector<int>> result;
  while (!queue.empty()) {
    auto [distance, path] = queue.top();
    queue.pop();
    auto r = graph.tramo(path.back());
    if (!r || !visited.insert(r->id).second)
      continue;
    auto n = nodo(r->hasta), a = nodo(r->desde);
    if (!n || !a)
      continue;
    if (admiteSalida(n->tipo)) {
      if (exits.insert(n->id).second)
        result.push_back(path);
      continue;
    }
    for (const auto &next : graph.tramos)
      if (next.desde == n->id && cost(next) > 0) {
        auto b = nodo(next.hasta);
        bool loop = next.hasta == entrada;
        for (int id : path)
          loop |= graph.tramo(id)->hasta == next.hasta;
        if (loop)
          continue;
        auto extended = path;
        extended.push_back(next.id);
        int turn = a->columna != b->columna && a->fila != b->fila;
        queue.push({distance + cost(next) + turn, std::move(extended)});
      }
  }
  std::stable_sort(result.begin(), result.end(),
                   [&](const auto &a, const auto &b) {
                     return (turns(a) == 0) > (turns(b) == 0);
                   });
  return result;
}
std::vector<int> MapaVial::ruta(int entrada) const {
  auto options = rutas(entrada);
  return options.empty() ? std::vector<int>{} : options.front();
}
std::vector<std::string> MapaVial::validar() const {
  auto e = erroresEstructura();
  if (!e.empty())
    return e;
  int crosses = 0, exits = 0;
  for (const auto &n : nodos) {
    crosses += n.tipo == TipoNodo::Cruce || n.tipo == TipoNodo::Rotonda;
    exits += admiteSalida(n.tipo);
  }
  if (tramos.empty())
    e.push_back("Dibuja una calle para comenzar. Las entradas y salidas se "
                "crean automáticamente.");
  if (crosses > 16)
    e.push_back("Esta versión admite hasta 16 intersecciones.");
  if (entradas() < 1 || entradas() > 8)
    e.push_back("El mapa debe tener entre 1 y 8 entradas.");
  if (exits < 1)
    e.push_back("Coloca al menos una salida.");
  for (const auto &t : tramos) {
    const auto &a = *nodo(t.desde);
    const auto &b = *nodo(t.hasta);
    if (a.columna != b.columna && a.fila != b.fila)
      e.push_back("Calle #" + std::to_string(t.id) +
                  ": solo se admiten trazos horizontales o verticales.");
    double len =
        (std::abs(a.columna - b.columna) + std::abs(a.fila - b.fila)) * 80.;
    double clearance = (esTerminal(a.tipo) ? 0 : radioNodo(a.id) + 23) +
                       (esTerminal(b.tipo) ? 0 : radioNodo(b.id) + 23) + 60;
    if (len < clearance)
      e.push_back("Calle #" + std::to_string(t.id) +
                  ": alarga el tramo para dejar espacio entre la avenida o "
                  "rotonda y sus conexiones (mínimo " +
                  std::to_string(int(std::ceil(clearance / 80))) + " celdas).");
    if (std::abs(a.columna - b.columna) + std::abs(a.fila - b.fila) < 3)
      e.push_back("Calle #" + std::to_string(t.id) +
                  ": separa los puntos al menos 3 celdas.");
    for (const auto &n : nodos)
      if (n.id != a.id && n.id != b.id) {
        if ((a.columna == b.columna && n.columna == a.columna &&
             n.fila > std::min(a.fila, b.fila) &&
             n.fila < std::max(a.fila, b.fila)) ||
            (a.fila == b.fila && n.fila == a.fila &&
             n.columna > std::min(a.columna, b.columna) &&
             n.columna < std::max(a.columna, b.columna)))
          e.push_back("La calle #" + std::to_string(t.id) +
                      " atraviesa un punto: divídela en dos conexiones.");
      }
  }
  for (size_t i = 0; i < tramos.size(); ++i)
    for (size_t j = i + 1; j < tramos.size(); ++j) {
      const auto &a = *nodo(tramos[i].desde);
      const auto &b = *nodo(tramos[i].hasta);
      const auto &c = *nodo(tramos[j].desde);
      const auto &d = *nodo(tramos[j].hasta);
      if (a.fila == b.fila && c.columna == d.columna) {
        if (c.columna > std::min(a.columna, b.columna) &&
            c.columna < std::max(a.columna, b.columna) &&
            a.fila > std::min(c.fila, d.fila) &&
            a.fila < std::max(c.fila, d.fila))
          e.push_back("Dos calles se cruzan sin una intersección. Añade un "
                      "cruce y divide las calles.");
      } else if (a.columna == b.columna && c.fila == d.fila) {
        if (a.columna > std::min(c.columna, d.columna) &&
            a.columna < std::max(c.columna, d.columna) &&
            c.fila > std::min(a.fila, b.fila) &&
            c.fila < std::max(a.fila, b.fila))
          e.push_back("Dos calles se cruzan sin una intersección. Añade un "
                      "cruce y divide las calles.");
      }
      if ((a.fila == b.fila && c.fila == d.fila && a.fila == c.fila &&
           std::max(std::min(a.columna, b.columna),
                    std::min(c.columna, d.columna)) <
               std::min(std::max(a.columna, b.columna),
                        std::max(c.columna, d.columna))) ||
          (a.columna == b.columna && c.columna == d.columna &&
           a.columna == c.columna &&
           std::max(std::min(a.fila, b.fila), std::min(c.fila, d.fila)) <
               std::min(std::max(a.fila, b.fila), std::max(c.fila, d.fila))))
        e.push_back("Dos calles se superponen.");
    }
  // El ancho forma parte del mapa: las calles independientes y las islas
  // necesitan espacio físico, aunque sus líneas centrales no se crucen.
  struct Bounds {
    double left, top, right, bottom;
  };
  auto bounds = [&](const TramoVial &r) {
    auto a = nodo(r.desde), b = nodo(r.hasta);
    double half = semiancho(r);
    bool horizontal = a->fila == b->fila;
    return Bounds{
        (std::min(a->columna, b->columna) + .5) * 80 - (horizontal ? 0 : half),
        (std::min(a->fila, b->fila) + .5) * 80 - (horizontal ? half : 0),
        (std::max(a->columna, b->columna) + .5) * 80 + (horizontal ? 0 : half),
        (std::max(a->fila, b->fila) + .5) * 80 + (horizontal ? half : 0)};
  };
  for (size_t i = 0; i < tramos.size(); ++i) {
    auto a = bounds(tramos[i]);
    if (a.left < 0 || a.top < 0 || a.right > columnas * 80 ||
        a.bottom > filas * 80)
      e.push_back("Calle #" + std::to_string(tramos[i].id) +
                  ": el ancho de la vía supera el borde del mapa.");
    for (size_t j = i + 1; j < tramos.size(); ++j) {
      const auto &x = tramos[i], &y = tramos[j];
      if (x.desde == y.desde || x.desde == y.hasta || x.hasta == y.desde ||
          x.hasta == y.hasta)
        continue;
      auto b = bounds(y);
      if (std::min(a.right, b.right) > std::max(a.left, b.left) &&
          std::min(a.bottom, b.bottom) > std::max(a.top, b.top))
        e.push_back("Calles #" + std::to_string(x.id) + " y #" +
                    std::to_string(y.id) +
                    ": sepáralas para que sus carriles no se superpongan.");
    }
  }
  for (const auto &n : nodos)
    if (n.tipo == TipoNodo::Rotonda) {
      double x = (n.columna + .5) * 80, y = (n.fila + .5) * 80,
             radius = radioRotonda(n.id) + 47;
      for (const auto &r : tramos)
        if (r.desde != n.id && r.hasta != n.id) {
          auto b = bounds(r);
          double dx = x - std::clamp(x, b.left, b.right),
                 dy = y - std::clamp(y, b.top, b.bottom);
          if (std::hypot(dx, dy) < radius)
            e.push_back("Rotonda #" + std::to_string(n.id) +
                        ": deja espacio con la calle #" + std::to_string(r.id) +
                        " que pasa junto a ella.");
        }
      for (const auto &other : nodos)
        if (other.id != n.id && !esTerminal(other.tipo)) {
          double dx = (other.columna - n.columna) * 80.,
                 dy = (other.fila - n.fila) * 80.;
          double otherRadius = other.tipo == TipoNodo::Rotonda
                                   ? radioRotonda(other.id) + 47
                                   : radioNodo(other.id);
          if (std::hypot(dx, dy) < radius + otherRadius)
            e.push_back("Rotonda #" + std::to_string(n.id) +
                        ": sepárala del punto #" + std::to_string(other.id) +
                        ".");
        }
    }
  const auto graph = dirigida();
  std::set<int> reachable, exitsReachable;
  for (const auto &n : nodos) {
    int in = 0, out = 0, physical = 0, doubles = 0;
    std::set<std::pair<int, int>> arms;
    for (const auto &r : graph.tramos) {
      in += r.hasta == n.id;
      out += r.desde == n.id;
    }
    for (const auto &r : tramos)
      if (r.desde == n.id || r.hasta == n.id) {
        ++physical;
        doubles += r.dobleSentido;
        auto other = nodo(r.desde == n.id ? r.hasta : r.desde);
        arms.insert(
            {(other->columna > n.columna) - (other->columna < n.columna),
             (other->fila > n.fila) - (other->fila < n.fila)});
      }
    auto id = std::to_string(n.id);
    if (n.tipo == TipoNodo::Entrada && (physical != 1 || in != 0 || out != 1))
      e.push_back("Entrada #" + id +
                  ": necesita una calle saliente de un sentido.");
    if (n.tipo == TipoNodo::Salida && (physical != 1 || in != 1 || out != 0))
      e.push_back("Salida #" + id +
                  ": necesita una calle entrante de un sentido.");
    if (n.tipo == TipoNodo::Acceso &&
        (physical != 1 || doubles != 1 || in != 1 || out != 1))
      e.push_back("Acceso #" + id +
                  ": necesita el extremo de una calle de doble sentido.");
    if (admiteEntrada(n.tipo)) {
      if (ruta(n.id).empty())
        e.push_back(
            "Entrada #" + id +
            ": no existe un recorrido hasta otra salida, sin girar en U.");
      for (const auto &r : graph.tramos)
        if (r.desde == n.id)
          reachable.insert(r.id);
    }
    if (admiteSalida(n.tipo))
      for (const auto &r : graph.tramos)
        if (r.hasta == n.id)
          exitsReachable.insert(r.id);
    if (!esTerminal(n.tipo)) {
      double margin = n.tipo == TipoNodo::Rotonda ? radioRotonda(n.id) + 45
                                                  : radioNodo(n.id);
      if ((n.columna + .5) * 80 < margin || (n.fila + .5) * 80 < margin ||
          (columnas - n.columna - .5) * 80 < margin ||
          (filas - n.fila - .5) * 80 < margin)
        e.push_back("Punto #" + id +
                    ": deja espacio hasta el borde para el ancho de la vía.");
    }
    if (n.tipo == TipoNodo::Curva) {
      std::set<int> widths;
      for (auto r : tramos)
        if (r.desde == n.id || r.hasta == n.id)
          widths.insert(r.carriles);
      if (widths.size() > 1)
        e.push_back("Curva #" + id +
                    ": ambos tramos deben tener el mismo número de carriles.");
      bool perpendicular =
          arms.size() == 2 &&
          arms.begin()->first != std::next(arms.begin())->first &&
          arms.begin()->second != std::next(arms.begin())->second;
      bool directions = (doubles == 2 && in == 2 && out == 2) ||
                        (doubles == 0 && in == 1 && out == 1);
      if (physical != 2 || !perpendicular || !directions)
        e.push_back("Curva #" + id +
                    ": sus dos tramos deben tener el mismo tipo de circulación "
                    "y permitir continuar.");
    }
    if ((n.tipo == TipoNodo::Cruce || n.tipo == TipoNodo::Rotonda) &&
        (physical < 3 || physical > 4 || int(arms.size()) != physical ||
         in < 1 || out < 1))
      e.push_back(
          "Cruce #" + id +
          ": necesita tres o cuatro brazos distintos, con entrada y salida.");
  }
  // Alcanzabilidad por carril, sin vueltas en U ni recorridos que atraviesen
  // un extremo del mapa. Llegar al mismo acceso de origen no es una salida.
  bool changed = true;
  while (changed) {
    changed = false;
    for (const auto &a : graph.tramos)
      for (const auto &b : graph.tramos)
        if (a.hasta == b.desde && a.desde != b.hasta &&
            !esTerminal(nodo(a.hasta)->tipo)) {
          if (reachable.count(a.id))
            changed |= reachable.insert(b.id).second;
          if (exitsReachable.count(b.id))
            changed |= exitsReachable.insert(a.id).second;
        }
  }
  for (const auto &r : graph.tramos)
    if (!reachable.count(r.id) || !exitsReachable.count(r.id)) {
      e.push_back("Hay un carril sin recorrido desde una entrada hasta una "
                  "salida. Revisa los sentidos de las calles.");
      break;
    }
  std::vector<std::string> unique;
  for (const auto &item : e)
    if (std::find(unique.begin(), unique.end(), item) == unique.end())
      unique.push_back(item);
  return unique;
}
MapaVial MapaVial::ejemplo(int cruces) {
  MapaVial m;
  int id = 1, road = 1;
  auto add = [&](int x, int y, TipoNodo t) {
    m.nodos.push_back({id++, x, y, t});
    return id - 1;
  };
  auto link = [&](int a, int b) { m.tramos.push_back({road++, a, b}); };
  const int rows = cruces == 4 ? 2 : 1, cols = cruces == 1 ? 1 : 2;
  m.nombre = cruces == 4   ? "Cuatro cruces"
             : cruces == 1 ? "Un cruce"
                           : "Dos cruces";
  m.filas = cruces == 4 ? 16 : 10;
  m.columnas = cols == 1 ? 10 : 16;
  int junctions[2][2]{};
  for (int y = 0; y < rows; ++y)
    for (int x = 0; x < cols; ++x)
      junctions[y][x] = add(4 + x * 6, 4 + y * 6, TipoNodo::Cruce);
  for (int y = 0; y < rows; ++y) {
    int last = add(1, 4 + y * 6, TipoNodo::Entrada);
    for (int x = 0; x < cols; ++x) {
      link(last, junctions[y][x]);
      last = junctions[y][x];
    }
    link(last, add(cols == 1 ? 7 : 13, 4 + y * 6, TipoNodo::Salida));
  }
  for (int x = 0; x < cols; ++x) {
    int last = add(4 + x * 6, 1, TipoNodo::Entrada);
    for (int y = 0; y < rows; ++y) {
      link(last, junctions[y][x]);
      last = junctions[y][x];
    }
    link(last, add(4 + x * 6, rows == 1 ? 7 : 13, TipoNodo::Salida));
  }
  return m;
}

MapaVial MapaVial::ejemploVia(bool curva) {
  MapaVial m;
  m.variarDestinos = true;
  if (curva) {
    m.nombre = "Curva de 90°";
    m.columnas = 12;
    m.filas = 12;
    m.nodos = {{1, 1, 7, TipoNodo::Entrada},
               {2, 7, 7, TipoNodo::Curva},
               {3, 7, 1, TipoNodo::Salida}};
    m.tramos = {{1, 1, 2}, {2, 2, 3}};
  } else {
    m.nombre = "Cruce en T";
    m.columnas = 16;
    m.filas = 10;
    m.nodos = {{1, 7, 5, TipoNodo::Cruce},
               {2, 1, 5, TipoNodo::Entrada},
               {3, 13, 5, TipoNodo::Salida},
               {4, 7, 1, TipoNodo::Entrada}};
    m.tramos = {{1, 2, 1}, {2, 1, 3}, {3, 4, 1}};
  }
  return m;
}

MapaVial MapaVial::ejemploDoble() {
  auto m = ejemplo(1);
  m.nombre = "Cruce de doble sentido";
  m.variarDestinos = true;
  for (auto &r : m.tramos)
    r.dobleSentido = true;
  for (auto &n : m.nodos)
    if (esTerminal(n.tipo))
      n.tipo = TipoNodo::Acceso;
  return m;
}

MapaVial MapaVial::ejemploAvenida(bool round) {
  MapaVial m;
  m.nombre = round ? "Rotonda y avenidas" : "Avenida de tres carriles";
  m.columnas = 18;
  m.filas = 18;
  m.variarDestinos = true;
  m.nodos = {{1, 8, 8, round ? TipoNodo::Rotonda : TipoNodo::Cruce},
             {2, 1, 8, TipoNodo::Acceso},
             {3, 15, 8, TipoNodo::Acceso},
             {4, 8, 1, TipoNodo::Acceso},
             {5, 8, 15, TipoNodo::Acceso}};
  int lanes = round ? 2 : 3;
  m.tramos = {{1, 2, 1, true, lanes},
              {2, 1, 3, true, lanes},
              {3, 4, 1, true, lanes},
              {4, 1, 5, true, lanes}};
  return m;
}
