#include <Wire.h>
#include <math.h>

#define MPU_ADDR 0x68

// ---------- Pines (ajusta si cambias algún cable en Wokwi) ----------
const int PIN_SDA    = 21;
const int PIN_SCL    = 22;
const int PIN_BUZZER = 25;
const int PIN_LED    = 26;   // LED indicador (o ajusta a tu pin/LED RGB)
const int PIN_BOTON  = 27;   // Botón opcional con INPUT_PULLUP (conectar a GND)

// ---------- Umbrales (en g y grados/s) ----------
const float IMPACT_THRESHOLD       = 2.2;   // Magnitud de aceleración para detectar impacto
const float MIN_ORIENTATION_CHANGE = 40.0;  // Cambio mínimo de inclinación (grados)
const float MAX_STABLE_GYRO        = 35.0;  // Máxima velocidad angular para considerar quietud

const unsigned long IMPACT_WAIT     = 800;   // Espera tras el impacto antes de evaluar postura
const unsigned long STABILITY_TIME  = 1200;  // Tiempo quieto e inclinado para confirmar caída
const unsigned long FALL_TIMEOUT    = 6000;  // Tiempo máximo para confirmar o descartar
const unsigned long ALERT_DURATION  = 8000;  // Duración de la alarma antes de reiniciar

// ---------- Estados ----------
enum Estado {
  NORMAL,
  EVALUANDO,
  ALERTA
};

Estado estado = NORMAL;

// ---------- Variables de sensores y orientación ----------
float ax = 0, ay = 0, az = 1;
float gx = 0, gy = 0, gz = 0;

float baseX = 0, baseY = 0, baseZ = 1;
float refX  = 0, refY  = 0, refZ  = 1;

bool baselineReady = false;
unsigned long impactTime = 0;
unsigned long stableStartTime = 0;
unsigned long alertStartTime = 0;

// ---------- Funciones auxiliares ----------
int16_t readWord() {
  int16_t val = (int16_t)(Wire.read() << 8);
  val |= Wire.read();
  return val;
}

bool readMPU() {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;

  if (Wire.requestFrom((uint8_t)MPU_ADDR, (uint8_t)14, (uint8_t)true) != 14) return false;

  // Rango +/- 8g -> 4096 LSB/g
  ax = readWord() / 4096.0f;
  ay = readWord() / 4096.0f;
  az = readWord() / 4096.0f;

  readWord(); // Temperatura (se descarta)

  // Rango +/- 500 °/s -> 65.5 LSB/(°/s)
  gx = readWord() / 65.5f;
  gy = readWord() / 65.5f;
  gz = readWord() / 65.5f;

  return true;
}

float calcAngleDeg(float x1, float y1, float z1, float x2, float y2, float z2, float mag2) {
  if (mag2 < 0.01f) return 0.0f;
  float dot = (x1 * (x2 / mag2)) + (y1 * (y2 / mag2)) + (z1 * (z2 / mag2));
  dot = constrain(dot, -1.0f, 1.0f);
  return acos(dot) * 180.0f / PI;
}

void actualizarReferenciaBase(float acc, float gyro) {
  // Actualiza suavemente cuando está cerca de 1g y con poco giro
  if (acc > 0.80f && acc < 1.20f && gyro < 20.0f) {
    float nx = ax / acc;
    float ny = ay / acc;
    float nz = az / acc;

    if (!baselineReady) {
      baseX = nx;
      baseY = ny;
      baseZ = nz;
      baselineReady = true;
    } else {
      baseX = 0.95f * baseX + 0.05f * nx;
      baseY = 0.95f * baseY + 0.05f * ny;
      baseZ = 0.95f * baseZ + 0.05f * nz;

      float norm = sqrt(baseX * baseX + baseY * baseY + baseZ * baseZ);
      if (norm > 0.001f) {
        baseX /= norm;
        baseY /= norm;
        baseZ /= norm;
      }
    }
  }
}

void resetearSistema(const char* motivo) {
  estado = NORMAL;
  stableStartTime = 0;
  digitalWrite(PIN_BUZZER, LOW);
  digitalWrite(PIN_LED, LOW);
  Serial.print(">> Estado NORMAL (");
  Serial.print(motivo);
  Serial.println(")");
}

