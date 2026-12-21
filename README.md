# S-PockShower

**Sistemas Basados en Computador (SBC) · Grado en Ingeniería de Computadores**  
ETSI Sistemas Informáticos · Universidad Politécnica de Madrid

## 1. Grupo: CIM41-M14

**Repositorio:** [github.com/r-nunop/esp-shower](https://github.com/r-nunop/esp-shower)

| Miembro | Nombre y apellidos |
| --- | --- |
| 1 | Mario Reyes Morales |
| 2 | Rubén Nuño Peña |
| 3 | Lucas Rojas Tena |
| 4 | David Sánchez Sánchez |

## 2. Objetivo del proyecto

Ducha portátil a 12 V: calienta el agua de un depósito a una temperatura objetivo, la manda a la ducha con una válvula motorizada y una bomba, y al terminar mide la turbidez del agua usada para saber si el filtro está saturado. Se controla desde una pantalla táctil y desde ThingsBoard, que avisa por Telegram cuando salta una alarma.

El firmware corre en un ESP32 con ESP-IDF y FreeRTOS. Se comunica con ThingsBoard por MQTT y se actualiza por OTA desde las Releases de este repositorio.

## 3. Prototipo final

![Prototipo terminado, vista frontal](documents/img/montaje/03_frontal.jpg)

El prototipo es un armario de madera de tres niveles, que imita el recorrido del agua de arriba abajo:

- **Arriba, el depósito:** la bomba sumergible, el calentador de inmersión y la sonda DS18B20. El sensor de nivel va pegado por fuera del recipiente. El depósito se apoya en un marco impreso en 3D, sobre una balda sujeta con una escuadra también impresa en 3D.
- **En medio, la ducha:** el agua sale por la alcachofa impresa en 3D y cae en la bandeja, que desagua por gravedad por un agujero.
- **Abajo, el filtro:** el agua de la bandeja llega a una botella con el sensor de turbidez, que mide si el filtro está saturado.
- **En un lateral:** la pantalla táctil y el buzzer, y el relé de 10 A con la fuente del calentador.
- **Detrás:** la válvula motorizada y una caja con toda la electrónica, separada en dos zonas, la de 12 V arriba y la de control abajo. Así los cables de potencia no se cruzan con los de señal.

### 3.1. Proceso de montaje

<table>
  <tr>
    <td align="center"><img src="documents/img/montaje/01_estructura.jpg" width="250"><br>1. Estructura</td>
    <td align="center"><img src="documents/img/montaje/02_armario.jpg" width="250"><br>2. Armario montado</td>
    <td align="center"><img src="documents/img/montaje/03_frontal.jpg" width="250"><br>3. Prototipo terminado</td>
  </tr>
  <tr>
    <td align="center"><img src="documents/img/montaje/04_lateral.jpg" width="250"><br>4. Lateral: pantalla, buzzer y calentador</td>
    <td align="center"><img src="documents/img/montaje/05_trasera.jpg" width="250"><br>5. Parte de atrás</td>
    <td align="center"><img src="documents/img/montaje/06_caja_electronica.jpg" width="250"><br>6. Caja de la electrónica</td>
  </tr>
</table>

## 4. Lista de componentes (Bill of Materials, BOM)

| Componente / modelo | Fabricante | Ref. fabricante | Cantidad | Función | Proveedor |
| --- | --- | --- | ---: | --- | --- |
| ESP32 DevKit (módulo ESP32-WROOM-32D, USB por CP2102) | Espressif (módulo) | ESP32-WROOM-32D | 1 | Control y comunicaciones | Pendiente |
| Módulo de 4 relés 5 V con optoacoplador y disparo alto/bajo | Keenso | SRD-05VDC-SL-C (10 A, 30 V DC) | 1 | Bomba, calentador y válvula | 9,59 € |
| Sensor de nivel sin contacto | DFRobot | SEN0204 | 1 | Nivel del depósito 1 | Pendiente |
| Sensor de turbidez | DFRobot | SEN0189 | 1 | Estado del agua usada (filtro) | Pendiente |
| Sonda de temperatura sumergible | Maxim (Analog Devices) | DS18B20 | 1 | Temperatura del agua | Pendiente |
| Módulo de relé de 10 A con bobina de 12 V | Songle | SRD-12VDC-SL-C | 1 | Calentador | Pendiente |
| Válvula de bola motorizada de 12 V | - | CWX-25S (modo CR02) | 1 | Paso del agua a la ducha | Pendiente |
| Bomba sumergible de 12 V y 0,25 A | - | Pendiente | 1 | Impulsión | Pendiente |
| Calentador de inmersión de 12 V y 120 W | - | Pendiente | 1 | Calentamiento | Pendiente |
| Pantalla TFT de 3,5" SPI, 320×480 (tipo MSP3520) | - | ILI9488 + XPT2046 | 1 | Interfaz local | Pendiente |
| Buzzer | - | - | 1 | Avisos sonoros | Pendiente |
| Fuente de 12 V y 15 A | - | - | 1 | Alimentación del calentador | Pendiente |
| Fuente de 12 V y 2 A, con adaptador de jack | - | - | 1 | Bomba, válvula y bobina del relé de 10 A | Pendiente |
| Protoboard para los 12 V | - | - | 1 | Raíles de 12 V, aparte de la lógica | Pendiente |
| Cargador USB de 5 V y 2 A | - | - | 1 | ESP32, módulo de relés y sensores de 5 V | Pendiente |

La placa de extensión STEMinds V1.0 (MCP23017 + ADS1115) y el relé Gravity DFR0017 ya no se usan (ver 9.2).

## 5. Arquitectura del sistema (SysML)

### 5.1. Diagrama de definición de bloques (BDD)

```mermaid
classDiagram
    direction LR
    class SPockShower
    <<block>> SPockShower
    class ESP32DevKit
    <<block>> ESP32DevKit
    ESP32DevKit : firmware ESP-IDF
    class ModuloReles
    <<block>> ModuloReles
    ModuloReles : 4 relés SRD-05VDC por GPIO
    class Acondicionamiento
    <<block>> Acondicionamiento
    Acondicionamiento : calentador, relé 10 A, DS18B20
    class Circulacion
    <<block>> Circulacion
    Circulacion : válvula, bomba, sensor de nivel
    class Filtrado
    <<block>> Filtrado
    Filtrado : sensor de turbidez
    class ConfiguracionLocal
    <<block>> ConfiguracionLocal
    ConfiguracionLocal : pantalla táctil, buzzer
    class ConfiguracionRemota
    <<block>> ConfiguracionRemota
    ConfiguracionRemota : ThingsBoard, Telegram, OTA
    SPockShower *-- ESP32DevKit
    SPockShower *-- ModuloReles
    SPockShower *-- Acondicionamiento
    SPockShower *-- Circulacion
    SPockShower *-- Filtrado
    SPockShower *-- ConfiguracionLocal
    SPockShower o-- ConfiguracionRemota
```

El sistema es un único dispositivo. Los cinco subsistemas son bloques del mismo firmware en un solo ESP32, no nodos de red separados. La configuración remota está en la nube (ThingsBoard Cloud) y no forma parte del hardware.

| Subsistema | Componentes |
| --- | --- |
| Acondicionamiento del agua | Calentador, relé de 10 A (activado por el relé 2, GPIO33), DS18B20, histéresis de 1 °C y corte a 55 °C. |
| Circulación | Válvula (relé 3, GPIO16), bomba (relé 1, GPIO32) y sensor de nivel. La bomba arranca `VALVULA_T_APERTURA_MS` después de abrir la válvula. |
| Filtrado | Turbidez por el ADC1 del ESP32 (GPIO34, divisor 10k/10k), medida al final de FILTRADO, con el umbral `UMBRAL_TURBIDEZ_PCT`. |
| Configuración local | Pantalla táctil con LVGL y buzzer. |
| Configuración remota | ThingsBoard (telemetría, RPC, paneles y alarmas), Telegram y OTA. |

### 5.2. Diagrama de bloques internos (IBD)

Circuito del agua: el agua va del depósito 1 (con el calentador, el sensor de temperatura y la bomba) a la válvula, de ahí a la bandeja de la ducha y, por gravedad, al depósito 2, donde está el sensor de turbidez. El depósito 1 se llena a mano.

```mermaid
flowchart LR
    D1["Depósito 1"] --> V["Válvula"] --> B["Bandeja"] -- "gravedad" --> D2["Depósito 2"]
```

Conexiones entre bloques y con la nube:

```mermaid
flowchart LR
    F1["Fuente 12 V 2 A"] -- "COM de los relés 1, 2 y 3" --> REL
    USB["Cargador USB 5 V"] --> DEV["ESP32 DevKit"]
    DEV -- "5V, GND, IN1-IN4 (IO32/IO33/IO16/IO17)" --> REL["Módulo de 4 relés 5 V"]
    F2["Fuente 12 V calentador"] --> FUS["Clavija con fusible"] --> R10["Relé 10 A"] --> CAL["Calentador 120 W"]
    REL -- "relé 1" --> BOMBA["Bomba 12 V"]
    REL -- "relé 2" --> R10
    REL -- "relé 3" --> VAL["Válvula motorizada"]
    DEV -- "IO14" --> BUZ["Buzzer"]
    DEV -- "IO34 (divisor 10k/10k)" --> TURB["Sensor de turbidez SEN0189"]
    DEV -- "IO21 (divisor)" --> NIVEL["Sensor de nivel SEN0204"]
    DEV -- "OneWire IO19" --> TEMP["DS18B20"]
    DEV -- "SPI IO18/IO23/IO27" --> PANT["Pantalla ILI9488 + táctil XPT2046"]
    DEV -- "Wi-Fi, MQTT" --> TB["ThingsBoard Cloud"]
    TB -- "REST API Call" --> TG["Bot de Telegram"]
    GH["GitHub Releases"] -- "HTTPS (OTA)" --> DEV
```

Telegram se integra a través de las reglas de ThingsBoard, no directamente con el ESP32.

### 5.3. Arquitectura lógica del firmware

#### Máquina de estados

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

Desde cualquier estado se pasa a ERROR si salta una condición de seguridad ([seguridad.c](main/control/seguridad.c)) o si no se pudieron configurar los GPIO de los relés.

| `estado` | Estado | Qué hace |
| --- | --- | --- |
| 0 | REPOSO | Todo apagado, esperando `iniciar`. El ESP32 entra en light sleep. |
| 1 | LLENADO | Espera a que se llene el depósito a mano. Todo apagado. Máximo 120 s. |
| 2 | PRECALENTAMIENTO | Calienta hasta la temperatura objetivo con la válvula cerrada y la bomba parada. Máximo 25 min. |
| 3 | DUCHA | Abre la válvula y, cuando ha terminado de abrir (`VALVULA_T_APERTURA_MS`), enciende la bomba. El calentador mantiene la temperatura con 1 °C de histéresis. Máximo 10 min. |
| 4 | FILTRADO | Cierra la válvula, para la bomba, espera 30 s y mide la turbidez para decidir si el filtro está saturado. |
| 5 | ERROR | Todo apagado hasta recibir `reset`. |

| `error` | Código | Causa |
| --- | --- | --- |
| 0 | `ERR_NINGUNO` | Sin error. |
| 1 | `ERR_TIMEOUT_LLENADO` | El depósito no se llenó en 120 s. |
| 2 | `ERR_TIMEOUT_PRECALENT` | No llegó a la temperatura objetivo en 25 min. |
| 3 | `ERR_NIVEL_BAJO` | Falta agua durante el precalentamiento. |
| 4 | `ERR_SOBRETEMP` | La temperatura llegó a 55 °C. |
| 5 | `ERR_SENSOR_TEMP` | Más de 5 s seguidos sin lectura de temperatura mientras se calienta. |
| 6 | `ERR_ACTUADORES` | No se pudieron configurar los GPIO de los relés. |

"Nivel bajo", "calentando", "agua lista" y "filtro saturado" no son estados: son indicadores de la pantalla.

#### Módulos

El código está en `main/`: el control en `main/control/`, los actuadores y el buzzer en `main/actuadores/`, la pantalla en `main/pantalla/`, los sensores en `main/sensores/` y la conectividad en `main/red/`. En `main/` quedan el arranque, `config.h` y `tipos.h`.

| Archivo | Qué hace |
| --- | --- |
| [main.c](main/main.c) | Arranque: apaga los actuadores, inicia NVS, sensores, pantalla, máquina de estados, OTA y Wi-Fi. |
| [maquina_estados.c](main/control/maquina_estados.c) | Máquina de estados, control del calentador y tarea de telemetría. |
| [seguridad.c](main/control/seguridad.c) | Condiciones que llevan a ERROR: sobretemperatura y falta de nivel. El sensor caído lo detecta la máquina de estados. |
| [energia.c](main/control/energia.c) | Frecuencia dinámica y light sleep en REPOSO. |
| [actuadores.c](main/actuadores/actuadores.c) | Bombas, válvula y calentador (módulo de 4 relés por GPIO) y buzzer. Al arrancar pone cada pin al nivel de apagado antes y después de configurarlo como salida. |
| [avisos.c](main/actuadores/avisos.c) | Pitidos del buzzer. |
| [sensor_nivel.c](main/sensores/sensor_nivel.c) | Sensor de nivel con antirrebote. |
| [sensor_turbidez.c](main/sensores/sensor_turbidez.c) | Turbidez por el ADC1 del ESP32 (`adc_oneshot`, calibración line fitting) tras el divisor 10k/10k. Se mide al final de FILTRADO. |
| [sensor_temperatura.c](main/sensores/sensor_temperatura.c) | DS18B20. Una lectura cada 250 ms fuera de REPOSO y una por minuto en REPOSO, soltando el bus entre medidas. |
| [pantalla.c](main/pantalla/pantalla.c) | Pantalla táctil con LVGL: pantallas de inicio, ducha y error, botones y estado. |
| [thingsboard.c](main/red/thingsboard.c) | Cliente MQTT: telemetría, RPC y atributos. |
| [ota.c](main/red/ota.c) | Actualización OTA: comprobación, descarga, vuelta atrás y planificación diaria. |
| [wifi_manager.c](main/red/wifi_manager.c) | Wi-Fi en modo estación, portal en modo AP para configurarla y SNTP. |

Las constantes (pines, tiempos y umbrales) están en [config.h](main/config.h) y los tipos compartidos en [tipos.h](main/tipos.h).

#### Pantalla

Las pantallas se dibujan desde el ESP32 con LVGL ([pantalla.c](main/pantalla/pantalla.c)). El ESP32 elige la pantalla según el estado:

<table>
  <tr>
    <td align="center"><img src="documents/img/pantalla/01_inicio.jpg" width="220"><br>Inicio (REPOSO)</td>
    <td align="center"><img src="documents/img/pantalla/02_ducha.jpg" width="220"><br>Ducha (en LLENADO)</td>
    <td align="center"><img src="documents/img/pantalla/03_error.jpg" width="220"><br>Error (depósito no llenado a tiempo)</td>
  </tr>
</table>

| Pantalla | Estados | Contenido |
| --- | --- | --- |
| Inicio | REPOSO | Botón **Iniciar ducha**. |
| Ducha | LLENADO a FILTRADO | Mensaje de estado, temperatura del agua con barra, LEDs de nivel bajo, agua lista, calentando y filtro, temperatura objetivo con botones **−** y **+**, **Aplicar** y **Parar (mantener)**. |
| Error | ERROR | Causa del error y botón **Reiniciar**. |

**−** y **+** cambian la temperatura objetivo de 0,5 en 0,5 °C, pero no se aplica hasta pulsar **Aplicar**. Un LED pequeño junto a Aplicar indica que hay un cambio sin aplicar, y a los 15 s sin pulsar se descarta. Iniciar, Parar (mantener) y Reiniciar mandan las mismas órdenes que los RPC de ThingsBoard. Parar (mantener) solo actúa si se mantiene pulsado 1 s (`T_PULSACION_LARGA_MS` en [pantalla.c](main/pantalla/pantalla.c)), porque el ruido del relé del calentador metía toques fantasma. En REPOSO, tras un minuto sin tocarla, la pantalla se apaga y deja dormir al chip; un toque (T_IRQ) la vuelve a encender. Ese toque no pulsa ningún botón, porque se ignora durante 1 s (`T_IGNORAR_TOQUE_US`).

El táctil se calibra en el callback process_coordinates de pantalla.c con los valores TACTIL_* de config.h, medidos tocando las cuatro esquinas. Para recalibrar, poner TACTIL_DEBUG a 1 y leer el log.

#### Tareas de FreeRTOS

| Tarea | Prioridad | Cuándo existe | Qué hace |
| --- | --- | --- | --- |
| `fsm_task` | 5 | Siempre | Máquina de estados. Periodo de 100 ms (1 s en REPOSO). La vigila el watchdog, que reinicia el chip si se cuelga. |
| `temp_task` | 4 | Siempre | Lecturas del DS18B20. |
| `taskLVGL` | 4 | Siempre | Dibuja la pantalla y lee la táctil (la crea `esp_lvgl_port`). |
| `portal_ap` | 4 | Solo si la Wi-Fi guardada no llega a conectar | Abre el portal de configuración. Sin Wi-Fi guardada, el portal se abre directamente al arrancar. |
| `telemetria` | 3 | Siempre | Envía la telemetría sin bloquear la máquina de estados. |
| `ota_task` | 3 | Solo durante una OTA | Descarga e instala el firmware. |
| `ota_planif` | 2 | Siempre | Valida el firmware nuevo y lanza las comprobaciones de OTA. |

La Wi-Fi, MQTT y lwIP tienen sus propias tareas dentro de ESP-IDF.

### 5.4. Parámetros técnicos del firmware

| Parámetro | Valor configurado | Referencia |
| --- | --- | --- |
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
| Calibración de la turbidez | 4,2 V limpia, 2,5 V turbia (tensión del sensor, antes del divisor), media de 8 muestras (valores del datasheet, sin calibrar) | `TURBIDEZ_V_LIMPIA`, `TURBIDEZ_V_TURBIA`, `TURBIDEZ_MUESTRAS` en [config.h](main/config.h) |
| Entrada de la turbidez | GPIO34 (ADC1), atenuación de 12 dB, divisor 10k/10k (factor 2) | `PIN_TURBIDEZ`, `TURBIDEZ_FACTOR_DIVISOR` en [config.h](main/config.h) |
| Watchdog de tareas | 5 s, reinicia el chip | `CONFIG_ESP_TASK_WDT_TIMEOUT_S`, `CONFIG_ESP_TASK_WDT_PANIC` en [sdkconfig.defaults](sdkconfig.defaults) |
| Flash | 4 MB | `CONFIG_ESPTOOLPY_FLASHSIZE_4MB` en [sdkconfig.defaults](sdkconfig.defaults) |
| Particiones OTA | `ota_0` y `ota_1` de 1984K; además nvs 16K, otadata 8K, phy_init 4K y spiffs 64K | [partitions.csv](partitions.csv) |
| Plazo para validar una OTA | 5 min con Wi-Fi | `PLAZO_VALIDAR_MS` en [ota.c](main/red/ota.c) |
| Comprobación diaria de OTA | 3 h (hora de Madrid) | `OTA_HORA_DIARIA` en [Kconfig.projbuild](main/Kconfig.projbuild) |
| URL de la OTA | `https://github.com/r-nunop/esp-shower/releases/latest/download/S_PockShower.bin` | `OTA_URL` en [Kconfig.projbuild](main/Kconfig.projbuild) |
| Broker MQTT | `mqtt://mqtt.eu.thingsboard.cloud` | `TB_URI` en [Kconfig.projbuild](main/Kconfig.projbuild) |
| SSID del AP de configuración | `ESP32_SBC26M14`, canal 6, abierto | `AP_SSID`, `AP_CANAL` en [config.h](main/config.h) |
| Reintentos de conexión Wi-Fi | 10 | `WIFI_MAX_REINTENTOS` en [config.h](main/config.h) |
| Pantalla | 320×480, SPI a 20 MHz | `PANTALLA_ANCHO`, `PANTALLA_ALTO`, `PANTALLA_SPI_HZ` en [config.h](main/config.h) |

## 6. Diseño electrónico y conexiones

### 6.1. Circuito esquemático

![Diagrama de conexiones](documents/img/esquema.svg)

**Herramienta:** Pendiente

Diagrama de conexiones provisional; el esquema eléctrico definitivo del montaje con el DevKit está pendiente. El diseño del anteproyecto, con la Eduponics Mini, está en [documents/anteproyecto](documents/anteproyecto) (EasyEDA).

Hay tres alimentaciones:

- **Cargador USB de 5 V y 2 A**: alimenta el DevKit. Del DevKit salen 3,3 V a la pantalla y al DS18B20, y 5 V (pin 5V) al DC+ del módulo de relés y a los sensores de nivel y turbidez.
- **Fuente de 12 V y 2 A**: llega por el adaptador de jack. Su − va a una protoboard aparte, solo para los 12 V y separada de la de la lógica. El raíl + va a los COM de los relés 1, 2 y 3. El raíl − va al − de la bomba, al común de la válvula y al DC− del módulo de relé de 10 A. No hace falta unir el − de 12 V con el GND del DevKit: los relés aíslan los dos lados. Por la protoboard pasan menos de 0,5 A (bomba 0,25 A, válvula unos 0,17 A y la bobina del relé de 10 A). El circuito del calentador (unos 10 A) nunca pasa por la protoboard: va con cable grueso y bornas de tornillo, de su fuente al fusible, al relé de 10 A y al calentador.
- **Fuente independiente de 12 V y 15 A**: solo el calentador, protegido por el fusible de su clavija de mechero.

Cada bobina SRD-05VDC del módulo de relés gasta unos 0,36 W (≈ 72 mA a 5 V), según el datasheet de Songle.

### 6.2. Pinout de conexiones

Tal como están en [config.h](main/config.h):

| Pin ESP32 | Componente(s) | Pin periférico | Señal / función |
| --- | --- | --- | --- |
| IO32 | Módulo de relés, relé 1 | IN1 | Bomba. Activo en alto |
| IO33 | Módulo de relés, relé 2 | IN2 | Activa el módulo de relé de 10 A del calentador (SRD-12VDC-SL-C). Activo en alto |
| IO16 | Módulo de relés, relé 3 | IN3 | Válvula motorizada: activado = abierta (COM a +12 V, NO al cable que abre, NC al que cierra) |
| IO17 | Módulo de relés, relé 4 | IN4 | Bomba de la bandeja. Opcional, desactivada con `USAR_BOMBA_BANDEJA 0`: la bandeja vacía por gravedad. El pin se deja apagado |
| IO14 | Buzzer activo | + | Avisos sonoros. Activo en alto |
| IO34 | Sensor de turbidez SEN0189 | OUT | ADC1, tras un divisor 10 kΩ / 10 kΩ (el sensor da hasta unos 4,5 V). Pin solo de entrada |
| IO21 | Sensor de nivel SEN0204 | OUT | Nivel, con divisor de 10 kΩ (lado sensor) y 20 kΩ (a GND) porque el sensor da 5 V. `NIVEL_VALOR_CON_AGUA` por comprobar. |
| IO19 | DS18B20 | DQ | OneWire, con 4,7 kΩ entre datos y 3,3 V |
| IO18 | Pantalla y táctil | SCK / T_CLK | SPI: reloj |
| IO23 | Pantalla y táctil | SDI / T_DIN | SPI: datos hacia los periféricos |
| IO27 | Táctil XPT2046 | T_DO | SPI: datos de la táctil (el SDO de la pantalla no se conecta) |
| IO5 | Pantalla ILI9488 | CS | Selección de la pantalla (20 MHz) |
| IO4 | Pantalla ILI9488 | DC | Dato / comando |
| IO22 | Pantalla ILI9488 | RESET | Reset |
| IO25 | Pantalla ILI9488 | LED | Retroiluminación |
| IO26 | Táctil XPT2046 | T_CS | Selección de la táctil (1 MHz) |
| IO13 | Táctil XPT2046 | T_IRQ | Toque; despierta del light sleep |

Por qué estos pines (también está en [config.h](main/config.h)):

- GPIO32 y GPIO33 quedan libres al quitar el I2C de la placa de extensión.
- GPIO16 y GPIO17 sirven en el módulo WROOM; en un WROVER los ocupa la PSRAM.
- Ningún relé va en un pin de arranque (0, 2, 5, 12, 15). Al arrancar o tras un reinicio los GPIO quedan sin nivel y, con disparo por nivel alto (jumpers S1–S4 en «High», `RELE_NIVEL_ON 1`), los relés quedan apagados.
- GPIO34 es del ADC1 (el ADC2 lo comparte el Wi-Fi) y es solo de entrada.
- El divisor de la turbidez es 10k/10k porque el ADC del ESP32 con atenuación de 12 dB solo mide bien entre 150 y 2450 mV (documentación de ESP-IDF): 4,5 V / 2 = 2,25 V.

### 6.3. Detalles de los módulos

La placa original, la STEMinds Eduponics Mini, se averió (regulador de 3,3 V en cortocircuito), y después la placa de extensión dejó de dar 3,3 V a sus chips (ver 9.2). El montaje actual usa un **ESP32 DevKit** con los actuadores y sensores conectados directamente a sus GPIO.

- **Módulo de 4 relés de 5 V** Keenso (SRD-05VDC-SL-C, 10 A a 30 V DC, con optoacoplador). Jumpers S1–S4 en «High»: cada relé se activa con nivel alto en su IN. Las bobinas se alimentan del pin 5V del DevKit y cada IN va directo a un GPIO.
- **Bomba** de 12 V sumergible, en el relé 1. No puede funcionar en seco.
- **Válvula motorizada** de 12 V, en el relé 3: COM a +12 V fijo, NO al cable que abre y NC al que cierra, así que relé activado = válvula abierta.
- **Calentador** de inmersión de 12 V y 120 W (unos 10 A). Lo conmuta un módulo de relé de 10 A con bobina de 12 V (SRD-12VDC-SL-C, 10 A a 30 V DC), activado por el relé 2 del módulo de 4 relés. El circuito del calentador va aparte, con su propia fuente.
- **Buzzer** activo, directo a GPIO14 y activo en alto.
- **Sensor de nivel** DFRobot SEN0204, sin contacto.
- **Sensor de turbidez** DFRobot SEN0189. Da hasta unos 4,5 V y va al ADC1 del ESP32 (GPIO34) por un divisor 10k/10k. Va siempre alimentado desde los 5 V del DevKit.
- **Sensor de temperatura** DS18B20 (OneWire).
- **Pantalla** TFT de 3,5" y 320×480 por SPI, con controlador ILI9488 y táctil resistiva XPT2046 (módulo tipo MSP3520). Va a 3,3 V.

## 7. Casos de uso y vídeos demostrativos

**🎬 Vídeo general del proyecto:** Pendiente

| ID | Caso de uso | Acción del usuario o evento | Resultado esperado | Vídeo (MM:SS) | Evidencia visual |
| --- | --- | --- | --- | :---: | --- |
| CU-01 | Configurar la Wi-Fi desde el portal AP | Conectarse a la red `ESP32_SBC26M14` y enviar el SSID y la contraseña desde el portal. | El portal responde "Credenciales guardadas", la placa se reinicia y se conecta a la Wi-Fi y a ThingsBoard. | Pendiente | Pendiente |
| CU-02 | Ducha completa desde la pantalla | Pulsar **Iniciar ducha** con el depósito lleno. | PRECALENTAMIENTO hasta la temperatura objetivo, aviso de agua lista, DUCHA con la válvula abierta y la bomba en marcha, FILTRADO y vuelta a REPOSO. | Pendiente | Pendiente |
| CU-03 | Iniciar y fijar la temperatura desde ThingsBoard | RPC `setTemperatura` e `iniciar` desde el panel. | La temperatura objetivo cambia y empieza la ducha; el panel muestra el estado y la temperatura. | Pendiente | Sí: [captura del panel](documents/thingsboard/panel_s-pockshower.png) |
| CU-04 | Alarma y aviso por Telegram | Se produce un error, falta agua con la ducha en marcha, el agua pasa de 50 °C o el filtro se satura. | ThingsBoard crea la alarma y llega un mensaje por Telegram. | Pendiente | Parcial: lista de alarmas en la [captura del panel](documents/thingsboard/panel_s-pockshower.png) |
| CU-05 | Error de seguridad | Quitar la sonda de temperatura o el agua mientras se calienta. | Se pasa a ERROR con todo apagado, suena el aviso y la pantalla muestra la causa hasta `reset`. | Pendiente | Pendiente |
| CU-06 | Filtro saturado tras la ducha | Terminar una ducha con agua turbia en el depósito 2. | Al final de FILTRADO la turbidez supera el umbral, suena el aviso y se marca `filtro_saturado`. | Pendiente | Pendiente |
| CU-07 | Actualización OTA | Publicar una versión nueva y lanzar `startOTA` o asignarla desde ThingsBoard. | La placa descarga la versión nueva, se reinicia y envía `fw_state: UPDATED`. | Pendiente | Pendiente |
| CU-08 | Reposo con light sleep | Dejar la ducha en REPOSO sin tocar la pantalla. | Al minuto se apaga la pantalla, el chip entra en light sleep y sigue respondiendo a los RPC. | Pendiente | Pendiente |

## 8. EVIDENCIAS sobre implementación de los retos de la asignatura

**Sí** significa que la funcionalidad está implementada; **No** que no se ha hecho. Lo implementado en el firmware compila en el CI, pero falta probarlo con el montaje final (sección 9.4).

| Funcionalidad | ¿Implementado? | Descripción / evidencia |
| --- | :---: | --- |
| Sensores | Sí | Nivel (SEN0204), temperatura (DS18B20) y turbidez (SEN0189 por el ADC1 del ESP32) (CU-02, CU-05, CU-06) |
| Actuadores | Sí | Bomba, válvula motorizada, calentador por relé de 10 A y buzzer, con un módulo de 4 relés controlado por GPIO (CU-02) |
| Plataforma IoT | Sí | ThingsBoard Cloud por MQTT: telemetría, RPC y atributos (CU-03) |
| ↳ Paneles de monitorización de datos | Sí | Panel principal y vista de mantenimiento (OTA, cadencia e histórico de turbidez) (CU-03) |
| ↳ Alarmas y reglas | Sí | Cuatro reglas de alarma en el perfil del dispositivo y cadenas de reglas (CU-04) |
| Punto de acceso para configurar Wi-Fi y/u otros parámetros | Sí | Portal en modo AP para guardar el SSID y la contraseña (CU-01) |
| Telegram unidireccional | Sí | Las alarmas se envían al bot desde la cadena de reglas de ThingsBoard (CU-04) |
| Telegram bidireccional | No | - |
| Bluetooth | No | - |
| Actualización remota de firmware (OTA) | Sí | Desde GitHub Releases, con comprobación diaria, disparo desde ThingsBoard y vuelta atrás (CU-07) |
| Estrategias de ahorro de consumo | Sí | Light sleep y cadencias lentas en REPOSO (CU-08) |

### 8.0. Trazabilidad de los retos en el código fuente

| Funcionalidad | Implementación documentada | Evidencia |
| --- | --- | --- |
| Sensores | [sensor_nivel.c](main/sensores/sensor_nivel.c), [sensor_temperatura.c](main/sensores/sensor_temperatura.c), [sensor_turbidez.c](main/sensores/sensor_turbidez.c) | [config.h](main/config.h), CU-02, CU-05, CU-06 |
| Actuadores | [actuadores.c](main/actuadores/actuadores.c), [avisos.c](main/actuadores/avisos.c) | [config.h](main/config.h), CU-02 |
| Máquina de estados y seguridad | [maquina_estados.c](main/control/maquina_estados.c), [seguridad.c](main/control/seguridad.c) | CU-02, CU-05 |
| Pantalla | [pantalla.c](main/pantalla/pantalla.c) | CU-02 |
| IoT | [thingsboard.c](main/red/thingsboard.c), [maquina_estados.c](main/control/maquina_estados.c) (tarea de telemetría) | CU-03 |
| Paneles y reglas | Configuración en ThingsBoard, exportada en [documents/thingsboard](documents/thingsboard): [panel](documents/thingsboard/dashboard_s-pockshower.json), [perfil del dispositivo](documents/thingsboard/device_profile_s-pockshower.json), [cadena raíz](documents/thingsboard/rule_chain_root.json), reglas de alarma (`alarm_rule_*.json`) y [campo calculado](documents/thingsboard/calculated_field_textos.json) | CU-03, CU-04 |
| Access Point | [wifi_manager.c](main/red/wifi_manager.c) | CU-01 |
| Telegram unidireccional | [Cadena de reglas de Telegram](documents/thingsboard/rule_chain_telegram.json), en ThingsBoard; no hay código de Telegram en el firmware | CU-04 |
| OTA | [ota.c](main/red/ota.c), [thingsboard.c](main/red/thingsboard.c) (atributos), [build.yml](.github/workflows/build.yml), [partitions.csv](partitions.csv) | CU-07 |
| Bajo consumo | [energia.c](main/control/energia.c), [maquina_estados.c](main/control/maquina_estados.c), [sensor_temperatura.c](main/sensores/sensor_temperatura.c), [pantalla.c](main/pantalla/pantalla.c) | CU-08 |

### 8.1. Punto de acceso y configuración

![Portal de configuración](documents/img/portal-ap.png)

*Pendiente: captura del portal.*

Sin Wi-Fi guardada, o si la guardada no llega a conectar tras 10 intentos, la placa abre la red abierta `ESP32_SBC26M14` con un portal para introducir el SSID y la contraseña ([wifi_manager.c](main/red/wifi_manager.c)). Las credenciales se guardan en SPIFFS y la placa se reinicia. El token de ThingsBoard no se configura aquí: va en `menuconfig` (sección 11).

### 8.2. Plataforma IoT: paneles y reglas

![Panel de ThingsBoard](documents/thingsboard/panel_s-pockshower.png)

El panel muestra el estado y el error como texto, la temperatura actual y la objetivo, si hay agua, si el filtro está saturado, la turbidez y la gráfica de temperatura de los últimos 30 minutos. Tiene botones RPC para **Iniciar ducha**, **Detener** y **Reset**, un deslizador para la temperatura objetivo (20 a 45 °C) y la lista de alarmas. El botón **Mantenimiento** abre una segunda vista con la versión del firmware, el botón de OTA, la cadencia de telemetría y el histórico de turbidez ([captura](documents/thingsboard/panel_s-pockshower_mantenimiento.png)).

Un campo calculado ([calculated_field_textos.json](documents/thingsboard/calculated_field_textos.json)) traduce los códigos `estado` y `error` a texto para el panel.

#### Reglas de alarma

Están en el perfil del dispositivo ([device_profile_s-pockshower.json](documents/thingsboard/device_profile_s-pockshower.json)):

| Alarma | Gravedad | Se crea cuando | Se borra cuando |
| --- | --- | --- | --- |
| Agua demasiado caliente | Crítica | `temp` > 50 °C | `temp` < 45 °C |
| Ducha en error | Crítica | `estado` = 5 (ERROR); el detalle lleva el código de `error` | La ducha sale de ERROR |
| Sin agua con la ducha en marcha | Mayor | `nivel_ok` = no en PRECALENTAMIENTO o DUCHA | `nivel_ok` = sí |
| Filtro saturado | Aviso | `filtro_saturado` = sí | `filtro_saturado` = no |

La alarma de agua caliente salta a 50 °C, antes del corte del firmware a 55 °C, como aviso previo.

#### Telemetría

Se publica en `v1/devices/me/telemetry`. En REPOSO y ERROR, cada 60 s. En las fases activas, con la cadencia de `setCadencia` (1 s por defecto). En cada cambio de estado se envía al momento.

| Clave | Tipo | Notas |
| --- | --- | --- |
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
| --- | --- | --- |
| `iniciar` | - | Empieza una ducha (solo en REPOSO y sin OTA en curso). |
| `detener` | - | En DUCHA pasa a FILTRADO. En LLENADO o PRECALENTAMIENTO vuelve a REPOSO. |
| `setTemperatura` | número, 20–45 | Temperatura objetivo en °C. |
| `reset` | - | Sale de ERROR. |
| `setCadencia` | número, 1–3600 | Segundos entre envíos de telemetría en las fases activas. |
| `startOTA` | - | Comprueba si hay una versión nueva (solo en REPOSO). |

La respuesta es `{"status": ...}` con `ok`, `rechazado`, `comando_invalido` o `json_invalido`.

### 8.3. Telegram

Las alarmas se envían a un bot de Telegram desde ThingsBoard, no desde el ESP32. La cadena raíz pasa los eventos de alarma a la cadena [Telegram](documents/thingsboard/rule_chain_telegram.json), que:

1. Filtra los mensajes que son alarmas (nodo *Es alarma*).
2. Compone el texto con un script TBEL: `S-PockShower: <alarma> (<gravedad>) - <detalle>`.
3. Lo envía con un nodo **REST API Call** a `https://api.telegram.org/bot<TOKEN_BOT>/sendMessage`.

El token del bot y el `chat_id` solo están en ThingsBoard: en el archivo exportado van como `<TOKEN_BOT>` y `<CHAT_ID>`.

*Pendiente: captura de un aviso recibido en Telegram.*

### 8.4. Actualización remota del firmware (OTA)

| Característica | Implementación |
| --- | --- |
| Plataforma de alojamiento del binario | GitHub Releases de este repositorio (`S_PockShower.bin`) |
| URL o repositorio del firmware | `https://github.com/r-nunop/esp-shower/releases/latest/download/S_PockShower.bin` (`OTA_URL` en [Kconfig.projbuild](main/Kconfig.projbuild)) |
| Protocolo de descarga | HTTPS, con el paquete de certificados de mbedTLS. Solo se aceptan URL `https://` |
| Actualización automática periódica | Sí |
| Frecuencia u horario de comprobación | Todos los días a las 03:00, hora de Madrid (`OTA_HORA_DIARIA`) |
| Actualización automática por evento | Sí: al arrancar la placa |
| Actualización manual por el usuario | Sí |
| Mecanismo de activación manual | ThingsBoard: RPC `startOTA` (botón de la vista de mantenimiento) o asignando la versión en el panel de OTA |
| Control de versiones | `PROJECT_VER` en el [CMakeLists.txt](CMakeLists.txt) raíz y etiquetas `vX.Y.Z`, comprobadas en el CI. Solo se instalan versiones más nuevas que la instalada |

**Política de actualización:**

La placa solo empieza una actualización en REPOSO, y si mientras descarga empieza una ducha, espera a que vuelva a REPOSO o a ERROR para reiniciar. La descarga se escribe en la partición OTA libre (`ota_0` u `ota_1`) y, al reiniciar, la versión nueva queda pendiente de validar: si no conecta con ThingsBoard en 5 minutos con Wi-Fi, el bootloader vuelve sola a la anterior y la placa envía `fw_state: FAILED`. El estado de la actualización se publica en los atributos de cliente `current_fw_title`, `current_fw_version`, `fw_state` (`DOWNLOADING`, `DOWNLOADED`, `VERIFIED`, `UPDATING`, `UPDATED` o `FAILED`) y `fw_error`. Desde el panel de OTA de ThingsBoard se asigna una versión con los atributos compartidos `fw_title`, `fw_version` y `fw_url`, creando el paquete con **URL externa** (la de la Release).

Para publicar una versión:

1. En una rama, subir `PROJECT_VER` en el [CMakeLists.txt](CMakeLists.txt) raíz (por ejemplo, de `1.1.0` a `1.2.0`) y fusionarla en `main`.
2. Crear la etiqueta y subirla:

   ```sh
   git switch main && git pull
   git tag v1.2.0
   git push origin v1.2.0
   ```

3. GitHub Actions comprueba que la etiqueta coincide con `PROJECT_VER`, compila y publica `S_PockShower.bin` en una Release.

No publicar nunca un binario sin cambiar la versión, ni repetir un número de versión.

- [Implementación de la actualización OTA](main/red/ota.c)
- Vídeo demostrativo de actualización OTA: Pendiente

### 8.5. Política de ahorro energético

La ducha pasa casi todo el tiempo en REPOSO. Ahí la telemetría baja a un envío por minuto, la máquina de estados a un ciclo por segundo, el sensor de temperatura a una lectura por minuto y el chip entra en light sleep con frecuencia dinámica, sin perder la conexión con ThingsBoard. Mientras se usa la pantalla, el light sleep se bloquea; tras un minuto sin tocarla en REPOSO se apaga y el chip puede dormir, y un toque la despierta. No se usa deep sleep porque la placa tiene que responder en todo momento a un RPC o a la pantalla.

El calentador (120 W, unos 10 A) es casi todo el consumo, así que va con su fuente propia. La justificación, las estimaciones y el balance de potencia están en [politica_consumo.md](documents/politica_consumo.md).

## 9. Limitaciones y aspectos de mejora

| Limitación / mejora | Impacto | Mejora propuesta |
| --- | --- | --- |
| Firmware sin probar con el montaje final | Las funciones marcadas como implementadas no están validadas en la placa | Completar las pruebas de la issue [#5](https://github.com/r-nunop/esp-shower/issues/5) |
| El portal AP es abierto y guarda la contraseña de la Wi-Fi en texto plano en SPIFFS | Cualquiera cerca puede entrar al portal o leer la contraseña de la flash | WPA2 en el AP y NVS cifrada |
| La conexión MQTT con ThingsBoard no va cifrada | El token del dispositivo viaja en claro | `mqtts://` con TLS |
| Un RPC responde `ok` cuando el comando entra en la cola, no cuando se ejecuta | El panel puede dar por hecha una orden que luego se rechaza | Responder cuando la máquina de estados ejecuta el comando |
| Sin termostato de respaldo en el calentador | No hay corte independiente del firmware | Termostato bimetálico en serie con el calentador |
| En REPOSO, tras un minuto sin tocar la pantalla, se apaga | El primer toque solo la enciende | Atender también el primer toque |
| Montaje con cables Dupont | Conexiones que se pueden soltar | PCB propia |
| Consumo sin medir | Las cifras de consumo son estimaciones | Medirlo (ver [politica_consumo.md](documents/politica_consumo.md)) |
| Turbidez y apertura de la válvula sin calibrar | Los umbrales salen del datasheet y el retardo de la bomba es provisional | Calibrar el sensor y cronometrar la válvula |
| Llenado a mano | El usuario tiene que llenar el depósito 1 | Bomba de llenado |
| Sin Telegram bidireccional ni Bluetooth | Retos no cubiertos | Comandos del bot por la cadena de reglas |

### 9.1. Seguridad

Física y eléctrica:

| Medida | Cómo se consigue |
| --- | --- |
| Corte por sobretemperatura | Con 55 °C o más se pasa a ERROR y se apaga todo ([seguridad.c](main/control/seguridad.c)). |
| Falta de agua | Sin nivel en PRECALENTAMIENTO se pasa a ERROR; sin nivel en DUCHA se pasa a FILTRADO. El calentador no funciona en seco. |
| Sensor de temperatura caído | Más de 5 s seguidos sin lectura mientras se calienta: ERROR. |
| Timeouts | 120 s de LLENADO, 25 min de PRECALENTAMIENTO y 10 min de DUCHA. |
| Watchdog | Si la tarea de la máquina de estados se cuelga 5 s, se reinicia el chip. |
| Arranque seguro | Al arrancar se apagan todos los actuadores antes de iniciar nada más. Los relés se disparan por nivel alto: al arrancar o tras un reinicio (también por watchdog) los GPIO quedan sin nivel y los relés, apagados, hasta que `actuadores_init()` los configura. |
| Fallo de los GPIO de los relés | Si no se pueden configurar, se pasa a ERROR (`ERR_ACTUADORES`). |
| Válvula | Relé apagado = válvula cerrada (NC al cable que cierra). |
| Calentador | Fuente propia de 12 V y 15 A, fusible en la clavija y relé de 10 A, activado por el relé 2 del módulo. |

Comunicaciones:

| Aspecto | Estado |
| --- | --- |
| Token de ThingsBoard | Fuera del código: se configura en menuconfig y el `sdkconfig` está en `.gitignore`. |
| Token del bot de Telegram | Solo en ThingsBoard; fuera de la exportación del repositorio. |
| OTA | Por HTTPS con el paquete de certificados; solo URL `https://` y vuelta atrás si la versión nueva falla. |
| MQTT, portal AP y credenciales de la Wi-Fi | Sin cifrar (ver la tabla de limitaciones). Mejoras: `mqtts://`, WPA2 en el AP, NVS cifrada, Secure Boot y Flash Encryption. |

### 9.2. Problemas encontrados

| Problema | Consecuencia | Solución |
| --- | --- | --- |
| La válvula era de bola motorizada, no de solenoide. | Tarda unos segundos en abrir y cerrar. | La bomba arranca con retardo y se quitó la recirculación. |
| La Eduponics Mini se quemó el 8/12 (cortocircuito en el regulador U102). | Sin placa principal. | ESP32 DevKit conectado a la extensión por cables Dupont. |
| 18/12: la placa de extensión no daba 3,3 V a sus chips (MCP23017 a 1 V con 5 V en J5). | Sin relés, buzzer ni turbidez. | Se sustituye por un módulo de 4 relés controlado por GPIO y la turbidez pasa al ADC del ESP32. |
| La pantalla 4D Systems dejó de responder (Workshop4 y PmmC Loader). | Sin interfaz local. | Pantalla TFT SPI ILI9488 con LVGL. El anuncio decía ILI9341 por error. |
| El toque de la pantalla salía en otro sitio: los ejes de la táctil no coinciden con los de la pantalla. | Botones que no respondían donde se pulsaba. | 20/12: calibración tocando las cuatro esquinas (`TACTIL_*` en config.h, callback `process_coordinates`). |
| El portal Wi-Fi daba «HTTP 431 Request Header Fields Too Large» con algunos navegadores. | No se podía guardar la Wi-Fi. | `CONFIG_HTTPD_MAX_REQ_HDR_LEN=2048` en sdkconfig.defaults. |
| El calentador consume unos 10 A. | Las fuentes del laboratorio no llegan. | Fuente propia de 15 A, fusible y relé de 10 A. |
| Al principio hubo commits directos a `main`. | Cambios sin revisar ni compilar. | Rama + PR + CI en verde + squash. |

Todo esto retrasó las pruebas con hardware real a la última semana.

### 9.3. Estado actual

Hecho, sin probar en hardware: montaje con el ESP32 DevKit y el módulo de 4 relés; actuadores y sensores; máquina de estados con desconexión de seguridad; pantalla táctil y buzzer; ThingsBoard (telemetría, RPC y atributos); OTA con vuelta atrás; gestión de consumo.

Hecho en ThingsBoard: panel, alarmas y aviso por Telegram, exportados en [documents/thingsboard](documents/thingsboard).

Pendiente:

- Pruebas con el montaje, ordenadas por seguridad en la issue [#5](https://github.com/r-nunop/esp-shower/issues/5): lógica sin 12 V; después relés, válvula y bomba con 12 V; y el calentador lo último, solo después de comprobar que los relés se activan con nivel alto (jumpers en «High») y el sensor de nivel.
- Comprobar los colores de la pantalla (`PANTALLA_INVERTIR_COLOR`). La táctil ya está calibrada (20/12).
- Cronometrar la apertura de la válvula y calibrar el sensor de turbidez.
- Esquema eléctrico del montaje actual.
- Fotos, capturas y vídeo de la entrega (secciones 6.1, 7, 8.1 y 8.3).

## 10. Coste y dedicación reales

### 10.1. Coste en materiales

| Componente | Cantidad | Origen | Coste unitario real (€) | Importe pagado (€) | Reposición estimada (€) |
| --- | ---: | --- | ---: | ---: | ---: |
| ESP32 DevKit | 1 | ND | ND | ND | ND |
| Módulo de 4 relés 5 V Keenso | 1 | ND | 9,59 | ND | ND |
| Sensor de nivel SEN0204 | 1 | ND | ND | ND | ND |
| Sensor de turbidez SEN0189 | 1 | ND | ND | ND | ND |
| Sonda DS18B20 | 1 | ND | ND | ND | ND |
| Relé de 10 A SRD-12VDC-SL-C | 1 | ND | ND | ND | ND |
| Válvula CWX-25S | 1 | ND | ND | ND | ND |
| Bomba de 12 V | 1 | ND | ND | ND | ND |
| Calentador de 12 V y 120 W | 1 | ND | ND | ND | ND |
| Pantalla TFT ILI9488 + XPT2046 | 1 | ND | ND | ND | ND |
| Buzzer | 1 | ND | ND | ND | ND |
| Fuente de 12 V y 15 A | 1 | ND | ND | ND | ND |
| Fuente de 12 V y 2 A | 1 | ND | ND | ND | ND |
| Protoboard para los 12 V | 1 | ND | ND | ND | ND |
| Cargador USB de 5 V y 2 A | 1 | ND | ND | ND | ND |
| **Total** | | | | **ND** | **ND** |

ND = no disponible todavía. La placa de extensión V1.0 y el relé Gravity DFR0017 ya no se usan y no están en la tabla.

### 10.2. Horas de trabajo reales (horas-persona)

| Actividad | Mario | Rubén | Lucas | David | Total (h) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Hardware y montaje | ND | ND | ND | ND | ND |
| Firmware y control | ND | ND | ND | ND | ND |
| Pantalla | ND | ND | ND | ND | ND |
| ThingsBoard y Telegram | ND | ND | ND | ND | ND |
| OTA y CI | ND | ND | ND | ND | ND |
| Pruebas, documentación y presentación | ND | ND | ND | ND | ND |
| **Total** | **ND** | **ND** | **ND** | **ND** | **ND** |

## 11. Especificar versiones de software y librerías utilizadas

- **IDE**: Pendiente
- **ESP-IDF**: v5.3.1 (la del CI). Necesita 5.2 o posterior.
- **Plataforma IoT**: ThingsBoard Cloud (EU), v4.4.2.
- **CI**: GitHub Actions ([build.yml](.github/workflows/build.yml)), que compila cada push y cada pull request y publica las Releases.

### 11.1. Componentes de ESP-IDF

| Componente | Uso |
| --- | --- |
| FreeRTOS | Tareas, colas, notificaciones y secciones críticas. |
| `driver` | GPIO (relés y buzzer) y SPI de la pantalla. |
| `esp_adc` | ADC de la turbidez (`adc_oneshot` y calibración line fitting). |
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

### 11.2. Componentes externos

Declarados en [idf_component.yml](main/idf_component.yml) y descargados por el gestor de componentes de ESP-IDF. Las versiones son las restricciones de ese archivo; la versión exacta descargada queda en `dependencies.lock`, que no se sube al repositorio.

| Componente | Versión | Uso |
| --- | --- | --- |
| `espressif/onewire_bus` | `^1.0.0` | Bus OneWire del sensor de temperatura. |
| `espressif/ds18b20` | `^0.2.0` | Sensor de temperatura. |
| `atanisoft/esp_lcd_ili9488` | `^1.1.1` | Controlador ILI9488 de la pantalla (convierte el color a 18 bits, que es lo único que admite por SPI). |
| `atanisoft/esp_lcd_touch_xpt2046` | `^1.0.6` | Táctil resistiva XPT2046. |
| `espressif/esp_lvgl_port` | `^2.4.0` | Integración de LVGL con ESP-IDF y lectura de la táctil. |
| `lvgl/lvgl` | `~9.2.0` | Dibujo de las pantallas y botones. |

### 11.3. Drivers propios

Ya no hay drivers propios: los relés y el buzzer van por GPIO con `driver/gpio.h` ([actuadores.c](main/actuadores/actuadores.c)) y la turbidez por el ADC con `esp_adc` ([sensor_turbidez.c](main/sensores/sensor_turbidez.c)).

### 11.4. Compilar y flashear

```sh
idf.py set-target esp32
idf.py menuconfig
idf.py build
idf.py flash monitor
```

En `menuconfig`, menú **S-PockShower** ([Kconfig.projbuild](main/Kconfig.projbuild)):

| Opción | Por defecto | Qué es |
| --- | --- | --- |
| `TB_URI` | `mqtt://mqtt.eu.thingsboard.cloud` | Broker MQTT de ThingsBoard. |
| `TB_TOKEN` | vacío | Token del dispositivo. No se sube al repositorio. |
| `OTA_URL` | Última Release de este repositorio | Binario para la OTA. |
| `OTA_HORA_DIARIA` | 3 | Hora (de Madrid) de la comprobación diaria de OTA. |
| `SHOWER_LIGHT_SLEEP` | Activado | Light sleep automático en REPOSO. |

**Borrar el `sdkconfig` local** antes de compilar si ya existía. `sdkconfig.defaults` no cambia un `sdkconfig` que ya existe, y sin borrarlo no se activan la vuelta atrás de la OTA ni la gestión de energía. Comprobar que en el `sdkconfig` nuevo aparecen `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y` y `CONFIG_PM_ENABLE=y`.

`sdkconfig.defaults` pone `CONFIG_HTTPD_MAX_REQ_HDR_LEN=2048`, porque el portal Wi-Fi daba «HTTP 431 Request Header Fields Too Large» con algunos navegadores. Igual que lo anterior, solo se aplica al regenerar el `sdkconfig`; si no, hay que cambiarlo en `menuconfig` → Component config → HTTP Server → Max HTTP Request Header Length.

El primer flasheo por USB instala también el bootloader y la [tabla de particiones](partitions.csv). La OTA no los actualiza. Después de ese flasheo la placa arranca en modo AP (`ESP32_SBC26M14`) para configurar la Wi-Fi.

Para importar la configuración de ThingsBoard, ver [documents/thingsboard/README.md](documents/thingsboard/README.md).
