#pragma once
#include "ComparadorVial.hpp"
#include "MapController.hpp"
#include "MonitorSimulacion.hpp"
#include "Simulador.hpp"
#include "VehicleModel.hpp"
#include <QElapsedTimer>
#include <QObject>
#include <QSortFilterProxyModel>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <atomic>
#include <memory>
#include <thread>

// Bitacora incremental: inserta los eventos nuevos sin recrear la lista visual.
class EventLogModel final : public QAbstractListModel {
public:
  enum Role { Time = Qt::UserRole + 1, Type, Axis, Id, Description };
  int rowCount(const QModelIndex &parent = {}) const override;
  QVariant data(const QModelIndex &index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;
  void append(const std::vector<EventoSimulacion> &events);
  void clear();

private:
  std::vector<EventoSimulacion> events_;
};

class SimulationController final : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantMap experiment READ experiment NOTIFY experimentChanged)
  Q_PROPERTY(QVariantMap comparison READ comparison NOTIFY comparisonChanged)
  Q_PROPERTY(QVariantList schedule READ schedule NOTIFY scheduleChanged)
  Q_PROPERTY(QObject *mapEditor READ mapEditor CONSTANT)
  Q_PROPERTY(QVariantMap selectedVehicle READ selectedVehicle NOTIFY
                 vehicleSelectionChanged)
  Q_PROPERTY(
      QVariantList selectedRoute READ selectedRoute NOTIFY selectedRouteChanged)
  Q_PROPERTY(
      QVariantList incidentIds READ incidentIds NOTIFY incidentListChanged)
  Q_PROPERTY(
      QVariantMap incidentStates READ incidentStates NOTIFY incidentsChanged)
  Q_PROPERTY(QVariantMap junctions READ junctions NOTIFY statusChanged)
  Q_PROPERTY(QVariantMap status READ status NOTIFY statusChanged)
  Q_PROPERTY(QAbstractItemModel *events READ events CONSTANT)
  Q_PROPERTY(int eventCount READ eventCount NOTIFY eventsChanged)
  Q_PROPERTY(int eventFilter READ eventFilter WRITE setEventFilter NOTIFY
                 eventsChanged)
  Q_PROPERTY(QVariantList history READ history NOTIFY historyChanged)
  Q_PROPERTY(QAbstractItemModel *vehicles READ vehicles CONSTANT)
  Q_PROPERTY(bool stopping READ stopping NOTIFY statusChanged)
  Q_PROPERTY(int playbackSpeedIndex READ playbackSpeedIndex WRITE setPlaybackSpeedIndex NOTIFY playbackSpeedChanged)
  Q_PROPERTY(double playbackSpeed READ playbackSpeed NOTIFY playbackSpeedChanged)
  Q_PROPERTY(int hiddenNS READ hiddenNS NOTIFY queuesChanged)
  Q_PROPERTY(int hiddenEO READ hiddenEO NOTIFY queuesChanged)
  Q_PROPERTY(QString message READ message NOTIFY messageChanged)
  Q_PROPERTY(bool messageIsError READ messageIsError NOTIFY messageChanged)