// ---------- Setup ----------
void setup() {
  Serial.begin(115200);
  Wire.begin(PIN_SDA, PIN_SCL);

  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BOTON, INPUT_PULLUP);

  digitalWrite(PIN_BUZZER, LOW);
  digitalWrite(PIN_LED, LOW);

  Serial.println("=== DETECTOR DE CAIDAS (ESP32 + MPU6050) ===");

  // Despertar MPU6050
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B);
  Wire.write(0x00);
  if (Wire.endTransmission() != 0) {
    Serial.println("ERROR: No se detecta el MPU6050 en 0x68. Revisa SDA/SCL/VCC/GND.");
    while (true) {
      digitalWrite(PIN_LED, !digitalRead(PIN_LED));
      delay(250);
    }
  }

  // Acelerómetro +/- 8g (0x10)
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x1C);
  Wire.write(0x10);
  Wire.endTransmission();

  // Giroscopio +/- 500 °/s (0x08)
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x1B);
  Wire.write(0x08);
  Wire.endTransmission();

  Serial.println("MPU6050 listo. Monitoreando...");
}

// ---------- Loop ----------
void loop() {
  // Botón opcional para cancelar alerta o volver a normal
  if (digitalRead(PIN_BOTON) == LOW) {
    delay(50);
    if (digitalRead(PIN_BOTON) == LOW) {
      resetearSistema("boton presionado");
      while (digitalRead(PIN_BOTON) == LOW) delay(10);
    }
  }

  if (!readMPU()) {
    Serial.println("Error de lectura I2C del MPU6050");
    delay(100);
    return;
  }

  unsigned long now = millis();
  float acc  = sqrt(ax * ax + ay * ay + az * az);
  float gyro = sqrt(gx * gx + gy * gy + gz * gz);

  if (estado == NORMAL) {
    actualizarReferenciaBase(acc, gyro);

    // Si aún no había referencia y hay un impacto fuerte, usa vector actual como referencia
    if (acc >= IMPACT_THRESHOLD) {
      if (!baselineReady && acc > 0.01f) {
        baseX = ax / acc;
        baseY = ay / acc;
        baseZ = az / acc;
        baselineReady = true;
      }

      refX = baseX;
      refY = baseY;
      refZ = baseZ;
      impactTime = now;
      stableStartTime = 0;
      estado = EVALUANDO;

      Serial.println();
      Serial.print("!!! IMPACTO DETECTADO (acc=");
      Serial.print(acc, 2);
      Serial.println(" g) -> Evaluando...");
    }

    digitalWrite(PIN_LED, LOW);
    digitalWrite(PIN_BUZZER, LOW);
  }
  else if (estado == EVALUANDO) {
    digitalWrite(PIN_LED, (now / 200) % 2 == 0);
    digitalWrite(PIN_BUZZER, LOW);

    if (now - impactTime >= IMPACT_WAIT) {
      float angle = calcAngleDeg(refX, refY, refZ, ax, ay, az, acc);
      bool quieto = (acc >= 0.75f && acc <= 1.25f) && (gyro < MAX_STABLE_GYRO);
      bool inclinado = (angle >= MIN_ORIENTATION_CHANGE);

      if (quieto && inclinado) {
        if (stableStartTime == 0) {
          stableStartTime = now;
        }
        if (now - stableStartTime >= STABILITY_TIME) {
          estado = ALERTA;
          alertStartTime = now;
          Serial.println();
          Serial.println("====================================");
          Serial.println("   ALERTA: POSIBLE CAIDA CONFIRMADA");
          Serial.println("====================================");
        }
      } else {
        stableStartTime = 0;
      }
    }

    if (estado == EVALUANDO && (now - impactTime >= FALL_TIMEOUT)) {
      resetearSistema("sin cambio de orientacion o sin quietud");
    }
  }
  else if (estado == ALERTA) {
    bool sonar = (now / 250) % 2 == 0;
    digitalWrite(PIN_LED, sonar);
    digitalWrite(PIN_BUZZER, sonar);

    if (now - alertStartTime >= ALERT_DURATION) {
      resetearSistema("fin de alerta");
    }
  }

  // Salida periódica para depuración
  static unsigned long lastLog = 0;
  if (now - lastLog >= 300) {
    lastLog = now;
    float ang = baselineReady ? calcAngleDeg(baseX, baseY, baseZ, ax, ay, az, acc) : 0.0f;
    Serial.print("Estado: ");
    Serial.print(estado == NORMAL ? "NORMAL" : (estado == EVALUANDO ? "EVALUANDO" : "ALERTA"));
    Serial.print(" | Acc: ");
    Serial.print(acc, 2);
    Serial.print("g | Gyro: ");
    Serial.print(gyro, 1);
    Serial.print("°/s | Ang: ");
    Serial.print(ang, 1);
    Serial.println("°");
  }

  delay(20);
}