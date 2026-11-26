#include "Synapse/Imu.hpp"

namespace synapse {
   // Pins
   constexpr PinName IMU_SDA  = P0_7;
   constexpr PinName IMU_SCL  = P0_27;
   constexpr PinName IMU_INT1 = P0_11;
   constexpr PinName IMU_PWR  = P1_8;

   // Identity
   constexpr uint8_t IMU_I2C_ADDR = 0x6A << 1;
   constexpr uint8_t WHO_AM_I_REG = 0x0F;
   constexpr uint8_t WHO_AM_I_VAL = 0x6A;

   // Control registers
   constexpr uint8_t CTRL1_XL = 0x10;
   constexpr uint8_t CTRL2_G  = 0x11;
   constexpr uint8_t CTRL3_C  = 0x12;

   constexpr uint8_t CTRL1_VAL = (0x3 << 4) | (0x3 << 2);   // ODR 52 Hz | ±8 g
   constexpr uint8_t CTRL2_VAL = (0x3 << 4) | (0x2 << 2);   // ODR 52 Hz | ±1000 dps
   constexpr uint8_t CTRL3_VAL = (1 << 6) | (1 << 2);       // BDU | IF_INC (0x44)

   // Interrupt routing
   constexpr uint8_t INT1_CTRL     = 0x0D;
   constexpr uint8_t INT1_CTRL_VAL = (1 << 3);              // INT1_FTH only

   // FIFO control
   constexpr uint8_t FIFO_CTRL1 = 0x06;
   constexpr uint8_t FIFO_CTRL2 = 0x07;
   constexpr uint8_t FIFO_CTRL3 = 0x08;
   constexpr uint8_t FIFO_CTRL5 = 0x0A;

   constexpr uint8_t FIFO_CTRL1_VAL = FIFO_THRESHOLD & 0xFF;          // FTH[7:0]
   constexpr uint8_t FIFO_CTRL2_VAL = (FIFO_THRESHOLD >> 8) & 0x07;   // FTH[10:8], rest 0
   constexpr uint8_t FIFO_CTRL3_VAL = (0x1 << 3) | 0x1;               // gyro + accel, no decimation
   constexpr uint8_t FIFO_CTRL5_VAL = (0x3 << 3) | 0x6;               // FIFO ODR 52 Hz | continuous
   constexpr uint8_t FIFO_BYPASS    = 0x00;

   // FIFO status / output
   constexpr uint8_t FIFO_STATUS1     = 0x3A;
   constexpr uint8_t FIFO_STATUS2     = 0x3B;
   constexpr uint8_t FIFO_STATUS3     = 0x3C;   
   constexpr uint8_t FIFO_DATA_OUT_L  = 0x3E;

   Imu::Imu() : i2c(IMU_SDA, IMU_SCL), int1(IMU_INT1, PullDown), power(IMU_PWR, 0) {

   }

   Imu& Imu::Get_Instance() {
      static Imu instance;
      return instance;
   }

   uint8_t Imu::Write_Reg(uint8_t reg, uint8_t val) {
      char data[2] = {(char)reg, (char)val};
      if (i2c.write(IMU_I2C_ADDR, data, 2) != 0) return IMU_ERR_WRITE;
      return IMU_OK;
   }

   uint8_t Imu::Read_Reg(uint8_t reg, uint8_t &val) {
      char data = reg;
      if (i2c.write(IMU_I2C_ADDR, &data, 1, true) != 0) return IMU_ERR_WRITE;
      if (i2c.read(IMU_I2C_ADDR, &data, 1) != 0) return IMU_ERR_READ;
      val = (uint8_t)data;
      return IMU_OK;
   }

   uint8_t Imu::Read_Burst(uint8_t start_reg, uint8_t *buf, size_t len){
      char reg = (char)start_reg;
      if (i2c.write(IMU_I2C_ADDR, &reg, 1, true) != 0) return IMU_ERR_WRITE;
      if (i2c.read(IMU_I2C_ADDR, (char *)buf, len) != 0) return IMU_ERR_READ;
      return IMU_OK;
   }

   
   uint8_t Imu::Fifo_Status(uint16_t &words, bool &overrun) {
      uint8_t buffer[2];

      if (Read_Burst(FIFO_STATUS1, buffer, 2) != 0) {
         return IMU_ERR_READ;
      }

      // Word count is 11 bits: low 8 bits in STATUS1, top 3 bits in STATUS2
      words = ((buffer[1] & 0x07) << 8) | buffer[0];  // DIFF_FIFO [10:0]
      overrun = (buffer[1] & (1 << 6)) != 0;          // Overrun

      return IMU_OK;
   }

