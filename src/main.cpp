#include <Arduino.h>

#include "Synapse/Synapse.hpp"

using namespace synapse;

void setup() {
  uint8_t status = Init_Synapse();

  if (status != INIT_OK) {
    while (true) {
      ThisThread::sleep_for(1s);
    }
  }
}

void loop() {
  ThisThread::sleep_for(1s);
}