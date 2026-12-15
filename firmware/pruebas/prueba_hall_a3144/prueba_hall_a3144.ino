// Prueba del sensor Hall A3144 en el pin 2 del Arduino Mega
// - Indica por el monitor serie (115200 baudios) cuando detecta un iman
// - Sirve para saber que polo del iman y que cara del sensor funcionan
// - Al girar la rueda cuenta pulsos y calcula las RPM (8 imanes por vuelta)

const byte PIN_HALL = 2;          // OUT del A3144 (con pull-up interno activado)
const byte IMANES_POR_VUELTA = 8;

volatile unsigned long pulsos = 0;
volatile unsigned long ultimoPulsoUs = 0;
volatile unsigned long periodoUs = 0;

void contarPulso() {
  unsigned long ahora = micros();
  if (ahora - ultimoPulsoUs > 2000) {   // filtro de rebotes/ruido: 2 ms
    periodoUs = ahora - ultimoPulsoUs;
    ultimoPulsoUs = ahora;
    pulsos++;
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_HALL, INPUT_PULLUP);      // el A3144 es de colector abierto
  pinMode(LED_BUILTIN, OUTPUT);
  attachInterrupt(digitalPinToInterrupt(PIN_HALL), contarPulso, FALLING);

  Serial.println(F("=== Prueba sensor Hall A3144 ==="));
  Serial.println(F("Acerca un iman a la CARA CON LETRAS del sensor."));
  Serial.println(F("Si aparece 'IMAN DETECTADO', ese polo es el SUR: es el que debe mirar al sensor."));
  Serial.println(F("Si no reacciona, dale la vuelta al iman."));
  Serial.println();
}

void loop() {
  static bool estadoAnterior = HIGH;
  static unsigned long ultimoInforme = 0;
  static unsigned long pulsosAnteriores = 0;

  bool estado = digitalRead(PIN_HALL);  // LOW = iman delante
  digitalWrite(LED_BUILTIN, estado == LOW);  // el LED de la placa (pin 13) se enciende con el iman

  if (estado != estadoAnterior) {
    if (estado == LOW) Serial.println(F(">> IMAN DETECTADO (polo SUR hacia la cara con letras)"));
    else               Serial.println(F("   iman retirado"));
    estadoAnterior = estado;
  }

  // Cada segundo: pulsos totales y RPM si la rueda esta girando
  if (millis() - ultimoInforme >= 1000) {
    ultimoInforme = millis();
    noInterrupts();
    unsigned long p = pulsos;
    unsigned long per = periodoUs;
    unsigned long ult = ultimoPulsoUs;
    interrupts();

    if (p != pulsosAnteriores) {
      float rpm = 0;
      if (per > 0 && micros() - ult < 2000000UL) {
        rpm = 60000000.0 / (per * (float)IMANES_POR_VUELTA);
      }
      Serial.print(F("Pulsos: "));
      Serial.print(p);
      Serial.print(F("  | Vueltas: "));
      Serial.print(p / (float)IMANES_POR_VUELTA, 2);
      Serial.print(F("  | RPM rueda: "));
      Serial.println(rpm, 1);
      pulsosAnteriores = p;
    }
  }
}
