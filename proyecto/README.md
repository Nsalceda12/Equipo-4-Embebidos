# Proyecto · Detector de caídas con ESP32 y MPU-6050

## 1. Integrantes y roles

| Integrante | Actividades |
| :--- | :--- |
| Izquierdo Garnica Lizett | Diseño del circuito, cableado del bus I2C y perifericos, calibración inicial del MPU-6050, pruebas físicas y captura de evidencias. |
| Salceda Solórzano Norma Angélica | Desarrollo del firmware en ESP32 (`detector_caidas.ino`), implementación de la máquina de estados no bloqueante con `millis()`, depuración serie y control de versiones. |
| Sánchez Cornejo Gael Antonio | Definición de umbrales y ventanas de tiempo, pruebas de escenarios de caída/movimiento, registro de datos en `proyecto/datos/` y revisión de documentación. |
| Todo el equipo | Pruebas integrales del prototipo, análisis comparativo frente a los códigos de referencia, revisión del README y actualización de la bitácora. |

## 2. Objetivo

Diseñar, implementar y validar un sistema embebido basado en microcontrolador ESP32 y sensor inercial MPU-6050 capaz de detectar eventos compatibles con una caída mediante muestreo periódico no bloqueante, verificar la quietud posterior al impacto para discriminar movimientos bruscos cotidianos, ofrecer una ventana de cancelación manual ante falsas alarmas y activar una alerta local clara.

## 3. Plataforma y conexiones

- **Microcontrolador:** ESP32 (programado con Arduino-ESP32 / ESP-IDF).
- **Sensor inercial:** MPU-6050 (acelerómetro y giroscopio de 3 ejes, dirección I2C `0x68`), conectado mediante `SDA`, `SCL`, `VCC` y `GND`.
- **Entradas y salidas de usuario:** botón de cancelación configurado con resistencia pull-up interna (`INPUT_PULLUP`), indicadores luminosos (LEDs) y señal acústica (buzzer).
- **Referencias clonadas en el repositorio:**
  - `proyecto/referencias/arielslai/Fall_Detector/Fall_Detector.ino` (lógica de detección de caída por impacto, verificación de reposo y cancelación).
  - `proyecto/referencias/arielslai/Messaging_System/Messaging_System.ino` (módulo de mensajería/notificación de referencia).
  - `proyecto/referencias/arielslai/LICENSE` (aviso de licencia MIT original).
  - `proyecto/referencias/strix007/stream_websocket.ino` (copia de `liveFallDetector.py` conservada como referencia de transmisión en tiempo real / WebSocket).
  - `proyecto/referencias/strix007/README.org` (documentación de referencia sobre calibración del MPU-6050 y flujo de datos).

## 4. Desarrollo, decisiones y problemas

### Desarrollo

Para estructurar el proyecto con orden y trazabilidad, primero se crearon las carpetas `proyecto/firmware/detector_caidas/`, `proyecto/referencias/`, `proyecto/datos/` y `proyecto/evidencias/`. En `proyecto/referencias/` se respaldaron los archivos originales de los dos repositorios de referencia (`arielslai/ESP32-Fall-Detector` y `Strix007/esp32_fall-detector`) junto con la licencia MIT de `arielslai`.

A partir del análisis conceptual de ambos repositorios, se escribió desde cero el sketch `proyecto/firmware/detector_caidas/detector_caidas.ino`. El programa inicializa la comunicación I2C con el MPU-6050, configura el rango de aceleración, realiza una calibración de reposo al arranque para estimar sesgos en los ejes y ejecuta un lazo principal no bloqueante basado en `millis()`. Cuando la magnitud de aceleración supera el umbral de impacto, el sistema transita a la verificación de quietud, luego a una ventana de cancelación mediante botón y, si no se cancela a tiempo, activa el estado de alerta.

### Decisiones

