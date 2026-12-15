/*
  =====================================================================
   CONTROL DE LA TRITURADORA DE PLASTICO  -  Arduino Mega + BTS7960
  =====================================================================
   - Arranque suave (rampa) del motor 775
   - Sensor Hall A3144 (8 imanes) para medir RPM y detectar atascos
   - Medida de corriente del BTS7960 para detectar sobrecarga
   - Marcha atras automatica al atascarse y reintento
   - Temperatura del motor con NTC (opcional)
   - LEDs verde / amarillo / rojo, zumbador y LCD 16x2 I2C (opcional)
   - Watchdog: si el Arduino se cuelga, se reinicia y el motor queda parado
   - Dosificador de husillo (28BYJ-48 + ULN2003): al arrancar ceba el husillo girando
     despacio hasta el primer atasco; despues, cada vez que el molino lleva un rato en
     vacio, avanza a pasos con pausas hasta el siguiente atasco. Sin bloquear el programa

   CONTROL POR EL MONITOR SERIE (115200 baudios), por si aun no tienes botones:
     m = marcha     p = paro     r = rearmar tras una alarma
     c = activar/desactivar modo calibracion (muestra corriente y RPM cada 0,2 s)
     d = una dosis ahora (con la trituradora parada o triturando; sirve para probar el sentido)
     o = dosificador automatico on/off (al activarlo vuelve a cebar)

   FILOSOFIA: todo empieza MUY sensible (se para enseguida). Ve subiendo
   los valores de la seccion 2 poco a poco hasta que triture sin pararse
   innecesariamente. Si dudas, deja el valor mas sensible.
  =====================================================================
*/

// =====================================================================
// 1) QUE HAY CONECTADO  (1 = si, 0 = no)
// =====================================================================
#define USAR_LCD          0   // 1 si conectas una LCD 16x2 I2C (necesita la libreria "LiquidCrystal I2C" de Frank de Brabander)
#define USAR_TEMPERATURA  0   // 1 cuando pegues la NTC al motor. Con 1 y la NTC sin conectar, NO arranca (seguridad)
#define USAR_CORRIENTE    1   // 1: para si el consumo pasa de CORRIENTE_ATASCO_A (R_IS/L_IS del BTS7960 a A0 y A1)
                              //    OJO: este modulo marca unas 30 veces mas de lo real, asi que se trabaja en RELATIVO:
                              //    aprende la lectura en vacio y salta cuando sube un % por encima.
#define USAR_HALL         1   // 1: detecta atascos con el sensor Hall de los imanes (RPM). 0: lo ignora
#define USAR_BOTONES      1   // 1 cuando pongas los pulsadores de MARCHA y PARO (mientras, usa el monitor serie)
#define USAR_DOSIFICADOR  1   // 1: dosificador de husillo con 28BYJ-48 + placa ULN2003 en los pines 26-29

// =====================================================================
// 2) SENSIBILIDADES Y AJUSTES  (empieza asi y ve subiendo poco a poco)
// =====================================================================

// --- Velocidad del motor ---
// (La velocidad de trabajo va en cada MODO, mas abajo: pwm 0-255, 255 = 100 %, 12 V al motor)
const byte PWM_INVERSA = 255;            // Velocidad en marcha atras, 0-255 (algo mas lenta que avanzando)
const unsigned int RAMPA_ARRANQUE_MS = 800;  // Tiempo en ir de parado a la velocidad de trabajo (arranque suave)

// --- Deteccion de atasco por el sensor Hall (RPM) ---
const unsigned int TIEMPO_GRACIA_MS = 1500;  // Tras arrancar o invertir, tiempo sin vigilar RPM mientras coge velocidad
const unsigned int TIEMPO_APRENDIZAJE_MS = 1500; // Tras la gracia, mide las RPM "normales" en vacio durante este tiempo
const byte PORCENTAJE_RPM_MINIMO = 0;    // Limite en % de las RPM de vacio (0 = no se usa; manda RPM_MINIMA_ABSOLUTA)
                                         //   (90 = muy sensible; para al minimo esfuerzo. Ve bajando a 80, 70, 60...)

// --- MODOS DE TRABAJO: cambia de modo mandando '1' o '2' por el monitor serie ---
// Se recuerda el ultimo modo aunque se apague el Arduino. La corriente (CORRIENTE_ATASCO_A)
// vigila igual en todos los modos: un atasco de verdad siempre para por consumo.
//   rpmMin:      ATASCO si la rueda baja de estas RPM...
//   msRpmBaja:   ...durante este tiempo seguido (ms)
//   msSinPulsos: ATASCO si pasa este tiempo sin ver ningun iman (no bajar de ~1,3 veces 7500/rpmMin)
//   msInversa:   cuanto tiempo gira hacia atras al atascarse (ms)
//   pwm:         velocidad de trabajo 0-255. Si la subes, revisa que en vacio la rueda vaya por encima de rpmMin
//   minVacio:    PARO AUTOMATICO si lleva estos minutos triturando sin atascos y con las RPM estables (0 = no se usa)
//   tolRpm:      "estable" = la rueda no se separa mas de esto de las RPM de vacio (si se frena mas, hay material)
struct Modo { const char* nombre; float rpmMin; unsigned int msRpmBaja; unsigned int msSinPulsos; unsigned int msInversa; byte pwm; unsigned int minVacio; float tolRpm; };
const Modo MODOS_FABRICA[] = {   // valores del firmware: se cargan siempre al arrancar ('f' en el monitor vuelve a ellos)
  //  nombre           rpmMin  msRpmBaja  msSinPulsos  msInversa  pwm  minVacio  tolRpm
  { "Piezas duras",     16.5,     100,       540,         6000,      100,   20,      1.2 },   // modo 1: muy sensible, despacio y con fuerza
  { "Purgas",           19,     400,       500,        4000,      130,   20,      1.2 },   // modo 2: blando, casi no se atasca, mas rapido
};
const byte NUM_MODOS = sizeof(MODOS_FABRICA) / sizeof(MODOS_FABRICA[0]);
Modo MODOS[NUM_MODOS];           // los que se usan: 's' los cambia al vuelo SOLO hasta reiniciar (no se guardan)

// --- Deteccion de sobrecarga por corriente (BTS7960) ---
// Calibrado con tu amperimetro: en vacio 1,5 A reales = ~3,2 V en A0. OJO: A0 llega como mucho a 5 V,
// asi que este modulo solo puede medir hasta ~2,35 A. Por encima marca 2,35 (saturado).
const float AMPERIOS_POR_VOLTIO = 0.47;  // 1,5 A / 3,2 V. Si en vacio no marca ~1,5 A, ajusta este numero.
const float CORRIENTE_ATASCO_A = 1.6;   // ATASCO (marcha atras y reintento) por encima de esto.
                                         //   Querias 2,5 A, pero el modulo satura en ~2,35 A: 2,2 es lo mas alto fiable.
const unsigned int TIEMPO_SOBRECORRIENTE_MS = 200; // Tiempo ACUMULADO por encima para dar ATASCO.
                                         //   Acumula aunque vaya a golpes (el "clac-clac" del engranaje saltando)
const float CORRIENTE_PICO_A = 99.0;     // (sin bloqueo directo: el modulo no mide mas alla de ~2,35 A)
const unsigned int TIEMPO_PICO_MS = 100;
const float CORRIENTE_PICO_ARRANQUE_A = 99.0; // Durante la rampa no se vigila (la punta de arranque es normal);
const unsigned int TIEMPO_PICO_ARRANQUE_MS = 300; //   protegen el fusible y el propio driver
const unsigned int PARADA_SIN_HALL_MS = 1500; // Sin sensor Hall: tiempo que espera parado (por inercia) antes de invertir

// --- Que hacer al atascarse ---
const byte MAX_REINTENTOS = 200;          // Cuantas veces hace marcha atras y vuelve a intentar antes de bloquearse
                                         //   (0 = no reintenta: se para y espera a que rearmes. 1 = muy prudente)
const unsigned long VENTANA_REINTENTOS_MS = 30000; // Si pasa este tiempo sin atascos, el contador de reintentos vuelve a 0
const unsigned int PAUSA_ANTES_INVERTIR_MS = 400;  // Pausa MINIMA con el motor suelto antes de cambiar de sentido (protege engranajes)
const unsigned int ESPERA_MAX_PARADA_MS = 3000;    // Espera hasta que el motor se pare SOLO (por inercia, sin freno) antes de invertir
const unsigned int SIN_PULSOS_PARADO_MS = 200;     // Sin imanes durante este tiempo = el motor ya esta parado
const unsigned int TIEMPO_INVERSA_MS = 4000;       // Cuanto tiempo gira hacia atras para soltar la pieza (las cuchillas van muy lentas)

// --- Temperatura del motor (NTC 10k pegada a la carcasa) ---
const float TEMP_AVISO_C = 40.0;         // A partir de aqui LED amarillo de aviso
const float TEMP_MAXIMA_C = 50.0;        // A partir de aqui se para y se bloquea hasta que enfrie
const float TEMP_REARME_C = 35.0;        // No deja rearmar hasta que baje de esta temperatura

// --- Tiempo de trabajo ---
const unsigned long TIEMPO_MAX_TRABAJO_S = 1200; // Maximo de trabajo seguido en segundos (1200 = 20 min). 0 = sin limite
const unsigned long TIEMPO_DESCANSO_S = 300;    // Descanso obligatorio tras el maximo (300 = 5 min)
const bool REANUDAR_TRAS_DESCANSO = true;       // true: al acabar el descanso vuelve a arrancar SOLO. false: espera a 'm'

// --- Mecanica (solo para mostrar velocidades) ---
const byte IMANES_POR_VUELTA = 8;        // Imanes en el anillo
const unsigned int FILTRO_PULSO_MS = 2;  // Ignora "imanes" a menos de esto del anterior (ruido). Como al principio
const float RELACION_RUEDA_A_CUCHILLAS = 7.4; // Vueltas de la rueda de imanes por cada vuelta de las cuchillas

