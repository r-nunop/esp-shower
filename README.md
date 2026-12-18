# S-PockShower

Sistemas Basados en Computador (SBC) · Grado en Ingeniería de Computadores · ETSI Sistemas Informáticos · Universidad Politécnica de Madrid

## 1. Grupo: CIM41-M14

| Miembro |
|---|
| Mario Reyes Morales |
| Rubén Nuño Peña |
| Lucas Rojas Tena |
| David Sánchez Sánchez |

## 2. Objetivo del proyecto

Ducha portátil a 12 V: calienta el agua de un depósito a una temperatura objetivo, la manda a la ducha con una válvula motorizada y una bomba, y al terminar mide la turbidez del agua usada para saber si el filtro está saturado. Se controla desde una pantalla táctil y desde ThingsBoard.

El firmware corre en un ESP32 con ESP-IDF y FreeRTOS. Se comunica con ThingsBoard por MQTT y se actualiza por OTA desde las Releases de este repositorio.

## 3. Prototipo final

![Montaje del prototipo](documents/img/prototipo.jpg)

## 4. Lista de componentes (BOM)

| Componente / modelo | Fabricante | Ref. fabricante | Cantidad | Función | Proveedor |
|---|---|---|---|---|---|
| ESP32 DevKit (módulo ESP32-WROOM-32D, USB por CP2102) | Espressif (módulo) | ESP32-WROOM-32D | 1 | Control y comunicaciones | Pendiente |
| Placa de extensión V1.0 (MCP23017 + ADS1115, 4 relés) | STEMinds | Eduponics Extension Board V1.0 | 1 | Relés de 12 V, buzzer y entradas analógicas | Pendiente |
| Sensor de nivel sin contacto | DFRobot | SEN0204 | 1 | Nivel del depósito 1 | Pendiente |
| Sensor de turbidez | DFRobot | SEN0189 | 1 | Estado del agua usada (filtro) | Pendiente |
| Sonda de temperatura sumergible | Maxim (Analog Devices) | DS18B20 | 1 | Temperatura del agua | Pendiente |
| Módulo de relé Gravity | DFRobot | DFR0017 | 1 | Válvula | Pendiente |
| Módulo de relé de 10 A con bobina de 12 V | Songle | SRD-12VDC-SL-C | 1 | Calentador | Pendiente |
| Válvula de bola motorizada de 12 V | — | CWX-25S (modo CR02) | 1 | Paso del agua a la ducha | Pendiente |
| Bomba sumergible de 12 V y 0,25 A | — | Pendiente | 1 | Impulsión | Pendiente |
| Calentador de inmersión de 12 V y 120 W | — | Pendiente | 1 | Calentamiento | Pendiente |
| Pantalla TFT de 3,5" SPI, 320×480 (tipo MSP3520) | — | ILI9488 + XPT2046 | 1 | Interfaz local | Pendiente |
| Buzzer | — | — | 1 | Avisos sonoros | Pendiente |
| Fuente de 12 V y 15 A (calentador), adaptador de 12 V y cargador USB de 5 V y 2 A | — | — | 1 c/u | Alimentación | Pendiente |

## 5. Arquitectura del sistema

### 5.1 Subsistemas

Los cinco subsistemas son bloques del mismo firmware en un único ESP32, no nodos de red separados.

| Subsistema | Componentes |
|---|---|
| Acondicionamiento del agua | Calentador, relé de 10 A (activado desde GPA1), DS18B20, histéresis de 1 °C y corte a 55 °C. |
| Circulación | Válvula (relé Gravity en GPA5), bomba (GPA0) y sensor de nivel. La bomba arranca `VALVULA_T_APERTURA_MS` después de abrir la válvula. |
| Filtrado | Turbidez por el ADS1115 (AIN0), medida al final de FILTRADO, con el umbral `UMBRAL_TURBIDEZ_PCT`. |
| Configuración local | Pantalla táctil con LVGL y buzzer. |
| Configuración remota | ThingsBoard (telemetría, RPC y alarmas), Telegram y OTA. Las alarmas y Telegram están pendientes (sección 8). |

