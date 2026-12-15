/*
  PRUEBA DEL DRIVER BTS7960 (sin seguridades, solo para diagnosticar)
  ------------------------------------------------------------------
  Mismas conexiones que trituradora_control:
    RPWM -> 5   LPWM -> 6   R_EN -> 7   L_EN -> 8
    R_IS -> A0  L_IS -> A1  VCC -> 5V   GND -> GND

  Monitor serie a 115200 baudios, "Nueva linea":
    a = adelante al 30 % durante 2 s
    b = atras    al 30 % durante 2 s
  Cada 50 ms muestra la lectura de R_IS y L_IS en voltios.
    - Parado: las dos cerca de 0 V
    - Girando en vacio (1,5 A): unos 0,2 V en una de las dos
    - 2,5 V o mas: el driver esta en FALLO (corto, mala alimentacion...)
  Si algo va mal, desenchufa la fuente.
*/

const byte PIN_RPWM = 5, PIN_LPWM = 6, PIN_R_EN = 7, PIN_L_EN = 8;
const byte PWM_PRUEBA = 77;            // 30 % (de 255)
const unsigned long DURACION_MS = 2000;

void parar() {
  analogWrite(PIN_RPWM, 0);
  analogWrite(PIN_LPWM, 0);
  digitalWrite(PIN_R_EN, LOW);
  digitalWrite(PIN_L_EN, LOW);
}

void mostrar(const __FlashStringHelper* txt) {
  float vR = analogRead(A0) * 5.0 / 1023.0;
  float vL = analogRead(A1) * 5.0 / 1023.0;
  Serial.print(txt);
  Serial.print(F("  R_IS: ")); Serial.print(vR, 2);
  Serial.print(F(" V   L_IS: ")); Serial.print(vL, 2);
  Serial.println(F(" V"));
}

void probar(bool adelante) {
  Serial.println(adelante ? F(">> ADELANTE 30 %") : F(">> ATRAS 30 %"));
  digitalWrite(PIN_R_EN, HIGH);
  digitalWrite(PIN_L_EN, HIGH);
  analogWrite(adelante ? PIN_LPWM : PIN_RPWM, 0);
  analogWrite(adelante ? PIN_RPWM : PIN_LPWM, PWM_PRUEBA);
  unsigned long t0 = millis();
  while (millis() - t0 < DURACION_MS) {
    mostrar(F("  marcha"));
    delay(50);
  }
  parar();
  Serial.println(F(">> PARADO"));
  for (byte i = 0; i < 5; i++) { mostrar(F("  parado")); delay(100); }
}

void setup() {
  pinMode(PIN_RPWM, OUTPUT); pinMode(PIN_LPWM, OUTPUT);
  pinMode(PIN_R_EN, OUTPUT); pinMode(PIN_L_EN, OUTPUT);
  parar();
  Serial.begin(115200);
  Serial.println(F("Prueba BTS7960: envia 'a' (adelante) o 'b' (atras)"));
  mostrar(F("  reposo"));
}

void loop() {
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 'a') probar(true);
    else if (c == 'b') probar(false);
  }
}
