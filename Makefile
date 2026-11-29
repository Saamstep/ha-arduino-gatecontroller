# Arduino Makefile

# Project settings (override with: make PROJECT_NAME=gate-test)
PROJECT_NAME ?= gate-controller
BUILD_DIR = build

# Arduino settings
BOARD = arduino:avr:uno
PORT ?= /dev/cu.usbmodem212501
BAUD = 115200

# Arduino CLI commands
ARDUINO_CLI = arduino-cli

# PubSubClient waits up to 15 s for broker replies by default, longer than the
# 8 s watchdog. 4 s keeps every blocking MQTT call inside the watchdog window.
BUILD_FLAGS = --build-property "compiler.cpp.extra_flags=-DMQTT_SOCKET_TIMEOUT=4"

# Build and upload
all: compile upload

deps:
	$(ARDUINO_CLI) lib install "home-assistant-integration" "Ethernet"

compile:
	$(ARDUINO_CLI) compile --fqbn $(BOARD) $(BUILD_FLAGS) $(PROJECT_NAME)

upload:
	$(ARDUINO_CLI) upload -p $(PORT) --fqbn $(BOARD) $(PROJECT_NAME)

monitor:
	$(ARDUINO_CLI) monitor -p $(PORT) -c baudrate=$(BAUD)

clean:
	rm -rf $(BUILD_DIR)

.PHONY: all deps compile upload monitor clean
