#include <Adafruit_NeoPixel.h>

#define LED_PIN 5
#define LED_COUNT 16

Adafruit_NeoPixel ring(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

void setup() {
  ring.begin();
  ring.clear();

  ring.setBrightness(20);        // keep power usage low
  ring.setPixelColor(0, ring.Color(0, 0, 255)); // first LED = blue

  ring.show();
}

void loop() {
}
