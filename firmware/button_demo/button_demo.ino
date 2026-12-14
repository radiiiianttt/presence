#include <Adafruit_NeoPixel.h>
#include <math.h>

#define LED_PIN 5
#define BUTTON_PIN 4
#define LED_COUNT 16

Adafruit_NeoPixel ring(
  LED_COUNT,
  LED_PIN,
  NEO_GRB + NEO_KHZ800
);

// ---------------------------------
// Brightness
// ---------------------------------

// Brightness cap used in this prototype.
// All documented percentages are relative to this value.
const int MAX_BRIGHTNESS = 80;

const int BRIGHTNESS_50 = MAX_BRIGHTNESS * 0.50;
const int BRIGHTNESS_75 = MAX_BRIGHTNESS * 0.75;

const int ACTING_MIN = MAX_BRIGHTNESS * 0.45;
const int ACTING_MAX = MAX_BRIGHTNESS * 0.85;

// Same blue hue for every state.
const uint8_t BLUE_R = 0;
const uint8_t BLUE_G = 0;
const uint8_t BLUE_B = 255;

// ---------------------------------
// States
// ---------------------------------

enum State {
  IDLE,
  LISTENING,
  THINKING,
  ACTING
};

State currentState = IDLE;

unsigned long stateStartedAt = 0;

// These are ONLY simulated system events.
// They are not part of the ring patterns.
const unsigned long LISTENING_DURATION = 3000;
const unsigned long THINKING_DURATION  = 4000;
const unsigned long ACTING_DURATION    = 3000;

// ---------------------------------
// State transitions
// ---------------------------------

void enterState(State newState) {
  currentState = newState;
  stateStartedAt = millis();

  ring.clear();

  Serial.print("STATE → ");

  switch (newState) {
    case IDLE:
      Serial.println("IDLE");
      break;

    case LISTENING:
      Serial.println("LISTENING");
      break;

    case THINKING:
      Serial.println("THINKING");
      break;

    case ACTING:
      Serial.println("ACTING");
      break;
  }
}

// ---------------------------------
// Ring patterns
// ---------------------------------

void renderIdle() {
  ring.clear();

  ring.setBrightness(BRIGHTNESS_50);

  // Temporary physical reference position.
  ring.setPixelColor(
    0,
    ring.Color(BLUE_R, BLUE_G, BLUE_B)
  );

  ring.show();
}

void renderListening() {
  ring.setBrightness(BRIGHTNESS_75);

  for (int i = 0; i < LED_COUNT; i++) {
    ring.setPixelColor(
      i,
      ring.Color(BLUE_R, BLUE_G, BLUE_B)
    );
  }

  ring.show();
}

void renderThinking() {
  ring.clear();
  ring.setBrightness(BRIGHTNESS_75);

  // One revolution every 1.5 seconds.
  const unsigned long REVOLUTION_TIME = 1500;

  // 16 LEDs → ~93.75 ms per position.
  int head =
    ((millis() - stateStartedAt) * LED_COUNT / REVOLUTION_TIME)
    % LED_COUNT;

  // Quarter-ring arc = 4 LEDs on a 16 LED ring.
  const int ARC_LENGTH = LED_COUNT / 4;

  for (int i = 0; i < ARC_LENGTH; i++) {
    int pixel = (head - i + LED_COUNT) % LED_COUNT;

    ring.setPixelColor(
      pixel,
      ring.Color(BLUE_R, BLUE_G, BLUE_B)
    );
  }

  ring.show();
}

void renderActing() {
  // Smooth pulse: one full cycle per second.
  const float PULSE_PERIOD = 1000.0;

  float phase =
    (millis() - stateStartedAt) / PULSE_PERIOD
    * 2.0 * PI;

  // sine maps smoothly from -1 → +1
  float normalized = (sin(phase) + 1.0) / 2.0;

// More visible pulse: 45–85% brightness.
int brightness =
  ACTING_MIN +
  normalized * (ACTING_MAX - ACTING_MIN);

  ring.setBrightness(brightness);

  for (int i = 0; i < LED_COUNT; i++) {
    ring.setPixelColor(
      i,
      ring.Color(BLUE_R, BLUE_G, BLUE_B)
    );
  }

  ring.show();
}

// ---------------------------------
// Setup
// ---------------------------------

void setup() {
  Serial.begin(115200);

  pinMode(BUTTON_PIN, INPUT_PULLUP);

  ring.begin();
  ring.clear();
  ring.show();

  enterState(IDLE);
}

// ---------------------------------
// Main loop
// ---------------------------------

void loop() {

  // USER INTENT
  // Button only starts an interaction.
  if (
    currentState == IDLE &&
    digitalRead(BUTTON_PIN) == LOW
  ) {
    delay(30); // simple debounce

    if (digitalRead(BUTTON_PIN) == LOW) {
      enterState(LISTENING);

      // Wait for release so one press = one intent.
      while (digitalRead(BUTTON_PIN) == LOW) {
        delay(5);
      }
    }
  }

  // SIMULATED SYSTEM EVENTS
  unsigned long elapsed = millis() - stateStartedAt;

  if (
    currentState == LISTENING &&
    elapsed >= LISTENING_DURATION
  ) {
    enterState(THINKING);
  }

  else if (
    currentState == THINKING &&
    elapsed >= THINKING_DURATION
  ) {
    enterState(ACTING);
  }

  else if (
    currentState == ACTING &&
    elapsed >= ACTING_DURATION
  ) {
    enterState(IDLE);
  }

  // RENDER CURRENT STATE
  switch (currentState) {
    case IDLE:
      renderIdle();
      break;

    case LISTENING:
      renderListening();
      break;

    case THINKING:
      renderThinking();
      break;

    case ACTING:
      renderActing();
      break;
  }
}
