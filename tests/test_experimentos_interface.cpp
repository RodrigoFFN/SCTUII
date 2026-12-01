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
    for (auto *p = i->parentItem(); p; p = p->parentItem())
      if (p->property("contentY").isValid()) {
        auto *content = qvariant_cast<QQuickItem *>(p->property("contentItem"));
        if (content) {
          double y = i->mapToItem(content, QPointF(0, 0)).y();
          p->setProperty(
              "contentY",
              std::clamp(y - 30., 0.,
                         std::max(0., p->property("contentHeight").toDouble() -
                                          p->height())));
        }
      }
    QTest::qWait(40);
    QTest::mouseClick(
        window, Qt::LeftButton, Qt::NoModifier,
        i->mapToScene(QPointF(i->width() / 2, i->height() / 2)).toPoint());
    QTest::qWait(35);
    return true;
  };
  auto capture = [&](const QString &name) {
    if (name == "choque_detectado" || name == "conteo_sin_accidentados")
      for (auto panel : {"controlScroll", "statisticsScroll"})
        if (auto *scroll = find(panel)) {
          auto *content =
              qvariant_cast<QQuickItem *>(scroll->property("contentItem"));
          if (content)
            content->setProperty("contentY", 0);
        }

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
  CHECK(map->useRoadTemplate("avenue"));
  map->setActive(true);
  QTest::qWait(60);
  CHECK(click("openExperiments"));
  auto *dialog = window->findChild<QObject *>("experimentDialog");
  CHECK(dialog);
  CHECK(dialog->property("visible").toBool());
  find("experimentMode")->setProperty("currentIndex", 1);
  find("scheduledEventType")->setProperty("currentIndex", 0);
  find("eventDuration")->setProperty("value", 5);
  find("eventLocation")->setProperty("currentIndex", 2);
  CHECK(click("addScheduledEvent"));
  CHECK(capture("experimento_programado"));
  CHECK(click("applyExperiment"));
  CHECK(simulation.experiment()["program"].toList().size() == 1);
  CHECK(!simulation.configureExperiment({{"seed", 0}}));
  simulation.clearMessage();
  CHECK(click("openExperiments"));
  CHECK(click("compareButton"));
  QElapsedTimer timer;
  timer.start();
  while (simulation.status()["running"].toBool() && timer.elapsed() < 15000)
    QTest::qWait(10);
  CHECK(!simulation.status()["running"].toBool());
  CHECK(simulation.comparison()["complete"].toBool());
  auto scenario = simulation.comparison()["scenario"].toMap();
  CHECK(scenario["incidents"].toInt() == 1);
  CHECK(scenario["served"].toInt() == 24);
  CHECK(simulation.comparison()["base"].toMap()["incidents"].toInt() == 0);
  auto *heading = find("comparisonHeading");
  CHECK(heading);
  auto scrollResults = [&] {
    for (auto *p = heading->parentItem(); p; p = p->parentItem())
      if (p->property("contentY").isValid())
        p->setProperty("contentY",
                       std::max(0., p->property("contentHeight").toDouble() -
                                        p->height()));
    QTest::qWait(80);
  };
  scrollResults();
  CHECK(capture("comparacion_resultados"));
  for (auto size : {QSize(1120, 680), QSize(1920, 1080)}) {
    window->resize(size);
    scrollResults();
    CHECK(capture(
        QString("experimentos_%1x%2").arg(size.width()).arg(size.height())));
  }
  window->resize(1440, 900);
  scrollResults();
  QTemporaryDir temp;
  auto url = QUrl::fromLocalFile(temp.filePath("comparison.csv"));
  CHECK(simulation.exportComparison(url));
  QFile file(url.toLocalFile());
  CHECK(file.open(QIODevice::ReadOnly));
  auto data = file.readAll();
  CHECK(data.contains("metadatos"));
  CHECK(data.contains("sin_incidentes,con_incidentes"));
  CHECK(data.contains("suceso,previsto_ms"));
  CHECK(data.contains("1.14.0"));
  CHECK(click("applyExperiment"));
  CHECK(simulation.comparison().contains("base"));
  CHECK(simulation.configureExperiment({{"random", true},
                                        {"seed", 704},
                                        {"count", 3},
                                        {"start", 1000},
                                        {"interval", 2000},
                                        {"duration", 1000},
                                        {"program", QVariantList{}}}));
  CHECK(simulation.start(10, 100, 200, 800, 40, false));
  CHECK(!simulation.configureExperiment({{"seed", 50}}));
  CHECK(!simulation.startComparison(10, 100, 200, 800, 40, false));
  simulation.stop();
  timer.restart();
  while (simulation.status()["running"].toBool() && timer.elapsed() < 2000)
    QTest::qWait(10);
  CHECK(!simulation.status()["running"].toBool());
  simulation.reset();
  CHECK(simulation.comparison().empty());
  CHECK(simulation.schedule().empty());
  CHECK(!map->locked());
  CHECK(map->load(
      QUrl::fromLocalFile(SIMTRAFFIC_MAPS_DIR "/alcances-recta.json")));
  CHECK(simulation.configureExperiment({{"random", false}}));
  find("countField")->setProperty("value", 10);
  find("arrivalField")->setProperty("value", 140);
  find("crossingField")->setProperty("value", 500);
  CHECK(click("startButton"));
  int chosen = 0;
  timer.restart();
  while (!chosen && timer.elapsed() < 3000) {
    QTest::qWait(15);
    for (int i = 0; i < simulation.vehicles()->rowCount(); ++i) {
      int id = simulation.vehicles()
                   ->data(simulation.vehicles()->index(i, 0), VehicleModel::Id)
                   .toInt();
      if (simulation.selectVehicle(id) &&
          simulation.selectedVehicle()["canCollide"].toBool()) {
        chosen = id;
        break;
      }
    }
  }
  CHECK(chosen);
  QTest::qWait(40);
  find("crashDuration")->setProperty("value", 2);
  CHECK(click("provokeCollisionButton"));
  timer.restart();
  while (simulation.status()["collisions"].toInt() == 0 &&
         timer.elapsed() < 4000)
    QTest::qWait(15);
  CHECK(simulation.status()["collisions"].toInt() == 1);
  CHECK(simulation.incidentStates()["1"].toMap()["collision"].toBool());
  CHECK(simulation.status()["excluded"].toInt() == 2);
  CHECK(simulation.status()["expected"].toInt() == 20);
  CHECK(find("completedTotal")->property("text").toString().contains("20"));
  CHECK(simulation.status()["planned"].toInt() == 20);
  CHECK(simulation.selectedVehicle()["crashed"].toBool());
  CHECK(simulation.status()["pending"].toInt() ==
        simulation.status()["generated"].toInt() -
            simulation.status()["served"].toInt() - 2);
  CHECK(capture("choque_detectado"));
  timer.restart();
  while (simulation.status()["retired"].toInt() < 2 && timer.elapsed() < 4500)
    QTest::qWait(20);
  CHECK(simulation.status()["retired"].toInt() == 2);
  CHECK(simulation.selectedVehicle()["retired"].toBool());
  CHECK(simulation.status()["pending"].toInt() ==
        simulation.status()["generated"].toInt() -
            simulation.status()["served"].toInt() - 2);
  timer.restart();
  while (simulation.status()["running"].toBool() && timer.elapsed() < 12000)
    QTest::qWait(20);
  CHECK(!simulation.status()["running"].toBool());
  CHECK(simulation.status()["served"].toInt() == 18);
  CHECK(find("completedPercent")->property("text").toString() == "90 %");
  CHECK(simulation.status()["expected"].toInt() == 20);
  CHECK(find("completedTotal")->property("text").toString().contains("20"));
  CHECK(simulation.status()["pending"].toInt() == 0);
  CHECK(simulation.status()["generated"].toInt() == 20);
  CHECK(simulation.status()["retired"].toInt() == 2);
  for (int i = 0; i < simulation.vehicles()->rowCount(); ++i) {
    auto ix = simulation.vehicles()->index(i, 0);
    if (simulation.vehicles()->data(ix, VehicleModel::Crashed).toBool())
      CHECK(!simulation.vehicles()->data(ix, VehicleModel::Visible).toBool());
  }
  simulation.clearVehicleSelection();
  CHECK(capture("conteo_sin_accidentados"));
  simulation.reset();
  CHECK(simulation.start(4, 140, 500, 800, 50, false));
  timer.restart();
  while (!simulation.status()["canCrash"].toBool() && timer.elapsed() < 3000)
    QTest::qWait(20);
  CHECK(click("quickCrashButton"));
  timer.restart();
  while (!simulation.status()["excluded"].toInt() && timer.elapsed() < 3000)
    QTest::qWait(20);
  CHECK(simulation.status()["excluded"].toInt() == 2);
  simulation.stop();
  timer.restart();
  while (simulation.status()["running"].toBool() && timer.elapsed() < 2000)
    QTest::qWait(10);
  simulation.reset();
  CHECK(simulation.status()["excluded"].toInt() == 0);
  CHECK(warnings.empty());
  std::cout << "Experimentos: controles, comparación, CSV, configuración, "
               "bloqueo, tamaños y reinicio: OK\n";
}