- **Firmware propio desde cero:** Se redactó `detector_caidas.ino` de forma independiente en lugar de editar los archivos de terceros, dejando intactos los originales y la licencia MIT en `proyecto/referencias/` para mantener transparencia académica y cumplimiento legal.
- **Arquitectura no bloqueante con `millis()`:** En lugar de detener la CPU con esperas largas (`delay()`) durante la verificación de quietud o la ventana de cancelación, se comparan marcas de tiempo (`unsigned long`) para seguir leyendo el sensor y respondiendo al botón de cancelación sin bloqueos.
- **Separación en cuatro estados (`MONITOREO`, `VERIFICANDO_QUIETUD`, `VENTANA_CANCELACION`, `ALERTA_ACTIVA`):** Dividir el proceso en etapas reduce falsos disparos causados por golpes aislados o movimientos rápidos que no terminan en reposo prolongado.
- **Respaldo de archivos de referencia y datos:** Conservar `Fall_Detector.ino`, `Messaging_System.ino`, `stream_websocket.ino` y `README.org` dentro de `proyecto/referencias/` permite consultar de dónde provienen las ideas base sin mezclarlas con el código propio del equipo.

### Problemas encontrados

- **Diferencia entre impacto momentáneo y caída real:** Un movimiento rápido o un golpe seco sobre el soporte puede generar un pico de aceleración alto sin que exista una caída sostenida; por ello fue necesario exigir un lapso de quietud posterior antes de abrir la ventana de cancelación.
- **Rebotes mecánicos en el botón de cancelación:** Al pulsar el botón durante la ventana de cancelación o alerta, el contacto físico puede generar lecturas transitorias múltiples, lo que se atendió mediante antirrebote por tiempo (`DEBOUNCE_MS`).
- **Pendiente de captura física completa:** Aún falta volcar en `proyecto/datos/` los registros seriados de todas las corridas experimentales y en `proyecto/evidencias/` más registros de pruebas.

## 5. Resultados

| Escenario / Prueba | Parámetro o referencia | Comportamiento observado / esperado | Estado |
| :--- | :--- | :--- | :--- |
| Inicio y calibración del sensor | Bus I2C `0x68` + promedio de muestras en reposo | Inicializa el MPU-6050, calcula offsets iniciales y entra en `MONITOREO`. | Implementado en firmware |
| Movimiento normal / caminata | Magnitud `< 2.6 g` | Se mantiene en `MONITOREO` sin activar quietud ni alerta. | Implementado en firmware |
| Pico de impacto + quietud | `>= 2.6 g` seguido de `1500 ms` de quietud (`0.75 g` – `1.25 g`) | Avanza a `VERIFICANDO_QUIETUD` y posteriormente a `VENTANA_CANCELACION`. | Implementado en firmware |
| Cancelación por usuario | Botón presionado durante ventana o alerta | Cancela el evento y devuelve el sistema a `MONITOREO`. | Implementado en firmware |
| Expiración de ventana de cancelación | `10000 ms` sin cancelación | Entra en `ALERTA_ACTIVA` manteniendo señal visual y sonora. | Implementado en firmware |
| Referencia de detección base | `proyecto/referencias/arielslai/Fall_Detector/Fall_Detector.ino` | Sirvió como referencia de flujo de detección y cancelación. | Respaldado en `proyecto/referencias/` |
| Referencia de mensajería y streaming | `Messaging_System.ino`, `stream_websocket.ino` y `README.org` | Conservados como referencia de notificaciones, calibración y flujo de datos. | Respaldado en `proyecto/referencias/` |

## 6. Evidencias

## Fotografías y capturas

