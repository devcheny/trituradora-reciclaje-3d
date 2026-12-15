# Trituradora de plástico para reciclaje 3D

> **⚠️ Proyecto en pruebas.** La máquina funciona, pero aún se está ajustando: el firmware, el dosificador y algunas piezas cambian a menudo. **Se admiten sugerencias de mejora**: abre un *issue* o un *pull request*, o déjalo en los comentarios del canal **cheny3d**.

Trituradora de plástico (PETG / PET de purgas, piezas fallidas y botellas) para triturar y reciclar en filamento. Está hecha con piezas impresas en 3D, un motor 775 con reductora, un Arduino Mega y un dosificador de husillo que la alimenta sola desde una botella.

Diseñada en **SolidCraft** (archivos `.sc` paramétricos) e impresa en PETG en una Flashforge AD5X.

## Contenido

| Carpeta | Qué hay |
|---|---|
| `stl/` | Piezas listas para imprimir |
| `diseno/solidcraft/` | Diseños originales de SolidCraft (`.sc`), paramétricos |
| `diseno/slicer/` | Proyecto de laminado (`.3mf`) de la caja reductora |
| `firmware/trituradora_control/` | Firmware principal (Arduino Mega) |
| `firmware/pruebas/` | Sketches de prueba del BTS7960 y del sensor Hall |
| `docs/` | Notas de montaje |

## Electrónica

- Arduino Mega 2560
- Driver BTS7960 (43 A) para el motor 775
- Sensor Hall A3144 y disco con 8 imanes: RPM y detección de atascos
- Medida de corriente con R_IS / L_IS del BTS7960
- Dosificador: motor paso a paso 28BYJ-48 (5 V) con placa ULN2003 y alimentación de 5 V aparte
- Pulsadores de MARCHA (NA) y PARO (NC), LEDs y zumbador
- Opcionales: NTC en el motor y LCD 16x2 I2C

### Pines

| Pin | Conexión |
|---|---|
| D2 | OUT del Hall A3144 (interrupción) |
| D5 / D6 | BTS7960 RPWM / LPWM |
| D7 / D8 | BTS7960 R_EN / L_EN (con 10 k a GND) |
| A0 / A1 | BTS7960 R_IS / L_IS |
| A2 | NTC 10 k (opcional) |
| D22 / D23 / D24 | LED verde / amarillo / rojo |
| D25 | Zumbador |
| D26–D29 | ULN2003 IN1–IN4 (dosificador), con GND común con el Mega |
| D30 | Pulsador MARCHA, normalmente abierto a GND |
| D31 | Pulsador PARO, normalmente cerrado a GND (si se suelta un cable, también para) |

## Firmware

Monitor serie a 115200 baudios:

| Orden | Qué hace |
|---|---|
| `m` / `p` / `r` | Marcha / paro / rearmar tras una alarma |
| `1` / `2` | Modo *Piezas duras* / *Purgas* |
| `c` | Modo calibración (corriente y RPM cada 0,2 s) |
| `d` | Una dosis del husillo ahora |
| `o` | Dosificador automático on/off |
| `s nombre valor` | Cambia un ajuste **temporalmente** (se pierde al reiniciar) |
| `l` | Muestra los ajustes y las líneas listas para copiar al firmware |
| `f` | Vuelve a los valores del firmware |

Ajustes con `s`: `rpm`, `tiempo`, `sinpulsos`, `inversa`, `pwm`, `vaciomin`, `tolrpm`, `amp`, `dosifus` y `cebadous`.

**Cómo calibrar:** prueba valores con `s`, y cuando funcione bien, manda `l` y pega las líneas que imprime en `MODOS_FABRICA`, `CORRIENTE_ATASCO_A` y `DOSIF_US_POR_PASO`. Los ajustes no se guardan en la EEPROM: al arrancar mandan siempre los valores del firmware.

Mientras tritura, cada segundo muestra el tiempo entre imanes (mínimo, máximo y máximo acumulado). Pon `sinpulsos` un 20-30 % por encima del máximo de una tanda sin atascos.

### Funcionamiento

1. **Arranque suave** del motor con rampa.
2. **Atasco** (RPM baja, sin pulsos del Hall o sobrecorriente): marcha atrás y reintento, y si se repite demasiadas veces, se bloquea.
3. **Dosificador**:
   - Al dar MARCHA ceba el husillo despacio hasta el primer atasco.
   - Tras cada atasco espera a que el molino lleve un rato en vacío.
   - Entonces avanza media vuelta cada pocos segundos hasta el siguiente atasco.
4. **Paro automático** tras 20 min en vacío sin atascos: ya no queda material.
5. **Límite de trabajo** de 20 min seguidos con descanso obligatorio, y watchdog.

## Impresión

- PETG, de 3 a 5 perímetros. El husillo va en vertical, sin soportes.
- Las piezas están pensadas para imprimirse sin soportes (voladizos ≤ 45°), salvo donde se indica en `docs/`.

## Licencia

- Diseños (`stl/`, `diseno/`, `docs/`): [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/deed.es)
- Firmware (`firmware/`): MIT. Ver [LICENSE](LICENSE).

Autor: **cheny3d**