### 5.2 Diagrama de conexiones y circuito del agua

El agua va del depósito 1 (con el calentador, el sensor de temperatura y la bomba) a la válvula, de ahí a la bandeja de la ducha y, por gravedad, al depósito 2, donde está el sensor de turbidez. El depósito 1 se llena a mano.

```mermaid
flowchart LR
    D1["Depósito 1"] --> V["Válvula"] --> B["Bandeja"] -- "gravedad" --> D2["Depósito 2"]
```

Diagrama de conexiones entre módulos. **No es el esquema eléctrico** (sección 6.1).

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

### 5.3 Máquina de estados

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

"Nivel bajo", "calentando", "agua lista" y "filtro saturado" no son estados: son indicadores de la pantalla.

### 5.4 Arquitectura del firmware

#### Módulos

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

#### Pantalla

Las pantallas se dibujan desde el ESP32 con LVGL ([pantalla.c](main/pantalla/pantalla.c)). El ESP32 elige la pantalla según el estado:

| Pantalla | Estados | Contenido |
|---|---|---|
| Inicio | REPOSO | Botón **Iniciar ducha**. |
| Ducha | LLENADO a FILTRADO | Mensaje de estado, temperatura del agua con barra, LEDs de nivel bajo, agua lista, calentando y filtro, temperatura objetivo con botones **−** y **+**, **Aplicar** y **Detener**. |
| Error | ERROR | Causa del error y botón **Reiniciar**. |

**−** y **+** cambian la temperatura objetivo de 0,5 en 0,5 °C, pero no se aplica hasta pulsar **Aplicar**. Un LED pequeño junto a Aplicar indica que hay un cambio sin aplicar, y a los 15 s sin pulsar se descarta. Iniciar, Detener y Reiniciar mandan las mismas órdenes que los RPC de ThingsBoard.

Librerías: `atanisoft/esp_lcd_ili9488` (pantalla), `atanisoft/esp_lcd_touch_xpt2046` (táctil) y `espressif/esp_lvgl_port` con LVGL 9.2. En REPOSO, tras un minuto sin tocarla, la pantalla se apaga y deja dormir al chip; un toque (T_IRQ) la vuelve a encender.

#### Tareas de FreeRTOS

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

### 5.5 Parámetros técnicos

