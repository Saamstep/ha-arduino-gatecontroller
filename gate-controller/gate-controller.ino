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
HASensor logSensor("gate_log");   // mirrors log messages into Home Assistant

bool pulseActive = false;
unsigned long pulseStartedAt = 0;
unsigned long mqttConnectedAt = 0;
uint8_t mqttConnectCount = 0;

#define LOG_MAX_LEN 64

// Log to serial and, when connected, to the "Log" sensor in Home Assistant.
// Messages from before the MQTT connection (boot, DHCP errors) only reach
// serial; the first message HA sees after a boot is "Online after restart".
void logMsg(const char* msg) {
    Serial.println(msg);
    if (mqtt.isConnected()) {
        logSensor.setValue(msg);
    }
}

void logMsg(const __FlashStringHelper* msg) {
    char buf[LOG_MAX_LEN];
    strncpy_P(buf, (const char*)msg, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    logMsg(buf);
}

void setOutput(bool active) {
    digitalWrite(OUTPUT_PIN, active ? OUTPUT_ACTIVE : OUTPUT_IDLE);
}

void onGateButton(HAButton* sender) {
    // The library fires this for ANY message on the command topic (it doesn't
    // check the payload), including a retained one replayed on reconnect.
    if (millis() - mqttConnectedAt < STARTUP_IGNORE_MS) {
        logMsg(F("Press ignored: stale command right after MQTT connect"));
        return;
    }
    if (pulseActive) {
        logMsg(F("Press ignored: pulse already running"));
        return;
    }
    logMsg(F("Gate button pressed: relay ON"));
    pulseActive = true;
    pulseStartedAt = millis();
    setOutput(true);
}

void onMqttConnected() {
    mqttConnectedAt = millis();
    if (mqttConnectCount < 255) mqttConnectCount++;

    // Built by hand: snprintf would cost ~2 KB of flash on the UNO
    char buf[LOG_MAX_LEN];
    strcpy_P(buf, mqttConnectCount == 1
                      ? PSTR("Online after restart, IP ")
                      : PSTR("Reconnected to MQTT, IP "));
    IPAddress ip = Ethernet.localIP();
    for (uint8_t i = 0; i < 4; i++) {
        if (i) strcat(buf, ".");
        utoa(ip[i], buf + strlen(buf), 10);
    }
    logMsg(buf);
}

void onMqttDisconnected() {
    // Can't reach HA while disconnected; the next "Reconnected" entry shows it.
    logMsg(F("MQTT disconnected"));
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
    device.setSoftwareVersion("1.2.0");
    // Lets HA mark the button unavailable when the Arduino drops off
    device.enableSharedAvailability();
    device.enableLastWill();

    gateButton.setName("Click Gate");
    gateButton.setIcon("mdi:gate");
    gateButton.onCommand(onGateButton);

    logSensor.setName("Log");
    logSensor.setIcon("mdi:text-box-outline");
    // Record every message in HA history, even if it repeats the previous one
    logSensor.setForceUpdate(true);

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
        logMsg(F("Pulse done: relay OFF"));
    }
}
