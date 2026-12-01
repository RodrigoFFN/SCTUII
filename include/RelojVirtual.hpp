#pragma once

#include <chrono>
#include <cmath>
#include <condition_variable>
#include <mutex>
#include <stdexcept>

// Un único tiempo simulado para llegadas, cruces, semáforos y estadísticas.
// Cambiar la velocidad conserva el instante actual y despierta las esperas
// para recalcular el tiempo real pendiente, sin saltar pasos de simulación.
class RelojVirtual {
public:
  void iniciar() {
    std::lock_guard<std::mutex> lock(mutex_);
    instanteMs_ = 0;
    referencia_ = Clock::now();
    activo_ = true;
    pausado_ = cancelado_ = false;
    cambio_.notify_all();
  }
  void establecerVelocidad(double factor) {
    if (!std::isfinite(factor) || factor < .25 || factor > 4)
      throw std::invalid_argument("La velocidad debe estar entre 0,25× y 4×.");
    std::lock_guard<std::mutex> lock(mutex_);
    actualizar();
    velocidad_ = factor;
    cambio_.notify_all();
  }
  double velocidad() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return velocidad_;
  }
  void establecerPausa(bool valor) {
    std::lock_guard<std::mutex> lock(mutex_);
    actualizar();
    pausado_ = valor;
    cambio_.notify_all();
  }
  void detener() {
    std::lock_guard<std::mutex> lock(mutex_);
    actualizar();
    activo_ = false;
    cancelado_ = true;
    cambio_.notify_all();
  }
  long long tiempoMs() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<long long>(ahora());
  }
  // true: interrumpida al detener; false: plazo simulado alcanzado.
  bool esperarHasta(double plazoMs) {
    std::unique_lock<std::mutex> lock(mutex_);
    return esperar(lock, plazoMs);
  }
  bool esperarPor(std::chrono::milliseconds duracion) {
    std::unique_lock<std::mutex> lock(mutex_);
    return esperar(lock, ahora() + duracion.count());
  }

private:
  using Clock = std::chrono::steady_clock;
  double ahora() const {
    return instanteMs_ + (activo_ && !pausado_
                              ? std::chrono::duration<double, std::milli>(
                                    Clock::now() - referencia_)
                                        .count() *
                                    velocidad_
                              : 0.);
  }
  void actualizar() {
    instanteMs_ = ahora();
    referencia_ = Clock::now();
  }
  bool esperar(std::unique_lock<std::mutex> &lock, double plazoMs) {
    while (!cancelado_) {
      if (pausado_) {
        cambio_.wait(lock);
        continue;
      }
      const double restante = plazoMs - ahora();
      if (restante <= 0)
        return false;
      cambio_.wait_for(lock, std::chrono::duration<double, std::milli>(
                                 restante / velocidad_));
    }
    return true;
  }
  mutable std::mutex mutex_;
  std::condition_variable cambio_;
  Clock::time_point referencia_ = Clock::now();
  double instanteMs_ = 0, velocidad_ = 1;
  bool activo_ = false, pausado_ = false, cancelado_ = false;
};