// --- Dosificador de husillo (28BYJ-48 de 5 V con placa ULN2003) ---
// Como trabaja (solo con la trituradora triturando):
//  1) CEBADO al dar MARCHA: gira despacio y seguido hasta el primer ATASCO del molino (ya llega material).
//     Si da DOSIF_CEBADO_MAX_VUELTAS sin atascarse, no se rinde: pasa al ciclo de dosis (paso 2).
//  2) CICLO DE DOSIS: avanza DOSIF_VUELTAS, para DOSIF_PAUSA_S, avanza otra vez... sin fin, hasta el siguiente ATASCO.
//  3) Tras ese atasco no pide mas hasta que el molino lleve DOSIF_TRAS_VACIO_S en vacio; entonces vuelve al paso 2.
//  Nunca deja de intentarlo. La maquina solo se para sola con el paro en vacio del modo (vaciomin, 20 min):
//  si en ese tiempo no llega nada (botella vacia), se para y ya no arranca sola.
//  (Usa la deteccion de vacio del paro automatico: con vaciomin 0 no empieza nunca el paso 3.)
// Par del 28BYJ-48: el fabricante da el par a 100-120 pasos/s; por encima cae rapido y salta pasos.
// Por eso va a PASO COMPLETO CON DOS BOBINAS (mas par que el medio paso, que alterna 1 y 2 bobinas)
// y bastante mas despacio que antes. Se calibra al vuelo con 's dosifus' y 's cebadous' (temporal).
const bool DOSIF_PASO_COMPLETO = true;           // true: paso completo 2 bobinas (mas fuerza). false: medio paso (mas suave)
const unsigned int DOSIF_US_POR_PASO = 4000;     // us por paso (completo): 4000 = 250 pasos/s = ~7 rpm del husillo
                                                 //   Mas lento = mas fuerza. Rapido pierde pasos (no bajar de ~2500)
const unsigned int DOSIF_RAMPA_PASOS = 64;       // arranque suave: empieza al doble de tiempo por paso y acelera en estos pasos
const float DOSIF_VUELTAS = 0.5;                 // vueltas del husillo en cada avance del ciclo
const float DOSIF_RETROCESO_VUELTAS = 0;         // retroceso al final de cada avance (0 = no retrocede; 0.08 lo reactiva)
const unsigned int DOSIF_TRAS_VACIO_S = 10;      // tras un atasco, el ciclo de dosis empieza cuando el molino lleva esto en vacio
const unsigned int DOSIF_PAUSA_S = 8;            // parada entre dos avances dentro del ciclo
const int8_t DOSIF_SENTIDO = 1;                  // 1 o -1. Si con 'd' el husillo lleva el material hacia el motor, cambialo
const unsigned int DOSIF_PASOS_VUELTA = DOSIF_PASO_COMPLETO ? 2048 : 4096;  // pasos por vuelta del eje del 28BYJ-48
const unsigned int DOSIF_US_POR_PASO_CEBADO = 5000; // cebado mas despacio que las dosis: ~6 rpm del husillo
const float DOSIF_CEBADO_MAX_VUELTAS = 10.0;     // vueltas seguidas de cebado; si no hay atasco, sigue con el ciclo de dosis

// =====================================================================
// 3) PINES DEL ARDUINO MEGA
// =====================================================================
const byte PIN_HALL         = 2;   // OUT del A3144 (pin con interrupcion)
const byte PIN_RPWM         = 5;   // BTS7960 RPWM -> giro hacia delante (triturar)
const byte PIN_LPWM         = 6;   // BTS7960 LPWM -> giro hacia atras
const byte PIN_R_EN         = 7;   // BTS7960 R_EN  (pon una resistencia de 10k a GND en R_EN y L_EN)
const byte PIN_L_EN         = 8;   // BTS7960 L_EN
const byte PIN_R_IS         = A0;  // BTS7960 R_IS (corriente avanzando)
const byte PIN_L_IS         = A1;  // BTS7960 L_IS (corriente en marcha atras)
const byte PIN_NTC          = A2;  // NTC 10k a GND + resistencia de 10k a 5V
const byte PIN_BOTON_MARCHA = 30;  // Pulsador normalmente ABIERTO a GND
const byte PIN_BOTON_PARO   = 31;  // Pulsador/seta normalmente CERRADO a GND (si se suelta un cable, tambien para)
const byte PIN_LED_VERDE    = 22;  // Verde: funcionando (fijo) / listo (parpadeo lento)
const byte PIN_LED_AMARILLO = 23;  // Amarillo: arrancando, marcha atras o aviso de temperatura
const byte PIN_LED_ROJO     = 24;  // Rojo: alarma. Parpadea N veces = codigo de alarma (ver tabla abajo)
const byte PIN_ZUMBADOR     = 25;  // Zumbador activo (opcional)
const byte PIN_DOSIF_IN1    = 26;  // ULN2003 IN1  (dosificador)
const byte PIN_DOSIF_IN2    = 27;  // ULN2003 IN2
const byte PIN_DOSIF_IN3    = 28;  // ULN2003 IN3
const byte PIN_DOSIF_IN4    = 29;  // ULN2003 IN4  (la placa ULN2003 a 5 V aparte, con GND comun con el Mega)

// Datos de la NTC (los tipicos de una NTC 10k B3950)
const float NTC_R_SERIE = 10000.0;
const float NTC_R25     = 10000.0;
const float NTC_BETA    = 3950.0;

/*
  CODIGOS DE ALARMA (parpadeos del LED rojo y numero en pantalla)
   1 = Sin pulsos del Hall (rueda parada con el motor en marcha)
   2 = RPM por debajo del limite
   3 = Corriente por encima de vacio + CORRIENTE_MARGEN_A
   4 = Pico de corriente (bloqueo inmediato)
   5 = Temperatura del motor alta
   6 = Sensor de temperatura desconectado o averiado
   7 = Paro de emergencia
   8 = Tiempo maximo de trabajo (descanso obligatorio)
   9 = Atasco tambien en marcha atras / se agotaron los reintentos
*/

// =====================================================================
//                FIN DE LA CONFIGURACION - programa
// =====================================================================
#include <avr/wdt.h>
#include <EEPROM.h>
#if USAR_LCD
  #include <Wire.h>
  #include <LiquidCrystal_I2C.h>
  LiquidCrystal_I2C lcd(0x27, 16, 2);   // Si no se ve nada, prueba la direccion 0x3F
#endif

enum Estado { PARADO, ARRANCANDO, APRENDIENDO, TRABAJANDO, PAUSA_INVERTIR, INVERSA, PAUSA_REINTENTO, BLOQUEADO, DESCANSO };
enum Alarma { SIN_ALARMA = 0, A_SIN_PULSOS = 1, A_RPM_BAJA = 2, A_SOBRECORRIENTE = 3, A_PICO_CORRIENTE = 4,
              A_TEMPERATURA = 5, A_SENSOR_TEMP = 6, A_EMERGENCIA = 7, A_TIEMPO_MAX = 8, A_REINTENTOS = 9 };

const char* const NOMBRE_ALARMA[] = { "Ninguna", "Sin pulsos", "RPM baja", "Sobrecorriente", "Pico corriente",
                                      "Temp. alta", "Sensor temp.", "Emergencia", "Tiempo max.", "Reintentos" };

Estado estado = PARADO;
Alarma alarma = SIN_ALARMA;
unsigned long tEstado = 0;          // momento en que se entro en el estado actual

// --- Hall ---
volatile unsigned long pulsos = 0;
volatile unsigned long ultimoPulsoUs = 0;
volatile unsigned long periodoUs = 0;
volatile unsigned long periodos[IMANES_POR_VUELTA]; // tiempo entre los ultimos imanes
volatile byte idxPulso = 0;
volatile byte pulsosSeguidos = 0;       // imanes seguidos vistos (hasta IMANES_POR_VUELTA)
volatile unsigned long filtroUs = 2000; // pulsos mas seguidos que esto se ignoran (se ajusta solo a la velocidad)
bool rpmPorVuelta = false;              // true cuando la lectura es de vuelta completa (fiable)
volatile unsigned long perMinUs = 0xFFFFFFFF, perMaxUs = 0;  // diagnostico: periodo minimo y maximo entre imanes
// Diagnostico para calibrar 'sinpulsos': hueco maximo entre imanes triturando (sin contar el arranque)
volatile unsigned long huecoMaxTramoUs = 0;   // desde que paso a TRABAJANDO por ultima vez
volatile unsigned long huecoMaxMarchaUs = 0;  // desde que se pulso MARCHA
volatile bool midiendoHuecos = false;
volatile bool saltarHueco = false;            // el primer hueco tras pasar a TRABAJANDO viene del arranque: no cuenta

// --- Medidas ---
float rpmRueda = 0;
float rpmReferencia = 0;
float sumaAprendizaje = 0;
unsigned int muestrasAprendizaje = 0;
float corrienteA = 0;
float corrienteReferencia = 0;   // corriente en vacio aprendida
float sumaCorriente = 0;
float temperaturaC = 25;
bool sensorTempOk = true;

// --- Contadores ---
byte reintentos = 0;
unsigned long tUltimoAtasco = 0;
unsigned long tInicioRpmBaja = 0;
unsigned long tInicioSobrecorriente = 0;
unsigned long tInicioPico = 0;
float corrienteMaxVista = 0;   // la corriente mas alta desde el ultimo arranque (diagnostico)
unsigned long trabajoTotalMs = 0;     // tiempo total triturando desde que se encendio
unsigned long trabajoSeguidoMs = 0;   // tiempo triturando sin descanso
unsigned long tUltimoCalculo = 0;
unsigned int numAtascos = 0;
bool modoCalibracion = false;
float corrienteAtasco = CORRIENTE_ATASCO_A;   // limite en uso (se cambia con 's amp')
unsigned long msVacio = 0;     // tiempo seguido triturando sin atascos y con RPM estables (para el paro automatico)
byte modo = 0;                 // indice en MODOS (0 = modo 1)
const int EEPROM_MODO = 0;     // direccion donde se guarda el modo