public:
  explicit SimulationController(QObject *parent = nullptr);
  ~SimulationController() override;
  MapController *mapEditor() { return &mapEditor_; }
  QVariantMap selectedVehicle() const { return selectedVehicle_; }
  QVariantList selectedRoute() const { return selectedRoute_; }
  Q_INVOKABLE bool selectVehicle(int id);
  Q_INVOKABLE bool selectVehicleAt(double x, double y, double tolerance);
  Q_INVOKABLE void clearVehicleSelection();
  QVariantList incidentIds() const { return incidentIds_; }
  QVariantMap incidentStates() const { return incidentStates_; }
  QVariantMap experiment() const;
  QVariantMap comparison() const { return comparisonView_; }
  QVariantList schedule() const { return schedule_; }
  Q_INVOKABLE bool configureExperiment(const QVariantMap &settings);
  Q_INVOKABLE bool startComparison(int count, int arrival, int crossing,
                                   int green, int red, bool adaptive);
  Q_INVOKABLE bool exportComparison(const QUrl &file);
  Q_INVOKABLE bool provokeCrash();
  Q_INVOKABLE bool provokeCollision(int vehicle, int seconds);
  Q_INVOKABLE bool createIncident(int vehicle, bool allLanes, int seconds);
  Q_INVOKABLE bool resolveIncident(int id);
  QVariantMap junctions() const { return junctions_; }
  QVariantMap status() const { return status_; }
  QAbstractItemModel *events() { return &eventProxy_; }
  int eventFilter() const { return eventFilter_; }
  void setEventFilter(int filter);
  Q_INVOKABLE void togglePause();
  int playbackSpeedIndex() const { return playbackSpeedIndex_; }
  double playbackSpeed() const;
  void setPlaybackSpeedIndex(int index);
  int eventCount() const { return eventModel_.rowCount(); }
  QVariantList history() const { return history_; }
  QAbstractItemModel *vehicles() { return &vehicles_; }
  bool stopping() const { return stopping_; }
  int hiddenNS() const { return vehicles_.hiddenNS(); }
  int hiddenEO() const { return vehicles_.hiddenEO(); }
  QString message() const { return message_; }
  bool messageIsError() const { return messageIsError_; }
  Q_INVOKABLE bool start(int count, int arrival, int crossing, int green,
                         int red, bool adaptive);
  Q_INVOKABLE void stop();
  Q_INVOKABLE void reset();
  Q_INVOKABLE void setReducedMotion(bool reduced);
  Q_INVOKABLE void setSceneExtent(double horizontal, double vertical);
  Q_INVOKABLE bool exportCsv(const QUrl &file);
  Q_INVOKABLE void clearMessage();
signals:
  void playbackSpeedChanged();
  void experimentChanged();
  void comparisonChanged();
  void scheduleChanged();
  void incidentListChanged();
  void incidentsChanged();
  void vehicleSelectionChanged();
  void selectedRouteChanged();
  void statusChanged();
  void eventsChanged();
  void historyChanged();
  void queuesChanged();
  void messageChanged();

private:
  void clearIncidents();
  void pollComparison();
  ExperimentoVial experiment_;
  std::shared_ptr<ComparadorVial> comparison_;
  QVariantMap comparisonView_, comparisonMetadata_;
  QVariantList schedule_;
  std::vector<int> selectedPath_;
  QVariantList incidentIds_;
  QVariantMap incidentStates_;
  void poll();
  void pollNetwork();
  void refreshVehicleSelection();
  int selectedVehicleId_ = 0;
  QVariantMap selectedVehicle_;
  QVariantList selectedRoute_;
  std::vector<VehiculoRed> networkCars_;
  void animate();
  void setMessage(const QString &text, bool error = false);
  void join();
  MonitorSimulacion monitor_;
  MapController mapEditor_;
  std::shared_ptr<SimuladorRed> network_;
  QVariantMap junctions_;
  bool networkAdaptive_ = false;
  VehicleModel vehicles_;
  EventLogModel eventModel_;
  QSortFilterProxyModel eventProxy_;
  int eventFilter_ = 0;
  std::shared_ptr<Simulador> simulator_;
  std::thread worker_;
  std::atomic<bool> cancel_{false};
  bool stopping_ = false;
  int playbackSpeedIndex_ = 2;
  QTimer pollTimer_, frameTimer_;
  QElapsedTimer clock_, snapshotClock_;
  qint64 previousFrame_ = 0;
  MonitorSimulacion::Instantanea snapshot_;
  QVariantMap status_;
  QVariantList history_;
  QString message_;
  bool messageIsError_ = false;
  unsigned long long run_ = 0;
  size_t eventCount_ = 0;
};
