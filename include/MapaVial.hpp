#pragma once
#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

// Coordenadas de cuadrícula, independientes de la ventana. Una celda = 80
// unidades visuales.
enum class TipoNodo { Cruce, Entrada, Salida, Curva, Acceso, Rotonda };
inline bool admiteEntrada(TipoNodo t) {
  return t == TipoNodo::Entrada || t == TipoNodo::Acceso;
}
inline bool admiteSalida(TipoNodo t) {
  return t == TipoNodo::Salida || t == TipoNodo::Acceso;
}
inline bool esTerminal(TipoNodo t) {
  return admiteEntrada(t) || admiteSalida(t);
}
struct PlanSemaforico {
  bool personalizado = false;
  int verdeNSms = 2400, verdeEOms = 2400, todoRojoms = 350, demoraInicialMs = 0;
  bool primeroNS = true, adaptativo = false;
};
struct NodoVial {
  int id = 0, columna = 0, fila = 0;
  TipoNodo tipo = TipoNodo::Cruce;
  PlanSemaforico semaforos;
};
struct TramoVial {
  int id = 0, desde = 0, hasta = 0;
  bool dobleSentido = false;
  int carriles = 1;
  // Datos internos de la expansión del motor; no se guardan en JSON.
  int indiceCarril = -1, calleOriginal = 0;
  bool contrario = false;
};
struct MapaVial {
  static constexpr int celda = 80;
  std::string nombre = "Dos cruces";
  int columnas = 16, filas = 10;
  bool variarDestinos = false;
  std::vector<NodoVial> nodos;
  std::vector<TramoVial> tramos;
  const NodoVial *nodo(int id) const;
  const TramoVial *tramo(int id) const;
  // Expansión de calles a carriles: +id conserva la orientación guardada,
  // -id representa el regreso. El documento conserva una sola calle física.
  MapaVial dirigida() const;
  MapaVial carrilesDirigidos() const;
  double semiancho(const TramoVial &r) const;
  double radioNodo(int id) const;
  double radioRotonda(int id) const;
  static int idCarril(int tramo, int indice) {
    return (tramo > 0 ? 1 : -1) * (std::abs(tramo) + indice * 1000000);
  }
  static double desplazamiento(const TramoVial &r) {
    int i = std::max(0, r.indiceCarril);
    return r.dobleSentido || r.contrario || r.carriles == 1
               ? 25 + i * 50
               : (i - (r.carriles - 1) / 2.0) * 50;
  }
  static MapaVial ejemploAvenida(bool rotonda);
  std::vector<std::string> erroresEstructura() const;
  std::vector<std::string> validar() const;
  std::vector<int> ruta(int entrada) const;
  std::vector<std::vector<int>> rutas(int entrada) const;
  int entradas() const;
  static MapaVial ejemploVia(bool curva);
  static MapaVial ejemploDoble();
  static MapaVial ejemplo(int cruces = 2);
};
