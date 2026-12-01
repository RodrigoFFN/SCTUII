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
  CHECK(map->newMap(16, 12));
  CHECK(click("mapFit"));
  auto point = [&](int x, int y) {
    return find("mapWorld")
        ->mapToScene(QPointF((x + .5) * 80, (y + .5) * 80))
        .toPoint();
  };
  auto cell = [&](int x, int y) {
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point(x, y));
    QTest::qWait(35);
  };
  auto choose = [&](const char *name, bool last) {
    if (!click(name))
      return false;
    QTest::keyClick(window, last ? Qt::Key_End : Qt::Key_Home);
    QTest::keyClick(window, Qt::Key_Return);
    QTest::qWait(60);
    return true;
  };
  CHECK(choose("drawingDirection", true));
  CHECK(map->drawingTwoWay());
  CHECK(click("tool_curve"));
  cell(1, 9);
  cell(7, 9);
  QTest::mouseMove(window, point(7, 1), 30);
  QTest::qWait(80);
  CHECK(capture("preview_doble_sentido"));
  cell(7, 1);
  CHECK(map->valid());
  CHECK(map->entranceCount() == 2);
  CHECK(click("tool_select"));
  cell(4, 9);
  CHECK(map->selected()["kind"] == "road");
  CHECK(find("roadDirection")->isVisible());
  CHECK(find("roadDirection")->property("currentIndex").toInt() == 1);
  CHECK(!find("reverseRoadButton")->isEnabled());
  CHECK(choose("roadDirection", false));
  CHECK(map->valid());
  CHECK(map->entranceCount() == 1);
  CHECK(find("reverseRoadButton")->isEnabled());
  CHECK(click("undoMapButton"));
  CHECK(map->entranceCount() == 2);
  cell(4, 9);
  CHECK(find("roadDirection")->property("currentIndex").toInt() == 1);
  CHECK(click("tool_draw"));
  cell(1, 5);
  cell(13, 5);
  cell(10, 1);
  cell(10, 5);
  CHECK(map->valid());
  CHECK(map->entranceCount() == 5);
  map->setName("Barrio · ida y vuelta");
  CHECK(click("tool_select"));
  cell(4, 9);
  CHECK(capture("editor_doble_sentido"));
  for (auto size : {QSize(1120, 680), QSize(1366, 768), QSize(1920, 1080)}) {
    window->resize(size);
    QTest::qWait(80);
    CHECK(capture(QString("doble_%1x%2").arg(size.width()).arg(size.height())));
  }
  window->resize(1440, 900);
  QTest::qWait(80);
  CHECK(click("tool_signals"));
  cell(7, 5);
  CHECK(map->selected()["lights"].toList().size() == 4);
  CHECK(capture("semaforos_doble_sentido"));
  // Los cuatro cabezales pueden seleccionarse y mantienen el eje correcto.
  auto selection = map->selected();
  for (const auto &v : selection["lights"].toList()) {
    auto light = v.toMap();
    auto where = find("mapWorld")
                     ->mapToScene(QPointF(
                         selection["x"].toDouble() + light["x"].toDouble(),
                         selection["y"].toDouble() + light["y"].toDouble()))
                     .toPoint();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, where);
    QTest::qWait(25);
    CHECK(map->selectedSignalAxis() == light["axis"].toString());
  }
  QTemporaryDir temp;
  auto saved = QUrl::fromLocalFile(temp.filePath("double.json"));
  CHECK(map->save(saved));
  CHECK(click("template_two_way"));
  CHECK(map->name() == "Cruce de doble sentido");
  CHECK(map->entranceCount() == 4);
  CHECK(map->load(saved));
  if (app.arguments().contains("--layout-only")) {
    CHECK(warnings.empty());
    return 0;
  }
  CHECK(click("simulateMapButton"));
  find("countField")->setProperty("value", 4);
  find("arrivalField")->setProperty("value", 100);
  find("crossingField")->setProperty("value", 300);
  find("greenField")->setProperty("value", 700);
  find("redField")->setProperty("value", 100);
  CHECK(click("startButton"));
  CHECK(simulation.status()["expected"].toInt() == 20);
  CHECK(!find("editorTab")->isEnabled());
  QElapsedTimer timer;
  timer.start();
  bool captured = false;
  while (simulation.status()["running"].toBool() && timer.elapsed() < 25000) {
    QTest::qWait(30);
    int east = 0, west = 0;
    for (int i = 0; i < simulation.vehicles()->rowCount(); ++i) {
      auto ix = simulation.vehicles()->index(i, 0);
      if (!simulation.vehicles()->data(ix, VehicleModel::Visible).toBool())
        continue;
      double h =
          simulation.vehicles()->data(ix, VehicleModel::Heading).toDouble();
      east += std::abs(std::remainder(h - 90., 360.)) < 1;
      west += std::abs(std::remainder(h - 270., 360.)) < 1;
    }
    if (!captured && east && west && simulation.status()["turns"].toInt() > 0) {
      CHECK(capture("simulacion_doble_sentido"));
      captured = true;
    }
  }
  CHECK(captured);
  CHECK(!simulation.status()["running"].toBool());
  CHECK(simulation.status()["served"].toInt() == 20);
  CHECK(simulation.status()["generated"].toInt() == 20);
  CHECK(simulation.status()["nsServed"] == simulation.status()["nsGenerated"]);
  CHECK(simulation.status()["eoServed"] == simulation.status()["eoGenerated"]);
  auto csv = QUrl::fromLocalFile(temp.filePath("events.csv"));
  CHECK(simulation.exportCsv(csv));
  QFile file(csv.toLocalFile());
  CHECK(file.open(QIODevice::ReadOnly));
  auto content = file.readAll();
  CHECK(content.contains("interseccion,tramo,carril"));
  CHECK(content.contains(",-"));
  CHECK(warnings.empty());
  std::cout << "Interfaz: dibujo doble, selector, cuatro luces, mapas y "
               "simulación ida/vuelta: OK\n";
}