// --- Dosificador ---
bool dosifActivo = true;            // 'o' lo activa o desactiva
long dosifPasosAdelante = 0;        // pasos que quedan hacia delante en la dosis actual
long dosifPasosAtras = 0;           // pasos que quedan de retroceso al final de la dosis
bool dosifManual = false;           // dosis pedida con 'd' (se permite con la trituradora parada)
byte dosifFase = 0;                 // posicion en la secuencia de medio paso
unsigned long dosifUltimoPasoUs = 0;
unsigned long tUltimaDosis = 0;     // fin del ultimo avance (para la pausa del ciclo)
unsigned int dosisTotales = 0;
bool dosifCebando = false;          // true desde MARCHA hasta el primer atasco
bool dosifRondaCebado = false;      // el giro en curso es el de cebado (no un avance del ciclo)
bool dosifCiclo = false;            // ciclo de dosis en marcha: avanza a pasos hasta el siguiente atasco
unsigned int dosifUsPaso = DOSIF_US_POR_PASO;          // 's dosifus' (temporal)
unsigned int dosifUsPasoCebado = DOSIF_US_POR_PASO_CEBADO; // 's cebadous' (temporal)
unsigned int dosifPasosHechos = 0;  // pasos desde que empezo el giro (para la rampa)

#if USAR_DOSIFICADOR
const byte PINES_DOSIF[4] = { PIN_DOSIF_IN1, PIN_DOSIF_IN2, PIN_DOSIF_IN3, PIN_DOSIF_IN4 };
// Medio paso del 28BYJ-48 (bit 0 = IN1 ... bit 3 = IN4): IN1, IN1+IN2, IN2, IN2+IN3, IN3, IN3+IN4, IN4, IN4+IN1
const byte SECUENCIA_MEDIO_PASO[8] = { 0b0001, 0b0011, 0b0010, 0b0110, 0b0100, 0b1100, 0b1000, 0b1001 };
#endif

void dosifBobinas(byte patron) {
#if USAR_DOSIFICADOR
  for (byte i = 0; i < 4; i++) digitalWrite(PINES_DOSIF[i], (patron >> i) & 1);
#endif
}
bool dosificando() { return dosifPasosAdelante > 0 || dosifPasosAtras > 0; }
// Atasco del molino: termina el cebado o el ciclo de dosis. Vuelve a dosificar cuando haya DOSIF_TRAS_VACIO_S de vacio
void dosifAtasco() {
  if (dosifCebando || dosifCiclo) {
    Serial.print(F(">> Dosificador: atasco = ya llega material. Para hasta llevar "));
    Serial.print(DOSIF_TRAS_VACIO_S); Serial.println(F(" s en vacio"));
  }
  dosifCebando = false;
  dosifCiclo = false;
  if (dosifPasosAdelante > 0) dosifPasosAdelante = 0;
}
// Corta la dosis y deja las bobinas sin corriente (en reposo el 28BYJ-48 no debe quedar alimentado: se calienta)
void dosifApagar() { dosifPasosAdelante = 0; dosifPasosAtras = 0; dosifManual = false; dosifRondaCebado = false; dosifBobinas(0); }
void dosifEmpezar(bool manual) {
  dosifRondaCebado = false;
  dosifPasosAdelante = (long)(DOSIF_VUELTAS * DOSIF_PASOS_VUELTA);
  dosifPasosAtras = (long)(DOSIF_RETROCESO_VUELTAS * DOSIF_PASOS_VUELTA);
  dosifManual = manual;
  dosifUltimoPasoUs = micros();
  dosifPasosHechos = 0;
  tUltimaDosis = millis();
  dosisTotales++;
}

// =====================================================================
void contarPulso() {
  unsigned long ahora = micros();
  if (ahora - ultimoPulsoUs > filtroUs) {  // filtro de ruido del motor
    periodoUs = ahora - ultimoPulsoUs;
    if (periodoUs < perMinUs) perMinUs = periodoUs;
    if (periodoUs > perMaxUs) perMaxUs = periodoUs;
    ultimoPulsoUs = ahora;
    if (midiendoHuecos) {
      if (saltarHueco) saltarHueco = false;
      else {
        if (periodoUs > huecoMaxTramoUs) huecoMaxTramoUs = periodoUs;
        if (periodoUs > huecoMaxMarchaUs) huecoMaxMarchaUs = periodoUs;
      }
    }
    periodos[idxPulso] = periodoUs;
    idxPulso = (idxPulso + 1) % IMANES_POR_VUELTA;
    if (pulsosSeguidos < IMANES_POR_VUELTA + 1) pulsosSeguidos++;
    pulsos++;
  }
}

// ---------------------- Motor ----------------------
void motorHabilitar(bool si) {
  digitalWrite(PIN_R_EN, si ? HIGH : LOW);
  digitalWrite(PIN_L_EN, si ? HIGH : LOW);
}
void motorAvance(byte pwm) { analogWrite(PIN_LPWM, 0); analogWrite(PIN_RPWM, pwm); }
void motorAtras(byte pwm)  { analogWrite(PIN_RPWM, 0); analogWrite(PIN_LPWM, pwm); }
void motorFrenar()         { analogWrite(PIN_RPWM, 0); analogWrite(PIN_LPWM, 0); }   // ambos a 0 = freno
void motorCortar()         { motorFrenar(); motorHabilitar(false); }                // sin corriente al motor

// ---------------------- Estados ----------------------
void cambiarEstado(Estado nuevo) {
  estado = nuevo;
  tEstado = millis();
  tInicioRpmBaja = 0;
  tInicioSobrecorriente = 0;
  tInicioPico = 0;
  noInterrupts();
  midiendoHuecos = (nuevo == TRABAJANDO);
  if (midiendoHuecos) { huecoMaxTramoUs = 0; saltarHueco = true; }
  interrupts();
}

// Cuanto tiempo ha pasado entre imanes: para encontrar el valor de 's sinpulsos'
void imprimirHuecosImanes(unsigned long msSinIman, unsigned long ultimoHuecoUs) {
  noInterrupts();
  unsigned long tramo = huecoMaxTramoUs, marcha = huecoMaxMarchaUs;
  interrupts();
  Serial.print(F("   Imanes: sin ver iman desde hace ")); Serial.print(msSinIman);
  Serial.print(F(" ms (sinpulsos ")); Serial.print(MODOS[modo].msSinPulsos);
  Serial.print(F(") | ultimo hueco entre imanes ")); Serial.print(ultimoHuecoUs / 1000);
  Serial.print(F(" ms | hueco maximo triturando: este tramo ")); Serial.print(tramo / 1000);
  Serial.print(F(" ms, desde MARCHA ")); Serial.print(marcha / 1000); Serial.println(F(" ms"));
}

void bloquear(Alarma a) {
  motorCortar();
  dosifApagar();
  alarma = a;
  cambiarEstado(BLOQUEADO);
  Serial.print(F("!!! BLOQUEADO - alarma "));
  Serial.print((int)a);
  Serial.print(F(": "));
  Serial.println(NOMBRE_ALARMA[a]);
  Serial.print(F("    Corriente en ese momento: ")); Serial.print(corrienteA, 2);
  Serial.print(F(" A  | maxima vista: ")); Serial.print(corrienteMaxVista, 2);
  Serial.print(F(" A  | estado: ")); Serial.println(textoEstado());
  Serial.println(F("    Revisa la trituradora y pulsa MARCHA o envia 'r' para rearmar."));
  pitar(3);
}

// Atasco recuperable: intenta marcha atras si quedan reintentos
void atasco(Alarma motivo) {
  float rpmAlAtascar = rpmRueda;
  unsigned long msSinIman = msDesdeUltimoPulso();
  noInterrupts(); unsigned long ultimoHuecoUs = periodoUs; interrupts();
  motorCortar();                       // corta y deja que pare por inercia (sin frenazo)
  if (millis() - tUltimoAtasco > VENTANA_REINTENTOS_MS) { reintentos = 0; numAtascos = 0; }
  msVacio = 0;                         // ha habido material: empieza de cero la cuenta de vacio
  dosifAtasco();                       // el material del husillo ha llegado: para de dosificar
  numAtascos++;
  tUltimoAtasco = millis();
  alarma = motivo;
  Serial.print(F("** ATASCO: "));
  Serial.print(NOMBRE_ALARMA[motivo]);
  Serial.print(F("  (rueda ")); Serial.print(rpmAlAtascar, 1);
  Serial.print(F(" rpm, limite ")); Serial.print(rpmReferencia * PORCENTAJE_RPM_MINIMO / 100.0, 1);
  Serial.println(F(" rpm)"));
  imprimirHuecosImanes(msSinIman, ultimoHuecoUs);
  if (reintentos >= MAX_REINTENTOS) { bloquear(motivo == SIN_ALARMA ? A_REINTENTOS : motivo); return; }
  reintentos++;
  Serial.print(F("   Marcha atras, intento "));
  Serial.print(reintentos);
  Serial.print(F(" de "));
  Serial.println(MAX_REINTENTOS);
  pitar(1);
  cambiarEstado(PAUSA_INVERTIR);
}

