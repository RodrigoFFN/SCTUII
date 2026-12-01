#pragma once
#include "MapaVial.hpp"
#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

class MapController final : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString selectedSignalAxis READ selectedSignalAxis NOTIFY
                 selectionChanged)
  Q_PROPERTY(int customSignalCount READ customSignalCount NOTIFY mapChanged)
  Q_PROPERTY(QVariantList nodes READ nodes NOTIFY mapChanged)
  Q_PROPERTY(QVariantList roads READ roads NOTIFY mapChanged)
  Q_PROPERTY(QVariantList blocks READ blocks NOTIFY mapChanged)
  Q_PROPERTY(QString name READ name WRITE setName NOTIFY mapChanged)
  Q_PROPERTY(int columns READ columns NOTIFY mapChanged)
  Q_PROPERTY(int rows READ rows NOTIFY mapChanged)
  Q_PROPERTY(int entranceCount READ entranceCount NOTIFY mapChanged)
  Q_PROPERTY(QStringList errors READ errors NOTIFY mapChanged)
  Q_PROPERTY(bool valid READ valid NOTIFY mapChanged)
  Q_PROPERTY(bool dirty READ dirty NOTIFY mapChanged)
  Q_PROPERTY(bool canUndo READ canUndo NOTIFY mapChanged)
  Q_PROPERTY(bool canRedo READ canRedo NOTIFY mapChanged)
  Q_PROPERTY(bool locked READ locked NOTIFY lockedChanged)
  Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
  Q_PROPERTY(bool variedRoutes READ variedRoutes WRITE setVariedRoutes NOTIFY
                 mapChanged)
  Q_PROPERTY(QString tool READ tool WRITE setTool NOTIFY selectionChanged)
  Q_PROPERTY(int drawingLanes READ drawingLanes WRITE setDrawingLanes NOTIFY
                 drawingSettingsChanged)
  Q_PROPERTY(bool drawingTwoWay READ drawingTwoWay WRITE setDrawingTwoWay NOTIFY
                 drawingSettingsChanged)
  Q_PROPERTY(QVariantMap selected READ selected NOTIFY selectionChanged)
  Q_PROPERTY(int connectionFrom READ connectionFrom NOTIFY selectionChanged)
  Q_PROPERTY(QString message READ message NOTIFY messageChanged)
  Q_PROPERTY(bool messageIsError READ messageIsError NOTIFY messageChanged)
  Q_PROPERTY(QString fileName READ fileName NOTIFY mapChanged)
public:
  explicit MapController(QObject *parent = nullptr);
  QVariantList nodes() const;
  QVariantList roads() const;
  QVariantList blocks() const;
  int customSignalCount() const;
  QString selectedSignalAxis() const { return signalAxis_; }
  Q_INVOKABLE void selectSignal(int id, const QString &axis);
  Q_INVOKABLE bool setSignalPlan(int id, bool custom, int ns, int eo, int red,
                                 int delay, bool firstNS, bool adaptive);
  Q_INVOKABLE bool drawStreet(int x1, int y1, int x2, int y2);
  Q_INVOKABLE QVariantMap previewStreet(int x1, int y1, int x2, int y2) const;
  Q_INVOKABLE bool reverseStreet();
  Q_INVOKABLE bool setStreetTwoWay(bool value);
  Q_INVOKABLE bool setStreetLanes(int lanes);
  Q_INVOKABLE bool setRoundabout(bool value);
  int drawingLanes() const { return drawingLanes_; }
  void setDrawingLanes(int n) {
    if (locked_ || n < 1 || n > 3 || n == drawingLanes_)
      return;
    drawingLanes_ = n;
    emit drawingSettingsChanged();
  }
  bool drawingTwoWay() const { return drawingTwoWay_; }
  void setDrawingTwoWay(bool value) {
    if (locked_ || drawingTwoWay_ == value)
      return;
    drawingTwoWay_ = value;
    emit drawingSettingsChanged();
  }
  Q_INVOKABLE bool drawCurve(int ax, int ay, int cx, int cy, int bx, int by);
  Q_INVOKABLE QVariantMap previewCurve(int ax, int ay, int cx, int cy, int bx,
                                       int by) const;
  Q_INVOKABLE bool useRoadTemplate(const QString &kind);
  bool variedRoutes() const { return map_.variarDestinos; }
  void setVariedRoutes(bool value);
  Q_INVOKABLE bool deleteStreet();
  QString name() const { return QString::fromStdString(map_.nombre); }
  int columns() const { return map_.columnas; }
  int rows() const { return map_.filas; }
  int entranceCount() const { return map_.entradas(); }
  QStringList errors() const;
  bool valid() const { return map_.validar().empty(); }
  bool dirty() const;
  bool canUndo() const { return !undo_.empty() && !locked_; }
  bool canRedo() const { return !redo_.empty() && !locked_; }
  bool locked() const { return locked_; }
  void setLocked(bool);
  bool active() const { return active_; }
  void setActive(bool);
  QString tool() const { return tool_; }
  void setTool(const QString &);
  QVariantMap selected() const;
  int connectionFrom() const { return connectFrom_; }
  QString message() const { return message_; }
  bool messageIsError() const { return error_; }
  QString fileName() const { return file_.fileName(); }
  const MapaVial &map() const { return map_; }
  QByteArray serializedMap() const { return json(map_); }
  Q_INVOKABLE void setName(const QString &);
  Q_INVOKABLE bool newMap(int columns, int rows);
  Q_INVOKABLE bool useTemplate(int crossings);
  Q_INVOKABLE bool resizeMap(int columns, int rows);
  Q_INVOKABLE bool addNode(const QString &kind, int column, int row);
  Q_INVOKABLE bool moveNode(int id, int column, int row);
  Q_INVOKABLE bool connectNodes(int from, int to);
  Q_INVOKABLE void clickAt(double x, double y);
  Q_INVOKABLE int hitNode(double x, double y) const;
  Q_INVOKABLE void selectNode(int id);
  Q_INVOKABLE void selectRoad(int id);
  Q_INVOKABLE bool deleteSelection();
  Q_INVOKABLE bool reverseRoad();
  Q_INVOKABLE void undo();
  Q_INVOKABLE void redo();
  Q_INVOKABLE bool save(const QUrl &);
  Q_INVOKABLE bool load(const QUrl &);
  Q_INVOKABLE void clearMessage() {
    message_.clear();
    error_ = false;
    emit messageChanged();
  }
signals:
  void documentChanged();
  void drawingSettingsChanged();
  void mapChanged();
  void selectionChanged();
  void lockedChanged();
  void activeChanged();
  void messageChanged();

private:
  QByteArray json(const MapaVial &) const;
  bool change(MapaVial next);
  void notify(const QString &, bool error = false);
  MapaVial map_;
  std::vector<MapaVial> undo_, redo_;
  QByteArray saved_;
  QUrl file_;
  int drawingLanes_ = 1;
  int selectedNode_ = 0, selectedRoad_ = 0, connectFrom_ = 0;
  bool locked_ = false, active_ = false, error_ = false, drawingTwoWay_ = false;
  QString tool_ = "select", message_, signalAxis_ = "ns";
};
