#include <Arduino.h>
#include "AudioTools.h"
#include "BluetoothA2DPSink.h"

// ESP32 built-in DAC (GPIO 25 & 26)
AnalogAudioStream out;

// Bluetooth audio receiver
BluetoothA2DPSink a2dp_sink(out);

void setup() {
  Serial.begin(115200);

  // Start the built-in DAC on GPIO 25 and 26
  auto cfg = out.defaultConfig(TX_MODE);
  out.begin(cfg);

  // Start Bluetooth receiver
  a2dp_sink.start("CAPRI Speaker");

  Serial.println("CAPRI Bluetooth Speaker Ready!");
}

void loop() {
  delay(1000);
}