bool arranqueDesdeDescanso = false;   // true solo cuando arranca solo tras el descanso
void arrancar() {
  bool desdeDescanso = arranqueDesdeDescanso; arranqueDesdeDescanso = false;
  if (estado == DESCANSO) { Serial.print(F("   En descanso obligatorio, quedan ")); imprimirTiempoDescanso(); Serial.println(); return; }
  if (estado == BLOQUEADO) return;
#if USAR_TEMPERATURA
  if (!sensorTempOk) { bloquear(A_SENSOR_TEMP); return; }
  if (temperaturaC >= TEMP_MAXIMA_C) { bloquear(A_TEMPERATURA); return; }
#endif
  alarma = SIN_ALARMA;
  if (!desdeDescanso) { noInterrupts(); huecoMaxMarchaUs = 0; interrupts(); }
  rpmReferencia = 0;
  corrienteReferencia = 0;
  corrienteMaxVista = 0;
  if (!desdeDescanso) {               // al reanudar tras el descanso sigue contando el vacio y no vuelve a cebar
    msVacio = 0;
    dosifCebando = (USAR_DOSIFICADOR && dosifActivo); dosifCiclo = false;
  }
  motorHabilitar(true);
  cambiarEstado(ARRANCANDO);
  Serial.println(F(">> MARCHA"));
}

void parar() {
  motorCortar();
  dosifApagar();
  if (estado != BLOQUEADO && estado != DESCANSO) cambiarEstado(PARADO);
  Serial.println(F(">> PARO"));
}

// Segundos que faltan para terminar el descanso obligatorio
unsigned long segundosDescansoRestantes() {
  unsigned long pasado = (millis() - tEstado) / 1000;
  return (pasado < TIEMPO_DESCANSO_S) ? TIEMPO_DESCANSO_S - pasado : 0;
}
void imprimirTiempoDescanso() {
  unsigned long q = segundosDescansoRestantes();
  Serial.print(q / 60); Serial.print(':'); if (q % 60 < 10) Serial.print('0'); Serial.print(q % 60);
}

void rearmar() {
  if (estado == DESCANSO) { Serial.print(F("   En descanso obligatorio, quedan ")); imprimirTiempoDescanso(); Serial.println(); return; }
  if (estado != BLOQUEADO) return;
#if USAR_TEMPERATURA
  if (!sensorTempOk || temperaturaC > TEMP_REARME_C) {
    Serial.println(F("   No se puede rearmar: el motor sigue caliente o el sensor falla."));
    return;
  }
#endif
#if USAR_BOTONES
  if (digitalRead(PIN_BOTON_PARO) == HIGH) { Serial.println(F("   Suelta el paro de emergencia primero.")); return; }
#endif
  alarma = SIN_ALARMA;
  reintentos = 0;
  cambiarEstado(PARADO);
  Serial.println(F(">> Rearmado. Listo para MARCHA."));
}

// ---------------------- Medidas ----------------------
void medir() {
  // RPM de la rueda con la MEDIANA de los ultimos 8 tiempos entre imanes:
  // un iman que el sensor se salte (tiempo doble) o un pico de ruido (tiempo muy corto)
  // no cambian la mediana, asi que la lectura queda estable.
  unsigned long copia[IMANES_POR_VUELTA];
  noInterrupts();
  unsigned long per = periodoUs;
  unsigned long ult = ultimoPulsoUs;
  byte seguidos = pulsosSeguidos;
  for (byte i = 0; i < IMANES_POR_VUELTA; i++) copia[i] = periodos[i];
  interrupts();
  rpmPorVuelta = false;
  if ((micros() - ult) >= 1500000UL) {          // parado
    rpmRueda = 0;
    noInterrupts(); pulsosSeguidos = 0; filtroUs = FILTRO_PULSO_MS * 1000UL; interrupts();
  } else if (seguidos >= IMANES_POR_VUELTA) {
    for (byte i = 1; i < IMANES_POR_VUELTA; i++) {          // ordenar (son solo 8)
      unsigned long v = copia[i]; int j = i - 1;
      while (j >= 0 && copia[j] > v) { copia[j + 1] = copia[j]; j--; }
      copia[j + 1] = v;
    }
    float mediana = (copia[IMANES_POR_VUELTA / 2 - 1] + copia[IMANES_POR_VUELTA / 2]) / 2.0;
    rpmRueda = 60000000.0 / (mediana * IMANES_POR_VUELTA);
    rpmPorVuelta = true;
    unsigned long f = (unsigned long)(mediana * 0.45);       // ruido: lo que llegue antes del 45 % del tiempo normal
    if (f < FILTRO_PULSO_MS * 1000UL) f = FILTRO_PULSO_MS * 1000UL;
    noInterrupts(); filtroUs = f; interrupts();
  } else if (per > 0) {
    rpmRueda = 60000000.0 / ((float)per * IMANES_POR_VUELTA);
  } else {
    rpmRueda = 0;
  }

#if USAR_CORRIENTE
  int adc = (estado == INVERSA) ? analogRead(PIN_L_IS) : analogRead(PIN_R_IS);
  float i = (adc * 5.0 / 1023.0) * AMPERIOS_POR_VOLTIO;
  corrienteA = corrienteA * 0.7 + i * 0.3;          // filtro suave contra el ruido
#endif

#if USAR_TEMPERATURA
  int adcT = analogRead(PIN_NTC);
  if (adcT < 15 || adcT > 1008) {                    // cable cortado o en corto
    sensorTempOk = false;
  } else {
    sensorTempOk = true;
    float rNtc = NTC_R_SERIE * adcT / (1023.0 - adcT);
    float t = 1.0 / (log(rNtc / NTC_R25) / NTC_BETA + 1.0 / 298.15) - 273.15;
    temperaturaC = temperaturaC * 0.9 + t * 0.1;
  }
#endif
}

// Limite de corriente: vacio aprendido + margen (sin pasar del maximo absoluto)
float limiteCorriente() { return corrienteAtasco; }
float limitePico()      { return CORRIENTE_PICO_A; }

unsigned long msDesdeUltimoPulso() {
  noInterrupts();
  unsigned long ult = ultimoPulsoUs;
  interrupts();
  return (micros() - ult) / 1000UL;
}

// ---------------------- Seguridades ----------------------
// Si la marcha atras tambien se atasca: corta y pasa al reintento hacia delante.
// No bloquea aqui: el limite lo pone el numero de reintentos (MAX_REINTENTOS).
void finInversaAnticipado(const __FlashStringHelper* motivo) {
  motorCortar();
  Serial.print(F("   Marcha atras cortada antes de tiempo ("));
  Serial.print(motivo);
  Serial.println(F(")"));
  cambiarEstado(PAUSA_REINTENTO);
}

void comprobarSeguridades() {
  bool motorEnMarcha = (estado == ARRANCANDO || estado == APRENDIENDO || estado == TRABAJANDO || estado == INVERSA);

#if USAR_BOTONES
  if (digitalRead(PIN_BOTON_PARO) == HIGH && estado != BLOQUEADO) { bloquear(A_EMERGENCIA); return; }
#endif

#if USAR_TEMPERATURA
  if (!sensorTempOk && estado != BLOQUEADO) { bloquear(A_SENSOR_TEMP); return; }
  if (temperaturaC >= TEMP_MAXIMA_C && estado != BLOQUEADO) { bloquear(A_TEMPERATURA); return; }
#endif

  if (!motorEnMarcha) return;

#if USAR_CORRIENTE
  // Pico: parada inmediata y bloqueo, sin reintentos
  if (corrienteA > corrienteMaxVista) corrienteMaxVista = corrienteA;
  bool enArranque = (estado == ARRANCANDO) || (estado == INVERSA && millis() - tEstado < TIEMPO_GRACIA_MS);  // arrancando (en cualquier sentido)
  float pico = enArranque ? CORRIENTE_PICO_ARRANQUE_A : limitePico();
  unsigned int tPico = enArranque ? TIEMPO_PICO_ARRANQUE_MS : TIEMPO_PICO_MS;
  if (corrienteA >= pico) {
    if (tInicioPico == 0) tInicioPico = millis();
    if (millis() - tInicioPico >= tPico) { bloquear(A_PICO_CORRIENTE); return; }
  } else {
    tInicioPico = 0;
  }

  // Sobrecorriente sostenida (no se vigila durante la rampa de arranque)
  // Acumula el tiempo por encima del limite y lo descuenta a la mitad de ritmo cuando baja:
  // asi detecta tambien los golpes repetidos (engranaje saltando dientes), no solo un esfuerzo seguido.
  static unsigned long tPrevio = 0;
  static long msEncima = 0;
  unsigned long ahoraMs = millis();
  long dt = (tPrevio == 0) ? 0 : (long)(ahoraMs - tPrevio);
  tPrevio = ahoraMs;
  if (enArranque) msEncima = 0;
  else if (corrienteA >= limiteCorriente()) msEncima += dt;
  else { msEncima -= dt / 2; if (msEncima < 0) msEncima = 0; }
  if (msEncima >= (long)TIEMPO_SOBRECORRIENTE_MS) {
    msEncima = 0;
    if (estado == INVERSA) finInversaAnticipado(F("consumo alto")); else atasco(A_SOBRECORRIENTE);
    return;
  }
#endif

#if USAR_HALL
  // Vigilancia del Hall: no durante la rampa/gracia de arranque ni en la marcha atras
  // (en esos momentos manda la corriente, que se vigila arriba)
  // En marcha atras: si tras la gracia de arranque deja de girar (atascado tambien hacia atras), se bloquea
  if (estado == INVERSA) {
    if (millis() - tEstado > TIEMPO_GRACIA_MS && msDesdeUltimoPulso() > MODOS[modo].msSinPulsos) finInversaAnticipado(F("no gira"));
    return;
  }
  if (estado == ARRANCANDO) return;

  if (msDesdeUltimoPulso() > MODOS[modo].msSinPulsos) {
    if (estado == INVERSA) bloquear(A_REINTENTOS); else atasco(A_SIN_PULSOS);
    return;
  }

  if (estado == TRABAJANDO && !modoCalibracion) {   // en calibracion no salta por RPM baja (solo por falta de imanes)
    float limite = rpmReferencia * PORCENTAJE_RPM_MINIMO / 100.0;
    if (limite < MODOS[modo].rpmMin) limite = MODOS[modo].rpmMin;
    if (rpmRueda < limite) {
      if (tInicioRpmBaja == 0) tInicioRpmBaja = millis();
      if (millis() - tInicioRpmBaja >= MODOS[modo].msRpmBaja) { atasco(A_RPM_BAJA); return; }
    } else {
      tInicioRpmBaja = 0;
    }
  }
#endif
}

