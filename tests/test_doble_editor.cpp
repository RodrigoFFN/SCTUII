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
  CHECK(map.useTemplate(1));
  CHECK(map.setSignalPlan(1, true, 1200, 2300, 200, 800, false, true));
  auto oldNodes = map.nodes(), oldRoads = map.roads();
  map.selectRoad(1);
  CHECK(map.setStreetTwoWay(true));
  CHECK(map.valid());
  CHECK(map.entranceCount() == 3);
  CHECK(map.selected()["twoWay"].toBool());
  int doubleRoads = 0;
  for (auto &r : map.map().tramos)
    doubleRoads += r.dobleSentido;
  CHECK(doubleRoads == 2);
  map.selectSignal(1, "ns");
  CHECK(map.selected()["lights"].toList().size() == 3);
  CHECK(map.map().nodo(1)->semaforos.verdeEOms == 2300);
  map.undo();
  CHECK(map.nodes() == oldNodes);
  CHECK(map.roads() == oldRoads);
  map.redo();
  CHECK(map.entranceCount() == 3);
  map.selectRoad(1);
  CHECK(map.setStreetTwoWay(false));
  CHECK(map.valid());
  CHECK(map.entranceCount() == 2);
  CHECK(map.nodes() == oldNodes);
  CHECK(map.roads() == oldRoads);
  CHECK(map.useRoadTemplate("two-way"));
  CHECK(map.valid());
  CHECK(map.entranceCount() == 4);
  map.selectSignal(1, "eo");
  CHECK(map.selected()["lights"].toList().size() == 4);
  CHECK(map.newMap(16, 12));
  map.setDrawingTwoWay(true);
  CHECK(map.previewCurve(1, 7, 7, 7, 7, 1)["valid"].toBool());
  CHECK(map.nodes().empty());
  CHECK(map.drawCurve(1, 7, 7, 7, 7, 1));
  CHECK(map.valid());
  CHECK(map.entranceCount() == 2);
  for (auto &r : map.map().tramos)
    CHECK(r.dobleSentido);
  map.selectRoad(map.map().tramos.front().id);
  CHECK(map.setStreetTwoWay(false));
  CHECK(map.valid());
  CHECK(map.entranceCount() == 1);
  map.undo();
  CHECK(map.entranceCount() == 2);
  map.selectRoad(map.map().tramos.back().id);
  CHECK(map.reverseStreet());
  CHECK(map.valid());
  CHECK(map.setStreetTwoWay(false));
  CHECK(map.valid());
  map.selectRoad(map.map().tramos.front().id);
  CHECK(map.setStreetTwoWay(true));
  CHECK(map.valid());
  CHECK(map.drawStreet(1, 4, 13, 4));
  CHECK(map.valid());
  CHECK(map.entranceCount() == 4);
  int junction = 0;
  for (auto &n : map.map().nodos)
    if (n.tipo == TipoNodo::Cruce)
      junction = n.id;
  CHECK(map.setSignalPlan(junction, true, 900, 1600, 100, 400, true, false));
  auto fileUrl = QUrl::fromLocalFile(dir.filePath("double.json"));
  CHECK(map.save(fileUrl));
  auto nodes = map.nodes(), roads = map.roads();
  CHECK(map.useTemplate(1));
  CHECK(map.load(fileUrl));
  CHECK(map.nodes() == nodes && map.roads() == roads);
  QFile f(fileUrl.toLocalFile());
  CHECK(f.open(QIODevice::ReadOnly));
  auto document = QJsonDocument::fromJson(f.readAll()).object();
  f.close();
  CHECK(document["version"].toInt() == 5);
  auto array = document["roads"].toArray();
  auto road = array[0].toObject();
  road["twoWay"] = 1;
  array[0] = road;
  document["roads"] = array;
  CHECK(f.open(QIODevice::WriteOnly));
  f.write(QJsonDocument(document).toJson());
  f.close();
  CHECK(!map.load(fileUrl));
  CHECK(map.nodes() == nodes && map.roads() == roads);
  map.setLocked(true);
  map.setDrawingTwoWay(false);
  CHECK(map.drawingTwoWay());
  map.selectRoad(map.map().tramos.front().id);
  CHECK(!map.setStreetTwoWay(false));
  CHECK(map.nodes() == nodes && map.roads() == roads);
  map.setLocked(false);
  // La división de una calle conserva su sentido previo al añadir una T.
  CHECK(map.newMap(16, 12));
  map.setDrawingTwoWay(false);
  CHECK(map.drawStreet(1, 5, 13, 5));
  map.setDrawingTwoWay(true);
  CHECK(map.drawStreet(7, 1, 7, 5));
  CHECK(map.valid());
  doubleRoads = 0;
  for (auto &r : map.map().tramos)
    doubleRoads += r.dobleSentido;
  CHECK(doubleRoads == 1);
  map.selectRoad(map.map().tramos.back().id);
  CHECK(map.deleteStreet());
  CHECK(map.valid());
  CHECK(map.roads().size() == 1);
  CHECK(map.entranceCount() == 1);
  std::cout << "Editor doble sentido, curvas, mezcla, historial, planes y JSON "
               "4: OK\n";
}
