# Equipo-4-Embebidos

# Detector Personal de Caídas 

**Instituto Politécnico Nacional**  
**Escuela Superior de Cómputo (ESCOM)**  
**Ingeniería en Inteligencia Artificial**  
*Materia:* Aplicaciones de IA en Sistemas Embebidos (Grupo 7BM1)  
*Profesor:* Rodrigo Ojeda Santillán  

---

##  Integrantes — Equipo 4

* **Izquierda Garnica Lizett** — Boleta: `2024630308`
* **Salceda Solórzano Norma Angélica** — Boleta: `2024630566`
* **Sánchez Cornejo Gael Antonio** — Boleta: `2023630660`

---

##  Descripción del Proyecto

El proyecto consiste en el diseño e implementación de un dispositivo físico embebido tipo *wearable* capaz de monitorear la orientación y aceleración corporal en tiempo real, ejecutando un modelo de aprendizaje automático directamente en el microcontrolador (inferencia en el borde / TinyML) para detectar caídas accidentales.

### Problemática que resuelve
Las caídas no detectadas en personas de la tercera edad y las afecciones asociadas a una mala postura representan un grave riesgo para la salud física y la calidad de vida. La ausencia de sistemas locales de monitoreo continuo en tiempo real retrasa la intervención médica oportuna, provocando lesiones severas, secuelas crónicas o complicaciones críticas. Este sistema alerta de forma local e inmediata ante impactos o pérdidas de verticalidad abruptas, facilitando la pronta asistencia.

### Usuarios objetivo
* Adultos mayores que viven solos y requieren auxilio rápido ante accidentes.
* Personas con movilidad reducida o antecedentes de desvanecimientos.
* Pacientes en programas de rehabilitación motriz y corrección postural.
* Trabajadores en áreas operativas y tareas de alto riesgo.

---

##  Arquitectura de Hardware y Presupuesto

El diseño se basa en componentes de bajo costo verificados eléctricamente antes de su energización:

| Componente | Función Principal | Costo Estimado (MXN) |
| :--- | :--- | :--- |
| **ESP32** (NodeMCU-32S / DevKit) | Microcontrolador principal; procesamiento continuo del flujo de datos e inferencia del modelo en el borde | \$160.00 |
| **MPU-6050** (IMU de 6 DoF) | Sensor inercial; mide aceleración tridimensional (\\(a_x, a_y, a_z\\)) y velocidad angular (\\(\omega_x, \omega_y, \omega_z\\)) | \$70.00 |
| **Buzzer Activo de 5V** | Actuador acústico para emisión de alarma sonora local inmediata tras impacto | \$20.00 |
| **LED RGB** | Señalización óptica del estado del sistema (normal, advertencia postural, alarma de caída) | \$5.00 |
| **Módulo TP4056** | Gestión y protección de carga para batería Li-Po/Li-Ion de alimentación portátil | ~\$25.00 |
| **Total Estimado** | | **\$280.00 MXN** |

```mermaid
flowchart LR
    subgraph Alimentacion [Alimentación y Batería]
        TP["Módulo TP4056"] -->|"OUT+ / 5V"| ESP_VIN["ESP32: VIN / 5V"]
        TP -->|"OUT- / GND"| ESP_GND1["ESP32: GND"]
    end
    
    subgraph Sensor [Sensor IMU I2C]
        ESP_3V3["ESP32: 3V3"] -->|"3.3V"| MPU_VCC["MPU-6050: VCC"]
        ESP_GND2["ESP32: GND"] -->|"GND"| MPU_GND["MPU-6050: GND"]
        ESP_D21["ESP32: GPIO 21"] <-->|"SDA"| MPU_SDA["MPU-6050: SDA"]
        ESP_D22["ESP32: GPIO 22"] <-->|"SCL"| MPU_SCL["MPU-6050: SCL"]
    end
    
    subgraph Alertas [Actuadores y Señalización]
        ESP_D18["ESP32: GPIO 18"] -->|"Señal"| BUZZ["Buzzer Activo (+)"]
        ESP_GND3["ESP32: GND"] --- BUZZ_GND["Buzzer (-)"]
        ESP_D25["ESP32: GPIO 25"] -->|"220 Ω"| LED_R["LED RGB: Rojo"]
        ESP_D26["ESP32: GPIO 26"] -->|"220 Ω"| LED_G["LED RGB: Verde"]
        ESP_D27["ESP32: GPIO 27"] -->|"220 Ω"| LED_B["LED RGB: Azul"]
        ESP_GND4["ESP32: GND"] --- LED_CAT["Cátodo Común"]
    end
```

---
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

## Prácticas

* [Práctica 1: Plataforma y medición](https://github.com/Nsalceda12/Equipo-4-Embebidos/blob/main/pr%C3%A1cticas/p01-plataforma/README.md)

## Créditos

El firmware del proyecto (`proyecto/`) parte de código abierto de terceros:

* **[arielslai/ESP32-Fall-Detector](https://github.com/arielslai/ESP32-Fall-Detector)** (Licencia MIT): base del firmware de detección (pico de aceleración, verificación de quietud y ventana de cancelación).
* **[Strix007/esp32_fall-detector](https://github.com/Strix007/esp32_fall-detector)** (Licencia GPL-3.0): referencia para la calibración del MPU-6050 y la transmisión de datos por WebSocket.

Los archivos originales se conservan sin modificar en `proyecto/referencias/`.
