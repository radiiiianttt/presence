#include <Adafruit_NeoPixel.h>
#include <math.h>
#include <stdio.h>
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

const unsigned long VOICE_TIMEOUT_MS = 250;
bool hasVoiceSample = false;
int voiceLevel = 0;
int voicePitch = 0;
unsigned long voiceReceivedAt = 0;

// One state name, capability request, or voice sample per line.
const size_t MAX_COMMAND_LENGTH = sizeof("VOICE 100 100") - 1;
char command[MAX_COMMAND_LENGTH + 1];
size_t commandLength = 0;
bool discardCommand = false;

void enterState(State newState) {
  currentState = newState;
  stateStartedAt = millis();
  hasVoiceSample = false;
  ring.clear();
}

void applyVoiceSample() {
  int level;
  int pitch;
  char extra;
  if (sscanf(command, "VOICE %d %d %c", &level, &pitch, &extra) != 2 ||
      level < 0 || level > 100 || pitch < 0 || pitch > 100) {
    Serial.println("ERR INVALID_SAMPLE");
    return;
  }

  if (currentState == LISTENING) {
    // Give quieter speech visible movement without increasing the peak.
    voiceLevel = static_cast<int>(sqrtf(level * 100.0f));
    voicePitch = pitch;
    voiceReceivedAt = millis();
    hasVoiceSample = true;
  }
}

void applyCommand() {
  if (strcmp(command, "CAPS") == 0) {
    Serial.println("OK VOICE 1");
    return;
  }
  if (strncmp(command, "VOICE ", 6) == 0) {
    applyVoiceSample();
    return;
  }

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
  if (hasVoiceSample && millis() - voiceReceivedAt >= VOICE_TIMEOUT_MS) {
    hasVoiceSample = false;
  }

  const int level = hasVoiceSample ? voiceLevel : 0;
  const int pitch = hasVoiceSample ? voicePitch : 0;
  const int unitsPerLED = 99;
  const int bandRadius = 2 * unitsPerLED;
  const int pitchArcLEDs = LED_COUNT * 3 / 4;
  const int quietBrightness = MAX_BRIGHTNESS * 15 / 100;
  const int baseLift = pitch > 0 ? 8 : 44;
  const int base = quietBrightness + level * baseLift / 100;

  // Keep every pixel blue. A voiced frame lifts a soft band above the ring.
  ring.setBrightness(MAX_BRIGHTNESS);
  for (int i = 0; i < LED_COUNT; i++) {
    int brightness = base;
    if (pitch > 0) {
      int distance = abs(i * unitsPerLED - (pitch - 1) * pitchArcLEDs);
      distance = min(distance, LED_COUNT * unitsPerLED - distance);
      int band = max(0, bandRadius - distance);
      const int bandLift = MAX_BRIGHTNESS - quietBrightness - baseLift;
      brightness += bandLift * level * band / (100 * bandRadius);
    }
    ring.setPixelColor(i, ring.Color(BLUE_R, BLUE_G, brightness * BLUE_B / MAX_BRIGHTNESS));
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
