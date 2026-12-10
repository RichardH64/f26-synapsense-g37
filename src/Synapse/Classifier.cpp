#include "Synapse/Classifier.hpp"

#include <math.h>

namespace synapse {
   // Sensor scales (must match Imu.cpp: accel +-8 g, gyro +-1000 dps)
   constexpr float ACC_G_PER_LSB    = 0.000244f;
   constexpr float GYRO_DPS_PER_LSB = 0.035f;
   constexpr float K_TWO_PI         = 6.28318530718f;

   constexpr int   WIN_N  = SAMPLE_BUFFER_SIZE;
   constexpr float BIN_HZ = (float)IMU_ODR_HZ / (float)WIN_N;   // 52 / 256 = 0.203 Hz per bin

   constexpr int Hz_To_Bin(float hz) { return (int)(hz / BIN_HZ + 0.5f); }

   constexpr int K_TOTAL_LO = Hz_To_Bin(TOTAL_LO_HZ);
   constexpr int K_TOTAL_HI = Hz_To_Bin(TOTAL_HI_HZ);
   constexpr int K_BAND_LO  = Hz_To_Bin(BAND_LO_HZ);
   constexpr int K_BAND_HI  = Hz_To_Bin(BAND_HI_HZ);
   constexpr int NUM_BINS   = K_TOTAL_HI - K_TOTAL_LO + 1;
   static_assert(K_TOTAL_HI < WIN_N / 2, "analysis band must be below Nyquist (ODR / 2)");

   // Static so they live in RAM, not on the consumer thread's 4 KB stack
   static float hann[WIN_N];
   static float goertzel_coef[NUM_BINS];
   static float axis_buf[WIN_N];
   static float spectrum[NUM_BINS];
   static bool  tables_ready = false;

   // Detector memory carried between windows
   static uint16_t      history    = 0;
   static uint8_t       neg_streak = 0;
   static uint16_t      cooldown   = 0;
   static DetectorState state      = STATE_IDLE;

   static void Build_Tables() {
      for (int n = 0; n < WIN_N; n++) {
         hann[n] = 0.5f - 0.5f * cosf(K_TWO_PI * n / (WIN_N - 1));
      }
      for (int i = 0; i < NUM_BINS; i++) {
         goertzel_coef[i] = 2.0f * cosf(K_TWO_PI * (K_TOTAL_LO + i) / WIN_N);
      }
      tables_ready = true;
   }

   static inline int16_t Axis(const Sample &s, int a) {
      switch (a) {
         case 0:  return s.ax;
         case 1:  return s.ay;
         case 2:  return s.az;
         case 3:  return s.gx;
         case 4:  return s.gy;
         default: return s.gz;
      }
   }

   // Copies one axis into axis_buf with its mean removed (removes gravity / gyro bias).
   // Returns the variance in raw counts^2.
   static float Detrend_Axis(const Sample *w, int a) {
      float mean = 0;
      for (int n = 0; n < WIN_N; n++) mean += Axis(w[n], a);
      mean /= WIN_N;

      float var = 0;
      for (int n = 0; n < WIN_N; n++) {
         float v = Axis(w[n], a) - mean;
         axis_buf[n] = v;
         var += v * v;
      }
      return var / WIN_N;
   }

   // Power of one DFT bin without computing a full FFT
   static float Goertzel_Power(const float *x, float coef) {
      float s1 = 0, s2 = 0;
      for (int n = 0; n < WIN_N; n++) {
         float s0 = x[n] + coef * s1 - s2;
         s2 = s1;
         s1 = s0;
      }
      return s1 * s1 + s2 * s2 - coef * s1 * s2;
   }

   static void Extract_Features(const Sample *w, Features &f) {
      float acc_var = 0, gyro_var = 0;
      for (int i = 0; i < NUM_BINS; i++) spectrum[i] = 0;

      // Accelerometer: strength + rhythm. Spectra of the 3 axes are ADDED
      // (not the magnitude, which would double the frequency).
      for (int a = 0; a < 3; a++) {
         acc_var += Detrend_Axis(w, a);
         for (int n = 0; n < WIN_N; n++) axis_buf[n] *= hann[n];
         for (int i = 0; i < NUM_BINS; i++) spectrum[i] += Goertzel_Power(axis_buf, goertzel_coef[i]);
      }

      // Gyroscope: strength only
      for (int a = 3; a < 6; a++) {
         gyro_var += Detrend_Axis(w, a);
      }

      f.acc_rms_g    = sqrtf(acc_var)  * ACC_G_PER_LSB;
      f.gyro_rms_dps = sqrtf(gyro_var) * GYRO_DPS_PER_LSB;

      float total = 0, band = 0, peak = 0;
      int peak_i = 0;
      for (int i = 0; i < NUM_BINS; i++) {
         int k = K_TOTAL_LO + i;
         total += spectrum[i];
         if (k >= K_BAND_LO && k <= K_BAND_HI) band += spectrum[i];
         if (spectrum[i] > peak) { peak = spectrum[i]; peak_i = i; }
      }
      f.band_ratio  = (total > 0) ? band / total : 0;
      f.dom_freq_hz = (K_TOTAL_LO + peak_i) * BIN_HZ;

      f.positive = f.acc_rms_g    >= ACC_RMS_TH_G    &&
                   f.gyro_rms_dps >= GYRO_RMS_TH_DPS &&
                   f.band_ratio   >= BAND_RATIO_TH   &&
                   f.dom_freq_hz  >= BAND_LO_HZ      &&
                   f.dom_freq_hz  <= BAND_HI_HZ;
   }

   static uint8_t Count_Bits(uint16_t v) {
      uint8_t c = 0;
      while (v) { c += v & 1; v >>= 1; }
      return c;
   }

   void Classify_Window(const Sample *w, Decision &out) {
      if (!tables_ready) Build_Tables();

      Extract_Features(w, out.f);

      // Remember the last HISTORY_LEN results as bits: newest in bit 0
      constexpr uint16_t MASK = (uint16_t)((1u << HISTORY_LEN) - 1);
      history = (uint16_t)(((history << 1) | (out.f.positive ? 1 : 0)) & MASK);
      uint8_t hits = Count_Bits(history);

      if (out.f.positive)    neg_streak = 0;
      else if (neg_streak < 255) neg_streak++;
      if (cooldown > 0) cooldown--;

      out.new_alert = false;
      switch (state) {
         case STATE_IDLE:
            if (out.f.positive && hits >= CANDIDATE_HITS) state = STATE_CANDIDATE;
            break;

         case STATE_CANDIDATE:
            if (hits >= CONFIRM_HITS) {
               state = STATE_SEIZURE;
               if (cooldown == 0) {             // one alert per event
                  out.new_alert = true;
                  cooldown = COOLDOWN_WINDOWS;
               }
            } else if (neg_streak >= RESET_NEGATIVES) {
               state = STATE_IDLE;
            }
            break;

         case STATE_SEIZURE:
            if (neg_streak >= RESET_NEGATIVES) state = STATE_IDLE;   // hysteresis
            break;
      }

      out.state        = state;
      out.hits         = hits;
      out.confidence   = (uint8_t)((hits * 100) / HISTORY_LEN);
      out.timestamp_ms = w[WIN_N - 1].timestamp;
   }
}