   uint8_t Imu::Fifo_Align() {
      uint8_t buffer[2];

         // FIFO_STATUS3/4 hold the pattern: the position (0-5) of the next word in a sample
      if (Read_Burst(FIFO_STATUS3, buffer, 2) != 0) {
         return IMU_ERR_READ;
      }

      // Pattern is 10 bits: low 8 bits in STATUS3, top 2 bits in STATUS4
      uint16_t pattern = ((buffer[1] & 0x03) << 8) | buffer[0];

      // Words to throw away to reach the next sample start (if at pattern 2, will discard all to get to pattern 0)
      uint16_t to_discard = (IMU_WORDS_PER_SAMPLE - pattern) % IMU_WORDS_PER_SAMPLE;

      if (to_discard == 0) { return IMU_OK; }

      // Make sure the FIFO actually holds enough words to discard.
      uint16_t words = 0;
      bool overrun = false;
      if (Fifo_Status(words, overrun) != 0) {
         return IMU_ERR_READ;
      }
      if (words < to_discard) {
         return IMU_ERR_FIFO_NOT_READY;
      }
      
      // Each 2-byte read of FIFO_DATA_OUT pops one word off the FIFO
      uint8_t junk[2];
      for (uint16_t i = 0; i < to_discard; i++) {
         if (Read_Burst(FIFO_DATA_OUT_L, junk, 2) != 0) {
            return IMU_ERR_READ;
         }
      }

      return IMU_OK;
   }

   uint8_t Imu::Init() {
      power.write(0);
      ThisThread::sleep_for(10ms);
      power.write(1);
      ThisThread::sleep_for(100ms);

      i2c.frequency(400000);
      
      // Check address of sensor
      uint8_t whoami = 0;
      if (Read_Reg(WHO_AM_I_REG, whoami) != 0) { return IMU_ERR_NO_RESPONSE; }
      if (whoami != WHO_AM_I_VAL) { return IMU_ERR_BAD_ID; }

      const uint8_t config[][2] = {
         { FIFO_CTRL5, FIFO_BYPASS     },
         { CTRL3_C,    CTRL3_VAL       },
         { CTRL1_XL,   CTRL1_VAL       },
         { CTRL2_G,    CTRL2_VAL       },
         { FIFO_CTRL1, FIFO_CTRL1_VAL  },
         { FIFO_CTRL2, FIFO_CTRL2_VAL  },
         { FIFO_CTRL3, FIFO_CTRL3_VAL  },
         { INT1_CTRL,  INT1_CTRL_VAL   },
         { FIFO_CTRL5, FIFO_CTRL5_VAL  },
      };

      for (size_t i = 0; i < sizeof(config) / sizeof(config[0]); i++) {
         if (Write_Reg(config[i][0], config[i][1]) != 0) { return IMU_ERR_WRITE; }
      }

      return IMU_OK;
   }

   uint8_t Imu::Read_Fifo(Sample *buf, size_t max_samples, size_t &got) {
      uint16_t words = 0;
      bool overrun = false;
      got = 0;

      if (Fifo_Status(words, overrun) != 0) { return IMU_ERR_READ; }
      if (overrun) { 
         uint8_t err = Fifo_Align();
         if (err != 0) { return err; }

         if (Fifo_Status(words, overrun) != 0) { return IMU_ERR_READ; }
         overrun = true;
      }

      uint16_t samples = words / IMU_WORDS_PER_SAMPLE;
      if (samples > max_samples) samples = max_samples;

      uint8_t buffer[12];
      for (got = 0; got < samples; got++) {
         if (Read_Burst(FIFO_DATA_OUT_L, buffer, 12) != 0) { return IMU_ERR_READ; }

         Sample data;
         data.gx = (int16_t)((buffer[1]  << 8) | buffer[0]);
         data.gy = (int16_t)((buffer[3]  << 8) | buffer[2]);
         data.gz = (int16_t)((buffer[5]  << 8) | buffer[4]);
         data.ax = (int16_t)((buffer[7]  << 8) | buffer[6]);
         data.ay = (int16_t)((buffer[9]  << 8) | buffer[8]);
         data.az = (int16_t)((buffer[11] << 8) | buffer[10]);
         data.timestamp = 0;

         buf[got] = data;
      }

      return overrun ? IMU_ERR_FIFO_OVERRUN : IMU_OK;
   }

   void Imu::Attach_Data_Ready(Callback<void()> cb) {
      int1.rise(cb);
   }
}