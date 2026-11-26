#ifndef SYNAPSE_TYPES_HPP_
#define SYNAPSE_TYPES_HPP_

#include "Synapse/Config.hpp"

namespace synapse{
   struct Sample{
      int16_t ax, ay, az; // Accelerometer Axis
      int16_t gx, gy, gz; // Gyroscope Axis
      uint32_t timestamp;  // Timestamp 
   };
}

#endif