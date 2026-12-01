#pragma once
#include <vector>

// Bloqueo manual/programado o contacto por alcance. Al despejar un bloqueo
// los viajes continúan; los implicados en una colisión se retiran.
struct IncidenteVial {
  int id = 0, vehiculo = 0, tramo = 0, carril = 0, numeroCarril = 1;
  bool todoSentido = false, activo = true, cancelado = false;
  long long inicioMs = 0, finMs = 0;
  int duracionMs = 0; // 0: resolución manual.
  double posicion = 0, x = 0, y = 0, angulo = 0;
  double barreraX = 0, barreraY = 0, ancho = 50;
  int afectados = 1, colaActual = 0, colaMaxima = 0;
  std::vector<int> carriles;
  int nodo = 0;
  bool colision = false;
  std::vector<int> implicados;
};
