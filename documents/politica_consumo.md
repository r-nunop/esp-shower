# Política de gestión de consumo

## Objetivo

La ducha pasa casi todo el tiempo en REPOSO, esperando una orden. En ese estado no hay nada encendido salvo la electrónica, así que es donde tiene sentido ahorrar. Durante una ducha el consumo lo marca el calentador (120 W), y lo que gaste el ESP32 es despreciable a su lado.

La política tiene una condición: **la placa tiene que poder responder en todo momento** a un `iniciar` o a un `startOTA` que llegue por RPC desde ThingsBoard, y a la pantalla táctil.

## Medidas

| Medida | REPOSO y ERROR | Fases activas |
|---|---|---|
| Wi-Fi en modem sleep (`WIFI_PS_MAX_MODEM`) | Sí | Sí |
| Telemetría | Cada 60 s, y al momento en cada cambio de estado | Cada `cadencia_ms` (se cambia con `setCadencia`) |
| Periodo de la máquina de estados | 1 s (ERROR: 100 ms), con despertar inmediato al llegar un comando | 100 ms |
| Frecuencia dinámica de la CPU (40–160 MHz) | Sí | Sí |
| Light sleep automático | Solo en REPOSO | No |

- **Modem sleep:** la radio duerme entre las balizas del router y se mantiene la conexión con ThingsBoard.
- **Telemetría más lenta en reposo:** cada envío enciende la radio. En REPOSO los datos casi no cambian, así que basta con uno por minuto. Los cambios de estado se envían al momento para que el panel no vaya con retraso.
- **Máquina de estados a 1 s en reposo:** no hay nada que controlar. La espera se hace sobre la cola de comandos, así que una orden se atiende al momento y no al cabo de un segundo.
- **Frecuencia dinámica y light sleep:** con la gestión de energía de ESP-IDF (`CONFIG_PM_ENABLE`), la CPU baja a 40 MHz cuando no tiene trabajo. En REPOSO, además, el chip entra solo en light sleep entre tareas. El light sleep se desactiva en las fases activas para no interferir con el control del calentador ni con los relés. Se puede quitar con `CONFIG_SHOWER_LIGHT_SLEEP` en menuconfig.
- **OTA:** durante la descarga se bloquea el light sleep (`ESP_PM_NO_LIGHT_SLEEP`) para que no vaya más lenta.
- **Sensor de turbidez:** va siempre alimentado, porque en la placa de extensión V1.0 los MOSFET del puerto B no están conectados. Solo se mide al final de FILTRADO.

## Por qué no deep sleep ni "Wi-Fi solo al transmitir"

1. **Hay que responder siempre.** Un RPC de ThingsBoard solo llega si la sesión MQTT está abierta. En deep sleep, o con la Wi-Fi apagada, cada despertar cuesta varios segundos (Wi-Fi, TLS y MQTT), y los RPC enviados mientras dormía se pierden.
2. **Seguridad.** En deep sleep los GPIO se reinician si no se fijan uno a uno. Los relés de la placa de extensión podrían cambiar de estado y habría que volver a configurar el MCP23017 en cada despertar.
3. **La pantalla táctil** también tiene que poder despertar el sistema.

El light sleep con modem sleep da la mayor parte del ahorro sin perder la conexión.

## Consumo estimado del ESP32

**Son estimaciones del datasheet del ESP32 y de la guía de bajo consumo de Espressif, no medidas.** No incluyen el resto de la placa (reguladores, LEDs, sensores, placa de extensión).

| Modo | Corriente del ESP32 |
|---|---|
| Wi-Fi transmitiendo | 160–260 mA (picos) |
| Modem sleep a 160 MHz | 27–44 mA |
| Modem sleep a 80 MHz | 20–31 mA |
| Light sleep (sin radio) | unos 0,8 mA |
| Light sleep automático con Wi-Fi conectada | pocos mA de media, según el DTIM del router |

Antes, en REPOSO el ESP32 estaba siempre en modem sleep a 160 MHz. Con esta política pasa la mayor parte del tiempo en light sleep, así que el consumo del ESP32 en reposo debería bajar en torno a un orden de magnitud.

## Balance de potencia a 12 V

| Carga | Tensión | Corriente | Potencia | Notas |
|---|---|---|---|---|
| Calentador | 12 V | ≈10 A | 120 W | Con fuente propia de 12 V y 15 A. |
| Bobina del relé SRD-12VDC-SL-C | 12 V | 30 mA | 0,36 W | Datasheet de Songle. |
| Bomba | 12 V | 0,25 A | 3 W | |
| Válvula | 12 V | ≤0,17 A | ≤2 W | Solo unos segundos al abrir o cerrar. |
| Relés HFD4/5 de la extensión | 5 V | ≈28 mA cada uno | ≈0,14 W cada uno | Por confirmar. |
| Relé Gravity | 5 V | ≈72 mA | ≈0,36 W | Por confirmar. |
| Sensor de turbidez SEN0189 | 5 V | ≤40 mA | ≤0,2 W | Wiki de DFRobot. |
| Sensor de nivel SEN0204 | 5 V | 5 mA | 0,025 W | Wiki de DFRobot. |
| Pantalla | 3,3 V | Por medir | Por medir | |

- El calentador es alrededor del 96 % de la potencia de las cargas de 12 V: 120 W de unos 125 W. El adaptador de 12 V auxiliar (bobina, bomba y válvula) carga menos de 0,5 A.
- **Energía para calentar el agua**: E = 4186 J/(kg·°C) × litros × ΔT. Subir 1 L de 20 a 38 °C cuesta 75,3 kJ ≈ 20,9 Wh, unos 10,5 min a 120 W sin pérdidas. Con `TIMEOUT_PRECALENT_MS` (25 min) caben como máximo unos 2,4 L. Desde una batería de 12 V, 25 min a 120 W son 50 Wh ≈ 4,2 Ah.

### Cómo medirlo

Con un multímetro en serie con la entrada de 12 V y con el USB, en estas situaciones:

- REPOSO con light sleep desactivado (`CONFIG_SHOWER_LIGHT_SLEEP` en menuconfig).
- REPOSO con light sleep activado.
- PRECALENTAMIENTO.
- DUCHA.

## Medidas reales

Pendiente de medir con la placa (issue #5).

| Situación | Corriente de la placa |
|---|---|
| REPOSO, light sleep desactivado | — |
| REPOSO, light sleep activado | — |

## Pantalla

La pantalla va por SPI y se dibuja con LVGL, que tiene una tarea y un temporizador propios. [pantalla.c](../main/pantalla/pantalla.c) lo gestiona así:

1. **Bloqueo del light sleep** (`ESP_PM_NO_LIGHT_SLEEP`) mientras la pantalla está encendida: fuera de REPOSO siempre, y en REPOSO durante el primer minuto tras el último toque.
2. **Apagado en REPOSO**: pasado ese minuto se apaga la retroiluminación, se para LVGL (`lvgl_port_stop`) y se suelta el bloqueo.
3. **Despertar por la táctil**: la línea T_IRQ del XPT2046 (IO13) baja al tocar. Está configurada como fuente de despertar del light sleep (`gpio_wakeup_enable`) y con una interrupción que avisa a la pantalla. Ese primer toque solo enciende la pantalla.
