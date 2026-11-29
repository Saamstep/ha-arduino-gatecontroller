#pragma once

// Copy this file to config.h (same folder) and fill in your values.
// config.h is git-ignored so your credentials never get committed.

// ---------------------------------------------------------------------------
// Network / MQTT settings — edit these for your setup
// ---------------------------------------------------------------------------

// MQTT broker (usually the Home Assistant host running the Mosquitto add-on)
#define BROKER_ADDR IPAddress(192, 168, 1, 10)
#define BROKER_PORT 1883

// Credentials of the MQTT user (set to nullptr for anonymous access)
#define MQTT_USERNAME "gate"
#define MQTT_PASSWORD "changeme"

// MAC address for the Ethernet Shield 2. If your shield has a sticker with a
// MAC, use that one. Otherwise any locally-unique value works. It also forms
// the Home Assistant device ID, so keep it stable once the device is set up.
static byte mac[] = {0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0x01};

// ---------------------------------------------------------------------------
// Output settings
// ---------------------------------------------------------------------------

// Relay module IN1 is on pin 5.
// Note: the on-board LED (pin 13) can't be used because the Ethernet shield
// uses pin 13 as the SPI clock.
#define OUTPUT_PIN 5

// Level that engages the output. This relay module is wired/jumpered as
// low-level trigger: LOW = relay on, HIGH = relay off. For a high-level
// trigger module, swap these two.
#define OUTPUT_ACTIVE LOW
#define OUTPUT_IDLE HIGH

// How long the output stays engaged per button press (milliseconds)
#define PULSE_MS 3000UL

// Button commands that arrive within this window after each MQTT (re)connect
// are ignored. Retained/stale messages are delivered right after subscribing,
// so this stops a reboot or reconnect from triggering the gate.
#define STARTUP_IGNORE_MS 3000UL
