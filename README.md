# S-PockShower

Ducha portátil con control por IoT. Proyecto de la asignatura Sistemas Basados en Computador (UPM), grupo CIM41-M14.

El firmware corre en un ESP32 con ESP-IDF y FreeRTOS. Calienta el agua de un depósito, la manda a la ducha a través de una válvula y, al terminar, mide la turbidez del agua usada para saber si el filtro está saturado. Se maneja desde una pantalla táctil y desde ThingsBoard por MQTT, y se actualiza por OTA desde las Releases de este repositorio.

## Funcionamiento

El agua va del depósito 1 (con el calentador, el sensor de temperatura y la bomba) a la válvula, de ahí a la bandeja de la ducha y, por gravedad, al depósito 2, donde está el sensor de turbidez. El depósito 1 se llena a mano.

La lógica es una máquina de estados ([maquina_estados.c](main/control/maquina_estados.c)):

```mermaid
stateDiagram-v2
    [*] --> REPOSO
    REPOSO --> LLENADO: iniciar, nivel bajo
    REPOSO --> PRECALENTAMIENTO: iniciar, nivel OK
    LLENADO --> PRECALENTAMIENTO: nivel OK
    LLENADO --> REPOSO: detener
    LLENADO --> ERROR: 120 s sin nivel
    PRECALENTAMIENTO --> DUCHA: temperatura objetivo
    PRECALENTAMIENTO --> REPOSO: detener
    PRECALENTAMIENTO --> ERROR: 25 min sin llegar
    DUCHA --> FILTRADO: detener, sin nivel o 10 min
    FILTRADO --> REPOSO: 30 s
    ERROR --> REPOSO: reset
```

Desde cualquier estado se pasa a ERROR si salta una condición de seguridad ([seguridad.c](main/control/seguridad.c)) o si falla la placa de extensión.

| `estado` | Estado | Qué hace |
|---|---|---|
| 0 | REPOSO | Todo apagado, esperando `iniciar`. El ESP32 entra en light sleep. |
| 1 | LLENADO | Espera a que se llene el depósito a mano. Todo apagado. Máximo 120 s. |
| 2 | PRECALENTAMIENTO | Calienta hasta la temperatura objetivo con la válvula cerrada y la bomba parada. Máximo 25 min. |
| 3 | DUCHA | Abre la válvula y, cuando ha terminado de abrir (`VALVULA_T_APERTURA_MS`), enciende la bomba. El calentador mantiene la temperatura con 1 °C de histéresis. Máximo 10 min. |
| 4 | FILTRADO | Cierra la válvula, para la bomba, espera 30 s y mide la turbidez para decidir si el filtro está saturado. |
| 5 | ERROR | Todo apagado hasta recibir `reset`. |

| `error` | Código | Causa |
|---|---|---|
| 0 | `ERR_NINGUNO` | Sin error. |
| 1 | `ERR_TIMEOUT_LLENADO` | El depósito no se llenó en 120 s. |
| 2 | `ERR_TIMEOUT_PRECALENT` | No llegó a la temperatura objetivo en 25 min. |
| 3 | `ERR_NIVEL_BAJO` | Falta agua durante el precalentamiento. |
| 4 | `ERR_SOBRETEMP` | La temperatura llegó a 55 °C. |
| 5 | `ERR_SENSOR_TEMP` | Más de 5 s seguidos sin lectura de temperatura mientras se calienta. |
| 6 | `ERR_ACTUADORES` | No responde la placa de extensión. |

## Hardware

La placa original, la STEMinds Eduponics Mini, se averió (regulador de 3,3 V en cortocircuito). El montaje actual usa un **ESP32 DevKit** conectado por cables a la placa de extensión de STEMinds.

### Componentes

- **ESP32 DevKit** (ESP32-WROOM-32D, USB por CP2102).
- **Placa de extensión STEMinds**, conectada al DevKit por su conector J5:
  - **MCP23017** (0x27, en algunos lotes 0x20): relés de 12 V en GPA0–GPA3, buzzer en GPA4, salida del relé de la válvula en GPA5. En la V1.0 los pines GPB0–GPB7 no están conectados, así que los sensores analógicos van siempre alimentados.
  - **ADS1115** (0x48): 4 entradas analógicas de 16 bits.
