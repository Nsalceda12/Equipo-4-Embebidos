/*
 * Proyecto: Firmware del Detector de Caídas (ESP32 + MPU-6050)
 * Autoría: Equipo 4 - Sistemas Embebidos (código propio escrito desde cero)
 * Referencias conceptuales: arielslai/ESP32-Fall-Detector (MIT) y
 * Strix007/esp32_fall-detector (GPL-3.0) en proyecto/referencias/.
 */

#include <Arduino.h>
#include <Wire.h>
#include <math.h>

// ===================== CONFIGURACIÓN DE PINES =====================
// Ajusta estos pines según tu diagrama de conexiones real:
#define PIN_I2C_SDA        21
#define PIN_I2C_SCL        22
#define PIN_BTN_CANCELAR   25   // Botón a GND (usa INPUT_PULLUP)
#define PIN_BUZZER         26   // Alerta sonora (opcional)
#define PIN_LED_ROJO       14   // Indicador de alerta / caída
#define PIN_LED_VERDE      12   // Indicador de operación normal
#define PIN_LED_AZUL       27   // Indicador de espera / cancelación

// ===================== DIRECCIÓN Y REGISTROS MPU-6050 =====================
constexpr uint8_t MPU6050_ADDR       = 0x68;
constexpr uint8_t REG_PWR_MGMT_1     = 0x6B;
constexpr uint8_t REG_ACCEL_CONFIG   = 0x1C;
constexpr uint8_t REG_ACCEL_XOUT_H   = 0x3B;

// Escala ±8g -> 4096 LSB/g
constexpr float ACCEL_LSB_PER_G      = 4096.0f;

// ===================== PARÁMETROS DE DETECCIÓN =====================
constexpr unsigned long SAMPLE_PERIOD_MS      = 20;     // ~50 Hz de muestreo
constexpr unsigned long QUIET_CHECK_MS        = 1500;   // Tiempo observando quietud tras impacto
constexpr unsigned long CANCEL_WINDOW_MS      = 10000;  // Ventana para cancelar falsa alarma
constexpr unsigned long DEBOUNCE_MS           = 50;

constexpr float IMPACT_THRESHOLD_G            = 2.6f;   // Umbral de pico de aceleración (g)
constexpr float QUIET_MIN_G                   = 0.75f;  // Rango de reposo (~1g)
constexpr float QUIET_MAX_G                   = 1.25f;

// ===================== MÁQUINA DE ESTADOS =====================
enum class EstadoCaida : uint8_t {
  MONITOREO,
  VERIFICANDO_QUIETUD,
  VENTANA_CANCELACION,
  ALERTA_ACTIVA
};

EstadoCaida estadoActual = EstadoCaida::MONITOREO;

unsigned long ultimoMuestreoMs  = 0;
unsigned long marcaEstadoMs     = 0;
unsigned long ultimoCambioBtnMs = 0;
uint8_t ultimoEstadoBtn         = HIGH;

float offsetAx = 0.0f;
float offsetAy = 0.0f;
float offsetAz = 0.0f;

// ===================== FUNCIONES AUXILIARES =====================
void setIndicadores(bool rojo, bool verde, bool azul, bool buzzer) {
  digitalWrite(PIN_LED_ROJO, rojo ? HIGH : LOW);
  digitalWrite(PIN_LED_VERDE, verde ? HIGH : LOW);
  digitalWrite(PIN_LED_AZUL, azul ? HIGH : LOW);
  digitalWrite(PIN_BUZZER, buzzer ? HIGH : LOW);
}

bool escribirRegistroMPU(uint8_t reg, uint8_t valor) {
  Wire.beginTransmission(MPU6050_ADDR);
  Wire.write(reg);
  Wire.write(valor);
  return (Wire.endTransmission() == 0);
}

bool leerAceleracionRaw(int16_t &ax, int16_t &ay, int16_t &az) {
  Wire.beginTransmission(MPU6050_ADDR);
  Wire.write(REG_ACCEL_XOUT_H);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }

  const size_t bytesSolicitados = 6;
  size_t recibidos = Wire.requestFrom(MPU6050_ADDR, bytesSolicitados, static_cast<size_t>(true));
  if (recibidos != bytesSolicitados) {
    return false;
  }

  ax = static_cast<int16_t>((Wire.read() << 8) | Wire.read());
  ay = static_cast<int16_t>((Wire.read() << 8) | Wire.read());
  az = static_cast<int16_t>((Wire.read() << 8) | Wire.read());
  return true;
}

float leerMagnitudG() {
  int16_t rawX = 0, rawY = 0, rawZ = 0;
  if (!leerAceleracionRaw(rawX, rawY, rawZ)) {
    return -1.0f;
  }

  float axG = (static_cast<float>(rawX) / ACCEL_LSB_PER_G) - offsetAx;
  float ayG = (static_cast<float>(rawY) / ACCEL_LSB_PER_G) - offsetAy;
  float azG = (static_cast<float>(rawZ) / ACCEL_LSB_PER_G) - offsetAz;

  return sqrtf(axG * axG + ayG * ayG + azG * azG);
}