| Parámetro | Valor | Referencia |
|---|---|---|
| ESP-IDF | v5.3.1 (necesita 5.2 o posterior) | [build.yml](.github/workflows/build.yml), [idf_component.yml](main/idf_component.yml) |
| Versión del firmware | 1.1.0 | `PROJECT_VER` en [CMakeLists.txt](CMakeLists.txt) |
| Periodo de la máquina de estados | 100 ms; 1 s en REPOSO | `PERIODO_FSM_MS`, `PERIODO_REPOSO_MS` en [config.h](main/config.h) |
| Telemetría en fases activas | 1 s por defecto, hasta 3600 s con `setCadencia` | `CADENCIA_DEFECTO_MS`, `CADENCIA_MAX_S` en [config.h](main/config.h) |
| Telemetría en REPOSO y ERROR | 60 s | `CADENCIA_REPOSO_MS` en [config.h](main/config.h) |
| Lectura del DS18B20 | 250 ms; 60 s en REPOSO | [sensor_temperatura.c](main/sensores/sensor_temperatura.c) |
| Timeout de LLENADO | 120 s | `TIMEOUT_LLENADO_MS` en [config.h](main/config.h) |
| Timeout de PRECALENTAMIENTO | 25 min | `TIMEOUT_PRECALENT_MS` en [config.h](main/config.h) |
| Duración máxima de DUCHA | 600 s (10 min) | `DUCHA_MAX_MS` en [config.h](main/config.h) |
| Duración de FILTRADO | 30 s | `FILTRADO_MS` en [config.h](main/config.h) |
| Apertura de la válvula | 8000 ms (provisional, sin cronometrar) | `VALVULA_T_APERTURA_MS` en [config.h](main/config.h) |
| Antirrebote del sensor de nivel | 500 ms | `NIVEL_ANTIRREBOTE_MS` en [config.h](main/config.h) |
| Temperatura objetivo por defecto | 38,0 °C | `TEMP_OBJETIVO_DEFECTO` en [config.h](main/config.h) |
| Temperatura objetivo mínima y máxima | 20,0 °C y 45,0 °C | `TEMP_MIN_C`, `TEMP_MAX_C` en [config.h](main/config.h) |
| Temperatura de seguridad | 55,0 °C | `TEMP_SEGURIDAD_C` en [config.h](main/config.h) |
| Histéresis del calentador | 1,0 °C | `HISTERESIS_C` en [config.h](main/config.h) |
| Tiempo máximo sin temperatura al calentar | 5000 ms | `TEMP_GRACIA_MS` en [config.h](main/config.h) |
| Umbral de filtro saturado | 60 % | `UMBRAL_TURBIDEZ_PCT` en [config.h](main/config.h) |
| Calibración de la turbidez | 4,2 V limpia, 2,5 V turbia, media de 8 muestras (valores del datasheet, sin calibrar) | `TURBIDEZ_V_LIMPIA`, `TURBIDEZ_V_TURBIA`, `TURBIDEZ_MUESTRAS` en [config.h](main/config.h) |
| Watchdog de tareas | 5 s, reinicia el chip | `CONFIG_ESP_TASK_WDT_TIMEOUT_S`, `CONFIG_ESP_TASK_WDT_PANIC` en [sdkconfig.defaults](sdkconfig.defaults) |
| Flash | 4 MB | `CONFIG_ESPTOOLPY_FLASHSIZE_4MB` en [sdkconfig.defaults](sdkconfig.defaults) |
| Particiones | nvs 16K, otadata 8K, phy_init 4K, `ota_0` y `ota_1` de 1984K, spiffs 64K | [partitions.csv](partitions.csv) |
| Plazo para validar una OTA | 5 min con Wi-Fi | `PLAZO_VALIDAR_MS` en [ota.c](main/red/ota.c) |
| Comprobación diaria de OTA | 3 h (hora de Madrid) | `OTA_HORA_DIARIA` en [Kconfig.projbuild](main/Kconfig.projbuild) |
| URL de la OTA | `https://github.com/r-nunop/esp-shower/releases/latest/download/S_PockShower.bin` | `OTA_URL` en [Kconfig.projbuild](main/Kconfig.projbuild) |
| Broker MQTT | `mqtt://mqtt.eu.thingsboard.cloud` | `TB_URI` en [Kconfig.projbuild](main/Kconfig.projbuild) |
| SSID del AP de configuración | `ESP32_SBC26M14`, canal 6, abierto | `AP_SSID`, `AP_CANAL` en [config.h](main/config.h) |
| Reintentos de conexión Wi-Fi | 10 | `WIFI_MAX_REINTENTOS` en [config.h](main/config.h) |
| Pantalla | 320×480, SPI a 20 MHz | `PANTALLA_ANCHO`, `PANTALLA_ALTO`, `PANTALLA_SPI_HZ` en [config.h](main/config.h) |

## 6. Diseño electrónico y conexiones

### 6.1 Esquema eléctrico

![Esquema](documents/img/esquema.png)

Diagrama de conexiones provisional. El esquema eléctrico definitivo está pendiente.

El diseño del anteproyecto, con la Eduponics Mini, está en [documents/anteproyecto](documents/anteproyecto).

#### Alimentación

- **Adaptador de 12 V**: al pin DC_12V del conector J5 de la extensión. Lo usan los relés, la bomba, la válvula y la bobina del módulo de relé de 10 A.
- **5 V**: del USB del DevKit (cargador de 5 V y 2 A), por su pin 5V al pin VCC5V de J5. Alimenta la extensión y los sensores de 5 V.
- **3,3 V**: del regulador del DevKit, al pin +3V3 de J5 y a la pantalla.
- **Fuente independiente de 12 V y 15 A**: solo el calentador, protegido por el fusible de su clavija de mechero.

