
#include "AudioTools.h"
#include "BluetoothA2DPSink.h"

// ESP32 built-in DAC
AnalogAudioStream out;

// Bluetooth audio receiver
BluetoothA2DPSink a2dp_sink(out);

void setup() {
  Serial.begin(115200);

  // Start Bluetooth receiver
  a2dp_sink.start("CAPRI Speaker");

  Serial.println("CAPRI Bluetooth Speaker Ready!");
  Serial.println("Connect your phone to CAPRI Speaker");
}

void loop() {
  // Bluetooth audio runs automatically
}
