#include "SimulationController.hpp"
#include "UiTestHelpers.hpp"
#include <QDir>
#include <QElapsedTimer>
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
  CHECK(map->newMap(16, 12));
  CHECK(click("mapFit"));
  auto point = [&](int x, int y) {
    return find("mapWorld")
        ->mapToScene(QPointF((x + .5) * 80, (y + .5) * 80))
        .toPoint();
  };
  auto cell = [&](int x, int y) {
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point(x, y));
    QTest::qWait(30);
  };
  CHECK(click("tool_curve"));
  cell(1, 9);
  cell(7, 9);
  CHECK(find("networkScene")->property("curveStage").toInt() == 2);
  QTest::mouseMove(window, point(7, 1), 30);
  QTest::qWait(60);
  CHECK(find("networkScene")->property("stroke").toMap()["valid"].toBool());
  CHECK(map->nodes().empty());
  CHECK(capture("vista_previa_curva"));
  cell(7, 1);
  CHECK(map->valid());
  CHECK(map->nodes().size() == 3);
  CHECK(map->selected()["kind"] == "curve");
  CHECK(!find("signalSettings")->isVisible());
  CHECK(capture("editor_curva"));
  CHECK(click("undoMapButton"));
  CHECK(map->nodes().empty());
  CHECK(click("redoMapButton"));
  CHECK(map->valid());
  CHECK(click("tool_curve"));
  cell(1, 1);
  QTest::keyClick(window, Qt::Key_Escape);
  CHECK(!find("networkScene")->property("drawing").toBool());
  CHECK(map->nodes().size() == 3);
  CHECK(click("tool_draw"));
  cell(1, 5);
  cell(13, 5);
  CHECK(map->valid());
  cell(10, 1);
  cell(10, 5);
  CHECK(map->valid());
  int tee = 0;
  for (const auto &v : map->nodes())
    if (v.toMap()["arms"].toInt() == 3)
      tee = v.toMap()["id"].toInt();
  CHECK(tee > 0);
  CHECK(map->setSignalPlan(tee, true, 1200, 2200, 250, 500, false, false));
  CHECK(click("tool_signals"));
  cell(10, 5);
  CHECK(map->selected()["id"] == tee);
  map->setName("Barrio · curvas y cruces en T");
  CHECK(capture("editor_vias_nuevas"));
  for (auto size : {QSize(1120, 680), QSize(1366, 768), QSize(1920, 1080)}) {
    window->resize(size);
    QTest::qWait(80);
    CHECK(find("networkViewport")->width() > 500);
    CHECK(capture(QString("vias_%1x%2").arg(size.width()).arg(size.height())));
  }
  window->resize(1440, 900);
  QTest::qWait(80);
  QTemporaryDir temporary;
  CHECK(map->save(QUrl::fromLocalFile(temporary.filePath("barrio.json"))));
  // Plantillas nuevas también pasan por la confirmación de cambios.
  CHECK(click("template_t"));
  CHECK(map->name() == "Cruce en T");
  CHECK(click("template_curve"));
  auto *dialog = window->findChild<QObject *>("discardMapDialog");
  CHECK(dialog && dialog->property("visible").toBool());
  CHECK(QMetaObject::invokeMethod(dialog, "reject"));
  CHECK(map->name() == "Cruce en T");
  // Con una sola entrada E–O, el otro campo no representa un semáforo activo.
  map->selectRoad(3);
  CHECK(map->reverseStreet());
  map->selectSignal(1, "eo");
  QTest::qWait(60);
  CHECK(!find("signalGreenNS")->isEnabled());
  CHECK(find("signalGreenEO")->isEnabled());
  CHECK(capture("cruce_t_un_eje"));
  CHECK(map->load(QUrl::fromLocalFile(temporary.filePath("barrio.json"))));
  if (app.arguments().contains("--layout-only")) {
    CHECK(warnings.empty());
    return 0;
  }
  CHECK(click("simulateMapButton"));
  CHECK(find("variedRoutes")->property("checked").toBool());
  find("countField")->setProperty("value", 6);
  find("arrivalField")->setProperty("value", 70);
  find("crossingField")->setProperty("value", 400);
  find("greenField")->setProperty("value", 650);
  find("redField")->setProperty("value", 100);
  CHECK(click("startButton"));
  CHECK(!find("variedRoutes")->isEnabled());
  QElapsedTimer timer;
  timer.start();
  bool captured = false;
  while (simulation.status()["running"].toBool() && timer.elapsed() < 25000) {
    QTest::qWait(30);
    if (!captured) {
      int turning = 0;
      for (int i = 0; i < simulation.vehicles()->rowCount(); ++i) {
        auto index = simulation.vehicles()->index(i, 0);
        double angle = simulation.vehicles()
                           ->data(index, VehicleModel::Heading)
                           .toDouble();
        double y =
            simulation.vehicles()->data(index, VehicleModel::WorldY).toDouble();
        bool visible =
            simulation.vehicles()->data(index, VehicleModel::Visible).toBool();
        // La curva inferior puede contener varios vehículos al mismo tiempo.
        if (visible && y > 650 && std::abs(std::remainder(angle, 90.)) > 2)
          ++turning;
      }
      if (turning >= 2) {
        CHECK(capture("simulacion_con_giros"));
        captured = true;
      }
    }
  }
  CHECK(captured);
  CHECK(!simulation.status()["running"].toBool());
  CHECK(simulation.status()["served"].toInt() == 18);
  CHECK(simulation.status()["turns"].toInt() >= 6);
  CHECK(warnings.empty());
  std::cout << "Interfaz: curva en tres clics, T, vista previa, plantillas, "
               "rutas y giros animados: OK\n";
}