Todas las masas van unidas.

### 6.2 Pinout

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

### 6.3 Detalles de los módulos

La placa original, la STEMinds Eduponics Mini, se averió (regulador de 3,3 V en cortocircuito). El montaje actual usa un **ESP32 DevKit** conectado por cables a la placa de extensión de STEMinds, por su conector J5.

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

## 7. Casos de uso y vídeos demostrativos

Vídeo: Pendiente

| ID | Caso de uso | Acción del usuario o evento | Resultado esperado | Vídeo (MM:SS) |
|---|---|---|---|---|
| CU-01 | Configurar la Wi-Fi desde el portal AP | Conectarse a la red `ESP32_SBC26M14` y enviar el SSID y la contraseña desde el portal. | El portal responde "Credenciales guardadas", la placa se reinicia y se conecta a la Wi-Fi y a ThingsBoard. | Pendiente |
| CU-02 | Ducha completa desde la pantalla | Pulsar **Iniciar ducha** con el depósito lleno. | PRECALENTAMIENTO hasta la temperatura objetivo, aviso de agua lista, DUCHA con la válvula abierta y la bomba en marcha, FILTRADO y vuelta a REPOSO. | Pendiente |
| CU-03 | Iniciar y fijar la temperatura desde ThingsBoard | RPC `setTemperatura` e `iniciar` desde el panel. | La temperatura objetivo cambia y empieza la ducha; la telemetría muestra el estado y la temperatura. | Pendiente |
| CU-04 | Alarma y aviso por Telegram | Se produce un error o el filtro se satura. | ThingsBoard crea la alarma y llega un mensaje por Telegram. | Pendiente |
| CU-05 | Error de seguridad | Quitar la sonda de temperatura o el agua mientras se calienta. | Se pasa a ERROR con todo apagado, suena el aviso y la pantalla muestra la causa hasta `reset`. | Pendiente |
| CU-06 | Filtro saturado tras la ducha | Terminar una ducha con agua turbia en el depósito 2. | Al final de FILTRADO la turbidez supera el umbral, suena el aviso y se marca `filtro_saturado`. | Pendiente |
| CU-07 | Actualización OTA | Publicar una versión nueva y lanzar `startOTA` o asignarla desde ThingsBoard. | La placa descarga la versión nueva, se reinicia y envía `fw_state: UPDATED`. | Pendiente |
| CU-08 | Reposo con light sleep | Dejar la ducha en REPOSO sin tocar la pantalla. | Al minuto se apaga la pantalla, el chip entra en light sleep y sigue respondiendo a los RPC. | Pendiente |

## 8. Evidencias de los retos

| Funcionalidad | ¿Implementado? | Descripción y caso de uso |
|---|---|---|
| Sensores | Sí | Nivel (SEN0204), temperatura (DS18B20) y turbidez (SEN0189 por el ADS1115). CU-02, CU-05, CU-06. |
| Actuadores | Sí | Bomba, válvula motorizada, calentador por relé de 10 A y buzzer, a través del MCP23017. CU-02. |
| Plataforma IoT | Sí | ThingsBoard por MQTT: telemetría, RPC y atributos. CU-03. |
| Paneles | Pendiente | Pendiente |
| Alarmas y reglas | Pendiente | Pendiente |
| Punto de acceso de configuración | Sí | Portal en modo AP para guardar la Wi-Fi. CU-01. |
| Telegram unidireccional | Pendiente | Pendiente |
| Telegram bidireccional | Pendiente | Pendiente |
| Bluetooth | No | — |
| OTA | Sí | Desde GitHub Releases, con comprobación diaria y vuelta atrás. CU-07. |
| Ahorro de consumo | Sí | Light sleep y cadencias lentas en REPOSO. CU-08. |

Lo marcado como implementado está hecho en el firmware y compila, pero falta probarlo con el montaje final (sección 15).

### 8.0 Trazabilidad

