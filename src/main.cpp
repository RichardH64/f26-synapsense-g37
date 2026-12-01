#include <Arduino.h>

#include "Synapse/Synapse.hpp"

using namespace synapse;

void setup() {
  #ifdef DEBUG
    Serial.begin(115200);
    while (!Serial) {}
  #endif
  
  uint8_t status = Init_Synapse();
  #ifdef DEBUG
    Serial.print("Init status: ");
    Serial.println(status);   // 0 = OK, 1 = IMU fail, 2 = thread fail
  #endif


  if (status != INIT_OK) {
    while (true) {
      ThisThread::sleep_for(1s);
    }
  }
}

void loop() {
  #ifdef DEBUG
    uint32_t prod, cons, ovr;
    Get_Thread_Stats(prod, cons, ovr);

    Serial.print("prod "); Serial.print(prod);
    Serial.print(" cons "); Serial.print(cons);
    Serial.print(" ovr "); Serial.println(ovr);
  #endif

  ThisThread::sleep_for(1s);
}