// Tras VENTANA_REINTENTOS_MS sin atascos, los contadores de atascos y reintentos vuelven a 0
// (en el momento, no al siguiente atasco, para que el monitor muestre "Atascos: 0")
void revisarVentanaAtascos() {
  if ((numAtascos > 0 || reintentos > 0) && millis() - tUltimoAtasco > VENTANA_REINTENTOS_MS) {
    numAtascos = 0;
    reintentos = 0;
    Serial.println(F("   30 s sin atascos: contador de atascos a 0"));
  }
}

// Paro automatico: si lleva MODOS[modo].minVacio minutos triturando sin atascos y con la rueda
// estable (sin moverse mas de +-tolRpm), es que ya no queda material -> se para solo.
// La referencia es la propia velocidad de la rueda: cada vez que se sale de +-tolRpm,
// la cuenta vuelve a 0 y se toma la velocidad actual como nueva referencia.
float rpmBaseVacio = 0;
void revisarVacio() {
  static unsigned long tPrev = 0;
  unsigned long ahora = millis();
  unsigned long dt = (tPrev == 0) ? 0 : ahora - tPrev;
  tPrev = ahora;
  if (estado != TRABAJANDO || MODOS[modo].minVacio == 0 || !rpmPorVuelta) return;
  if (msVacio == 0 || fabs(rpmRueda - rpmBaseVacio) > MODOS[modo].tolRpm) {   // empieza o se ha movido: hay material
    rpmBaseVacio = rpmRueda;
    msVacio = 1;
    return;
  }
  msVacio += dt;
  if (msVacio >= (unsigned long)MODOS[modo].minVacio * 60000UL) {
    msVacio = 0;
    Serial.print(F(">> PARO AUTOMATICO: ")); Serial.print(MODOS[modo].minVacio);
    Serial.println(F(" min en vacio sin atascos. Ya no queda material."));
    parar();
    pitar(2);
  }
}

// ---------------------- Dosificador ----------------------
// No bloquea: cada vuelta del loop da como mucho un medio paso, cuando toca.
// Si el loop se retrasa (mensajes por el monitor, pitidos), el husillo solo va mas lento: no pierde pasos.
void actualizarDosificador() {
#if USAR_DOSIFICADOR
  // Seguridad: solo gira con la trituradora triturando, o con una dosis manual ('d') estando parada
  bool permitido = (estado == TRABAJANDO) || (dosifManual && estado == PARADO);
  if (dosificando() && !permitido) {
    dosifApagar();
    Serial.println(F("   Dosis cortada (la trituradora ha dejado de triturar)"));
    return;
  }

  if (!dosificando() && dosifActivo && estado == TRABAJANDO) {
    if (dosifCebando) {
      // 1) Cebado: giro lento y seguido hasta el primer atasco (lo corta dosifAtasco)
      if (dosifRondaCebado) {        // vueltas de cebado completas sin atasco: no se rinde, pasa al ciclo
        dosifRondaCebado = false;
        dosifCebando = false;
        dosifCiclo = true;
        tUltimaDosis = millis();
        Serial.println(F(">> Cebado sin atasco: sigue con el ciclo de dosis"));
        return;
      }
      dosifRondaCebado = true;
      dosifPasosAdelante = (long)(DOSIF_CEBADO_MAX_VUELTAS * DOSIF_PASOS_VUELTA);
      dosifPasosAtras = (long)(DOSIF_RETROCESO_VUELTAS * DOSIF_PASOS_VUELTA);
      dosifManual = false;
      dosifUltimoPasoUs = micros();
      dosifPasosHechos = 0;
      Serial.println(F(">> Cebando el dosificador (giro lento hasta el primer atasco)"));
    } else if (!dosifCiclo) {
      // 3) Espera: tras un atasco, empieza el ciclo cuando el molino lleva DOSIF_TRAS_VACIO_S en vacio
      if (msVacio >= (unsigned long)DOSIF_TRAS_VACIO_S * 1000UL) {
        dosifCiclo = true;
        dosifEmpezar(false);
        Serial.print(F(">> Molino en vacio: ciclo de dosis hasta el siguiente atasco. Avance ")); Serial.println(dosisTotales);
      }
    } else if (millis() - tUltimaDosis >= (unsigned long)DOSIF_PAUSA_S * 1000UL) {
      // 2) Ciclo: otro avance tras la pausa
      dosifEmpezar(false);
      Serial.print(F(">> Avance ")); Serial.println(dosisTotales);
    }
  }

  if (!dosificando()) return;
  unsigned long ahora = micros();
  unsigned long usPaso = dosifRondaCebado ? dosifUsPasoCebado : dosifUsPaso;
  if (dosifPasosHechos < DOSIF_RAMPA_PASOS)        // rampa: del doble del tiempo por paso al normal
    usPaso += usPaso * (DOSIF_RAMPA_PASOS - dosifPasosHechos) / DOSIF_RAMPA_PASOS;
  if (ahora - dosifUltimoPasoUs < usPaso) return;
  dosifUltimoPasoUs = ahora;
  if (dosifPasosHechos < 65535) dosifPasosHechos++;
  int8_t dir;
  if (dosifPasosAdelante > 0) { dir = DOSIF_SENTIDO; dosifPasosAdelante--; }
  else                        { dir = -DOSIF_SENTIDO; dosifPasosAtras--; }
  if (DOSIF_PASO_COMPLETO) {
    dosifFase |= 1;                                   // fases impares de la tabla = dos bobinas a la vez
    dosifFase = (dosifFase + (dir > 0 ? 2 : 6)) & 7;
  } else dosifFase = (dosifFase + (dir > 0 ? 1 : 7)) & 7;
  dosifBobinas(SECUENCIA_MEDIO_PASO[dosifFase]);
  if (!dosificando()) {               // fin del avance: bobinas sin corriente y empieza la pausa
    dosifBobinas(0);
    dosifManual = false;
    tUltimaDosis = millis();
    if (!dosifCebando) dosifRondaCebado = false;   // si sigue cebando, la pasada de arriba pasa al ciclo
  }
#endif
}

void dosisManual() {
#if USAR_DOSIFICADOR
  if (estado != PARADO && estado != TRABAJANDO) { Serial.println(F("Dosis: solo con la trituradora en 'Listo' o triturando")); return; }
  if (dosificando()) { Serial.println(F("Dosis: ya esta dosificando")); return; }
  dosifEmpezar(estado == PARADO);
  Serial.print(F(">> Dosis manual de ")); Serial.print(DOSIF_VUELTAS, 2); Serial.println(F(" vueltas"));
#else
  Serial.println(F("Dosificador desactivado (USAR_DOSIFICADOR 0)"));
#endif
}

// ---------------------- Maquina de estados ----------------------
// Parado de verdad: ha pasado la pausa minima y no llegan imanes (o se agoto la espera)
bool motorParado(unsigned long t) {
#if !USAR_HALL
  return t >= PARADA_SIN_HALL_MS;               // sin sensor: espera un tiempo fijo
#endif
  if (t < PAUSA_ANTES_INVERTIR_MS) return false;
  if (t >= ESPERA_MAX_PARADA_MS) return true;
  return msDesdeUltimoPulso() >= SIN_PULSOS_PARADO_MS;
}

void actualizarMotor() {
  unsigned long t = millis() - tEstado;
  switch (estado) {
    case ARRANCANDO: {
      motorHabilitar(true);
      unsigned long pwm = (t >= RAMPA_ARRANQUE_MS) ? MODOS[modo].pwm : (unsigned long)MODOS[modo].pwm * t / RAMPA_ARRANQUE_MS;
      motorAvance((byte)pwm);
      if (t >= TIEMPO_GRACIA_MS && t >= RAMPA_ARRANQUE_MS) {
        if (rpmReferencia > 0 || corrienteReferencia > 0) {   // ya aprendido antes (vuelta tras marcha atras)
          cambiarEstado(TRABAJANDO);
        } else {
          sumaAprendizaje = 0; muestrasAprendizaje = 0; sumaCorriente = 0;
          cambiarEstado(APRENDIENDO);
        }
      }
      break;
    }
    case APRENDIENDO:
      motorAvance(MODOS[modo].pwm);
#if USAR_HALL
      if (rpmPorVuelta && rpmRueda > 0) { sumaAprendizaje += rpmRueda; sumaCorriente += corrienteA; muestrasAprendizaje++; }
#else
      sumaCorriente += corrienteA; muestrasAprendizaje++;
#endif
      if (t >= TIEMPO_APRENDIZAJE_MS) {
        rpmReferencia = (muestrasAprendizaje > 0) ? sumaAprendizaje / muestrasAprendizaje : 0;
        corrienteReferencia = (muestrasAprendizaje > 0) ? sumaCorriente / muestrasAprendizaje : 0;
        Serial.print(F("   RPM normales en vacio (rueda): "));
        Serial.println(rpmReferencia, 1);
#if USAR_CORRIENTE
        Serial.print(F("   Corriente en vacio: "));
        Serial.print(corrienteReferencia, 2);
        Serial.print(F(" A -> limite de atasco: "));
        Serial.print(limiteCorriente(), 2);
        Serial.print(F(" A | bloqueo: "));
        Serial.print(limitePico(), 2);
        Serial.println(F(" A"));
#endif
        cambiarEstado(TRABAJANDO);
      }
      break;
    case TRABAJANDO:
      motorAvance(MODOS[modo].pwm);
      break;
    case PAUSA_INVERTIR:
      motorCortar();
      if (motorParado(t)) cambiarEstado(INVERSA);
      break;
    case INVERSA: {
      motorHabilitar(true);
      unsigned long rampa = RAMPA_ARRANQUE_MS / 2;
      motorAtras((t >= rampa) ? PWM_INVERSA : (byte)((unsigned long)PWM_INVERSA * t / rampa));
      if (t >= MODOS[modo].msInversa) cambiarEstado(PAUSA_REINTENTO);
      break;
    }
    case PAUSA_REINTENTO:
      motorCortar();
      if (motorParado(t)) { Serial.println(F("   Reintentando hacia delante")); cambiarEstado(ARRANCANDO); }
      break;
    case DESCANSO:
      motorCortar();
      if (t >= TIEMPO_DESCANSO_S * 1000UL) {
        trabajoSeguidoMs = 0;
        alarma = SIN_ALARMA;
        cambiarEstado(PARADO);
        if (REANUDAR_TRAS_DESCANSO) {
          Serial.println(F(">> Fin del descanso. Reanudando la marcha."));
          arranqueDesdeDescanso = true;
          arrancar();
        } else {
          Serial.println(F(">> Fin del descanso. Listo para MARCHA."));
        }
      }
      break;
    case PARADO:
    case BLOQUEADO:
    default:
      motorCortar();
      break;
  }

  // Tiempo de trabajo
  unsigned long ahora = millis();
  if (estado == TRABAJANDO || estado == APRENDIENDO) {
    trabajoTotalMs += ahora - tUltimoCalculo;
    trabajoSeguidoMs += ahora - tUltimoCalculo;
    if (TIEMPO_MAX_TRABAJO_S > 0 && trabajoSeguidoMs >= TIEMPO_MAX_TRABAJO_S * 1000UL) {
      motorCortar();
      alarma = A_TIEMPO_MAX;
      cambiarEstado(DESCANSO);
      Serial.print(F("!!! Tiempo maximo de trabajo: descanso obligatorio de "));
      Serial.print(TIEMPO_DESCANSO_S / 60); Serial.println(F(" min."));
      pitar(2);
    }
  }
  tUltimoCalculo = ahora;
}