- **Bomba** de 12 V sumergible, en el relé 1. No puede funcionar en seco.
- **Válvula motorizada** de 12 V, conmutada por un relé Gravity DFR0017 en GPA5.
- **Calentador** de inmersión de 12 V y 120 W (unos 10 A). Lo conmuta un módulo de relé de 10 A con bobina de 12 V (SRD-12VDC-SL-C, 10 A a 30 V DC), activado por el relé 2 de la extensión (GPA1). Los relés de la extensión no aguantan 10 A.
- **Sensor de nivel** DFRobot SEN0204, sin contacto.
- **Sensor de turbidez** DFRobot SEN0189. Da hasta unos 4,5 V y va al ADS1115 sin divisor (rango de ±6,144 V).
- **Sensor de temperatura** DS18B20 (OneWire).
- **Pantalla** TFT de 3,5" y 320×480 por SPI, con controlador ILI9488 y táctil resistiva XPT2046 (módulo tipo MSP3520). Va a 3,3 V.
- **Buzzer** en GPA4.

### Alimentación

- **Adaptador de 12 V**: al pin DC_12V del conector J5 de la extensión. Lo usan los relés, la bomba, la válvula y la bobina del módulo de relé de 10 A.
- **5 V**: del USB del DevKit (cargador de 5 V y 2 A), por su pin 5V al pin VCC5V de J5. Alimenta la extensión y los sensores de 5 V.
- **3,3 V**: del regulador del DevKit, al pin +3V3 de J5 y a la pantalla.
- **Fuente independiente de 12 V y 15 A**: solo el calentador, protegido por el fusible de su clavija de mechero.

Todas las masas van unidas.

### Conexiones

Diagrama de conexiones entre módulos. **No es el esquema eléctrico.**

```mermaid
flowchart LR
    F1["Adaptador 12 V"] --> EXT
    USB["Cargador USB 5 V"] --> DEV["ESP32 DevKit"]
    DEV -- "5V, 3V3, GND, I2C IO32/IO33 (J5)" --> EXT["Placa de extensión: MCP23017 + ADS1115"]
    F2["Fuente 12 V"] --> FUS["Clavija con fusible"] --> R10["Relé 10 A"] --> CAL["Calentador 120 W"]
    EXT -- "relé 1 (GPA0)" --> BOMBA["Bomba 12 V"]
    EXT -- "relé 2 (GPA1)" --> R10
    EXT -- "GPA5" --> RG["Relé Gravity"] --> VAL["Válvula motorizada"]
    EXT -- "GPA4" --> BUZ["Buzzer"]
    EXT -- "AIN0" --> TURB["Sensor de turbidez SEN0189"]
    DEV -- "IO21 (divisor)" --> NIVEL["Sensor de nivel SEN0204"]
    DEV -- "OneWire IO19" --> TEMP["DS18B20"]
    DEV -- "SPI IO18/IO23/IO27" --> PANT["Pantalla ILI9488 + táctil XPT2046"]
```

### Pines

Tal como están en [config.h](main/config.h):

| Señal | Pin | Notas |
|---|---|---|
| I2C de la extensión | IO32 (SDA), IO33 (SCL) | Por el conector J5. |
| Sensor de nivel | IO21 | El sensor da 5 V: va con un divisor de 10 kΩ (lado sensor) y 20 kΩ (a GND). `NIVEL_VALOR_CON_AGUA` por comprobar. |
| DS18B20 | IO19 | Resistencia de 4,7 kΩ entre datos y 3,3 V. |
| Pantalla (ILI9488) | IO18 SCK, IO23 SDI, IO5 CS, IO4 DC, IO22 RESET, IO25 LED | SPI a 20 MHz. El SDO de la pantalla no se conecta. |
| Táctil (XPT2046) | IO18 T_CLK, IO23 T_DIN, IO27 T_DO, IO26 T_CS, IO13 T_IRQ | Mismo bus SPI que la pantalla, a 1 MHz. |
| Bomba | MCP23017 GPA0 (relé 1) | |
| Calentador | MCP23017 GPA1 (relé 2) | Activa la bobina del módulo de relé de 10 A (SRD-12VDC-SL-C). |
| Bomba de la bandeja | MCP23017 GPA2 (relé 3) | Opcional, desactivada con `USAR_BOMBA_BANDEJA 0`: la bandeja vacía por gravedad. |
| Buzzer | MCP23017 GPA4 | Conector J11. |
| Válvula | MCP23017 GPA5 | Conector J11, al relé Gravity. |
| Sensor de turbidez | ADS1115 AIN0 | Puerto SOIL1. |

