#pragma once
#include <cstdint>
#include <stdexcept>
#include <vector>

enum class TipoSuceso { Bloqueo, Colision };
enum class LugarSuceso { Cualquiera, Calle, Interseccion, Curva };
struct SucesoProgramado {
  int id = 0, instanteMs = 1000, duracionMs = 2000;
  bool todoSentido = false;
  TipoSuceso tipo = TipoSuceso::Colision;
  LugarSuceso lugar = LugarSuceso::Cualquiera;
  int objetivo = 0;
  // 0 pendiente, 1 ejecutado, 2 omitido, 3 cancelado.
  int estado = 0, incidente = 0, vehiculo = 0, aplicadoMs = 0;
};
struct ExperimentoVial {
  bool cambiosCarril = true, aleatorios = false;
  std::uint32_t semilla = 12345;
  int cantidad = 3, inicioMs = 1000, intervaloMs = 3000, duracionMs = 2000;
  TipoSuceso tipoAleatorio = TipoSuceso::Colision;
  int limiteMs = 120000;
  std::vector<SucesoProgramado> programa;
  void validar() const {
    if (!semilla || cantidad < 1 || cantidad > 8 || inicioMs < 0 ||
        inicioMs > 120000 || intervaloMs < 100 || intervaloMs > 30000 ||
        duracionMs < 100 || duracionMs > 120000 || limiteMs < 1000 ||
        limiteMs > 300000 || programa.size() > 16)
      throw std::invalid_argument(
          "Revisa la semilla, cantidad y tiempos del experimento.");
    for (const auto &s : programa)
      if (s.instanteMs < 0 || s.instanteMs > 120000 || s.duracionMs < 100 ||
          s.duracionMs > 120000 || s.objetivo < 0 || s.objetivo > 1000000 ||
          (s.tipo != TipoSuceso::Bloqueo && s.tipo != TipoSuceso::Colision) ||
          int(s.lugar) < 0 || int(s.lugar) > 3)
        throw std::invalid_argument(
            "Hay un incidente programado fuera de rango.");
    if (tipoAleatorio != TipoSuceso::Bloqueo &&
        tipoAleatorio != TipoSuceso::Colision)
      throw std::invalid_argument("Tipo aleatorio desconocido.");
  }
};
// Operaciones enteras explícitas para repetir la secuencia entre plataformas.
inline std::uint32_t siguienteAzar(std::uint32_t &estado) {
  estado ^= estado << 13;
  estado ^= estado >> 17;
  estado ^= estado << 5;
  return estado;
}