// ---------------------- Marcha atras manual ----------------------
// 'a': gira hacia atras (rampa suave) durante TIEMPO_INVERSA_MS para desatascar a mano.
// Funciona parado o con alarma (no rearma). 'p' lo para en cualquier momento.
void marchaAtrasManual() {
  if (estado != PARADO && estado != BLOQUEADO) { Serial.println(F("Marcha atras manual: primero para con 'p'")); return; }
  Serial.println(F("=== MARCHA ATRAS MANUAL ('p' para parar) ==="));
  dosifApagar();
  motorCortar();
  unsigned long t0 = millis();
  while (millis() - t0 < PARADA_SIN_HALL_MS) wdt_reset();       // por si aun gira hacia delante
  motorHabilitar(true);
  t0 = millis();
  while (millis() - t0 < TIEMPO_INVERSA_MS) {
    wdt_reset();
    unsigned long t = millis() - t0;
    motorAtras(t < 1000 ? (byte)((unsigned long)PWM_INVERSA * t / 1000) : PWM_INVERSA);
    if (Serial.available()) { char c = Serial.read(); if (c == 'p' || c == 'P') break; }
  }
  motorCortar();
  Serial.println(F("=== FIN MARCHA ATRAS. Si habia alarma, manda 'r' para rearmar ==="));
}

// ---------------------- Prueba del sensor Hall ----------------------
// 't': mueve el motor DESPACIO unos segundos y escribe cada iman que detecta.
// Sin deteccion de atascos (solo para comprobar el sensor). 'p' lo para.
const byte PWM_PRUEBA_SENSOR = 255;             // a tope: con tanta reductora, despacio la rueda casi no se mueve
const unsigned long DURACION_PRUEBA_SENSOR_MS = 8000;
void pruebaSensor() {
  if (estado != PARADO) { Serial.println(F("Prueba del sensor: solo con la trituradora en 'Listo' (manda 'r' si hay alarma)")); return; }
  Serial.println(F("=== PRUEBA DEL SENSOR: motor 8 s. 'p' para parar ==="));
  dosifApagar();
  noInterrupts(); unsigned long pulsosIni = pulsos; unsigned long ultimoVisto = pulsos; interrupts();
  unsigned long t0 = millis(), tUltIman = millis();
  motorHabilitar(true);
  while (millis() - t0 < DURACION_PRUEBA_SENSOR_MS) {
    wdt_reset();
    medir();
    unsigned long t = millis() - t0;
    motorAvance(t < 1000 ? (byte)(PWM_PRUEBA_SENSOR * t / 1000) : PWM_PRUEBA_SENSOR);
    noInterrupts(); unsigned long p = pulsos; interrupts();
    if (p != ultimoVisto) {
      ultimoVisto = p;
      Serial.print(F("  iman ")); Serial.print(p - pulsosIni);
      Serial.print(F("  a los ")); Serial.print(t);
      Serial.print(F(" ms  (+")); Serial.print(millis() - tUltIman); Serial.println(F(" ms)"));
      tUltIman = millis();
    }
    if (Serial.available()) { char c = Serial.read(); if (c == 'p' || c == 'P') break; }
  }
  float rpmFinal = rpmRueda;
  motorCortar();
  noInterrupts(); unsigned long total = pulsos - pulsosIni; interrupts();
  Serial.print(F("=== RPM de la rueda al final (mediana): ")); Serial.println(rpmFinal, 1);
  Serial.print(F("=== FIN: ")); Serial.print(total); Serial.println(F(" imanes detectados ==="));
}

// ---------------------- Vueltas de calibracion de imanes ----------------------
// 'v' + numero (ej. v1, v5): gira DESPACIO hasta contar ese numero de vueltas de la rueda
// (IMANES_POR_VUELTA imanes por vuelta) y se para sola. Pon una marca en el eje de la rueda
// frente a un punto fijo: si al parar la marca vuelve justo al punto, el sensor cuenta bien.
// Si se pasa de vuelta, el sensor se SALTA imanes; si se queda corta, cuenta ruido de mas.
// Sin filtro adaptativo. Se para tambien con 'p', por consumo alto o si deja de ver imanes.
const byte PWM_VUELTAS = 110;                    // velocidad de la prueba (bajala si va rapido; si no arranca, subela)
const unsigned long SIN_IMANES_VUELTAS_MS = 5000; // si no ve ningun iman en este tiempo, para (atascado o sensor)
void vueltaCalibracion(long vueltas) {
  if (estado != PARADO) { Serial.println(F("Vueltas: solo con la trituradora en 'Listo' (manda 'r' si hay alarma)")); return; }
  dosifApagar();
  if (vueltas < 1) vueltas = 1;
  if (vueltas > 50) vueltas = 50;
  unsigned long objetivo = (unsigned long)vueltas * IMANES_POR_VUELTA;
  Serial.print(F("=== VUELTAS: ")); Serial.print(vueltas); Serial.print(F(" vuelta(s) de la rueda = "));
  Serial.print(objetivo); Serial.println(F(" imanes. 'p' para parar ==="));
  noInterrupts(); filtroUs = FILTRO_PULSO_MS * 1000UL; unsigned long pulsosIni = pulsos; unsigned long ultimoVisto = pulsos; interrupts();
  unsigned long t0 = millis(), tUltIman = millis(), tPrev = millis(), msSobre = 0;
  byte motivo = 0;   // 0 = completado, 1 = 'p', 2 = consumo, 3 = sin imanes
  motorHabilitar(true);
  while (true) {
    wdt_reset();
    medir();
    noInterrupts(); filtroUs = FILTRO_PULSO_MS * 1000UL; unsigned long p = pulsos; interrupts();
    unsigned long contados = p - pulsosIni;
    if (contados >= objetivo) break;
    unsigned long t = millis() - t0;
    motorAvance(t < 1000 ? (byte)((unsigned long)PWM_VUELTAS * t / 1000) : PWM_VUELTAS);
    unsigned long dt = millis() - tPrev; tPrev = millis();
    if (t > 1000 && corrienteA >= corrienteAtasco) msSobre += dt; else msSobre = 0;
    if (msSobre >= TIEMPO_SOBRECORRIENTE_MS) { motivo = 2; break; }
    if (millis() - tUltIman > SIN_IMANES_VUELTAS_MS) { motivo = 3; break; }
    if (p != ultimoVisto) {
      ultimoVisto = p;
      Serial.print(F("  vuelta ")); Serial.print(contados / IMANES_POR_VUELTA + ((contados % IMANES_POR_VUELTA) ? 1 : 0));
      Serial.print(F("  iman ")); Serial.print(contados);
      Serial.print(F("  (+")); Serial.print(millis() - tUltIman);
      Serial.print(F(" ms)  I: ")); Serial.print(corrienteA, 2); Serial.println(F(" A"));
      tUltIman = millis();
    }
    if (Serial.available()) { char c = Serial.read(); if (c == 'p' || c == 'P') { motivo = 1; break; } }
  }
  motorCortar();
  noInterrupts(); unsigned long total = pulsos - pulsosIni; interrupts();
  if (motivo == 1) Serial.println(F("!! Parada con 'p'"));
  if (motivo == 2) Serial.println(F("!! Parada por consumo alto (posible atasco)"));
  if (motivo == 3) Serial.println(F("!! Parada: no ve imanes (sube PWM_VUELTAS si no llega a moverse, o revisa el sensor)"));
  Serial.print(F("=== FIN: ")); Serial.print(total); Serial.print(F(" imanes de ")); Serial.print(objetivo);
  Serial.print(F(" en ")); Serial.print((millis() - t0) / 1000.0, 1); Serial.println(F(" s ==="));
  if (motivo == 0) Serial.println(F("    Mira la marca: si esta en el punto, el sensor cuenta bien. Si se ha pasado, se salta imanes."));
}

