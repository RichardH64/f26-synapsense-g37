#ifndef SYNAPSE_CLASSIFIER_HPP_
#define SYNAPSE_CLASSIFIER_HPP_

#include "Synapse/Types.hpp"

namespace synapse {
   // ---------------- Tuning knobs (set these from your calibration recordings) ----------------
   constexpr float ACC_RMS_TH_G    = 1.50f;   // min shaking strength (g)
   constexpr float GYRO_RMS_TH_DPS = 250.0f;  // min wrist twisting (deg/s)
   constexpr float BAND_RATIO_TH   = 0.50f;   // min share of movement energy inside the seizure band
   constexpr float BAND_LO_HZ      = 3.0f;    // seizure rhythm band (clonic jerks)
   constexpr float BAND_HI_HZ      = 8.0f;
   constexpr float TOTAL_LO_HZ     = 0.5f;    // "all movement" band used for the ratio
   constexpr float TOTAL_HI_HZ     = 15.0f;

   constexpr uint8_t  HISTORY_LEN      = 10;  // windows remembered (~12 s at 1.23 s per hop)
   constexpr uint8_t  CANDIDATE_HITS   = 3;   // positives in history -> candidate (LED blinks)
   constexpr uint8_t  CONFIRM_HITS     = 8;   // positives in history -> seizure alert
   constexpr uint8_t  RESET_NEGATIVES  = 4;   // negatives in a row -> back to idle
   constexpr uint16_t COOLDOWN_WINDOWS = 49;  // ~60 s before another alert can fire
   static_assert(HISTORY_LEN <= 16, "history is a 16-bit shift register");

   enum DetectorState : uint8_t {
      STATE_IDLE      = 0,
      STATE_CANDIDATE = 1,
      STATE_SEIZURE   = 2
   };

   struct Features {
      float acc_rms_g;      // accel strength, gravity removed
      float gyro_rms_dps;   // gyro strength
      float dom_freq_hz;    // strongest rhythm
      float band_ratio;     // 0..1, how much of the movement is in the seizure band
      bool  positive;       // this window alone looks seizure-like
   };

   struct Decision {
      Features      f;
      DetectorState state;
      uint8_t       hits;          // positives in the last HISTORY_LEN windows
      uint8_t       confidence;    // 0..100
      bool          new_alert;     // true only on the window that fires the alert
      uint32_t      timestamp_ms;  // time of the newest sample in the window
   };

   // window: SAMPLE_BUFFER_SIZE samples, oldest first
   void Classify_Window(const Sample *window, Decision &out);
}

#endif