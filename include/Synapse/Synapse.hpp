#ifndef SYNAPSE_SYNAPSE_HPP_
#define SYNAPSE_SYNAPSE_HPP_

#include "Synapse/Threads.hpp"

namespace synapse{
   enum InitStatus : uint8_t {
      INIT_OK          = 0,
      INIT_IMU_FAIL    = (1 << 0),
      INIT_THREAD_FAIL = (1 << 1)
   };

   uint8_t Init_Synapse();
}

#endif