void calibrarReposo(uint16_t muestras = 100) {
  double sumX = 0.0, sumY = 0.0, sumZ = 0.0;
  uint16_t validas = 0;

  for (uint16_t i = 0; i < muestras; i++) {
    int16_t rx = 0, ry = 0, rz = 0;
    if (leerAceleracionRaw(rx, ry, rz)) {
      sumX += static_cast<float>(rx) / ACCEL_LSB_PER_G;
      sumY += static_cast<float>(ry) / ACCEL_LSB_PER_G;
      sumZ += static_cast<float>(rz) / ACCEL_LSB_PER_G;
      validas++;
    }
    delay(10);
  }

  if (validas > 0) {
    offsetAx = static_cast<float>(sumX / validas);
    offsetAy = static_cast<float>(sumY / validas);
    offsetAz = static_cast<float>(sumZ / validas) - 1.0f;
  }
}

bool botonCancelacionPresionado() {
  uint8_t lectura = digitalRead(PIN_BTN_CANCELAR);
  unsigned long ahora = millis();

  if (lectura != ultimoEstadoBtn) {
    ultimoCambioBtnMs = ahora;
    ultimoEstadoBtn = lectura;
  }

  if ((ahora - ultimoCambioBtnMs) >= DEBOUNCE_MS && lectura == LOW) {
    return true;
  }
  return false;
}

void cambiarEstado(EstadoCaida nuevoEstado, unsigned long ahora) {
  estadoActual = nuevoEstado;
  marcaEstadoMs = ahora;

  switch (estadoActual) {
    case EstadoCaida::MONITOREO:
      setIndicadores(false, true, false, false);
      Serial.println("[ESTADO] MONITOREO activo");
      break;

    case EstadoCaida::VERIFICANDO_QUIETUD:
      setIndicadores(false, false, true, false);
      Serial.println("[ESTADO] Impacto detectado -> VERIFICANDO_QUIETUD");
      break;

    case EstadoCaida::VENTANA_CANCELACION:
      setIndicadores(false, false, true, true);
      Serial.println("[ESTADO] Posible caída -> VENTANA_CANCELACION (presiona botón para cancelar)");
      break;

    case EstadoCaida::ALERTA_ACTIVA:
      setIndicadores(true, false, false, true);
      Serial.println("[ALERTA] Caída confirmada -> ALERTA_ACTIVA");
      break;
  }
}

// ===================== SETUP Y LOOP =====================
void setup() {
  Serial.begin(115200);
  delay(300);

  pinMode(PIN_BTN_CANCELAR, INPUT_PULLUP);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED_ROJO, OUTPUT);
  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_LED_AZUL, OUTPUT);

  setIndicadores(false, false, true, false);

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  if (!escribirRegistroMPU(REG_PWR_MGMT_1, 0x00) || !escribirRegistroMPU(REG_ACCEL_CONFIG, 0x10)) {
    Serial.println("[ERROR] No se pudo inicializar el MPU-6050. Revisa conexiones SDA/SCL.");
  } else {
    calibrarReposo();
    Serial.println("[INIT] MPU-6050 listo y calibrado.");
  }

  cambiarEstado(EstadoCaida::MONITOREO, millis());
}

void loop() {
  unsigned long ahora = millis();

  if (botonCancelacionPresionado()) {
    if (estadoActual == EstadoCaida::VENTANA_CANCELACION || estadoActual == EstadoCaida::ALERTA_ACTIVA) {
      Serial.println("[CANCELADO] Alerta cancelada por el usuario.");
      cambiarEstado(EstadoCaida::MONITOREO, ahora);
    }
  }

  if ((ahora - ultimoMuestreoMs) < SAMPLE_PERIOD_MS) {
    return;
  }
  ultimoMuestreoMs = ahora;

  float magG = leerMagnitudG();
  if (magG < 0.0f) {
    Serial.println("[WARN] Lectura I2C fallida en MPU-6050");
    return;
  }

  switch (estadoActual) {
    case EstadoCaida::MONITOREO:
      if (magG >= IMPACT_THRESHOLD_G) {
        Serial.printf("[IMPACTO] Magnitud: %.2f g\n", magG);
        cambiarEstado(EstadoCaida::VERIFICANDO_QUIETUD, ahora);
      }
      break;

    case EstadoCaida::VERIFICANDO_QUIETUD:
      if (magG > (QUIET_MAX_G + 0.6f)) {
        marcaEstadoMs = ahora;
      } else if ((ahora - marcaEstadoMs) >= QUIET_CHECK_MS) {
        if (magG >= QUIET_MIN_G && magG <= QUIET_MAX_G) {
          cambiarEstado(EstadoCaida::VENTANA_CANCELACION, ahora);
        } else {
          cambiarEstado(EstadoCaida::MONITOREO, ahora);
        }
      }
      break;

    case EstadoCaida::VENTANA_CANCELACION:
      if ((ahora - marcaEstadoMs) >= CANCEL_WINDOW_MS) {
        cambiarEstado(EstadoCaida::ALERTA_ACTIVA, ahora);
      }
      break;

    case EstadoCaida::ALERTA_ACTIVA:
      break;
  }
}
