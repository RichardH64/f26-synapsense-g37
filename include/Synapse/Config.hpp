#ifndef SYNAPSE_CONFIG_HPP_
#define SYNAPSE_CONFIG_HPP_

#include <mbed.h>
#include <chrono>

//#define DEBUG

namespace synapse {
   using mbed::I2C;
   using mbed::InterruptIn;
   using mbed::DigitalOut;
   using mbed::Callback;
   using mbed::ScopedLock;
   using rtos::Thread;
   using rtos::Mutex;
   using rtos::EventFlags;
   namespace ThisThread = rtos::ThisThread;
   using namespace std::chrono_literals;

   // Ring buffer / windowing
   constexpr uint16_t SAMPLE_BUFFER_SIZE = 256;
   constexpr uint16_t HOP_SIZE           = 64;

   static_assert((SAMPLE_BUFFER_SIZE & (SAMPLE_BUFFER_SIZE - 1)) == 0, "buffer size must be a power of 2");
   static_assert((HOP_SIZE & (HOP_SIZE - 1)) == 0, "hop size must be a power of 2");
   static_assert(HOP_SIZE <= SAMPLE_BUFFER_SIZE, "hop must fit in buffer");

   // Inertial Measurement Unit
   constexpr uint32_t IMU_ODR_HZ = 52;
   constexpr uint16_t IMU_WORDS_PER_SAMPLE = 6; // 3 accel + 3 gyro 
   constexpr uint16_t FIFO_THRESHOLD = HOP_SIZE * IMU_WORDS_PER_SAMPLE; 
   static_assert(FIFO_THRESHOLD <= 2047, "FTH is an 11-bit field");

   // Threads
   constexpr osPriority PRODUCER_PRIORITY   = osPriorityAboveNormal;
   constexpr osPriority CONSUMER_PRIORITY   = osPriorityNormal;
   constexpr uint32_t   PRODUCER_STACK_SIZE = 2048;
   constexpr uint32_t   CONSUMER_STACK_SIZE = 4096;
}

#endif