#include "SimulationController.hpp"
#include "UiTestHelpers.hpp"
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlError>
#include <QQuickStyle>
#include <QTemporaryDir>
#include <cmath>
#include <iostream>

#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      std::cerr << "Fallo rotonda/velocidad: " #x << " línea " << __LINE__     \
                << '\n';                                                       \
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
                     for (const auto &e : es) {
                       warnings << e.toString();
                       std::cerr << e.toString().toStdString() << '\n';
                     }
                   });
  engine.rootContext()->setContextProperty("simulation", &simulation);
  engine.load(QUrl::fromLocalFile(SIMTRAFFIC_QML_DIR "/Main.qml"));
  CHECK(!engine.rootObjects().isEmpty());
  auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
  CHECK(window);
  window->resize(1440, 900);
  QTest::qWait(100);
  auto find = [&](const char *name) {
    return uiFind(window->contentItem(), QString::fromUtf8(name));
  };
  auto click = [&](const char *name) {
    prepareUiTarget(window, QString::fromUtf8(name));
    return uiClick(window, find(name));
  };
  auto capture = [&](const QString &name) {
    auto folder = qEnvironmentVariable("SIMTRAFFIC_CAPTURE_DIR");
    if (folder.isEmpty())
      return true;
    if (window->devicePixelRatio() > 1)
      folder += "/hidpi";
    QDir().mkpath(folder);
    return window->grabWindow().save(folder + "/" + name + ".png");
  };
  QFile fixture(SIMTRAFFIC_MAP_DIR "/red-curvas-rotonda.json");
  CHECK(fixture.open(QIODevice::ReadOnly));
  auto json = QJsonDocument::fromJson(fixture.readAll()).object();
  auto nodes = json["nodes"].toArray();
  for (int i = 0; i < nodes.size(); ++i)
    if (nodes[i].toObject()["id"] == 9) {
      auto node = nodes[i].toObject();
      node["kind"] = "crossing";
      nodes[i] = node;
    }
  json["nodes"] = nodes;
  QTemporaryDir temp;
  QFile initial(temp.filePath("red.json"));
  CHECK(initial.open(QIODevice::WriteOnly));
  initial.write(QJsonDocument(json).toJson());
  initial.close();
  auto *map = simulation.mapEditor();
  CHECK(map->load(QUrl::fromLocalFile(initial.fileName())));
  map->setActive(true);
  window->setProperty("editing", true);
  map->selectNode(9);
  auto *scene = find("networkScene"), *world = find("mapWorld");
  CHECK(scene && world);
  scene->setProperty("showLabels", false);
  scene->setProperty("showGrid", false);
  QTest::qWait(150);
  const auto blocks = map->blocks();
  CHECK(blocks.size() > 3);
  const auto before = window->grabWindow();
  const auto origin = world->mapToScene(QPointF(0, 0));
  // Ejercer el selector real sobre el cruce inferior de la red con curvas.
  CHECK(click("intersectionType"));
  QTest::keyClick(window, Qt::Key_End);
  QTest::keyClick(window, Qt::Key_Return);
  QTest::qWait(150);
  CHECK(map->selected()["kind"] == "roundabout");
  CHECK(map->valid());
  CHECK(map->blocks() ==
        blocks); // Antes, el radio global eliminaba casi todas las manzanas.
  CHECK(world->mapToScene(QPointF(0, 0)) == origin);
  const auto after = window->grabWindow();
  CHECK(!after.isNull());
  auto pixel = [&](const QImage &image, QPointF pt) {
    pt = world->mapToScene(pt) * (double(image.width()) / window->width());
    return image.pixelColor(qRound(pt.x()), qRound(pt.y()));
  };
  const QPointF center(600, 760);
  int unchanged = 0;
  for (const auto &entry : blocks) {
    auto b = entry.toMap();
    QPointF pt(b["x"].toDouble() + b["w"].toDouble() / 2,
               b["y"].toDouble() + b["h"].toDouble() / 2);
    if (std::hypot(pt.x() - center.x(), pt.y() - center.y()) > 260) {
      CHECK(pixel(before, pt) == pixel(after, pt));
      ++unchanged;
    }
  }
  CHECK(unchanged >= 3);
  auto checkRing = [&]() {
    auto c = pixel(window->grabWindow(),
                   center + QPointF(110 / std::sqrt(2.), 110 / std::sqrt(2.)));
    return std::abs(c.red() - 73) < 20 && std::abs(c.green() - 84) < 20 &&
           std::abs(c.blue() - 87) < 20;
  };
  CHECK(checkRing());
  CHECK(click("undoMapButton"));
  CHECK(map->map().nodo(9)->tipo == TipoNodo::Cruce);
  CHECK(map->blocks() == blocks);
  CHECK(click("redoMapButton"));
  CHECK(map->map().nodo(9)->tipo == TipoNodo::Rotonda);
  map->selectNode(9);
  QTest::qWait(100);
  CHECK(checkRing());
  scene->setProperty("zoom", 1.12);
  QTest::qWait(80);
  CHECK(checkRing());
  scene->setProperty("zoom", 1.0);
  scene->setProperty("showLabels", true);
  scene->setProperty("showGrid", true);
  QTest::qWait(100);
  CHECK(capture("rotonda_red_corregida_editor"));
  auto saved = QUrl::fromLocalFile(temp.filePath("rotonda.json"));
  CHECK(map->save(saved));
  CHECK(map->load(saved));
  CHECK(map->blocks() == blocks);
  window->setProperty("editing", false);
  scene->setProperty("showLabels", false);
  QTest::qWait(120);
  CHECK(checkRing());
  CHECK(capture("rotonda_red_corregida_simulacion"));
  CHECK(simulation.playbackSpeedIndex() == 2);
  CHECK(click("speedFaster"));
  CHECK(simulation.playbackSpeed() == 2.);
  CHECK(click("speedFaster"));
  CHECK(simulation.playbackSpeed() == 4.);
  CHECK(!find("speedFaster")->isEnabled());
  CHECK(click("speedSelector"));
  QTest::keyClick(window, Qt::Key_Home);
  QTest::keyClick(window, Qt::Key_Return);
  QTest::qWait(40);
  CHECK(simulation.playbackSpeed() == .25);
  CHECK(!find("speedSlower")->isEnabled());
  auto elapsed = [&]() { return simulation.status()["elapsed"].toLongLong(); };
  auto delta = [&]() {
    const auto start = elapsed();
    QTest::qWait(300);
    return elapsed() - start;
  };
  auto stop = [&]() {
    simulation.stop();
    QElapsedTimer timer;
    timer.start();
    while (simulation.status()["running"].toBool() && timer.elapsed() < 1500)
      QTest::qWait(10);
    return !simulation.status()["running"].toBool();
  };
  find("countField")->setProperty("value", 12);
  find("arrivalField")->setProperty("value", 500);
  find("crossingField")->setProperty("value", 800);
  CHECK(click("startButton"));
  auto slow = delta();
  CHECK(slow >= 35 && slow <= 170);
  CHECK(click("speedSelector"));
  QTest::keyClick(window, Qt::Key_End);
  QTest::keyClick(window, Qt::Key_Return);
  QTest::qWait(60);
  CHECK(simulation.playbackSpeed() == 4.);
  auto fast = delta();
  CHECK(fast > slow * 4 && fast < 1800);
  CHECK(click("pauseButton"));
  CHECK(simulation.status()["paused"].toBool());
  auto frozen = elapsed();
  CHECK(click("speedSlower"));
  CHECK(simulation.playbackSpeed() == 2.);
  QTest::qWait(120);
  CHECK(elapsed() == frozen);
  CHECK(capture("velocidad_simulacion_pausa"));
  CHECK(click("pauseButton"));
  CHECK(delta() > 300);
  for (auto size : {QSize(1120, 680), QSize(1920, 1080)}) {
    window->resize(size);
    QTest::qWait(90);
    CHECK(find("speedSelector")->isVisible());
    CHECK(find("startButton") || find("pauseButton"));
    CHECK(capture(
        QString("velocidad_%1x%2").arg(size.width()).arg(size.height())));
  }
  CHECK(stop());
  simulation.reset();
  CHECK(simulation.playbackSpeed() == 2.);
  window->resize(1440, 900);
  map->setActive(false);
  simulation.setPlaybackSpeedIndex(0);
  CHECK(click("startButton"));
  slow = delta();
  CHECK(slow >= 35 && slow <= 170);
  simulation.setPlaybackSpeedIndex(4);
  QTest::qWait(60);
  fast = delta();
  CHECK(fast > slow * 4 && fast < 1800);
  CHECK(capture("velocidad_interseccion_original"));
  CHECK(stop());
  simulation.setPlaybackSpeedIndex(-1);
  CHECK(simulation.playbackSpeedIndex() == 4);
  simulation.setPlaybackSpeedIndex(5);
  CHECK(simulation.playbackSpeedIndex() == 4);
  CHECK(warnings.isEmpty());
  std::cout << "Rotonda: manzanas y cámara conservadas, selector, deshacer, "
               "guardar, recargar y ambas vistas. Velocidad: 0,25–4×, pausa y "
               "motores de red/clásico: OK\n";
}