| Funcionalidad | Archivos que la implementan |
|---|---|
| Sensores | [sensor_nivel.c](main/sensores/sensor_nivel.c), [sensor_temperatura.c](main/sensores/sensor_temperatura.c), [sensor_turbidez.c](main/sensores/sensor_turbidez.c), [ads1115.c](main/drivers/ads1115.c) |
| Actuadores | [actuadores.c](main/actuadores/actuadores.c), [avisos.c](main/actuadores/avisos.c), [mcp23017.c](main/drivers/mcp23017.c), [bus_i2c.c](main/drivers/bus_i2c.c) |
| Máquina de estados y seguridad | [maquina_estados.c](main/control/maquina_estados.c), [seguridad.c](main/control/seguridad.c) |
| Pantalla | [pantalla.c](main/pantalla/pantalla.c) |
| Plataforma IoT | [thingsboard.c](main/red/thingsboard.c), [maquina_estados.c](main/control/maquina_estados.c) (tarea de telemetría) |
| Punto de acceso de configuración | [wifi_manager.c](main/red/wifi_manager.c) |
| OTA | [ota.c](main/red/ota.c), [thingsboard.c](main/red/thingsboard.c) (atributos), [build.yml](.github/workflows/build.yml) |
| Ahorro de consumo | [energia.c](main/control/energia.c), [maquina_estados.c](main/control/maquina_estados.c), [sensor_temperatura.c](main/sensores/sensor_temperatura.c), [pantalla.c](main/pantalla/pantalla.c) |
| Paneles, alarmas y Telegram | En ThingsBoard, no en el firmware. Pendiente. |

### 8.1 Punto de acceso

![Portal de configuración](documents/img/portal-ap.png)

Sin Wi-Fi guardada, o si la guardada no llega a conectar, la placa abre la red abierta `ESP32_SBC26M14` con un portal para introducir el SSID y la contraseña ([wifi_manager.c](main/red/wifi_manager.c)). Las credenciales se guardan en SPIFFS y la placa se reinicia.

### 8.2 ThingsBoard

![Panel de ThingsBoard](documents/img/thingsboard.png)

#### Telemetría

Se publica en `v1/devices/me/telemetry`. En REPOSO y ERROR, cada 60 s. En las fases activas, con la cadencia de `setCadencia` (1 s por defecto). En cada cambio de estado se envía al momento.

| Clave | Tipo | Notas |
|---|---|---|
| `temp` | número (°C) | Solo si hay lectura válida. |
| `turbidez` | número (%) | 0 = limpia, 100 = muy turbia. Solo desde la primera medida. |
| `turbidez_v` | número (V) | Tensión del sensor, para calibrar. Solo desde la primera medida. |
| `nivel_ok` | booleano | Hay agua por encima del sensor. |
| `estado` | número | Ver la tabla de estados (sección 5.3). |
| `error` | número | Ver la tabla de errores (sección 5.3). |
| `temp_objetivo` | número (°C) | |
| `filtro_saturado` | booleano | Resultado de la última medida de turbidez. |

#### RPC

| Método | Parámetro | Qué hace |
|---|---|---|
| `iniciar` | — | Empieza una ducha (solo en REPOSO y sin OTA en curso). |
| `detener` | — | En DUCHA pasa a FILTRADO. En LLENADO o PRECALENTAMIENTO vuelve a REPOSO. |
| `setTemperatura` | número, 20–45 | Temperatura objetivo en °C. |
| `reset` | — | Sale de ERROR. |
| `setCadencia` | número, 1–3600 | Segundos entre envíos de telemetría en las fases activas. |
| `startOTA` | — | Comprueba si hay una versión nueva (solo en REPOSO). |

La respuesta es `{"status": ...}` con `ok`, `rechazado`, `comando_invalido` o `json_invalido`.

### 8.3 Telegram

Pendiente. Se hará con la cadena de reglas de ThingsBoard (nodo REST API Call), no desde el ESP32.

### 8.4 OTA

