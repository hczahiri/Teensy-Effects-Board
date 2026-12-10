
const uint8_t potPins[5] = { 23, 22, 21, 20, 19 }; // P1 to P5
const uint8_t btnPins[5] = { 39, 40, 41, 13, 14 }; // B1 to B5
const uint8_t ledPins[4] = { 18, 17, 16, 15 }; // LED1 to LED4

elapsedMillis printTimer, chaseTimer;
uint8_t chase = 0;

void setup() {
  Serial.begin(115200);
  for (uint8_t i = 0; i < 5; i++) pinMode(btnPins[i], INPUT_PULLUP);
  for (uint8_t i = 0; i < 4; i++) pinMode(ledPins[i], OUTPUT);
}

void loop() {
  
  if (chaseTimer > 400) {
    chaseTimer = 0;
    chase = (chase + 1) % 4;
  }
  for (uint8_t i = 0; i < 4; i++) {
    bool pressed = (digitalRead(btnPins[i]) == LOW);
    digitalWrite(ledPins[i], pressed || (i == chase));
  }

  if (printTimer > 300) {
    printTimer = 0;
    Serial.print("POTS  ");
    for (uint8_t i = 0; i < 5; i++) {
      Serial.print("P"); Serial.print(i + 1); Serial.print("=");
      Serial.print(analogRead(potPins[i])); Serial.print("  ");
    }
    Serial.print("| BUTTONS  ");
    for (uint8_t i = 0; i < 5; i++) {
      Serial.print("B"); Serial.print(i + 1); Serial.print("=");
      Serial.print(digitalRead(btnPins[i])); Serial.print("  ");
    }
    Serial.println();
  }
}