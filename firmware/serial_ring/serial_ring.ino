#include <Adafruit_NeoPixel.h>
#include <math.h>
#include <string.h>

#define LED_PIN 5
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

// One state name per line from the Mac.
const size_t MAX_COMMAND_LENGTH = sizeof("LISTENING") - 1;
char command[MAX_COMMAND_LENGTH + 1];
size_t commandLength = 0;
bool discardCommand = false;

void enterState(State newState) {
  currentState = newState;
  stateStartedAt = millis();
  ring.clear();
}

void applyCommand() {
  State requestedState;

  if (strcmp(command, "IDLE") == 0) {
    requestedState = IDLE;
  } else if (strcmp(command, "LISTENING") == 0) {
    requestedState = LISTENING;
  } else if (strcmp(command, "THINKING") == 0) {
    requestedState = THINKING;
  } else if (strcmp(command, "ACTING") == 0) {
    requestedState = ACTING;
  } else {
    Serial.println("ERR INVALID_STATE");
    return;
  }

  if (requestedState != currentState) {
    enterState(requestedState);
  }

  Serial.print("OK ");
  Serial.println(command);
}

void readSerialCommands() {
  while (Serial.available() > 0) {
    int incoming = Serial.read();

    if (incoming == '\n' || incoming == '\r') {
      if (discardCommand) {
        Serial.println("ERR INVALID_STATE");
      } else if (commandLength > 0) {
        command[commandLength] = '\0';
        applyCommand();
      }

      commandLength = 0;
      discardCommand = false;
    } else if (!discardCommand) {
      if (incoming == 0 || commandLength == MAX_COMMAND_LENGTH) {
        discardCommand = true;
      } else {
        command[commandLength++] = static_cast<char>(incoming);
      }
    }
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
  unsigned long elapsedInRevolution =
    (millis() - stateStartedAt) % REVOLUTION_TIME;
  int head = elapsedInRevolution * LED_COUNT / REVOLUTION_TIME;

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
  const unsigned long PULSE_PERIOD = 1000;
  unsigned long elapsedInPulse = (millis() - stateStartedAt) % PULSE_PERIOD;
  float phase = (static_cast<float>(elapsedInPulse) / PULSE_PERIOD) * 2.0 * PI;

  // sine maps smoothly from -1 → +1
  float normalized = (sin(phase) + 1.0) / 2.0;

  // More visible pulse: 45–85% brightness.
  int brightness = ACTING_MIN + normalized * (ACTING_MAX - ACTING_MIN);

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

  ring.begin();
  ring.clear();
  ring.show();

  enterState(IDLE);
  Serial.println("READY IDLE");
}

// ---------------------------------
// Main loop
// ---------------------------------

void loop() {
  readSerialCommands();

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
