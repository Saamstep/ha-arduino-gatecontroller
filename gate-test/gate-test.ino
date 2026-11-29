
void setup() {
    pinMode(LED_BUILTIN, OUTPUT);
    pinMode(2, INPUT);

    digitalWrite(LED_BUILTIN, LOW);
    digitalWrite(2, LOW);
}

void loop() {
    delay(1000);
    activate();
    delay(1000);
    deactivate();
    delay(5000);
}

void activate() {
    digitalWrite(LED_BUILTIN, HIGH);
    digitalWrite(2, HIGH);
}

void deactivate() {
    digitalWrite(LED_BUILTIN, LOW);
    digitalWrite(2, LOW);
}