La polaridad de los relés de la extensión (`RELE_EXT_NIVEL_ON`) está sin comprobar en la placa: hay que probarla antes de conectar el calentador.

### Esquema eléctrico

Pendiente de rehacer con el montaje actual. El diseño del anteproyecto, con la Eduponics, está en [documents/anteproyecto](documents/anteproyecto).

## Arquitectura del software

### Módulos

El código está en `main/`: el control en `main/control/`, los actuadores y el buzzer en `main/actuadores/`, la pantalla en `main/pantalla/`, los drivers en `main/drivers/`, los sensores en `main/sensores/` y la conectividad en `main/red/`. En `main/` quedan el arranque, `config.h` y `tipos.h`.

| Archivo | Qué hace |
|---|---|
| [main.c](main/main.c) | Arranque: apaga los actuadores, inicia NVS, sensores, pantalla, máquina de estados, OTA y Wi-Fi. |
| [maquina_estados.c](main/control/maquina_estados.c) | Máquina de estados, control del calentador y tarea de telemetría. |
| [seguridad.c](main/control/seguridad.c) | Condiciones que llevan a ERROR: sobretemperatura y falta de nivel. El sensor caído lo detecta la máquina de estados. |
| [actuadores.c](main/actuadores/actuadores.c) | Bombas, válvula y calentador (relés del MCP23017) y buzzer. El puerto del MCP23017 se reescribe en cada vuelta de la máquina de estados: así se detecta una desconexión también en REPOSO, y si el chip vuelve tras un fallo se configura de nuevo y se recupera. |
| [sensor_nivel.c](main/sensores/sensor_nivel.c) | Sensor de nivel con antirrebote. |
| [sensor_turbidez.c](main/sensores/sensor_turbidez.c) | Turbidez por el ADS1115. Se mide al final de FILTRADO. |
| [sensor_temperatura.c](main/sensores/sensor_temperatura.c) | DS18B20. Una lectura cada 250 ms fuera de REPOSO y una por minuto en REPOSO, soltando el bus entre medidas. |
| [pantalla.c](main/pantalla/pantalla.c) | Pantalla táctil con LVGL: pantallas de inicio, ducha y error, botones y estado. |
| [avisos.c](main/actuadores/avisos.c) | Pitidos del buzzer. |
| [bus_i2c.c](main/drivers/bus_i2c.c) | Bus I2C compartido por el MCP23017 y el ADS1115. |
| [mcp23017.c](main/drivers/mcp23017.c) | Driver del MCP23017. |
| [ads1115.c](main/drivers/ads1115.c) | Driver del ADS1115 en modo single-shot. |
| [thingsboard.c](main/red/thingsboard.c) | Cliente MQTT: telemetría, RPC y atributos. |
| [ota.c](main/red/ota.c) | Actualización OTA: comprobación, descarga, vuelta atrás y planificación diaria. |
| [energia.c](main/control/energia.c) | Frecuencia dinámica y light sleep en REPOSO. |
| [wifi_manager.c](main/red/wifi_manager.c) | Wi-Fi en modo estación, portal en modo AP para configurarla y SNTP. |

Las constantes (pines, tiempos y umbrales) están en [config.h](main/config.h) y los tipos compartidos en [tipos.h](main/tipos.h).

### Pantalla

Las pantallas se dibujan desde el ESP32 con LVGL ([pantalla.c](main/pantalla/pantalla.c)). El ESP32 elige la pantalla según el estado:

