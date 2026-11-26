#include "Synapse/Synapse.hpp"

#include "Synapse/Imu.hpp"

namespace synapse {
   uint8_t Init_Synapse() {
      uint8_t status = INIT_OK;

      if (Imu::Get_Instance().Init() != IMU_OK) {
         status |= INIT_IMU_FAIL;
      }

      // Threads only works if IMU works
      if (!(status & INIT_IMU_FAIL)) {
         if (Init_Threads() != THREAD_OK) {
            status |= INIT_THREAD_FAIL;
         }
      }

      return status;
   }
}