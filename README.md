# Gate Controller

Arduino UNO + Ethernet Shield 2 that shows up in Home Assistant as a **button** (not a cover). It uses the [arduino-home-assistant](https://github.com/dawidchyrzynski/arduino-home-assistant) library over MQTT.

When you press the button, the relay turns on for 3 seconds and then off again. The relay module is in low-level trigger mode, so pin 5 sits HIGH (off) and goes LOW (on) during the pulse. While a pulse is running, more presses are ignored.

## Phase 1: LED test (done)

> With the current active-LOW settings, wire a test LED the other way round: 5V → 220 Ω → LED anode, and LED cathode → pin 5. Then the LED lights while the relay would be on. The table below is the original active-HIGH wiring.

### Wiring

| From | To |
|---|---|
| UNO pin 5 | LED anode (long leg) |
| LED cathode | 220 Ω resistor, then GND |

Stack the Ethernet Shield 2 on the UNO and plug in the network cable.

> You can't use the on-board LED (pin 13): the Ethernet shield uses pin 13 as the SPI clock. The shield also uses pins 4, 10, 11, 12 and 13, so pin 5 is free.

### Home Assistant setup

1. Install the **Mosquitto broker** add-on (or use any MQTT broker you already have).
2. Create an MQTT user, for example a HA user named `gate`.
3. Add the **MQTT** integration (Settings → Devices & services). Discovery is on by default.

### Configure and flash

Your settings live in `gate-controller/config.h`. That file is git-ignored so your credentials never get committed. Create it from the template:

```bash
cp gate-controller/example.config.h gate-controller/config.h
```

Then edit `config.h`:

- `BROKER_ADDR`: the IP address of the broker
- `MQTT_USERNAME` / `MQTT_PASSWORD`: the MQTT user from the step above
- `mac`: use the MAC from the shield's sticker if it has one

Then run:

```bash
make deps
```

```bash
make compile upload
```

```bash
make monitor
```

To use a different port, run `make upload PORT=/dev/cu.usbmodemXXXX`.

In HA, a **Gate Controller** device appears with a **Click Gate** button and a **Log** sensor. Pressing the button switches the output on for 3 seconds.

The device has availability enabled. If the Arduino loses power or network, its entities show as *unavailable* in HA.

### Logs in Home Assistant

The board runs from a USB power brick with no serial monitor attached, so its log messages are also sent to Home Assistant. The **Log** sensor's state is the latest message. Open the sensor and look at its history (or the Logbook) to see past messages with timestamps:

| Message | Meaning |
|---|---|
| `Online after restart, IP x.x.x.x` | Board booted: power-up, reset, firmware update or watchdog reset |
| `Reconnected to MQTT, IP x.x.x.x` | MQTT dropped and came back without a reboot |
| `Gate button pressed: relay ON` / `Pulse done: relay OFF` | A normal press |
| `Press ignored: pulse already running` | Pressed again during the 3 s pulse |
| `Press ignored: stale command right after MQTT connect` | Startup guard dropped a replayed command (see Reboot safety) |

Messages from before the MQTT connection (DHCP errors, "Ethernet cable not connected") can't reach HA, so they only appear on serial (`make monitor`, 115200 baud). The sensor's history also shows gaps as *unavailable* while the board is offline.

## Phase 2: Relay

The relay connects to the same pin. The only setting that depends on the module is its trigger polarity, below.

| Relay module | UNO |
|---|---|
| VCC | 5V |
| GND | GND |
| IN1 | pin 5 |

- Leave the VCC–JD_VCC jumper on.
- This build is set up for the module in **low-level trigger** mode (`OUTPUT_ACTIVE LOW`, `OUTPUT_IDLE HIGH` in `config.h`). If you switch the module to high-level trigger, swap those two values.
- Wire the gate opener's push-button input to relay 1 **COM** and **NO**.

## Reboot safety

A power cut, reset or firmware upload must never move the gate. These are the ways that could happen, and how each is covered:

1. **Relay polarity and the reset window (hardware).** From reset until `setup()` runs (about 1 s while the bootloader waits during an upload), pin 5 isn't driven. The module is in low-level trigger mode, so an undriven input reads as *off*. The sketch then drives the pin HIGH (off) right away. Using the wrong polarity (`OUTPUT_IDLE LOW` on this module) is what made the relay cycle on every reset. **Don't add a pull-down resistor:** it would switch the relay on during reset. If you ever see a click during reset, add a 10 kΩ pull-*up* from pin 5 to 5V.
2. **Stale MQTT command (software).** The library treats *any* message on the button's command topic as a press. A retained message on `aha/<mac>/gate_trigger/cmd_t` would replay on every reconnect. The sketch now ignores presses for `STARTUP_IGNORE_MS` (3 s) after each MQTT connect.

3. **Frozen firmware (watchdog).** If `loop()` stops running for 8 seconds, the hardware watchdog resets the board. A reset releases pin 5, so a hang in the middle of a pulse can't hold the gate contact closed. The longest blocking calls are kept inside that window: DHCP renewal is capped at about 6 s in the sketch, and `make compile` sets the MQTT reply timeout to 4 s with `-DMQTT_SOCKET_TIMEOUT=4`. If you build in the Arduino IDE instead, that flag isn't applied. A broker that accepts the connection but never replies could then cause a reset. That's safe, it just restarts the board.

To tell which one you're seeing, reset the board and watch the **Log** sensor (or `make monitor`):

- If the relay clicks *before* `Online after restart` appears, it's the hardware one (#1).
- If you see `Press ignored: stale command right after MQTT connect`, a stale message was caught (#2). Find and clear it:

```bash
mosquitto_sub -h <broker-ip> -u gate -P <password> -t 'aha/#' -v --retained-only
```

```bash
mosquitto_pub -h <broker-ip> -u gate -P <password> -t 'aha/<mac>/gate_trigger/cmd_t' -r -n
```

## Files

- `gate-controller/`: main sketch (`config.h` holds all settings)
- `gate-test/`: original standalone blink test (`make compile PROJECT_NAME=gate-test`)
