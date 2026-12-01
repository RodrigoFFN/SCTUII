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
#include <QTest>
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
  CHECK(click("editorTab"));
  CHECK(window->property("editing").toBool());
  CHECK(simulation.mapEditor()->active());
  CHECK(find("mapEditorPanel")->isVisible());
  CHECK(!find("controlPanel")->isVisible());
  CHECK(capture("editor_dos_cruces"));
  for (auto size : {QSize(1120, 680), QSize(1366, 768), QSize(1920, 1080)}) {
    window->resize(size);
    QTest::qWait(80);
    CHECK(find("networkViewport")->width() > 500);
    CHECK(find("networkViewport")->height() > 380);
    CHECK(
        capture(QString("editor_%1x%2").arg(size.width()).arg(size.height())));
  }
  window->resize(1440, 900);
  QTest::qWait(60);
  CHECK(click("mapZoomIn"));
  CHECK(find("networkScene")->property("zoom").toDouble() > 1);
  CHECK(click("mapFit"));
  CHECK(find("networkScene")->property("zoom").toDouble() == 1);
  CHECK(click("newMapButton"));
  CHECK(simulation.mapEditor()->nodes().empty());
  CHECK(!simulation.mapEditor()->valid());
  CHECK(!find("simulateMapButton")->isEnabled());
  auto point = [&](int x, int y) {
    return find("mapWorld")
        ->mapToScene(QPointF((x + .5) * 80, (y + .5) * 80))
        .toPoint();
  };
  auto cell = [&](int x, int y) {
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point(x, y));
    QTest::qWait(25);
  };
  CHECK(simulation.mapEditor()->tool() == "draw");
  // Arrastrar una calle crea automáticamente sus extremos; el segundo trazo
  // crea el cruce.
  QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, point(1, 4));
  QTest::mouseMove(window, point(13, 4), 60);
  QTest::qWait(40);
  CHECK(find("networkScene")->property("drawing").toBool());
  CHECK(simulation.mapEditor()->nodes().empty());
  CHECK(capture("vista_previa_calle"));
  QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, point(13, 4));
  QTest::qWait(60);
  CHECK(simulation.mapEditor()->nodes().size() == 2);
  CHECK(simulation.mapEditor()->valid());
  cell(4, 1);
  cell(4, 10);
  CHECK(simulation.mapEditor()->nodes().size() == 5);
  CHECK(simulation.mapEditor()->valid());
  cell(10, 1);
  cell(10, 10);
  CHECK(simulation.mapEditor()->nodes().size() == 8);
  CHECK(simulation.mapEditor()->valid());
  int cross1 = 0, cross2 = 0;
  for (const auto &n : simulation.mapEditor()->map().nodos)
    if (n.tipo == TipoNodo::Cruce) {
      if (n.columna == 4)
        cross1 = n.id;
      else
        cross2 = n.id;
    }
  CHECK(cross1 && cross2);
  CHECK(click("tool_signals"));
  auto light = find("mapWorld")
                   ->mapToScene(QPointF((4 + .5) * 80 - 65, (4 + .5) * 80 + 65))
                   .toPoint();
  QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, light);
  QTest::qWait(40);
  CHECK(simulation.mapEditor()->selectedSignalAxis() == "eo");
  CHECK(simulation.mapEditor()->selected()["id"].toInt() == cross1);
  cell(4, 4);
  CHECK(simulation.mapEditor()->selected()["id"].toInt() == cross1);
  auto enterNumber = [&](const char *name, const std::string &number) {
    if (!click(name))
      return false;
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char c : number)
      QTest::keyClick(window, static_cast<Qt::Key>(c));
    QTest::keyClick(window, Qt::Key_Tab);
    QTest::qWait(60);
    return true;
  };
  CHECK(enterNumber("signalGreenNS", "1500"));
  CHECK(simulation.mapEditor()->map().nodo(cross1)->semaforos.personalizado);
  CHECK(simulation.mapEditor()->map().nodo(cross1)->semaforos.verdeNSms ==
        1500);
  CHECK(enterNumber("signalGreenEO", "600"));
  CHECK(enterNumber("signalOffset", "500"));
  CHECK(simulation.mapEditor()->map().nodo(cross1)->semaforos.verdeEOms == 600);
  CHECK(simulation.mapEditor()->map().nodo(cross1)->semaforos.demoraInicialMs ==
        500);
  cell(10, 4);
  CHECK(!simulation.mapEditor()->map().nodo(cross2)->semaforos.personalizado);
  CHECK(find("signalGreenNS")->property("value").toInt() == 2400);
  cell(4, 4);
  CHECK(find("signalGreenNS")->property("value").toInt() == 1500);
  CHECK(find("signalGreenEO")->property("value").toInt() == 600);
  CHECK(click("editorHelpButton"));
  auto *guide = window->findChild<QObject *>("editorGuide");
  CHECK(guide && guide->property("visible").toBool());
  CHECK(QMetaObject::invokeMethod(guide, "close"));
  QTest::qWait(50);
  CHECK(click("tool_select"));
  QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, point(4, 4));
  QTest::mouseMove(window, point(5, 5), 40);
  QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, point(5, 5));
  QTest::qWait(50);
  CHECK(simulation.mapEditor()->valid());
  CHECK(simulation.mapEditor()->map().nodo(cross1)->columna == 5);
  CHECK(click("undoMapButton"));
  CHECK(simulation.mapEditor()->map().nodo(cross1)->columna == 4);
  CHECK(simulation.mapEditor()->valid());
  CHECK(click("newMapButton"));
  auto *dialog = window->findChild<QObject *>("discardMapDialog");
  CHECK(dialog && dialog->property("visible").toBool());
  CHECK(QMetaObject::invokeMethod(dialog, "reject"));
  CHECK(simulation.mapEditor()->valid());
  // Desplazar el fondo y restablecer la cámara.
  auto a = point(10, 9), b = a + QPoint(35, 20);
  QTest::mousePress(window, Qt::RightButton, Qt::NoModifier, a);
  QTest::mouseMove(window, b, 50);
  QTest::mouseRelease(window, Qt::RightButton, Qt::NoModifier, b);
  QTest::qWait(30);
  CHECK(find("networkScene")->property("panX").toDouble() > 0);
  CHECK(click("mapFit"));
  CHECK(simulation.mapEditor()->useTemplate(4));
  CHECK(simulation.mapEditor()->setSignalPlan(1, true, 900, 300, 100, 0, true,
                                              false));
  CHECK(simulation.mapEditor()->setSignalPlan(2, true, 300, 900, 100, 400,
                                              false, false));
  CHECK(click("tool_signals"));
  simulation.mapEditor()->selectSignal(1, "ns");
  CHECK(capture("editor_cuatro_cruces"));
  if (app.arguments().contains("--layout-only")) {
    CHECK(warnings.empty());
    return 0;
  }
  CHECK(click("simulateMapButton"));
  CHECK(!window->property("editing").toBool());
  CHECK(find("controlPanel")->isVisible());
  CHECK(find("simulationMapBox")->property("currentIndex").toInt() == 1);
  find("countField")->setProperty("value", 5);
  find("arrivalField")->setProperty("value", 60);
  find("crossingField")->setProperty("value", 250);
  find("greenField")->setProperty("value", 700);
  find("redField")->setProperty("value", 100);
  CHECK(click("startButton"));
  CHECK(simulation.status()["running"].toBool());
  CHECK(!find("editorTab")->isEnabled());
  QElapsedTimer timer;
  timer.start();
  bool captured = false;
  while (simulation.status()["running"].toBool() && timer.elapsed() < 20000) {
    QTest::qWait(30);
    if (!captured && simulation.status()["crossings"].toInt() >= 4 &&
        simulation.status()["occupied"].toBool()) {
      CHECK(capture("simulacion_cuatro_cruces"));
      captured = true;
    }
  }
  CHECK(captured);
  CHECK(!simulation.status()["running"].toBool());
  CHECK(simulation.status()["served"].toInt() == 20);
  CHECK(simulation.status()["crossings"].toInt() == 40);
  CHECK(find("editorTab")->isEnabled());
  CHECK(warnings.empty());
  std::cout << "Interfaz: edición con ratón, deshacer, cámara, confirmación y "
               "simulación: OK\n";
}