| Aspecto | Implementación |
|---|---|
| Dónde está el binario | GitHub Releases de este repositorio (`S_PockShower.bin`). |
| URL | `OTA_URL` en [Kconfig.projbuild](main/Kconfig.projbuild). |
| Descarga | Por HTTPS, con el paquete de certificados de mbedTLS. Solo se aceptan URL `https://`. |
| Comprobación automática | Diaria a la hora `OTA_HORA_DIARIA` (hora de Madrid) y también al arrancar. |
| Comprobación manual | Con el RPC `startOTA` o asignando la versión en el panel de OTA de ThingsBoard. |
| Control de versiones | `PROJECT_VER` en el [CMakeLists.txt](CMakeLists.txt) raíz y etiquetas `vX.Y.Z`, comprobadas en el CI. Solo se instalan versiones más nuevas que la instalada. |
| Vuelta atrás | Si la versión nueva no conecta con ThingsBoard en 5 minutos con Wi-Fi, vuelve sola a la anterior y envía `fw_state: FAILED`. |

#### Atributos de la OTA

| Atributo | Tipo | Qué es |
|---|---|---|
| `current_fw_title`, `current_fw_version` | Cliente | Proyecto y versión instalada. Se envían en cada conexión. |
| `fw_state` | Cliente | `DOWNLOADING`, `DOWNLOADED`, `VERIFIED`, `UPDATING`, `UPDATED` o `FAILED`. |
| `fw_error` | Cliente | Motivo cuando `fw_state` es `FAILED`. |
| `fw_title`, `fw_version`, `fw_url` | Compartido | Versión asignada desde el panel de OTA de ThingsBoard. |

En el panel de OTA de ThingsBoard, el paquete se crea con **URL externa** (la de la Release), no subiendo el archivo. Solo se aceptan URL `https://`.

#### Publicar una versión por OTA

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

### 8.5 Ahorro de consumo

La ducha pasa casi todo el tiempo en REPOSO. Ahí la telemetría baja a un envío por minuto, la máquina de estados a un ciclo por segundo, el sensor de temperatura a una lectura por minuto y el chip entra en light sleep, sin perder la conexión con ThingsBoard. Mientras se usa la pantalla, el light sleep se bloquea; tras un minuto sin tocarla en REPOSO se apaga y el chip puede dormir. No se usa deep sleep porque la placa tiene que responder en todo momento a un RPC o a la pantalla.

La justificación, las estimaciones y el balance de potencia están en [politica_consumo.md](documents/politica_consumo.md).

## 9. Seguridad

### Física y eléctrica

| Medida | Cómo se consigue |
|---|---|
| Corte por sobretemperatura | Con 55 °C o más se pasa a ERROR y se apaga todo ([seguridad.c](main/control/seguridad.c)). |
| Falta de agua | Sin nivel en PRECALENTAMIENTO se pasa a ERROR; sin nivel en DUCHA se pasa a FILTRADO. El calentador no funciona en seco. |
| Sensor de temperatura caído | Más de 5 s seguidos sin lectura mientras se calienta: ERROR. |
| Timeouts | 120 s de LLENADO, 25 min de PRECALENTAMIENTO y 10 min de DUCHA. |
| Watchdog | Si la tarea de la máquina de estados se cuelga 5 s, se reinicia el chip. |
| Arranque seguro | Al arrancar se apagan todos los actuadores antes de iniciar nada más. |
| Fallo de la placa de extensión | Se pasa a ERROR y se sigue intentando apagar los relés en cada vuelta. |
| Válvula | Relé apagado = válvula cerrada. |
| Calentador | Fuente propia de 12 V y 15 A, fusible en la clavija y relé de 10 A; los relés de la extensión no lo conmutan directamente. |

Limitación: el calentador no tiene termostato bimetálico de respaldo. Si fallan a la vez el sensor de temperatura y el firmware, no hay un corte independiente.

### Comunicaciones