* [Diagrama en Protoboard](https://github.com/Nsalceda12/Equipo-4-Embebidos/blob/main/proyecto/evidencias/Protoboard.png)
* [Montaje físico con ESP32](https://github.com/Nsalceda12/Equipo-4-Embebidos/blob/main/proyecto/evidencias/ESP32.png)
* [Evidencia 1](https://github.com/Nsalceda12/Equipo-4-Embebidos/blob/main/proyecto/evidencias/1.png)
* [Evidencia 2](https://github.com/Nsalceda12/Equipo-4-Embebidos/blob/main/proyecto/evidencias/2.jpeg)
* [Evidencia 3](https://github.com/Nsalceda12/Equipo-4-Embebidos/blob/main/proyecto/evidencias/3.jpeg)
* [Evidencia 4](https://github.com/Nsalceda12/Equipo-4-Embebidos/blob/main/proyecto/evidencias/4.jpeg)

## Videos

* [Demostración del Detector Personal de Caídas](https://github.com/Nsalceda12/Equipo-4-Embebidos/blob/main/proyecto/evidencias/Video.txt)

## Documentación

* [Propuesta: Detector de caídas - Equipo 4](https://github.com/Nsalceda12/Equipo-4-Embebidos/blob/main/proyecto/Documentaci%C3%B3n/Documentacion_Detector_Caidas_Equipo4.pdf)

* [Documentación](https://github.com/Nsalceda12/Equipo-4-Embebidos/blob/main/proyecto/Documentaci%C3%B3n/Documentacion_Detector_Caidas_Equipo4.pdf)

- **Evidencias visuales del montaje y pruebas:** `proyecto/evidencias/device.jpg`, `proyecto/evidencias/log.png`, `proyecto/evidencias/prueba.png`, `proyecto/evidencias/arduino.png` y `proyecto/evidencias/ESP32.png`.
- **Archivos de referencia de `arielslai/ESP32-Fall-Detector`:**
  - `proyecto/referencias/arielslai/Fall_Detector/Fall_Detector.ino`
  - `proyecto/referencias/arielslai/Messaging_System/Messaging_System.ino`
  - `proyecto/referencias/arielslai/LICENSE`
- **Archivos de referencia de `Strix007/esp32_fall-detector`:**
  - `proyecto/referencias/strix007/stream_websocket.ino`
  - `proyecto/referencias/strix007/README.org`
- **Registros de ejecución y mediciones del equipo:** `proyecto/datos/` (carpeta preparada para bitácoras y capturas del monitor serie).

## 7. Conclusiones individuales

- **Lizett:** Trabajar con el sensor MPU-6050 y el ESP32 me permitió ver cómo la orientación, la estabilidad del cableado I2C y la calibración en reposo influyen directamente en la confiabilidad de las lecturas inerciales. Organizar las evidencias y respaldar los archivos de referencia en `proyecto/referencias/` facilita verificar el origen de cada parte del trabajo y preparar pruebas físicas (no se hicieron)
- **Norma Angélica:** Escribir el sketch `detector_caidas.ino` desde cero con una máquina de estados y temporización basada en `millis()` me ayudó a evitar bloqueos durante las esperas de quietud y cancelación. Además, mantener la licencia MIT y los créditos de los repositorios de referencia mientras el firmware principal es código propio deja el repositorio claro, ordenado y fácil de auditar.
- **Gael Antonio:** Comparar el comportamiento esperado ante movimientos cotidianos frente a eventos de impacto con reposo posterior evidenció la importancia de combinar umbrales de aceleración con ventanas temporales y cancelación manual para reducir falsas alarmas. Contar con las carpetas `proyecto/datos/` y `proyecto/evidencias/` sienta la base para documentar de forma cuantitativa las futuras pruebas del prototipo.

## 8. Uso de IA

Se empleó asistencia de inteligencia artificial para redactar y ampliar la documentación del proyecto siguiendo el formato de las prácticas del curso, estructurar la máquina de estados del firmware y organizar los comandos de Git. Todo el contenido y el código fueron revisados y validados por el equipo antes de integrarse al repositorio.

## 9. Referencias

- **arielslai/ESP32-Fall-Detector** (Licencia MIT): [https://github.com/arielslai/ESP32-Fall-Detector](https://github.com/arielslai/ESP32-Fall-Detector) — Archivos conservados en `proyecto/referencias/arielslai/` (`Fall_Detector.ino`, `Messaging_System.ino`, `LICENSE`).
- **Strix007/esp32_fall-detector** (Licencia GPL-3.0): [https://github.com/Strix007/esp32_fall-detector](https://github.com/Strix007/esp32_fall-detector) — Archivos conservados en `proyecto/referencias/strix007/` (`stream_websocket.ino`, `README.org`).
- **Documentación oficial de ESP32 / Arduino-ESP32 e InvenSense MPU-6050**.
