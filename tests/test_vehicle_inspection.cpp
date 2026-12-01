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
  CHECK(map->useRoadTemplate("two-way"));
  map->setVariedRoutes(false);
  map->setName("Cruces · paso simultáneo");
  CHECK(map->setSignalPlan(1, true, 2400, 2400, 100, 1000, true, false));
  CHECK(click("simulateMapButton"));
  find("countField")->setProperty("value", 4);
  find("arrivalField")->setProperty("value", 100);
  find("crossingField")->setProperty("value", 600);
  CHECK(click("startButton"));
  auto pick = [&](int stage) {
    for (int i = 0; i < simulation.vehicles()->rowCount(); ++i) {
      auto ix = simulation.vehicles()->index(i, 0);
      if (!simulation.vehicles()->data(ix, VehicleModel::Visible).toBool() ||
          simulation.vehicles()->data(ix, VehicleModel::Stage).toInt() != stage)
        continue;
      QPointF p(
          simulation.vehicles()->data(ix, VehicleModel::WorldX).toDouble(),
          simulation.vehicles()->data(ix, VehicleModel::WorldY).toDouble());
      QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                        find("mapWorld")->mapToScene(p).toPoint());
      QTest::qWait(20);
      return simulation.selectedVehicle().value("id").toInt() ==
             simulation.vehicles()->data(ix, VehicleModel::Id).toInt();
    }
    return false;
  };
  QElapsedTimer timer;
  timer.start();
  bool waiting = false;
  while (timer.elapsed() < 3000 && !waiting) {
    QTest::qWait(20);
    waiting = pick(2);
  }
  CHECK(waiting);
  CHECK(simulation.selectedVehicle()["reason"] == "Semáforo rojo" ||
        simulation.selectedVehicle()["reason"] == "Cola delante");
  CHECK(find("vehicleInspector")->isVisible());
  CHECK(find("vehicleRouteOverlay")->isVisible());
  CHECK(simulation.selectedRoute().size() > 3);
  CHECK(!simulation.selectVehicle(99999));
  CHECK(!simulation.selectedVehicle().empty());
  CHECK(capture("vehiculo_esperando"));
  bool parallel = false;
  timer.restart();
  while (timer.elapsed() < 6000 && !parallel) {
    QTest::qWait(20);
    parallel = simulation.junctions()["1"].toMap()["active"].toInt() >= 2;
  }
  CHECK(parallel);
  CHECK(pick(3));
  CHECK(!simulation.selectedVehicle()["waiting"].toBool());
  CHECK(capture("cruces_simultaneos"));
  for (auto size : {QSize(1120, 680), QSize(1366, 768), QSize(1920, 1080)}) {
    window->resize(size);
    QTest::qWait(60);
    CHECK(capture(
        QString("inspector_%1x%2").arg(size.width()).arg(size.height())));
  }
  window->resize(1440, 900);
  QTest::qWait(80);
  if (app.arguments().contains("--layout-only")) {
    simulation.stop();
    timer.restart();
    while (simulation.status()["running"].toBool() && timer.elapsed() < 2000)
      QTest::qWait(10);
    CHECK(!simulation.status()["running"].toBool());
    CHECK(warnings.empty());
    return 0;
  }
  int selected = simulation.selectedVehicle()["id"].toInt();
  timer.restart();
  while (simulation.status()["running"].toBool() && timer.elapsed() < 22000)
    QTest::qWait(20);
  CHECK(!simulation.status()["running"].toBool());
  CHECK(simulation.status()["served"].toInt() == 16);
  CHECK(simulation.selectedVehicle()["id"].toInt() == selected);
  CHECK(simulation.selectedVehicle()["completed"].toBool());
  CHECK(simulation.selectedVehicle()["state"] == "Viaje completado");
  CHECK(capture("viaje_completado"));
  CHECK(click("closeVehicleInspector"));
  CHECK(simulation.selectedVehicle().empty());
  CHECK(simulation.selectedRoute().empty());
  CHECK(simulation.selectVehicle(selected));
  simulation.reset();
  CHECK(simulation.selectedVehicle().empty());
  CHECK(simulation.selectedRoute().empty());
  CHECK(map->useRoadTemplate("curve"));
  CHECK(click("startButton"));
  QTest::qWait(80);
  CHECK(pick(1));
  CHECK(simulation.selectedRoute().size() > 30);
  CHECK(capture("ruta_con_curva"));
  simulation.stop();
  timer.restart();
  while (simulation.status()["running"].toBool() && timer.elapsed() < 2000)
    QTest::qWait(10);
  CHECK(!simulation.status()["running"].toBool());
  CHECK(simulation.selectedVehicle()["state"] == "Simulación detenida");
  CHECK(capture("simulacion_detenida"));
  CHECK(warnings.empty());
  std::cout << "Selección de vehículos, ruta, espera real, cruces simultáneos, "
               "reinicio y cancelación: OK\n";
}
