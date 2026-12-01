#include "MapController.hpp"
#include "SimuladorRed.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <iostream>
#define CHECK(e)                                                               \
  do {                                                                         \
    if (!(e)) {                                                                \
      std::cerr << "Fallo: " #e << " línea " << __LINE__ << '\n';              \
      return 1;                                                                \
    }                                                                          \
  } while (false)
int main(int argc, char **argv) {
  QCoreApplication app(argc, argv);
  MapController map;
  QTemporaryDir dir;
  CHECK(map.newMap(16, 16));
  auto empty = map.nodes();
  CHECK(map.previewStreet(1, 4, 13, 4)["valid"].toBool());
  CHECK(map.nodes() == empty);
  CHECK(map.drawStreet(1, 4, 13, 4));
  CHECK(map.valid());
  CHECK(map.nodes().size() == 2);
  CHECK(map.roads().size() == 1);
  CHECK(map.drawStreet(4, 1, 4, 13));
  CHECK(map.valid());
  CHECK(map.nodes().size() == 5);
  CHECK(map.roads().size() == 4);
  int cross = 0;
  for (const auto &n : map.map().nodos)
    if (n.tipo == TipoNodo::Cruce)
      cross = n.id;
  CHECK(cross > 0);
  CHECK(map.setSignalPlan(cross, true, 1700, 3200, 200, 800, false, true));
  CHECK(map.customSignalCount() == 1);
  CHECK(map.drawStreet(1, 10, 13, 10));
  CHECK(map.drawStreet(10, 1, 10, 13));
  CHECK(map.map().nodo(cross)->semaforos.verdeNSms == 1700);
  CHECK(map.roads().size() == 12);
  map.undo();
  CHECK(map.roads().size() == 7);
  map.redo();
  CHECK(map.roads().size() == 12);
  auto beforeNodes = map.nodes(), beforeRoads = map.roads();
  CHECK(!map.drawStreet(1, 4, 13, 4));
  CHECK(!map.drawStreet(2, 1, 2, 13));
  CHECK(map.drawStreet(7, 1, 7, 4));
  CHECK(map.valid());
  map.undo();
  CHECK(!map.drawStreet(1, 1, 4, 5));
  CHECK(!map.drawStreet(-1, 4, 7, 4));
  CHECK(map.nodes() == beforeNodes && map.roads() == beforeRoads);
  CHECK(map.moveNode(cross, 5, 5));
  CHECK(map.valid());
  CHECK(map.map().nodo(cross)->columna == 5);
  map.undo();
  CHECK(map.nodes() == beforeNodes);
  CHECK(!map.moveNode(cross, 9, 4));
  CHECK(map.nodes() == beforeNodes);
  int horizontal = 0, vertical = 0;
  for (const auto &r : map.map().tramos) {
    auto *a = map.map().nodo(r.desde);
    auto *b = map.map().nodo(r.hasta);
    if (a->fila == 4 && b->fila == 4)
      horizontal = r.id;
    if (a->columna == 4 && b->columna == 4)
      vertical = r.id;
  }
  map.selectRoad(horizontal);
  CHECK(map.reverseStreet());
  CHECK(map.valid());
  map.undo();
  CHECK(map.roads() == beforeRoads);
  map.selectRoad(vertical);
  CHECK(map.deleteStreet());
  CHECK(map.valid());
  CHECK(map.customSignalCount() == 0);
  map.undo();
  CHECK(map.nodes() == beforeNodes);
  CHECK(map.customSignalCount() == 1);
  auto path = QUrl::fromLocalFile(dir.filePath("signals.json"));
  CHECK(map.save(path));
  CHECK(!map.dirty());
  CHECK(map.setSignalPlan(cross, true, 800, 900, 100, 0, true, false));
  CHECK(map.load(path));
  const auto &plan = map.map().nodo(cross)->semaforos;
  CHECK(plan.personalizado && plan.verdeNSms == 1700 &&
        plan.verdeEOms == 3200 && plan.todoRojoms == 200 &&
        plan.demoraInicialMs == 800 && !plan.primeroNS && plan.adaptativo);
  CHECK(!map.setSignalPlan(cross, true, 99, 3200, 200, 800, false, true));
  CHECK(!map.dirty());
  QFile file(path.toLocalFile());
  CHECK(file.open(QIODevice::ReadOnly));
  auto json = QJsonDocument::fromJson(file.readAll()).object();
  file.close();
  CHECK(json["version"].toInt() == 5);
  auto nodes = json["nodes"].toArray();
  for (int i = 0; i < nodes.size(); ++i) {
    auto n = nodes[i].toObject();
    if (n["id"].toInt() == cross) {
      auto signal = n["signal"].toObject();
      signal["offset"] = -1;
      n["signal"] = signal;
      nodes[i] = n;
    }
  }
  json["nodes"] = nodes;
  CHECK(file.open(QIODevice::WriteOnly));
  file.write(QJsonDocument(json).toJson());
  file.close();
  beforeNodes = map.nodes();
  CHECK(!map.load(path));
  CHECK(map.nodes() == beforeNodes);
  map.setLocked(true);
  CHECK(!map.setSignalPlan(cross, true, 900, 900, 100, 0, true, false));
  CHECK(!map.drawStreet(7, 1, 7, 13));
  map.selectRoad(horizontal);
  CHECK(!map.reverseStreet());
  CHECK(!map.deleteStreet());
  CHECK(map.nodes() == beforeNodes);
  map.setLocked(false);
  CHECK(map.setSignalPlan(cross, false, 1700, 3200, 200, 800, false, true));
  CHECK(map.customSignalCount() == 0);
  // Una calle simple sin cruces también permite completar viajes.
  CHECK(map.newMap(16, 12));
  CHECK(map.drawStreet(13, 4, 1, 4));
  ConfiguracionSimulacion c;
  c.vehiculosPorEje = 3;
  c.intervaloLlegadaMs = 10;
  c.tiempoCruceMs = 20;
  c.mostrarConsola = false;
  SimuladorRed sim(map.map(), c);
  sim.ejecutar();
  CHECK(sim.instantanea().resumen.totalAtendidos() == 3);
  CHECK(sim.instantanea().cruces == 0);
  CHECK(map.newMap(16, 16));
  auto emptyNodes = map.nodes();
  CHECK(map.previewCurve(1, 7, 7, 7, 7, 1)["valid"].toBool());
  CHECK(map.nodes() == emptyNodes);
  CHECK(!map.drawCurve(1, 7, 7, 7, 13, 7));
  CHECK(map.nodes() == emptyNodes);
  CHECK(map.drawCurve(1, 7, 7, 7, 7, 1));
  CHECK(map.valid());
  CHECK(map.map().nodos.size() == 3);
  CHECK(map.variedRoutes());
  int corner = 0;
  for (const auto &n : map.map().nodos)
    if (n.tipo == TipoNodo::Curva)
      corner = n.id;
  CHECK(corner > 0);
  CHECK(map.moveNode(corner, 8, 8));
  CHECK(map.valid());
  map.undo();
  auto curveNodes = map.nodes();
  map.undo();
  CHECK(map.nodes() == emptyNodes);
  map.redo();
  CHECK(map.nodes() == curveNodes);
  map.selectRoad(map.map().tramos.front().id);
  CHECK(map.reverseStreet());
  CHECK(map.valid());
  map.undo();
  CHECK(map.save(path));
  CHECK(map.useTemplate(1));
  CHECK(map.load(path));
  CHECK(map.nodes() == curveNodes);
  map.setVariedRoutes(false);
  CHECK(!map.variedRoutes());
  map.undo();
  CHECK(map.variedRoutes());
  CHECK(map.useRoadTemplate("t"));
  CHECK(map.valid());
  map.selectRoad(3);
  CHECK(map.reverseStreet());
  CHECK(map.valid());
  CHECK(map.map().rutas(2).size() == 2);
  CHECK(!map.selected().isEmpty());
  map.selectRoad(1);
  auto teeNodes = map.nodes();
  CHECK(map.reverseStreet());
  CHECK(map.valid());
  map.undo();
  CHECK(map.nodes() == teeNodes);
  map.selectRoad(3);
  CHECK(map.deleteStreet());
  CHECK(map.valid());
  CHECK(map.map().nodos.size() == 2);
  // Archivos anteriores mantienen su política de recorridos y se actualizan al
  // guardar.
  CHECK(file.open(QIODevice::ReadOnly));
  auto old = QJsonDocument::fromJson(file.readAll()).object();
  file.close();
  CHECK(map.useTemplate(1));
  CHECK(map.save(path));
  CHECK(file.open(QIODevice::ReadOnly));
  old = QJsonDocument::fromJson(file.readAll()).object();
  file.close();
  old["version"] = 2;
  old.remove("variedRoutes");
  CHECK(file.open(QIODevice::WriteOnly));
  file.write(QJsonDocument(old).toJson());
  file.close();
  CHECK(map.load(path));
  CHECK(!map.variedRoutes());
  CHECK(map.valid());
  std::cout << "Dibujo automático, edición coherente, planes individuales y "
               "JSON v5: OK\n";
}
