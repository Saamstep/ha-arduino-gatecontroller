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

# Build and upload
all: compile upload

deps:
	$(ARDUINO_CLI) lib install "home-assistant-integration" "Ethernet"

compile:
	$(ARDUINO_CLI) compile --fqbn $(BOARD) $(PROJECT_NAME)

upload:
	$(ARDUINO_CLI) upload -p $(PORT) --fqbn $(BOARD) $(PROJECT_NAME)

monitor:
	$(ARDUINO_CLI) monitor -p $(PORT) -c baudrate=$(BAUD)

clean:
	rm -rf $(BUILD_DIR)

.PHONY: all deps compile upload monitor clean