// ---------------------- Modos ----------------------
void imprimirModo() {
  Serial.print(F(">> MODO ")); Serial.print(modo + 1); Serial.print(F(": ")); Serial.print(MODOS[modo].nombre);
  Serial.print(F("  (atasco < ")); Serial.print(MODOS[modo].rpmMin, 0); Serial.print(F(" rpm durante "));
  Serial.print(MODOS[modo].msRpmBaja); Serial.print(F(" ms, sin imanes ")); Serial.print(MODOS[modo].msSinPulsos);
  Serial.print(F(" ms, marcha atras ")); Serial.print(MODOS[modo].msInversa);
  Serial.print(F(" ms, velocidad pwm ")); Serial.print(MODOS[modo].pwm);
  Serial.print(F(", paro en vacio "));
  if (MODOS[modo].minVacio) { Serial.print(MODOS[modo].minVacio); Serial.print(F(" min +-")); Serial.print(MODOS[modo].tolRpm, 1); Serial.print(F(" rpm")); }
  else Serial.print(F("desactivado"));
  Serial.print(F(") | corriente atasco ")); Serial.print(corrienteAtasco, 2); Serial.println(F(" A"));
}
// ---- Ajustes al vuelo: TEMPORALES (no se guardan en la EEPROM) ----
// 's' cambia el valor en RAM para calibrar. Al reiniciar el Arduino vuelven los del firmware
// (MODOS_FABRICA y CORRIENTE_ATASCO_A). Cuando lo tengas calibrado, manda 'l' y copia al
// firmware las lineas que imprime. La EEPROM solo guarda el numero de modo.
void cargarAjustes() {
  for (byte i = 0; i < NUM_MODOS; i++) MODOS[i] = MODOS_FABRICA[i];
  corrienteAtasco = CORRIENTE_ATASCO_A;
}

// Imprime los ajustes actuales con el formato del firmware, listos para copiar y pegar
void imprimirParaFirmware() {
  Serial.println(F("   ---- Para copiar al firmware (sustituye las lineas de MODOS_FABRICA y CORRIENTE_ATASCO_A) ----"));
  for (byte i = 0; i < NUM_MODOS; i++) {
    const Modo &m = MODOS[i];
    Serial.print(F("  { \"")); Serial.print(m.nombre); Serial.print(F("\", "));
    Serial.print(m.rpmMin, 1); Serial.print(F(", ")); Serial.print(m.msRpmBaja); Serial.print(F(", "));
    Serial.print(m.msSinPulsos); Serial.print(F(", ")); Serial.print(m.msInversa); Serial.print(F(", "));
    Serial.print(m.pwm); Serial.print(F(", ")); Serial.print(m.minVacio); Serial.print(F(", "));
    Serial.print(m.tolRpm, 1); Serial.print(F(" },   // modo ")); Serial.println(i + 1);
  }
  Serial.print(F("  const float CORRIENTE_ATASCO_A = ")); Serial.print(corrienteAtasco, 2); Serial.println(F(";"));
  bool cambiado = (corrienteAtasco != CORRIENTE_ATASCO_A);
  for (byte i = 0; i < NUM_MODOS; i++) {
    const Modo &a = MODOS[i]; const Modo &b = MODOS_FABRICA[i];
    if (a.rpmMin != b.rpmMin || a.msRpmBaja != b.msRpmBaja || a.msSinPulsos != b.msSinPulsos || a.msInversa != b.msInversa ||
        a.pwm != b.pwm || a.minVacio != b.minVacio || a.tolRpm != b.tolRpm) cambiado = true;
  }
  Serial.print(F("  const unsigned int DOSIF_US_POR_PASO = ")); Serial.print(dosifUsPaso); Serial.println(F(";"));
  Serial.print(F("  const unsigned int DOSIF_US_POR_PASO_CEBADO = ")); Serial.print(dosifUsPasoCebado); Serial.println(F(";"));
  if (dosifUsPaso != DOSIF_US_POR_PASO || dosifUsPasoCebado != DOSIF_US_POR_PASO_CEBADO) cambiado = true;
  Serial.println(cambiado ? F("   (HAY cambios temporales sin pasar al firmware)") : F("   (igual que el firmware)"));
}

void imprimirVelDosif() {
  Serial.print(F("   Dosificador: ")); Serial.print(1000000.0 / dosifUsPaso, 0); Serial.print(F(" pasos/s = "));
  Serial.print(60000000.0 / ((float)dosifUsPaso * DOSIF_PASOS_VUELTA), 1); Serial.print(F(" rpm | cebado "));
  Serial.print(60000000.0 / ((float)dosifUsPasoCebado * DOSIF_PASOS_VUELTA), 1); Serial.println(F(" rpm"));
}

void ayudaAjustes() {
  Serial.println(F("   Ajustes del MODO ACTUAL:  s rpm 18 | s tiempo 300 | s sinpulsos 1000 | s inversa 3000 | s pwm 140"));
  Serial.println(F("   Paro en vacio:            s vaciomin 20 (0 = no) | s tolrpm 1.5"));
  Serial.println(F("   Para todos los modos:     s amp 1.6     |  l = ver ajustes  |  f = volver a firmware"));
  Serial.println(F("   Dosificador (us por paso): s dosifus 4000 | s cebadous 5000   (mas alto = mas lento y mas fuerza)"));
}

// 's nombre valor': cambia un ajuste del modo actual y lo aplica al momento (temporal, no se guarda)
void ajustarParametro() {
  Serial.setTimeout(50);
  String linea = Serial.readStringUntil('\n');
  linea.trim();
  int esp = linea.indexOf(' ');
  if (esp < 0) { ayudaAjustes(); return; }
  String nombre = linea.substring(0, esp); nombre.toLowerCase();
  float v = linea.substring(esp + 1).toFloat();
  Modo &m = MODOS[modo];
  bool ok = true;
  if      (nombre == "rpm")       { if (v < 0 || v > 60) ok = false; else m.rpmMin = v; }
  else if (nombre == "tiempo")    { if (v < 50 || v > 5000) ok = false; else m.msRpmBaja = (unsigned int)v; }
  else if (nombre == "sinpulsos") { if (v < 200 || v > 5000) ok = false; else m.msSinPulsos = (unsigned int)v; }
  else if (nombre == "inversa")   { if (v < 500 || v > 15000) ok = false; else m.msInversa = (unsigned int)v; }
  else if (nombre == "pwm")       { if (v < 50 || v > 255) ok = false; else m.pwm = (byte)v; }
  else if (nombre == "vaciomin")  { if (v < 0 || v > 600) ok = false; else { m.minVacio = (unsigned int)v; msVacio = 0; } }
  else if (nombre == "tolrpm")    { if (v < 0.2 || v > 20) ok = false; else m.tolRpm = v; }
  else if (nombre == "amp")       { if (v < 0.5 || v > 2.3) ok = false; else corrienteAtasco = v; }
  else if (nombre == "dosifus")   { if (v < 1000 || v > 30000) ok = false; else { dosifUsPaso = (unsigned int)v; imprimirVelDosif(); } }
  else if (nombre == "cebadous")  { if (v < 1000 || v > 30000) ok = false; else { dosifUsPasoCebado = (unsigned int)v; imprimirVelDosif(); } }
  else { Serial.print(F("   No conozco '")); Serial.print(nombre); Serial.println(F("'")); ayudaAjustes(); return; }
  if (!ok) { Serial.println(F("   Valor fuera de rango, no se cambia.")); return; }
  tInicioRpmBaja = 0;
  Serial.print(F("   Temporal (se pierde al reiniciar). ")); imprimirModo();
}

void volverAFabrica() {
  for (byte i = 0; i < NUM_MODOS; i++) MODOS[i] = MODOS_FABRICA[i];
  corrienteAtasco = CORRIENTE_ATASCO_A;
  dosifUsPaso = DOSIF_US_POR_PASO; dosifUsPasoCebado = DOSIF_US_POR_PASO_CEBADO;
  Serial.print(F("   Valores del firmware. ")); imprimirModo();
}

void cambiarModo(byte m) {
  if (m >= NUM_MODOS) return;
  modo = m;
  EEPROM.update(EEPROM_MODO, modo);
  tInicioRpmBaja = 0;
  imprimirModo();
}

// ---------------------- Botones y serie ----------------------
void leerOrdenes() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == 'm' || c == 'M') arrancar();
    else if (c == 'p' || c == 'P') parar();
    else if (c == 'r' || c == 'R') rearmar();
    else if (c == 't' || c == 'T') pruebaSensor();
    else if (c == 'v' || c == 'V') { Serial.setTimeout(50); vueltaCalibracion(Serial.parseInt()); }
    else if (c == 'a' || c == 'A') marchaAtrasManual();
    else if (c >= '1' && c < '1' + NUM_MODOS) cambiarModo(c - '1');
    else if (c == 's' || c == 'S') ajustarParametro();
    else if (c == 'l' || c == 'L') { imprimirModo(); imprimirHuecosImanes(msDesdeUltimoPulso(), periodoUs); imprimirVelDosif(); imprimirParaFirmware(); ayudaAjustes(); }
    else if (c == 'f' || c == 'F') volverAFabrica();
    else if (c == 'c' || c == 'C') { modoCalibracion = !modoCalibracion; Serial.println(modoCalibracion ? F("Calibracion ON") : F("Calibracion OFF")); }
    else if (c == 'd' || c == 'D') dosisManual();
    else if (c == 'o' || c == 'O') {
      dosifActivo = !dosifActivo;
      dosifCebando = dosifActivo; dosifRondaCebado = false; dosifCiclo = false;   // al activarlo vuelve a cebar
      if (!dosifActivo) dosifApagar();
      Serial.println(dosifActivo ? F("Dosificador automatico ON") : F("Dosificador automatico OFF"));
    }
  }
#if USAR_BOTONES
  static bool marchaAnterior = HIGH;
  static unsigned long tPulsado = 0;
  bool marcha = digitalRead(PIN_BOTON_MARCHA);
  if (marcha == LOW && marchaAnterior == HIGH && millis() - tPulsado > 300) {
    tPulsado = millis();
    if (estado == BLOQUEADO) rearmar();
    else if (estado == PARADO) arrancar();
  }
  marchaAnterior = marcha;