| Aspecto | Estado |
|---|---|
| Token de ThingsBoard | Fuera del código: se configura en menuconfig y el `sdkconfig` está en `.gitignore`. |
| OTA | Por HTTPS con el paquete de certificados; solo URL `https://` y vuelta atrás si la versión nueva falla. |
| MQTT | No hecho: sin TLS (`mqtt://`), el token viaja en claro. |
| Portal AP | No hecho: la red del portal es abierta. |
| Credenciales de la Wi-Fi | No hecho: se guardan en texto plano en SPIFFS. |
| Mejoras | `mqtts://`, WPA2 en el AP, NVS cifrada, Secure Boot y Flash Encryption. |

## 10. Problemas encontrados

| Problema | Consecuencia | Solución |
|---|---|---|
| La válvula era de bola motorizada, no de solenoide. | Tarda unos segundos en abrir y cerrar. | La bomba arranca con retardo y se quitó la recirculación. |
| La Eduponics Mini se quemó el 8/12 (cortocircuito en el regulador U102). | Sin placa principal. | ESP32 DevKit conectado a la extensión por cables Dupont. |
| La pantalla 4D Systems dejó de responder (Workshop4 y PmmC Loader). | Sin interfaz local. | Pantalla TFT SPI ILI9488 con LVGL. El anuncio decía ILI9341 por error. |
| El calentador consume unos 10 A. | Las fuentes del laboratorio no llegan. | Fuente propia de 15 A, fusible y relé de 10 A. |
| Al principio hubo commits directos a `main`. | Cambios sin revisar ni compilar. | Rama + PR + CI en verde + squash. |

Todo esto retrasó las pruebas con hardware real a la última semana.

## 11. Limitaciones y mejoras

| Limitación | Impacto | Mejora |
|---|---|---|
| El portal AP es abierto y guarda la contraseña de la Wi-Fi en texto plano en SPIFFS. | Cualquiera cerca puede entrar al portal o leer la contraseña de la flash. | WPA2 en el AP y NVS cifrada. |
| Un RPC responde `ok` cuando el comando entra en la cola, no cuando se ejecuta. | El panel puede dar por hecha una orden que luego se rechaza. | Responder cuando la máquina de estados ejecuta el comando. |
| La conexión MQTT con ThingsBoard no va cifrada. | El token del dispositivo viaja en claro. | `mqtts://` con TLS. |
| El ESP32 no puede cortar la alimentación de la extensión. | Si falla, solo se puede pasar a ERROR y seguir intentando apagar los relés. | Un corte de alimentación controlado por el ESP32. |
| En REPOSO, tras un minuto sin tocar la pantalla, se apaga. | El primer toque solo la enciende. | Atender también el primer toque. |
| Sin termostato de respaldo en el calentador. | No hay corte independiente del firmware. | Termostato bimetálico en serie con el calentador. |
| Montaje con cables Dupont. | Conexiones que se pueden soltar. | PCB propia. |
| Consumo sin medir. | Las cifras de consumo son estimaciones. | Medirlo (ver [politica_consumo.md](documents/politica_consumo.md)). |
| Llenado a mano. | El usuario tiene que llenar el depósito 1. | Bomba de llenado. |

## 12. Coste y dedicación

### Coste

| Componente | Origen | Coste unitario | Cantidad | Total |
|---|---|---|---|---|
| ESP32 DevKit | Pendiente | Pendiente | 1 | Pendiente |
| Placa de extensión V1.0 | Pendiente | Pendiente | 1 | Pendiente |
| Sensor de nivel SEN0204 | Pendiente | Pendiente | 1 | Pendiente |
| Sensor de turbidez SEN0189 | Pendiente | Pendiente | 1 | Pendiente |
| Sonda DS18B20 | Pendiente | Pendiente | 1 | Pendiente |
| Relé Gravity DFR0017 | Pendiente | Pendiente | 1 | Pendiente |
| Relé de 10 A SRD-12VDC-SL-C | Pendiente | Pendiente | 1 | Pendiente |
| Válvula CWX-25S | Pendiente | Pendiente | 1 | Pendiente |
| Bomba de 12 V | Pendiente | Pendiente | 1 | Pendiente |
| Calentador de 12 V y 120 W | Pendiente | Pendiente | 1 | Pendiente |
| Pantalla TFT ILI9488 + XPT2046 | Pendiente | Pendiente | 1 | Pendiente |
| Buzzer | Pendiente | Pendiente | 1 | Pendiente |
| Fuente de 12 V y 15 A | Pendiente | Pendiente | 1 | Pendiente |
| Adaptador de 12 V | Pendiente | Pendiente | 1 | Pendiente |
| Cargador USB de 5 V y 2 A | Pendiente | Pendiente | 1 | Pendiente |
| **Total** | | | | **Pendiente** |