| Pantalla | Estados | Contenido |
|---|---|---|
| Inicio | REPOSO | Botón **Iniciar ducha**. |
| Ducha | LLENADO a FILTRADO | Mensaje de estado, temperatura del agua con barra, LEDs de nivel bajo, agua lista, calentando y filtro, temperatura objetivo con botones **−** y **+**, **Aplicar** y **Detener**. |
| Error | ERROR | Causa del error y botón **Reiniciar**. |

**−** y **+** cambian la temperatura objetivo de 0,5 en 0,5 °C, pero no se aplica hasta pulsar **Aplicar**. Un LED pequeño junto a Aplicar indica que hay un cambio sin aplicar, y a los 15 s sin pulsar se descarta. Iniciar, Detener y Reiniciar mandan las mismas órdenes que los RPC de ThingsBoard.

Librerías: `atanisoft/esp_lcd_ili9488` (pantalla), `atanisoft/esp_lcd_touch_xpt2046` (táctil) y `espressif/esp_lvgl_port` con LVGL 9.2. En REPOSO, tras un minuto sin tocarla, la pantalla se apaga y deja dormir al chip; un toque (T_IRQ) la vuelve a encender.

### Tareas de FreeRTOS

| Tarea | Prioridad | Cuándo existe | Qué hace |
|---|---|---|---|
| `fsm_task` | 5 | Siempre | Máquina de estados. Periodo de 100 ms (1 s en REPOSO). La vigila el watchdog, que reinicia el chip si se cuelga. |
| `temp_task` | 4 | Siempre | Lecturas del DS18B20. |
| `taskLVGL` | 4 | Siempre | Dibuja la pantalla y lee la táctil (la crea `esp_lvgl_port`). |
| `portal_ap` | 4 | Solo si la Wi-Fi guardada no llega a conectar | Abre el portal de configuración. Sin Wi-Fi guardada, el portal se abre directamente al arrancar. |
| `telemetria` | 3 | Siempre | Envía la telemetría sin bloquear la máquina de estados. |
| `ota_task` | 3 | Solo durante una OTA | Descarga e instala el firmware. |
| `ota_planif` | 2 | Siempre | Valida el firmware nuevo y lanza las comprobaciones de OTA. |

La Wi-Fi, MQTT y lwIP tienen sus propias tareas dentro de ESP-IDF.

## Librerías

### Componentes de ESP-IDF

| Componente | Uso |
|---|---|
| FreeRTOS | Tareas, colas, notificaciones y secciones críticas. |
| `driver` | GPIO, bus SPI de la pantalla y bus I2C (`driver/i2c_master.h`). |
| `esp_wifi`, `esp_netif`, `esp_event` | Wi-Fi y eventos de red. SNTP con `esp_netif_sntp`. |
| `nvs_flash` | Datos internos del driver de Wi-Fi y estado de la OTA. |
| `spiffs` | Archivo con las credenciales de la Wi-Fi. |
| `esp_http_server` | Portal de configuración en modo AP. |
| `mqtt` | Conexión con ThingsBoard (sin TLS, `mqtt://`). |
| `esp-tls` | HTTPS de la OTA. |
| `json` (cJSON) | Telemetría, RPC y atributos. |
| `esp_http_client`, `esp_https_ota`, `app_update` | Descarga e instalación de la OTA y vuelta atrás. |
| mbedTLS (paquete de certificados) | Certificados para HTTPS. |
| `esp_timer` | Tiempos de la máquina de estados, de la pantalla y de la OTA. |
| `esp_pm` | Gestión de energía. |

### Componentes externos

Declarados en [idf_component.yml](main/idf_component.yml) y descargados por el gestor de componentes de ESP-IDF:

| Componente | Uso |
|---|---|
| `espressif/onewire_bus`, `espressif/ds18b20` | Sensor de temperatura. |
| `atanisoft/esp_lcd_ili9488` | Controlador ILI9488 de la pantalla (convierte el color a 18 bits, que es lo único que admite por SPI). |
| `atanisoft/esp_lcd_touch_xpt2046` | Táctil resistiva XPT2046. |
| `espressif/esp_lvgl_port` y `lvgl/lvgl` 9.2 | Dibujo de las pantallas, botones y lectura de la táctil. |

### Drivers propios

