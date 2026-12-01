#include "SimulationController.hpp"
#include "UiTestHelpers.hpp"
#include <QDir>
#include <QGuiApplication>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlError>
#include <QQuickStyle>
#include <QSignalSpy>
#include <cmath>
#include <iostream>
#define CHECK(e)                                                               \
  do {                                                                         \
    if (!(e)) {                                                                \
      std::cerr << "Fallo curva: " #e " línea " << __LINE__ << '\n';           \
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
                   [&](const QList<QQmlError> &list) {
                     for (const auto &e : list) {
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
  QTest::qWait(120);
  auto find = [&](const char *name) {
    return uiFind(window->contentItem(), QString::fromUtf8(name));
  };
  auto *map = simulation.mapEditor();
  map->setActive(true);
  auto *world = find("mapWorld"), *scene = find("networkScene");
  CHECK(world && scene);
  scene->setProperty("showLabels", false);
  scene->setProperty("showGrid", false);
  const QColor asphalt("#495457");
  auto isAsphalt = [&](const QImage &im, QPointF at) {
    auto pt = world->mapToScene(at) * (double(im.width()) / window->width());
    const int x = qRound(pt.x()), y = qRound(pt.y());
    if (x < 0 || y < 0 || x >= im.width() || y >= im.height())
      return false;
    auto color = im.pixelColor(x, y);
    return std::abs(color.red() - asphalt.red()) < 25 &&
           std::abs(color.green() - asphalt.green()) < 25 &&
           std::abs(color.blue() - asphalt.blue()) < 25;
  };
  auto capture = [&](const QString &name) {
    auto dir = qEnvironmentVariable("SIMTRAFFIC_CAPTURE_DIR");
    if (dir.isEmpty())
      return true;
    if (window->devicePixelRatio() > 1)
      dir += "/hidpi";
    QDir().mkpath(dir);
    return window->grabWindow().save(dir + "/" + name + ".png");
  };
  // Pixel-level regression: 1–3 lanes, one/two way and every orientation.
  // Sample the full paved width (not just the vehicle trajectories), and both
  // sides of each seam. The former half-width curve fails the first case.
  const QPointF directions[] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
  int cases = 0;
  for (bool twoWay : {false, true})
    for (int lanes = 1; lanes <= 3; ++lanes)
      for (int rotation = 0; rotation < 4; ++rotation)
        for (int turn : {-1, 1}) {
          CHECK(map->newMap(22, 22));
          map->setDrawingTwoWay(twoWay);
          map->setDrawingLanes(lanes);
          QPointF in = directions[rotation],
                  out = directions[(rotation + turn + 4) % 4];
          CHECK(map->drawCurve(10 - int(in.x()) * 7, 10 - int(in.y()) * 7, 10,
                               10, 10 + int(out.x()) * 7,
                               10 + int(out.y()) * 7));
          CHECK(map->valid());
          map->selectNode(0);
          const auto &m = map->map();
          int corner = 0;
          for (const auto &n : m.nodos)
            if (n.tipo == TipoNodo::Curva)
              corner = n.id;
          CHECK(corner);
          double half = m.semiancho(m.tramos.front()),
                 trim = m.radioNodo(corner) + 23;
          QPointF center(840, 840), normalIn(-in.y(), in.x()),
              normalOut(-out.y(), out.x());
          scene->setProperty("zoom", rotation % 2 ? 1.12 : 1.0);
          auto *surface = uiFind(window->contentItem(),
                                 "curveSurface" + QString::number(corner));
          CHECK(surface);
          // Canvas paints asynchronously. Wait for its actual first paint,
          // especially on high-DPI software rendering, before sampling pixels.
          QSignalSpy painted(surface, SIGNAL(painted()));
          CHECK(painted.isValid());
          CHECK(painted.wait(2000));
          QTest::qWait(20);
          auto image = window->grabWindow();
          CHECK(!image.isNull());
          for (double offset : {-half + 10, -half * .7, half * .7, half - 10}) {
            for (double delta : {-5., 0., 5.}) {
              if (!isAsphalt(image, center - in * (trim + delta) +
                                        normalIn * offset) ||
                  !isAsphalt(image, center + out * (trim + delta) +
                                        normalOut * offset)) {
                capture("fallo_union_curva");
                for (auto at :
                     {center - in * (trim + delta) + normalIn * offset,
                      center + out * (trim + delta) + normalOut * offset}) {
                  auto pt = world->mapToScene(at) *
                            (double(image.width()) / window->width());
                  std::cerr << "Píxel " << pt.x() << ',' << pt.y() << "="
                            << image.pixelColor(qRound(pt.x()), qRound(pt.y()))
                                   .name()
                                   .toStdString()
                            << " delta=" << delta << '\n';
                }
                std::cerr << "Unión discontinua: carriles=" << lanes
                          << " doble=" << twoWay << " rotación=" << rotation
                          << " giro=" << turn << " lateral=" << offset << '\n';
                return 1;
              }
            }
            // Independent check of the envelope between tangent boundary
            // curves.
            auto a = center - in * trim + normalIn * offset,
                 b = center + out * trim + normalOut * offset;
            auto cross = [](QPointF x, QPointF y) {
              return x.x() * y.y() - x.y() * y.x();
            };
            auto control = a + in * (cross(b - a, out) / cross(in, out));
            for (double t : {.15, .35, .5, .65, .85}) {
              QPointF pt = a * ((1 - t) * (1 - t)) +
                           control * (2 * t * (1 - t)) + b * (t * t);
              if (!isAsphalt(image, pt)) {
                capture("fallo_superficie_curva");
                std::cerr << "Hueco en calzada: carriles=" << lanes
                          << " doble=" << twoWay << " rotación=" << rotation
                          << " giro=" << turn << " lateral=" << offset
                          << " t=" << t << '\n';
                return 1;
              }
            }
          }
          // The pavement must not extend beyond the original straight-road
          // width.
          for (double side : {-1., 1.}) {
            CHECK(!isAsphalt(image, center - in * (trim + 20) +
                                        normalIn * (side * (half + 15))));
            CHECK(!isAsphalt(image, center + out * (trim + 20) +
                                        normalOut * (side * (half + 15))));
          }
          ++cases;
        }
  // Presentation reproduces the pair of opposite single-lane bends.
  CHECK(map->newMap(20, 14));
  map->setDrawingTwoWay(false);
  map->setDrawingLanes(1);
  CHECK(map->drawCurve(2, 3, 2, 10, 8, 10));
  CHECK(map->drawCurve(11, 10, 17, 10, 17, 3));
  map->setName("Curvas continuas · un carril");
  map->selectNode(0);
  window->setProperty("editing", true);
  scene->setProperty("zoom", 1.0);
  scene->setProperty("showLabels", true);
  QTest::qWait(150);
  CHECK(capture("curvas_corregidas_editor"));
  window->setProperty("editing", false);
  scene->setProperty("showLabels", false);
  QTest::qWait(80);
  CHECK(capture("curvas_corregidas_simulacion"));
  map->selectRoad(map->map().tramos.front().id);
  CHECK(map->setStreetTwoWay(true));
  CHECK(map->setStreetLanes(3));
  map->setName("Curvas continuas · avenida y calle");
  map->selectNode(0);
  QTest::qWait(120);
  CHECK(capture("curva_avenida_corregida"));
  CHECK(warnings.isEmpty());
  std::cout << cases
            << " configuraciones: superficie completa y uniones continuas, "
               "ambos sentidos de giro y zoom 100/112 %: OK\n";
}