### Dedicación (horas)

| Persona | Hardware y montaje | Firmware | Pantalla | ThingsBoard y Telegram | OTA y CI | Pruebas y documentación | Total |
|---|---|---|---|---|---|---|---|
| Mario Reyes Morales | Pendiente | Pendiente | Pendiente | Pendiente | Pendiente | Pendiente | Pendiente |
| Rubén Nuño Peña | Pendiente | Pendiente | Pendiente | Pendiente | Pendiente | Pendiente | Pendiente |
| Lucas Rojas Tena | Pendiente | Pendiente | Pendiente | Pendiente | Pendiente | Pendiente | Pendiente |
| David Sánchez Sánchez | Pendiente | Pendiente | Pendiente | Pendiente | Pendiente | Pendiente | Pendiente |

## 13. Versiones de software y librerías

- **ESP-IDF**: v5.3.1 (la del CI). Necesita 5.2 o posterior.
- **IDE**: Pendiente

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

Declarados en [idf_component.yml](main/idf_component.yml) y descargados por el gestor de componentes de ESP-IDF. Las versiones son las restricciones de ese archivo; la versión exacta descargada queda en `dependencies.lock`, que no se sube al repositorio.

| Componente | Versión | Uso |
|---|---|---|
| `espressif/onewire_bus` | `^1.0.0` | Bus OneWire del sensor de temperatura. |
| `espressif/ds18b20` | `^0.2.0` | Sensor de temperatura. |
| `atanisoft/esp_lcd_ili9488` | `^1.1.1` | Controlador ILI9488 de la pantalla (convierte el color a 18 bits, que es lo único que admite por SPI). |
| `atanisoft/esp_lcd_touch_xpt2046` | `^1.0.6` | Táctil resistiva XPT2046. |
| `espressif/esp_lvgl_port` | `^2.4.0` | Integración de LVGL con ESP-IDF y lectura de la táctil. |
| `lvgl/lvgl` | `~9.2.0` | Dibujo de las pantallas y botones. |

### Drivers propios

| Driver | Qué hace |
|---|---|
| [bus_i2c.c](main/drivers/bus_i2c.c) | Crea un único bus I2C para el MCP23017 y el ADS1115. |
| [mcp23017.c](main/drivers/mcp23017.c) | Busca el chip en 0x27 o 0x20 y escribe el puerto A (relés, buzzer y válvula). Si falla, la máquina de estados pasa a ERROR y sigue reescribiendo el puerto en cada vuelta; cuando el chip vuelve a responder, se recupera. |
| [ads1115.c](main/drivers/ads1115.c) | Lectura single-shot a ±6,144 V y 250 muestras/s, con un tiempo máximo de espera. |

Los registros salen de los datasheets y la asignación de relés, del código de ejemplo de STEMinds (`micropython-eduponics`).

## 14. Compilar y flashear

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

## 15. Estado actual y pruebas

### Pruebas con el hardware

Todo el firmware compila, pero falta probarlo con el montaje del DevKit. Las pruebas pendientes, ordenadas por seguridad, están en la issue [#5](https://github.com/r-nunop/esp-shower/issues/5). El orden es: lógica sin 12 V, después relés, válvula y bomba con 12 V, y el calentador lo último, solo después de comprobar la polaridad de los relés y el sensor de nivel.

### Estado actual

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
- Fotos, capturas y vídeo de la entrega (secciones 3, 6.1, 7, 8.1 y 8.2).

Las limitaciones conocidas están en la sección 11.
