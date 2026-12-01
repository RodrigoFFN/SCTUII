#pragma once
#include "ConfiguracionSimulacion.hpp"
#include "Eventos.hpp"
#include "ExperimentoVial.hpp"
#include "IncidenteVial.hpp"
#include "MapaVial.hpp"
#include "RelojVirtual.hpp"
#include <atomic>
#include <condition_variable>
#include <mutex>

enum class MotivoEspera {
  Ninguno,
  Cola,
  Semaforo,
  SalidaBloqueada,
  Trayectoria,
  Prioridad,
  CederRotonda,
  Incidente
};

struct VehiculoRed {
  int id = 0, tramo = 0, cruce = 0,
      etapa =
          0; // 1 circulando, 2 esperando, 3 cruzando, 4 completo, 6 retirado
  Eje eje = Eje::NorteSur;
  bool bus = false, visible = true, girando = false;
  double x = 0, y = 0, angulo = 0;
  MotivoEspera motivo = MotivoEspera::Ninguno;
  long long esperaMs = 0;
  int origen = 0, destino = 0;
  std::vector<int> ruta;
  int numeroCarril = 1;
  bool enRotonda = false;
  int carril = 0; // +tramo: ida; -tramo: vuelta. Colas independientes.
  int incidente = 0;
  bool implicado = false, admiteIncidente = false;
  double posicionTramo = 0;
  bool cambiandoCarril = false, enPausa = false, imprudente = false;
  bool admiteColision = false, retirado = false, accidentado = false;
  int carrilAnterior = 0;
};
struct EstadoCruceRed {
  int id = 0, fase = 0, pasos = 0, colaNS = 0, colaEO = 0;
  bool ocupado = false, curva = false;
  int activos = 0;
  bool rotonda = false;
};
struct InstantaneaRed {
  bool ejecutando = false, terminado = false, detenido = false, pausado = false;
  long long tiempoMs = 0;
  int previstos = 0, cruces = 0, giros = 0;
  ResumenEstadisticas resumen{};
  std::vector<VehiculoRed> vehiculos;
  std::vector<EstadoCruceRed> intersecciones;
  std::vector<EventoSimulacion> eventos;
  std::vector<IncidenteVial> incidentes;
  std::vector<SucesoProgramado> programa;
  int retirados = 0, cambiosCarril = 0, colisiones = 0, colaMaxima = 0;
  // Registro al contacto; no completan ni quedan pendientes. El total se
  // conserva.
  int accidentadosNS = 0, accidentadosEO = 0;
  int accidentados() const { return accidentadosNS + accidentadosEO; }
  // Subconjunto sin choques, mantenido para compatibilidad del CSV eligible.
  // No es el denominador del progreso (previstos).
  int previstosValidos() const { return previstos - accidentados(); }
  int pendientesValidos() const {
    return resumen.pendientes() - accidentados();
  }
  bool limiteAlcanzado = false;
  std::string error;
};
// Red dirigida con curvas, cruces en T y giros. Un trabajador actualiza la red;
// la GUI lee instantáneas con mutex. Varias intersecciones pueden permanecer
// ocupadas simultáneamente, con reservas de trayectorias compatibles.
class SimuladorRed {
public:
  SimuladorRed(MapaVial mapa, ConfiguracionSimulacion config,
               ExperimentoVial experimento = {});
  void ejecutar(bool tiempoReal = true);
  void solicitarDetencion();
  void establecerPausa(bool pausado);
  void establecerVelocidad(double factor) { reloj_.establecerVelocidad(factor); }
  void fallar(const std::string &);
  InstantaneaRed instantanea() const;
  int crearIncidente(int vehiculo, bool todoSentido, int duracionMs,
                     std::string *error = nullptr);
  bool resolverIncidente(int id);
  bool provocarColision(int vehiculo, int duracionMs,
                        std::string *error = nullptr);

private:
  const MapaVial documento_;
  const MapaVial mapa_;
  const ConfiguracionSimulacion config_;
  const ExperimentoVial experimento_;
  std::uint32_t azar_;
  struct Imprudencia {
    int vehiculo = 0, duracionMs = 3000;
    long long inicioMs = 0;
  };
  Imprudencia imprudencia_;
  mutable std::mutex mutex_;
  RelojVirtual reloj_;
  std::atomic<bool> parar_{false}, pausa_{false};
  InstantaneaRed snapshot_;
  void terminarIncidente(IncidenteVial &, long long ahora, bool cancelado);
  int crearIncidenteSinBloqueo(int vehiculo, bool todoSentido, int duracionMs,
                               std::string *error = nullptr);
  bool provocarColisionSinBloqueo(int vehiculo, int duracionMs,
                                  std::string *error = nullptr);
};
