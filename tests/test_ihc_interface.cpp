#include "SimulationController.hpp"
#include "UiTestHelpers.hpp"
#include <QColor>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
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
      std::cerr << "Fallo IHC: " #x " línea " << __LINE__ << '\n';             \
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
                   [&](const QList<QQmlError> &e) {
                     for (const auto &v : e) {
                       warnings << v.toString();
                       std::cerr << v.toString().toStdString() << '\n';
                     }
                   });
  engine.rootContext()->setContextProperty("simulation", &simulation);
  engine.load(QUrl::fromLocalFile(SIMTRAFFIC_QML_DIR "/Main.qml"));
  CHECK(!engine.rootObjects().isEmpty());
  auto *w = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
  CHECK(w);
  QTest::qWait(180);
  auto find = [&](const char *name) {
    return uiFind(w->contentItem(), QString::fromUtf8(name));
  };
  auto click = [&](const char *name) {
    prepareUiTarget(w, QString::fromUtf8(name));
    return uiClick(w, find(name));
  };
  auto capture = [&](const QString &name) {
    auto dir = qEnvironmentVariable("SIMTRAFFIC_CAPTURE_DIR");
    if (dir.isEmpty())
      return true;
    if (w->devicePixelRatio() > 1)
      dir += "/hidpi";
    QDir().mkpath(dir);
    QTest::qWait(120);
    return w->grabWindow().save(dir + "/" + name + ".png");
  };
  auto inside = [&](QQuickItem *item, QQuickItem *box) {
    if (!item || !box)
      return false;
    auto p = item->mapToItem(box, QPointF(0, 0));
    return p.x() >= -1 && p.y() >= -1 &&
           p.x() + item->width() <= box->width() + 1 &&
           p.y() + item->height() <= box->height() + 1;
  };
  auto *theme =
      qvariant_cast<QObject *>(find("controlPanel")->property("design"));
  CHECK(theme);
  auto lum = [](const QColor &color) {
    auto linear = [](double c) {
      return c <= .04045 ? c / 12.92 : std::pow((c + .055) / 1.055, 2.4);
    };
    return .2126 * linear(color.redF()) + .7152 * linear(color.greenF()) +
           .0722 * linear(color.blueF());
  };
  for (auto pair : {std::pair{"text", "panel"},
                    {"muted", "surface"},
                    {"disabledText", "surface"},
                    {"headerText", "header"},
                    {"headerMuted", "header"},
                    {"danger", "dangerSurface"},
                    {"warning", "warningSurface"},
                    {"ns", "panel"},
                    {"eo", "panel"}}) {
    double a = lum(theme->property(pair.first).value<QColor>()),
           b = lum(theme->property(pair.second).value<QColor>());
    CHECK((std::max(a, b) + .05) / (std::min(a, b) + .05) >= 4.5);
  }
  auto *stopHint = find("stopButtonDisabledHint");
  CHECK(stopHint);
  QTest::qWait(120);
  CHECK(stopHint->isVisible());
  QTest::mouseMove(w,
                   find("stopButton")->mapToScene(QPointF(35, 16)).toPoint());
  QTest::qWait(650);
  CHECK(stopHint->property("showing").toBool());
  CHECK(capture("ihc_ayuda_deshabilitado"));
  QTest::mouseMove(w, QPoint(10, 10));
  QTest::qWait(100);
  CHECK(find("eventLog")->property("collapsed").toBool());
  CHECK(find("simulationStateBadge")
            ->property("text")
            .toString()
            .contains("Lista"));
  auto *maps = simulation.mapEditor();
  CHECK(maps->useTemplate(2));
  maps->setActive(true);
  QTest::qWait(100);
  for (const auto &size :
       {QSize(1280, 720), QSize(1366, 768), QSize(1920, 1080)}) {
    w->resize(size);
    QTest::qWait(100);
    CHECK(inside(find("startButton"), find("controlPanel")));
    CHECK(inside(find("resetButton"), find("controlPanel")));
    CHECK(find("startButton")->height() >= 32);
    CHECK(find("networkViewport")->height() > 380);
    CHECK(capture(
        QString("ihc_simulacion_%1x%2").arg(size.width()).arg(size.height())));
  }
  w->resize(1366, 768);
  QTest::qWait(80);
  double canvas = find("networkScene")->width();
  CHECK(click("leftPanelToggle"));
  CHECK(find("networkScene")->width() > canvas + 200);
  CHECK(!find("controlPanel")->isVisible());
  CHECK(click("leftPanelToggle"));
  CHECK(click("rightPanelToggle"));
  CHECK(!find("statisticsPanel")->isVisible());
  CHECK(click("rightPanelToggle"));
  CHECK(click("signalSection"));
  CHECK(find("greenField")->isVisible());
  CHECK(find("greenField")->property("tooltipText").toString().contains("s"));
  CHECK(click("signalSection"));
  CHECK(!find("greenField")->isVisible());
  CHECK(click("editorTab"));
  for (const auto &size :
       {QSize(1280, 720), QSize(1366, 768), QSize(1920, 1080)}) {
    w->resize(size);
    QTest::qWait(100);
    CHECK(inside(find("tool_select"), find("networkScene")));
    for (auto name :
         {"tool_select", "tool_draw", "tool_curve", "tool_eraseStreet",
          "tool_signals", "undoMapButton", "redoMapButton"}) {
      auto *button = find(name);
      CHECK(button && button->height() >= 32);
      auto *content =
          qvariant_cast<QQuickItem *>(button->property("contentItem"));
      CHECK(content && !content->property("truncated").toBool());
    }
    CHECK(inside(find("redoMapButton"), find("networkScene")));
    CHECK(inside(find("simulateMapButton"), find("mapInspector")));
    CHECK(find("networkViewport")->height() > 380);
    CHECK(capture(
        QString("ihc_editor_%1x%2").arg(size.width()).arg(size.height())));
  }
  w->resize(1366, 768);
  QTest::qWait(100);
  CHECK(click("tool_select"));
  QTest::keyClick(w, Qt::Key_L);
  CHECK(maps->tool() == "draw");
  QTest::keyClick(w, Qt::Key_C);
  CHECK(maps->tool() == "curve");
  QTest::keyClick(w, Qt::Key_V);
  CHECK(maps->tool() == "select");
  CHECK(click("mapZoomIn"));
  CHECK(find("networkScene")->property("zoom").toDouble() > 1);
  QTest::keyClick(w, Qt::Key_0, Qt::ControlModifier);
  CHECK(find("networkScene")->property("zoom").toDouble() == 1);
  CHECK(click("mapLayersButton"));
  bool old = find("networkScene")->property("showLabels").toBool();
  CHECK(click("showMapLabels"));
  CHECK(find("networkScene")->property("showLabels").toBool() != old);
  CHECK(click("showMapGrid"));
  CHECK(!find("networkScene")->property("showGrid").toBool());
  CHECK(click("mapLegendToggle"));
  CHECK(capture("ihc_capas_leyenda"));
  QTest::keyClick(w, Qt::Key_Escape);
  QTest::qWait(60);
  CHECK(click("templatesButton"));
  for (auto name : {"template_1", "template_2", "template_4", "template_curve",
                    "template_t", "template_two_way", "template_avenue",
                    "template_roundabout"})
    CHECK(find(name) && find(name)->isVisible());
  CHECK(capture("ihc_plantillas"));
  QTest::keyClick(w, Qt::Key_Escape);
  QTest::qWait(60);
  CHECK(click("advancedMapOptions"));
  CHECK(click("mapNameField"));
  const auto tool = maps->tool();
  QTest::keyClick(w, Qt::Key_A, Qt::ControlModifier);
  for (char c : std::string("Vista LCRV"))
    QTest::keyClick(w, c);
  CHECK(maps->tool() == tool);
  CHECK(!simulation.status()["running"].toBool());
  QTest::keyClick(w, Qt::Key_Tab);
  QTest::qWait(50);
  CHECK(maps->name() == "Vista LCRV");
  CHECK(click("tool_select"));
  QTest::keyClick(w, Qt::Key_Z, Qt::ControlModifier);
  QTest::qWait(30);
  CHECK(maps->name() != "Vista LCRV");
  QTest::keyClick(w, Qt::Key_Y, Qt::ControlModifier);
  QTest::qWait(30);
  CHECK(maps->name() == "Vista LCRV");
  CHECK(click("editorHelpButton"));
  auto *guide = w->findChild<QObject *>("editorGuide");
  CHECK(guide && guide->property("visible").toBool());
  CHECK(capture("ihc_ayuda"));
  CHECK(QMetaObject::invokeMethod(guide, "close"));
  QTest::qWait(60);
  CHECK(click("simulateMapButton"));
  find("countField")->setProperty("value", 12);
  find("arrivalField")->setProperty("value", 160);
  find("crossingField")->setProperty("value", 350);
  // A focused text input must not launch/reset a run through one-letter
  // shortcuts.
  CHECK(click("arrivalField"));
  QTest::keyClick(w, Qt::Key_Space);
  CHECK(!simulation.status()["running"].toBool());
  find("mapMouseArea")->forceActiveFocus();
  QTest::keyClick(w, Qt::Key_Space);
  QTest::qWait(250);
  CHECK(simulation.status()["running"].toBool());
  CHECK(click("pauseButton"));
  CHECK(simulation.status()["paused"].toBool());
  auto paused = simulation.status()["elapsed"].toLongLong();
  QTest::qWait(250);
  CHECK(simulation.status()["elapsed"].toLongLong() == paused);
  CHECK(find("simulationStateBadge")
            ->property("text")
            .toString()
            .contains("Pausada"));
  CHECK(capture("ihc_pausa"));
  CHECK(click("pauseButton"));
  QTest::qWait(250);
  CHECK(simulation.status()["elapsed"].toLongLong() > paused);
  CHECK(simulation.eventCount() > 0);
  simulation.setEventFilter(2);
  CHECK(simulation.events()->rowCount() > 0);
  for (int i = 0; i < simulation.events()->rowCount(); ++i)
    CHECK(simulation.events()
              ->data(simulation.events()->index(i, 0), EventLogModel::Type)
              .toString() == "fase");
  CHECK(capture("ihc_filtro_semaforos"));
  QTemporaryDir tmp;
  auto path = tmp.filePath("completa.csv");
  CHECK(simulation.exportCsv(QUrl::fromLocalFile(path)));
  QFile csv(path);
  CHECK(csv.open(QIODevice::ReadOnly));
  auto data = csv.readAll();
  CHECK(data.contains("llegada"));
  simulation.setEventFilter(1);
  for (int i = 0; i < simulation.events()->rowCount(); ++i)
    CHECK(simulation.events()
              ->data(simulation.events()->index(i, 0), EventLogModel::Type)
              .toString() != "fase");
  simulation.setEventFilter(0);
  CHECK(click("pauseButton"));
  find("mapMouseArea")->forceActiveFocus();
  QTest::keyClick(w, Qt::Key_Space);
  QElapsedTimer timer;
  timer.start();
  while (simulation.status()["running"].toBool() && timer.elapsed() < 1500)
    QTest::qWait(20);
  CHECK(!simulation.status()["running"].toBool());
  CHECK(!simulation.status()["paused"].toBool());
  find("mapMouseArea")->forceActiveFocus();
  QTest::keyClick(w, Qt::Key_R);
  CHECK(simulation.eventCount() == 0);
  CHECK(warnings.isEmpty());
  std::cout << "IHC: 3 resoluciones, paneles, capas, plantillas, atajos, pausa "
               "y filtros con CSV completo: OK\n";
}
