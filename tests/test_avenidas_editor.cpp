#include "MapController.hpp"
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
  CHECK(map.useRoadTemplate("avenue"));
  CHECK(map.drawingLanes() == 3 && map.drawingTwoWay());
  CHECK(map.valid());
  map.selectRoad(1);
  CHECK(map.selected()["lanes"].toInt() == 3);
  CHECK(map.setStreetLanes(2));
  CHECK(map.valid());
  map.undo();
  map.selectRoad(1);
  CHECK(map.selected()["lanes"].toInt() == 3);
  CHECK(map.setSignalPlan(1, true, 900, 1100, 100, 300, false, true));
  map.selectNode(1);
  CHECK(map.setRoundabout(true));
  CHECK(map.selected()["kind"] == "roundabout");
  CHECK(map.valid());
  auto nodes = map.nodes(), roads = map.roads();
  auto path = QUrl::fromLocalFile(dir.filePath("avenue.json"));
  CHECK(map.save(path));
  CHECK(map.useTemplate(1));
  CHECK(map.load(path));
  CHECK(map.nodes() == nodes && map.roads() == roads);
  map.selectNode(1);
  CHECK(map.setRoundabout(false));
  CHECK(map.map().nodo(1)->semaforos.verdeNSms == 900);
  CHECK(map.map().nodo(1)->semaforos.adaptativo);
  CHECK(map.useTemplate(1));
  map.selectNode(1);
  nodes = map.nodes();
  CHECK(!map.setRoundabout(true));
  CHECK(map.nodes() == nodes);
  CHECK(map.newMap(18, 18));
  map.setDrawingTwoWay(true);
  map.setDrawingLanes(2);
  CHECK(map.drawStreet(1, 8, 15, 8));
  CHECK(map.drawStreet(8, 1, 8, 8));
  int round = map.selected()["id"].toInt();
  CHECK(map.setRoundabout(true));
  CHECK(map.drawStreet(8, 8, 8, 15));
  CHECK(map.map().nodo(round)->tipo == TipoNodo::Rotonda);
  CHECK(map.valid());
  map.selectRoad(map.map().tramos.front().id);
  CHECK(map.setStreetLanes(3));
  CHECK(map.valid());
  CHECK(map.save(path));
  QFile file(path.toLocalFile());
  CHECK(file.open(QIODevice::ReadOnly));
  auto json = QJsonDocument::fromJson(file.readAll()).object();
  file.close();
  CHECK(json["version"].toInt() == 5);
  auto array = json["roads"].toArray();
  auto road = array[0].toObject();
  road["lanes"] = 4;
  array[0] = road;
  json["roads"] = array;
  CHECK(file.open(QIODevice::WriteOnly));
  file.write(QJsonDocument(json).toJson());
  file.close();
  nodes = map.nodes();
  roads = map.roads();
  CHECK(!map.load(path));
  CHECK(map.nodes() == nodes && map.roads() == roads);
  map.setLocked(true);
  CHECK(!map.setStreetLanes(1));
  CHECK(!map.setRoundabout(false));
  map.setDrawingLanes(1);
  CHECK(map.drawingLanes() == 2);
  map.setLocked(false);
  CHECK(map.newMap(18, 18));
  map.setDrawingLanes(3);
  CHECK(map.drawCurve(1, 12, 12, 12, 12, 1));
  CHECK(map.valid());
  for (auto r : map.map().tramos)
    CHECK(r.carriles == 3);
  std::cout << "Avenidas y rotondas: edición, conversión, historial, espacio, "
               "JSON 5 y bloqueo: OK\n";
}
