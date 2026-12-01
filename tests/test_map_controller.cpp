#include "SimulationController.hpp"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QThread>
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
  QTemporaryDir dir;
  CHECK(dir.isValid());
  MapController map;
  for (const auto *file :
       {"un-cruce.json", "dos-cruces.json", "cuatro-cruces.json",
        "curva-90.json", "cruce-t.json", "barrio-con-giros.json",
        "doble-sentido.json", "curva-doble-sentido.json",
        "barrio-doble-sentido.json", "cruces-compatibles.json",
        "avenida-tres-carriles.json", "rotonda-avenidas.json",
        "avenida-rotonda-semaforos.json", "alcances-recta.json"}) {
    CHECK(map.load(
        QUrl::fromLocalFile(QStringLiteral(SIMTRAFFIC_MAPS_DIR) + "/" + file)));
    CHECK(map.valid());
  }
  CHECK(map.load(QUrl::fromLocalFile(
      QStringLiteral(SIMTRAFFIC_MAPS_DIR "/dos-cruces.json"))));
  auto path = QUrl::fromLocalFile(dir.filePath("map.json"));
  CHECK(map.valid());
  CHECK(!map.dirty());
  CHECK(map.save(path));
  QFile f(path.toLocalFile());
  CHECK(f.open(QIODevice::ReadOnly));
  auto bytes = f.readAll();
  f.close();
  CHECK(map.useTemplate(4));
  CHECK(map.dirty());
  map.undo();
  CHECK(!map.dirty());
  map.redo();
  CHECK(map.entranceCount() == 4);
  CHECK(map.load(path));
  CHECK(map.entranceCount() == 3);
  CHECK(!map.dirty());
  CHECK(!map.addNode("crossing", 4, 4));
  CHECK(!map.resizeMap(8, 8));
  auto nodes = map.nodes();
  CHECK(!map.moveNode(1, -1, 3));
  CHECK(map.nodes() == nodes);
  auto write = [&](const QByteArray &data) {
    f.open(QIODevice::WriteOnly | QIODevice::Truncate);
    f.write(data);
    f.close();
  };
  write("{broken");
  CHECK(!map.load(path));
  CHECK(map.nodes() == nodes);
  auto invalid = QJsonDocument::fromJson(bytes).object();
  auto roads = invalid["roads"].toArray();
  auto road = roads[0].toObject();
  road["to"] = 999;
  roads[0] = road;
  invalid["roads"] = roads;
  write(QJsonDocument(invalid).toJson());
  CHECK(!map.load(path));
  CHECK(map.nodes() == nodes);
  invalid = QJsonDocument::fromJson(bytes).object();
  invalid["version"] = 99;
  write(QJsonDocument(invalid).toJson());
  CHECK(!map.load(path));
  write(bytes);
  CHECK(map.load(path));
  CHECK(!map.save(QUrl::fromLocalFile(dir.filePath("missing/map.json"))));
  CHECK(!map.dirty());
  CHECK(map.newMap(16, 12));
  CHECK(!map.valid());
  CHECK(map.save(path));
  CHECK(map.load(path));
  CHECK(!map.valid());
  CHECK(map.useTemplate(2));
  map.setLocked(true);
  CHECK(!map.addNode("entry", 0, 0));
  CHECK(!map.load(path));
  CHECK(!map.reverseRoad());
  CHECK(!map.newMap(16, 12));
  map.setActive(true);
  CHECK(!map.active());
  map.setLocked(false);
  // Integración con el motor de red y posterior regreso al cruce clásico.
  SimulationController simulation;
  auto *editor = simulation.mapEditor();
  editor->setActive(true);
  CHECK(editor->active());
  CHECK(simulation.start(2, 10, 50, 150, 20, false));
  CHECK(!simulation.start(2, 10, 50, 150, 20, false));
  CHECK(editor->locked());
  CHECK(!editor->newMap(16, 12));
  QElapsedTimer timer;
  timer.start();
  while (simulation.status()["running"].toBool() && timer.elapsed() < 8000) {
    app.processEvents();
    QThread::msleep(5);
  }
  CHECK(!simulation.status()["running"].toBool());
  CHECK(!editor->locked());
  CHECK(simulation.status()["finished"].toBool());
  CHECK(simulation.status()["served"].toInt() == 6);
  CHECK(simulation.status()["crossings"].toInt() == 8);
  CHECK(simulation.history().size() == 6);
  CHECK(simulation.junctions().size() == 2);
  auto csv = QUrl::fromLocalFile(dir.filePath("events.csv"));
  CHECK(simulation.exportCsv(csv));
  QFile exported(csv.toLocalFile());
  CHECK(exported.open(QIODevice::ReadOnly));
  CHECK(exported.readLine().contains("interseccion,tramo"));
  CHECK(simulation.start(60, 10, 100, 200, 20, false));
  simulation.stop();
  timer.restart();
  while (simulation.status()["running"].toBool() && timer.elapsed() < 2000) {
    app.processEvents();
    QThread::msleep(5);
  }
  CHECK(simulation.status()["stopped"].toBool());
  simulation.reset();
  CHECK(simulation.eventCount() == 0);
  CHECK(!simulation.status()["finished"].toBool());
  CHECK(editor->newMap(16, 12));
  CHECK(!simulation.start(2, 10, 50, 150, 20, false));
  CHECK(simulation.messageIsError());
  editor->setActive(false);
  CHECK(simulation.start(1, 10, 30, 100, 20, false));
  timer.restart();
  while (simulation.status()["running"].toBool() && timer.elapsed() < 3000) {
    app.processEvents();
    QThread::msleep(5);
  }
  CHECK(simulation.status()["served"].toInt() == 2);
  CHECK(!simulation.status()["network"].toBool());
  std::cout << "Editor, JSON, historial, bloqueo y cambio de motor: OK\n";
}
