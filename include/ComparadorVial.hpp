#pragma once
#include "SimuladorRed.hpp"
#include <memory>

struct ResultadoComparacion {
  InstantaneaRed base, escenario;
  int fase = 0; // 0 listo, 1 base, 2 escenario, 3 terminado
  bool cancelado = false;
  std::string error;
};
// Un único trabajador ejecuta ambas muestras con demanda e identidades iguales.
// La cancelación protege también el intervalo entre las dos muestras.
class ComparadorVial {
public:
  ComparadorVial(MapaVial mapa, ConfiguracionSimulacion config,
                 ExperimentoVial experimento)
      : mapa_(std::move(mapa)), config_(config), experimento_(experimento) {
    config_.validar();
    experimento_.validar();
    auto base = experimento_;
    base.aleatorios = false;
    base.programa.clear();
    base_ = std::make_shared<SimuladorRed>(mapa_, config_, base);
    escenario_ = std::make_shared<SimuladorRed>(mapa_, config_, experimento_);
  }
  void ejecutar() {
    try {
      {
        std::lock_guard<std::mutex> l(mutex_);
        resultado_.fase = 1;
      }
      base_->ejecutar(false);
      {
        std::lock_guard<std::mutex> l(mutex_);
        resultado_.base = base_->instantanea();
        resultado_.fase = 2;
      }
      if (!cancelar_.load())
        escenario_->ejecutar(false);
      {
        std::lock_guard<std::mutex> l(mutex_);
        resultado_.escenario = escenario_->instantanea();
      }
    } catch (const std::exception &e) {
      std::lock_guard<std::mutex> l(mutex_);
      resultado_.error = e.what();
    }
    std::lock_guard<std::mutex> l(mutex_);
    resultado_.cancelado = cancelar_.load();
    resultado_.fase = 3;
  }
  void detener() {
    cancelar_.store(true);
    base_->solicitarDetencion();
    escenario_->solicitarDetencion();
  }
  ResultadoComparacion resultado() const {
    std::lock_guard<std::mutex> l(mutex_);
    return resultado_;
  }

private:
  MapaVial mapa_;
  ConfiguracionSimulacion config_;
  ExperimentoVial experimento_;
  std::shared_ptr<SimuladorRed> base_, escenario_;
  std::atomic<bool> cancelar_{false};
  mutable std::mutex mutex_;
  ResultadoComparacion resultado_;
};
