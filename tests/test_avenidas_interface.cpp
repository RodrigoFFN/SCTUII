#include "SimulationController.hpp"
#include "UiTestHelpers.hpp"
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlError>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>
#include <cmath>
#include <functional>
#include <iostream>
#include <set>
#define CHECK(e)                                                               \
  do {                                                                         \
    if (!(e)) {                                                                \
      std::cerr << "Fallo: " #e << " línea " << __LINE__ << '\n';              \
      return 1;                                                                \
    }                                                                          \
  } while (false)
int main(int argc, char **argv) {
  QGuiApplication app(argc, argv);
  QQuickStyle::setStyle("Basic");
  SimulationController simulation;
  QQmlApplicationEngine engine;
  QStringList warnings;
  QObject::connect(&engine, &QQmlApplicationEngine::warnings,
                   [&](const QList<QQmlError> &es) {
                     for (auto &e : es) {
                       warnings << e.toString();
                       std::cerr << e.toString().toStdString() << '\n';
                     }
                   });
  engine.rootContext()->setContextProperty("simulation", &simulation);
  engine.load(QUrl::fromLocalFile(SIMTRAFFIC_QML_DIR "/Main.qml"));
  CHECK(!engine.rootObjects().isEmpty());
  auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
  CHECK(window);
  QTest::qWait(200);
  std::function<QQuickItem *(QQuickItem *, const QString &)> search =
      [&](QQuickItem *parent, const QString &name) -> QQuickItem * {
    if (parent->objectName() == name)
      return parent;
    for (auto *child : parent->childItems())
      if (auto *found = search(child, name))
        return found;
    return nullptr;
  };
  auto find = [&](const char *name) {
    return search(window->contentItem(), QString::fromUtf8(name));
  };
  auto click = [&](const char *name) {
    prepareUiTarget(window, QString::fromUtf8(name));
    auto *i = find(name);
    if (!i || !i->isVisible() || !i->isEnabled())
      return false;
    QTest::mouseClick(
        window, Qt::LeftButton, Qt::NoModifier,
        i->mapToScene(QPointF(i->width() / 2, i->height() / 2)).toPoint());
    QTest::qWait(35);
    return true;
  };
  auto capture = [&](const QString &name) {
    auto path = qEnvironmentVariable("SIMTRAFFIC_CAPTURE_DIR");
    if (!path.isEmpty() && window->devicePixelRatio() > 1)
      path += "/hidpi";
    if (path.isEmpty())
      return true;
    QDir().mkpath(path);
    QTest::qWait(150);
    return window->grabWindow().save(path + "/" + name + ".png");
  };

  auto *map = simulation.mapEditor();
  CHECK(click("editorTab"));
  CHECK(click("template_avenue"));
  CHECK(map->valid());
  CHECK(find("drawingLanes")->property("currentIndex").toInt() == 2);
  auto choose = [&](const char *name, bool last) {
    if (!click(name))
      return false;
    QTest::keyClick(window, last ? Qt::Key_End : Qt::Key_Home);
    QTest::keyClick(window, Qt::Key_Return);
    QTest::qWait(40);
    return true;
  };
  auto cell = [&](int x, int y) {
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      find("mapWorld")
                          ->mapToScene(QPointF((x + .5) * 80, (y + .5) * 80))
                          .toPoint());
    QTest::qWait(40);
  };
  cell(4, 8);
  CHECK(map->selected()["kind"] == "road");
  CHECK(find("streetLanes")->property("currentIndex").toInt() == 2);
  CHECK(choose("streetLanes", false));
  CHECK(map->selected()["lanes"].toInt() == 1);
  CHECK(click("undoMapButton"));
  cell(4, 8);
  CHECK(map->selected()["lanes"].toInt() == 3);
  CHECK(capture("editor_avenidas"));
  cell(8, 8);
  CHECK(choose("intersectionType", true));
  CHECK(map->selected()["kind"] == "roundabout");
  CHECK(map->valid());
  CHECK(capture("editor_rotonda"));
  for (auto size : {QSize(1120, 680), QSize(1920, 1080)}) {
    window->resize(size);
    QTest::qWait(60);
    CHECK(
        capture(QString("rotonda_%1x%2").arg(size.width()).arg(size.height())));
  }
  window->resize(1440, 900);
  QTest::qWait(60);
  CHECK(map->newMap(18, 18));
  CHECK(map->drawCurve(1, 12, 12, 12, 12, 1));
  CHECK(map->valid());
  CHECK(capture("curva_avenida"));
  QTemporaryDir temp;
  CHECK(map->save(QUrl::fromLocalFile(temp.filePath("round.json"))));
  CHECK(click("template_roundabout"));
  CHECK(map->valid());
  CHECK(map->roads().front().toMap()["lanes"].toInt() == 2);
  CHECK(find("drawingLanes")->property("currentIndex").toInt() == 1);
  if (app.arguments().contains("--layout-only")) {
    CHECK(warnings.empty());
    return 0;
  }
  CHECK(click("simulateMapButton"));
  CHECK(!find("policyBox")->isEnabled());
  CHECK(!find("greenField")->isEnabled());
  find("countField")->setProperty("value", 6);
  find("arrivalField")->setProperty("value", 100);
  find("crossingField")->setProperty("value", 180);
  CHECK(click("startButton"));
  QElapsedTimer timer;
  timer.start();
  bool captured = false, yield = false;
  std::set<int> lanes;
  while (simulation.status()["running"].toBool() && timer.elapsed() < 25000) {
    QTest::qWait(30);
    auto junction = simulation.junctions()["1"].toMap();
    CHECK(junction["phase"] == "ceda");
    for (int i = 0; i < simulation.vehicles()->rowCount(); ++i) {
      auto ix = simulation.vehicles()->index(i, 0);
      if (!simulation.vehicles()->data(ix, VehicleModel::Visible).toBool())
        continue;
      int id = simulation.vehicles()->data(ix, VehicleModel::Id).toInt();
      CHECK(simulation.selectVehicle(id));
      lanes.insert(simulation.selectedVehicle()["laneNumber"].toInt());
      yield |= simulation.selectedVehicle()["reason"] ==
               "Cediendo el paso en la rotonda";
      if (!captured && junction["active"].toInt() >= 2 &&
          simulation.selectedVehicle()["state"] == "Circulando en rotonda") {
        CHECK(simulation.selectedRoute().size() > 30);
        CHECK(capture("simulacion_rotonda"));
        captured = true;
      }
    }
  }
  CHECK(captured);
  CHECK(yield);
  CHECK(lanes.size() == 2);
  CHECK(!simulation.status()["running"].toBool());
  CHECK(simulation.status()["served"].toInt() == 24);
  CHECK(warnings.empty());
  std::cout
      << "Interfaz: carriles, conversión, rotonda, prioridad y rutas: OK\n";
}