| Driver | Qué hace |
|---|---|
| [bus_i2c.c](main/drivers/bus_i2c.c) | Crea un único bus I2C para el MCP23017 y el ADS1115. |
| [mcp23017.c](main/drivers/mcp23017.c) | Busca el chip en 0x27 o 0x20 y escribe el puerto A (relés, buzzer y válvula). Si falla, la máquina de estados pasa a ERROR y sigue reescribiendo el puerto en cada vuelta; cuando el chip vuelve a responder, se recupera. |
| [ads1115.c](main/drivers/ads1115.c) | Lectura single-shot a ±6,144 V y 250 muestras/s, con un tiempo máximo de espera. |

Los registros salen de los datasheets y la asignación de relés, del código de ejemplo de STEMinds (`micropython-eduponics`).

## Compilar y flashear

Probado con ESP-IDF v5.3.1. Necesita 5.2 o posterior.

```sh
idf.py set-target esp32
idf.py menuconfig
idf.py build
idf.py flash monitor
```

En `menuconfig`, menú **S-PockShower** ([Kconfig.projbuild](main/Kconfig.projbuild)):

| Opción | Por defecto | Qué es |
|---|---|---|
| `TB_URI` | `mqtt://mqtt.eu.thingsboard.cloud` | Broker MQTT de ThingsBoard. |
| `TB_TOKEN` | vacío | Token del dispositivo. No se sube al repositorio. |
| `OTA_URL` | Última Release de este repositorio | Binario para la OTA. |
| `OTA_HORA_DIARIA` | 3 | Hora (de Madrid) de la comprobación diaria de OTA. |
| `SHOWER_LIGHT_SLEEP` | Activado | Light sleep automático en REPOSO. |

**Borrar el `sdkconfig` local** antes de compilar si ya existía. `sdkconfig.defaults` no cambia un `sdkconfig` que ya existe, y sin borrarlo no se activan la vuelta atrás de la OTA ni la gestión de energía. Comprobar que en el `sdkconfig` nuevo aparecen `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y` y `CONFIG_PM_ENABLE=y`.

El primer flasheo por USB instala también el bootloader y la [tabla de particiones](partitions.csv) (`ota_0` y `ota_1` de 1984K, SPIFFS de 64K). La OTA no los actualiza. Después de ese flasheo la placa arranca en modo AP (`ESP32_SBC26M14`) para volver a configurar la Wi-Fi.

Cada push y cada pull request se compilan en GitHub Actions ([build.yml](.github/workflows/build.yml)).

## ThingsBoard

### Telemetría

Se publica en `v1/devices/me/telemetry`. En REPOSO y ERROR, cada 60 s. En las fases activas, con la cadencia de `setCadencia` (1 s por defecto). En cada cambio de estado se envía al momento.

| Clave | Tipo | Notas |
|---|---|---|
| `temp` | número (°C) | Solo si hay lectura válida. |
| `turbidez` | número (%) | 0 = limpia, 100 = muy turbia. Solo desde la primera medida. |
| `turbidez_v` | número (V) | Tensión del sensor, para calibrar. Solo desde la primera medida. |
| `nivel_ok` | booleano | Hay agua por encima del sensor. |
| `estado` | número | Ver la tabla de estados. |
| `error` | número | Ver la tabla de errores. |
| `temp_objetivo` | número (°C) | |
| `filtro_saturado` | booleano | Resultado de la última medida de turbidez. |

### RPC

| Método | Parámetro | Qué hace |
|---|---|---|
| `iniciar` | — | Empieza una ducha (solo en REPOSO y sin OTA en curso). |
| `detener` | — | En DUCHA pasa a FILTRADO. En LLENADO o PRECALENTAMIENTO vuelve a REPOSO. |
| `setTemperatura` | número, 20–45 | Temperatura objetivo en °C. |
| `reset` | — | Sale de ERROR. |
| `setCadencia` | número, 1–3600 | Segundos entre envíos de telemetría en las fases activas. |
| `startOTA` | — | Comprueba si hay una versión nueva (solo en REPOSO). |

La respuesta es `{"status": ...}` con `ok`, `rechazado`, `comando_invalido` o `json_invalido`.

### Atributos de la OTA

