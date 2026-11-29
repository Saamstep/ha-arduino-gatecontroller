// Gate controller — Arduino UNO + Ethernet Shield 2 + relay module
// Exposes a single "Gate" button to Home Assistant over MQTT (auto-discovery).
// Pressing it drives OUTPUT_PIN to OUTPUT_ACTIVE for PULSE_MS, then back to idle.

#include <avr/wdt.h>
#include <SPI.h>
#include <Ethernet.h>
#include <ArduinoHA.h>
#include "config.h"

#define SD_CS_PIN 4   // SD card slot on the Ethernet shield; kept deselected

// DHCP timeouts (ms). Defaults are 60 s / 4 s; these are kept short so a
// blocking lease renewal inside Ethernet.maintain() finishes well within the
// 8 s watchdog window.
#define DHCP_TIMEOUT_MS          4000UL
#define DHCP_RESPONSE_TIMEOUT_MS 2000UL

// After a watchdog reset the AVR keeps the watchdog running at its shortest
// timeout, so it must be switched off before setup() — this runs during
// startup, before the Arduino core init. Optiboot (the Uno R3 bootloader)
// also does this, but this guards against other bootloaders.
void disableWatchdogEarly() __attribute__((naked, used, section(".init3")));
void disableWatchdogEarly() {
    MCUSR = 0;
    wdt_disable();
}

EthernetClient client;
HADevice device(mac, sizeof(mac));
HAMqtt mqtt(client, device);
HAButton gateButton("gate_trigger");

bool pulseActive = false;
unsigned long pulseStartedAt = 0;
unsigned long mqttConnectedAt = 0;

void setOutput(bool active) {
    digitalWrite(OUTPUT_PIN, active ? OUTPUT_ACTIVE : OUTPUT_IDLE);
}

void onGateButton(HAButton* sender) {
    // The library fires this for ANY message on the command topic (it doesn't
    // check the payload), including a retained one replayed on reconnect.
    if (millis() - mqttConnectedAt < STARTUP_IGNORE_MS) {
        Serial.println(F("Press ignored: received right after MQTT connect (stale/retained?)"));
        return;
    }
    if (pulseActive) {
        Serial.println(F("Press ignored: pulse already running"));
        return;
    }
    Serial.println(F("Gate button pressed: output ON"));
    pulseActive = true;
    pulseStartedAt = millis();
    setOutput(true);
}

void onMqttConnected() {
    mqttConnectedAt = millis();
    Serial.println(F("MQTT connected"));
}

void onMqttDisconnected() {
    Serial.println(F("MQTT disconnected"));
}

void setup() {
    // Output idle before anything else. Write the level first, then switch to
    // output, so the pin never drives the active level even for a moment.
    // With an active-LOW relay, writing HIGH first also enables the internal
    // pull-up, so the pin goes straight from floating to HIGH (relay off).
    // Between reset and this line the pin floats, which a low-trigger module
    // reads as off. Never add a pull-DOWN here: it would engage the relay.
    setOutput(false);
    pinMode(OUTPUT_PIN, OUTPUT);

    pinMode(SD_CS_PIN, OUTPUT);
    digitalWrite(SD_CS_PIN, HIGH);

    Serial.begin(115200);
    Serial.println(F("Gate controller starting"));

    // DHCP; retry until the network comes up. The watchdog isn't running yet,
    // which is fine: the output is idle and no press can arrive before MQTT.
    while (Ethernet.begin(mac, DHCP_TIMEOUT_MS, DHCP_RESPONSE_TIMEOUT_MS) == 0) {
        if (Ethernet.hardwareStatus() == EthernetNoHardware) {
            Serial.println(F("Ethernet shield not found"));
        } else if (Ethernet.linkStatus() == LinkOFF) {
            Serial.println(F("Ethernet cable not connected"));
        } else {
            Serial.println(F("DHCP failed"));
        }
        delay(5000);
    }
    Serial.print(F("IP: "));
    Serial.println(Ethernet.localIP());

    device.setName("Gate Controller");
    device.setManufacturer("DIY");
    device.setModel("Arduino UNO + Ethernet Shield 2");
    device.setSoftwareVersion("0.1.0");
    // Lets HA mark the button unavailable when the Arduino drops off
    device.enableSharedAvailability();
    device.enableLastWill();

    gateButton.setName("Gate");
    gateButton.setIcon("mdi:gate");
    gateButton.onCommand(onGateButton);

    mqtt.onConnected(onMqttConnected);
    mqtt.onDisconnected(onMqttDisconnected);
    mqtt.begin(BROKER_ADDR, BROKER_PORT, MQTT_USERNAME, MQTT_PASSWORD);

    // Watchdog: if loop() stops running for 8 s (firmware hang, stuck network
    // call), the board resets. A reset releases pin 5, so the relay turns off
    // instead of holding the gate contact closed.
    wdt_enable(WDTO_8S);
}

void loop() {
    wdt_reset();
    Ethernet.maintain();
    mqtt.loop();

    // Non-blocking pulse timer so MQTT keeps running during the 3 s pulse
    if (pulseActive && millis() - pulseStartedAt >= PULSE_MS) {
        setOutput(false);
        pulseActive = false;
        Serial.println(F("Pulse done: output OFF"));
    }
}
