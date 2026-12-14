#include <Arduino.h>

void setup() {
  pinMode(25, OUTPUT);
}

void loop() {
  digitalWrite(25, HIGH);
  delayMicroseconds(1000);
  digitalWrite(25, LOW);
  delayMicroseconds(1000);
}

