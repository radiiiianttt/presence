#define BUTTON_PIN 4

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  delay(500);
  Serial.println("Button test ready");
}

void loop() {
  if (digitalRead(BUTTON_PIN) == LOW) {
    Serial.println("BUTTON PRESSED");

    while (digitalRead(BUTTON_PIN) == LOW) {
      delay(10);
    }

    delay(30);
  }
}