| Atributo | Tipo | Qué es |
|---|---|---|
| `current_fw_title`, `current_fw_version` | Cliente | Proyecto y versión instalada. Se envían en cada conexión. |
| `fw_state` | Cliente | `DOWNLOADING`, `DOWNLOADED`, `VERIFIED`, `UPDATING`, `UPDATED` o `FAILED`. |
| `fw_error` | Cliente | Motivo cuando `fw_state` es `FAILED`. |
| `fw_title`, `fw_version`, `fw_url` | Compartido | Versión asignada desde el panel de OTA de ThingsBoard. |

En el panel de OTA de ThingsBoard, el paquete se crea con **URL externa** (la de la Release), no subiendo el archivo. Solo se aceptan URL `https://`.

## Publicar una versión por OTA

1. En una rama, subir `PROJECT_VER` en el [CMakeLists.txt](CMakeLists.txt) raíz (por ejemplo, de `1.1.0` a `1.2.0`) y fusionarla en `main`.
2. Crear la etiqueta y subirla:

   ```sh
   git switch main && git pull
   git tag v1.2.0
   git push origin v1.2.0
   ```

3. GitHub Actions comprueba que la etiqueta coincide con `PROJECT_VER`, compila y publica `S_PockShower.bin` en una Release.

Las placas instalan la versión nueva al arrancar, a la hora diaria, con `startOTA` o al asignarla desde ThingsBoard. Solo instalan versiones más nuevas que la suya. Si la versión nueva no conecta con ThingsBoard en 5 minutos con Wi-Fi, vuelve sola a la anterior y envía `fw_state: FAILED`.

No publicar nunca un binario sin cambiar la versión, ni repetir un número de versión.

## Consumo

La ducha pasa casi todo el tiempo en REPOSO. Ahí la telemetría baja a un envío por minuto, la máquina de estados a un ciclo por segundo, el sensor de temperatura a una lectura por minuto y el chip entra en light sleep, sin perder la conexión con ThingsBoard. Mientras se usa la pantalla, el light sleep se bloquea; tras un minuto sin tocarla en REPOSO se apaga y el chip puede dormir. No se usa deep sleep porque la placa tiene que responder en todo momento a un RPC o a la pantalla. La justificación y las estimaciones están en [politica_consumo.md](documents/politica_consumo.md).

## Pruebas con el hardware

Todo el firmware compila, pero falta probarlo con el montaje del DevKit. Las pruebas pendientes, ordenadas por seguridad, están en la issue [#5](https://github.com/r-nunop/esp-shower/issues/5). El orden es: lógica sin 12 V, después relés, válvula y bomba con 12 V, y el calentador lo último, solo después de comprobar la polaridad de los relés y el sensor de nivel.

## Estado actual

Hecho, sin probar en hardware:

- Montaje con el ESP32 DevKit y la placa de extensión.
- Actuadores, sensores de nivel, temperatura y turbidez.
- Máquina de estados con desconexión de seguridad.
- Pantalla táctil y avisos con el buzzer.
- ThingsBoard: telemetría, RPC y atributos.
- OTA completa con vuelta atrás.
- Gestión de consumo.

Pendiente:

- Probar la pantalla SPI: colores, orientación y calibración de la táctil.
- Panel, alarmas y avisos por Telegram en ThingsBoard.
- Cronometrar la apertura de la válvula y calibrar el sensor de turbidez.
- Esquema eléctrico del montaje actual.

Limitaciones conocidas:

- El portal de configuración en modo AP es abierto y guarda la contraseña de la Wi-Fi en texto plano en SPIFFS.
- Un RPC responde `ok` cuando el comando entra en la cola, no cuando se ejecuta.
- La conexión MQTT con ThingsBoard no va cifrada: el token del dispositivo viaja en claro.
- El ESP32 no puede cortar la alimentación de la extensión: si falla, se pasa a ERROR y se sigue intentando apagar los relés.
- En REPOSO, tras un minuto sin tocar la pantalla, se apaga: el primer toque solo la enciende.

## Autores

- Mario Reyes Morales
- Lucas Rojas Tena
- David Sánchez Sánchez
- Rubén Nuño Peña

