#ifndef SYNAPSE_THREADS_HPP_
#define SYNAPSE_THREADS_HPP_

#include "Synapse/Types.hpp"
#include "Synapse/Classifier.hpp" 
#include <mbed.h>

namespace synapse {   
   enum THREAD_STATUS : uint8_t {
      THREAD_OK                 = 0,
      THREAD_ERR_CONSUMER_START = (1 << 0),
      THREAD_ERR_PRODUCER_START = (1 << 1)
   };

   uint8_t Init_Threads();
   // uint8_t Pause_Threads();
   // uint8_t Resume_Threads();

   // Called from loop(): returns true if a new window was classified since the last call.
   // alert is true if that window (or one before it) fired a seizure alert.
   bool Take_Decision(Decision &out, bool &alert);

   #ifdef DEBUG
      uint32_t Get_Producer_Wakeups();
      uint32_t Get_Consumer_Wakeups();
         void Get_Thread_Stats(uint32_t &prod, uint32_t &cons, uint32_t &overruns);
   #endif
}

#endif
