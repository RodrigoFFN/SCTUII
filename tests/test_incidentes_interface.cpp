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
  CHECK(click("simulateMapButton"));
  find("countField")->setProperty("value", 12);
  find("arrivalField")->setProperty("value", 40);
  find("crossingField")->setProperty("value", 400);
  CHECK(click("startButton"));
  QElapsedTimer timer;
  timer.start();
  int chosen = 0;
  auto selectEligible = [&]() {
    for (int i = 0; i < simulation.vehicles()->rowCount(); ++i) {
      auto ix = simulation.vehicles()->index(i, 0);
      if (!simulation.vehicles()->data(ix, VehicleModel::Visible).toBool())
        continue;
      int id = simulation.vehicles()->data(ix, VehicleModel::Id).toInt();
      if (simulation.selectVehicle(id) &&
          simulation.selectedVehicle()["canCreateIncident"].toBool())
        return id;
    }
    return 0;
  };
  while (!chosen && timer.elapsed() < 3000) {
    QTest::qWait(20);
    chosen = selectEligible();
  }
  CHECK(chosen);
  QTest::qWait(40);
  CHECK(click("showBlockControls"));
  auto choose = [&](const char *name, bool last) {
    if (!click(name))
      return false;
    QTest::keyClick(window, last ? Qt::Key_End : Qt::Key_Home);
    QTest::keyClick(window, Qt::Key_Return);
    QTest::qWait(30);
    return true;
  };
  CHECK(choose("incidentClearance", true));
  CHECK(click("createIncidentButton"));
  CHECK(simulation.incidentIds().size() == 1);
  CHECK(simulation.incidentStates()["1"].toMap()["active"].toBool());
  CHECK(!simulation.createIncident(chosen, false, 0));
  simulation.clearMessage();
  timer.restart();
  bool queue = false;
  while (timer.elapsed() < 3000) {
    QTest::qWait(30);
    if (simulation.incidentStates()["1"].toMap()["maxQueue"].toInt() >= 1) {
      queue = true;
      break;
    }
  }
  CHECK(queue);
  CHECK(simulation.selectedVehicle()["state"] ==
        "Vehículo detenido por incidente");
  CHECK(simulation.selectedVehicle()["waitMs"].toLongLong() > 0);
  CHECK(capture("incidente_activo"));
  for (auto size : {QSize(1120, 680), QSize(1920, 1080)}) {
    window->resize(size);
    QTest::qWait(60);
    CHECK(capture(
        QString("incidente_%1x%2").arg(size.width()).arg(size.height())));
  }
  window->resize(1440, 900);
  QTest::qWait(60);
  CHECK(click("resolveIncidentButton"));
  CHECK(!simulation.incidentStates()["1"].toMap()["active"].toBool());
  CHECK(capture("incidente_resuelto"));
  if (!app.arguments().contains("--layout-only")) {
    timer.restart();
    chosen = 0;
    while (!chosen && timer.elapsed() < 6000) {
      QTest::qWait(20);
      chosen = selectEligible();
    }
    CHECK(chosen);
    QTest::qWait(40);
    CHECK(choose("incidentClearance", false));
    CHECK(choose("incidentScope", true));
    find("incidentDuration")->setProperty("value", 1);
    CHECK(click("createIncidentButton"));
    CHECK(simulation.incidentIds().size() == 2);
    CHECK(simulation.incidentStates()["2"].toMap()["allLanes"].toBool());
    timer.restart();
    while (simulation.incidentStates()["2"].toMap()["active"].toBool() &&
           timer.elapsed() < 3000)
      QTest::qWait(25);
    CHECK(!simulation.incidentStates()["2"].toMap()["active"].toBool());
    CHECK(simulation.incidentStates()["2"].toMap()["elapsed"].toLongLong() >=
          1000);
    QTemporaryDir dir;
    auto file = QUrl::fromLocalFile(dir.filePath("incidentes.csv"));
    CHECK(simulation.exportCsv(file));
    QFile csv(file.toLocalFile());
    CHECK(csv.open(QIODevice::ReadOnly));
    auto data = csv.readAll();
    CHECK(data.contains(",carril,incidente"));
    CHECK(data.contains("incidente_resuelto"));
    CHECK(data.contains("cola máxima"));
    timer.restart();
    chosen = 0;
    while (!chosen && timer.elapsed() < 5000) {
      QTest::qWait(20);
      chosen = selectEligible();
    }
    CHECK(chosen);
    CHECK(simulation.createIncident(chosen, false, 0));
    QTest::qWait(70);
    CHECK(simulation.incidentIds().size() == 3);
  }
  CHECK(click("stopButton"));
  timer.restart();
  while (simulation.status()["running"].toBool() && timer.elapsed() < 1000)
    QTest::qWait(10);
  CHECK(!simulation.status()["running"].toBool());
  CHECK(simulation.status()["activeIncidents"].toInt() == 0);
  if (!app.arguments().contains("--layout-only")) {
    CHECK(simulation.incidentStates()["3"].toMap()["cancelled"].toBool());
    CHECK(simulation.selectedVehicle()["state"] == "Simulación detenida");
  }
  simulation.reset();
  CHECK(simulation.incidentIds().isEmpty());
  CHECK(simulation.incidentStates().isEmpty());
  CHECK(simulation.selectedVehicle().isEmpty());
  map->setActive(false);
  CHECK(!simulation.createIncident(1, false, 5));
  CHECK(warnings.empty());
  std::cout << "Interfaz: crear incidente manual/automático, carril/sentido, "
               "métricas, despeje, CSV y reinicio: OK\n";
}
