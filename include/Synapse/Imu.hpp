#ifndef SYNAPSE_IMU_HPP_
#define SYNAPSE_IMU_HPP_

#include "Synapse/Types.hpp"

namespace synapse {
   enum IMU_STATUS : uint8_t {
      IMU_OK                  = 0,
      IMU_ERR_NO_RESPONSE     = (1 << 0),
      IMU_ERR_BAD_ID          = (1 << 1),
      IMU_ERR_WRITE           = (1 << 2),
      IMU_ERR_READ            = (1 << 3),
      IMU_ERR_FIFO_NOT_READY  = (1 << 4),
      IMU_ERR_FIFO_OVERRUN    = (1 << 5)
   };

   class Imu {
   private:
      Imu();

      uint8_t Write_Reg(uint8_t reg, uint8_t val);
      uint8_t Read_Reg(uint8_t reg, uint8_t &val);
      uint8_t Read_Burst(uint8_t start_reg, uint8_t *buf, size_t len);

      uint8_t Fifo_Status(uint16_t &words, bool &overrun);
      uint8_t Fifo_Align();

      I2C i2c;
      InterruptIn int1;
      DigitalOut power;
   public:
      Imu(const Imu&) = delete;
      Imu& operator=(const Imu&) = delete;
      static Imu& Get_Instance();

      uint8_t Init();
      uint8_t Read_Fifo(Sample *buf, size_t max_samples, size_t &got);

      void Attach_Data_Ready(Callback<void()> cb);
   };
}

#endif