#endif
}

// ---------------------- Indicadores ----------------------
void pitar(byte veces) {
  for (byte i = 0; i < veces; i++) {
    digitalWrite(PIN_ZUMBADOR, HIGH); delay(120); wdt_reset();
    digitalWrite(PIN_ZUMBADOR, LOW);  delay(120); wdt_reset();
  }
}

void actualizarLeds() {
  unsigned long ms = millis();
  bool lento = (ms / 500) % 2;
  bool rapido = (ms / 150) % 2;
  bool verde = false, amarillo = false, rojo = false;

  switch (estado) {
    case PARADO:          verde = lento; break;
    case ARRANCANDO:
    case APRENDIENDO:     verde = true; amarillo = lento; break;
    case TRABAJANDO:      verde = true; break;
    case PAUSA_INVERTIR:
    case INVERSA:
    case PAUSA_REINTENTO: amarillo = rapido; break;
    case DESCANSO:        amarillo = lento; break;
    case BLOQUEADO: {
      // Parpadea N veces (N = codigo de alarma) y hace una pausa
      unsigned long ciclo = (unsigned long)alarma * 400UL + 1500UL;
      unsigned long pos = ms % ciclo;
      rojo = (pos < (unsigned long)alarma * 400UL) && ((pos % 400) < 200);
      break;
    }
  }
#if USAR_TEMPERATURA
  if (temperaturaC >= TEMP_AVISO_C && estado != BLOQUEADO) amarillo = true;
#endif
  digitalWrite(PIN_LED_VERDE, verde);
  digitalWrite(PIN_LED_AMARILLO, amarillo);
  digitalWrite(PIN_LED_ROJO, rojo);
}

const char* textoEstado() {
  switch (estado) {
    case PARADO: return "Listo";
    case ARRANCANDO: return "Arrancando";
    case APRENDIENDO: return "Midiendo vacio";
    case TRABAJANDO: return "Triturando";
    case PAUSA_INVERTIR: case INVERSA: case PAUSA_REINTENTO: return "Marcha atras";
    case BLOQUEADO: return "ALARMA";
    case DESCANSO: return "Descanso";
  }
  return "?";
}

void informar() {
  static unsigned long tInforme = 0;
  unsigned long intervalo = modoCalibracion ? 200 : 1000;
  if (millis() - tInforme < intervalo) return;
  tInforme = millis();

  unsigned long seg = trabajoTotalMs / 1000;
  Serial.print(textoEstado());
  Serial.print(F(" | Rueda: "));      Serial.print(rpmRueda, 1);
  Serial.print(F(" rpm | Cuchillas: ")); Serial.print(rpmRueda / RELACION_RUEDA_A_CUCHILLAS, 2);
  Serial.print(F(" rpm | Ref: "));    Serial.print(rpmReferencia, 1);
#if USAR_CORRIENTE
  Serial.print(F(" | I: "));         Serial.print(corrienteA, 2); Serial.print(F(" A"));
  Serial.print(F(" (lim ")); Serial.print(limiteCorriente(), 2); Serial.print(F(")"));
#endif
#if USAR_TEMPERATURA
  Serial.print(F(" | T: "));         Serial.print(temperaturaC, 1); Serial.print(F(" C"));
#endif
  Serial.print(F(" | Trabajo: "));   Serial.print(seg / 60); Serial.print(':'); if (seg % 60 < 10) Serial.print('0'); Serial.print(seg % 60);
  Serial.print(F(" | Atascos: "));   Serial.print(numAtascos);
  Serial.print(F(" | Modo ")); Serial.print(modo + 1);
  if (estado == TRABAJANDO && MODOS[modo].minVacio) {
    unsigned long sv = msVacio / 1000;
    Serial.print(F(" | Vacio ")); Serial.print(sv / 60); Serial.print(':'); if (sv % 60 < 10) Serial.print('0'); Serial.print(sv % 60);
    Serial.print('/'); Serial.print(MODOS[modo].minVacio); Serial.print(F(" min"));
  }
  if (estado == DESCANSO) {
    Serial.print(F(" | Descanso: quedan ")); imprimirTiempoDescanso();
  }
#if USAR_DOSIFICADOR
  Serial.print(F(" | Dosif: "));
  if (dosificando() && dosifRondaCebado) Serial.print(F("cebando"));
  else if (dosificando()) Serial.print(F("girando"));
  else if (!dosifActivo) Serial.print(F("off"));
  else if (dosifCiclo) Serial.print(F("ciclo (pausa)"));
  else Serial.print(F("espera vacio"));
  Serial.print(' '); Serial.print(dosisTotales);
#endif
  Serial.println();
  if (modoCalibracion) {
    static unsigned long pulsosAntes = 0;
    noInterrupts();
    unsigned long p = pulsos, pmin = perMinUs, pmax = perMaxUs;
    perMinUs = 0xFFFFFFFF; perMaxUs = 0;
    interrupts();
    Serial.print(F("   imanes en ")); Serial.print(intervalo); Serial.print(F(" ms: ")); Serial.print(p - pulsosAntes);
    Serial.print(F(" | entre imanes min ")); Serial.print(pmax ? pmin / 1000.0 : 0, 1);
    Serial.print(F(" ms, max ")); Serial.print(pmax / 1000.0, 1); Serial.println(F(" ms"));
    pulsosAntes = p;
  } else if (estado == TRABAJANDO) {
    // Triturando: tiempo entre imanes del ultimo segundo, para calibrar 's sinpulsos'
    noInterrupts();
    unsigned long pmin = perMinUs, pmax = perMaxUs, tramo = huecoMaxTramoUs, marcha = huecoMaxMarchaUs;
    perMinUs = 0xFFFFFFFF; perMaxUs = 0;
    interrupts();
    unsigned long msSin = msDesdeUltimoPulso();
    if (msSin > pmax / 1000) pmax = msSin * 1000UL;   // si ahora mismo lleva rato sin iman, tambien cuenta
    Serial.print(F("   Entre imanes: min ")); Serial.print(pmax ? pmin / 1000 : 0);
    Serial.print(F(" ms, max ")); Serial.print(pmax / 1000);
    Serial.print(F(" ms | max tramo ")); Serial.print(tramo / 1000);
    Serial.print(F(" ms, desde MARCHA ")); Serial.print(marcha / 1000);
    Serial.print(F(" ms | sinpulsos ")); Serial.print(MODOS[modo].msSinPulsos);
    if (pmax / 1000 >= (unsigned long)MODOS[modo].msSinPulsos * 8 / 10) Serial.print(F("  <-- CERCA DEL LIMITE"));
    Serial.println();
  }

#if USAR_LCD
  char linea[17];
  lcd.setCursor(0, 0);
  if (estado == BLOQUEADO) snprintf(linea, sizeof(linea), "AL%d %-12s", (int)alarma, NOMBRE_ALARMA[alarma]);
  else snprintf(linea, sizeof(linea), "%-11s%3drpm", textoEstado(), (int)(rpmRueda + 0.5));
  lcd.print(linea);
  lcd.setCursor(0, 1);
  char amp[6]; dtostrf(corrienteA, 4, 1, amp);
  if (estado == DESCANSO) {
    unsigned long q = segundosDescansoRestantes();
    snprintf(linea, sizeof(linea), "Quedan %2lu:%02lu   ", q / 60, q % 60);
  } else
  snprintf(linea, sizeof(linea), "%sA %2dC %3lu:%02lu", amp, (int)temperaturaC, seg / 60, seg % 60);
  lcd.print(linea);
#endif
}

// =====================================================================
void setup() {
  // Lo primero: motor sin corriente
  pinMode(PIN_R_EN, OUTPUT); pinMode(PIN_L_EN, OUTPUT);
  pinMode(PIN_RPWM, OUTPUT); pinMode(PIN_LPWM, OUTPUT);
  motorCortar();
#if USAR_DOSIFICADOR
  for (byte i = 0; i < 4; i++) pinMode(PINES_DOSIF[i], OUTPUT);
#endif
  dosifBobinas(0);                    // dosificador sin corriente

  pinMode(PIN_HALL, INPUT_PULLUP);
  pinMode(PIN_BOTON_MARCHA, INPUT_PULLUP);
  pinMode(PIN_BOTON_PARO, INPUT_PULLUP);
  pinMode(PIN_LED_VERDE, OUTPUT); pinMode(PIN_LED_AMARILLO, OUTPUT); pinMode(PIN_LED_ROJO, OUTPUT);
  pinMode(PIN_ZUMBADOR, OUTPUT);

  Serial.begin(115200);
  attachInterrupt(digitalPinToInterrupt(PIN_HALL), contarPulso, FALLING);

#if USAR_LCD
  lcd.init();
  lcd.backlight();
  lcd.print("Trituradora");
#endif

  // Si el ultimo reinicio fue por el watchdog, arranca bloqueado
  bool porWatchdog = MCUSR & (1 << WDRF);
  MCUSR = 0;
  wdt_enable(WDTO_1S);

  Serial.println(F("=== Control trituradora ==="));
  Serial.println(F("Ordenes: m=marcha p=paro r=rearmar a=atras manual c=calibracion t=prueba sensor v5=girar 5 vueltas de la rueda 1/2=modo s=ajustar l=ver ajustes d=dosis o=dosificador on/off"));
  cargarAjustes();
  modo = EEPROM.read(EEPROM_MODO);
  if (modo >= NUM_MODOS) modo = 0;
  imprimirModo();
  tUltimoCalculo = millis();
  if (porWatchdog) bloquear(A_REINTENTOS);
}

void loop() {
  wdt_reset();
  medir();
  leerOrdenes();
  comprobarSeguridades();
  revisarVentanaAtascos();
  revisarVacio();
  actualizarMotor();
  actualizarDosificador();
  actualizarLeds();
  informar();
}
