#include "Synapse/Threads.hpp"

#include "Synapse/Imu.hpp"


namespace synapse {
   #ifdef DEBUG
      static volatile uint32_t producer_wakeups = 0;
      static volatile uint32_t consumer_wakeups = 0;
   #endif

   // Constants
   constexpr uint32_t DATA_READY_FLAG     = 0x1;
   constexpr uint32_t WINDOW_READY_FLAG   = 0x2;
   constexpr size_t   IMU_BATCH_SIZE      = HOP_SIZE * 2;

   // Threads
   static Thread producer_thread(PRODUCER_PRIORITY, PRODUCER_STACK_SIZE, nullptr, "imu_producer");
   static Thread consumer_thread(CONSUMER_PRIORITY, CONSUMER_STACK_SIZE, nullptr, "imu_consumer");

   // Shared data 
   static Mutex      data_lock;
   static EventFlags thread_flags;
   static bool       sample_full;
   static uint16_t   sample_buffer_ind;
   static uint32_t   sample_count;
   static uint32_t   overrun_count;
   static Sample     sample_arr[SAMPLE_BUFFER_SIZE];

   // Classifier output shared with loop()
   static Mutex      decision_lock;
   static Decision   latest_decision;
   static bool       decision_fresh = false;
   static bool       alert_pending  = false;

   static void On_Imu_Data_Ready() {
      thread_flags.set(DATA_READY_FLAG);
   }

   static void Push_Sample(const Sample &s) {
      sample_arr[sample_buffer_ind] = s;
      sample_arr[sample_buffer_ind].timestamp = (uint32_t)(((uint64_t)sample_count * 1000) / IMU_ODR_HZ);
      sample_count++;

      sample_buffer_ind = (sample_buffer_ind + 1) & (SAMPLE_BUFFER_SIZE - 1);

      if (sample_buffer_ind == 0) {
         sample_full = true;                      // Just wrapped: ring is full
      }

      if (((sample_buffer_ind & (HOP_SIZE - 1)) == 0) && sample_full) {
         thread_flags.set(WINDOW_READY_FLAG);     // Just finished a hop
      }
   }

   // Thread bodies
   static void IMU_production_thread()  {
      static Sample batch[IMU_BATCH_SIZE];
      Imu &imu = Imu::Get_Instance();

      while (true) {
         thread_flags.wait_any(DATA_READY_FLAG);
         #ifdef DEBUG
            producer_wakeups++;
         #endif

         size_t got = 0;
         do  {
            uint8_t err = imu.Read_Fifo(batch, IMU_BATCH_SIZE, got);

            {
               ScopedLock<Mutex> lock(data_lock);
               for (size_t i = 0; i < got; i++) {
                  Push_Sample(batch[i]);
               }
            }

            if (err == IMU_ERR_FIFO_OVERRUN) {
               overrun_count++;
            } else if (err != IMU_OK) {
               break;                       // TODO: report sensor fault
            }
         } while (got == IMU_BATCH_SIZE);
      }
   }

   static void IMU_consumer_thread() {
      static Sample local_sample_arr[SAMPLE_BUFFER_SIZE];
      static Decision decision;
   
      while (true) {
         thread_flags.wait_any(WINDOW_READY_FLAG);
         #ifdef DEBUG
            consumer_wakeups++;
         #endif

         {
            ScopedLock<Mutex> lock(data_lock);

            size_t first = SAMPLE_BUFFER_SIZE - sample_buffer_ind;
            size_t second = sample_buffer_ind;

            memcpy(&local_sample_arr[0],     &sample_arr[sample_buffer_ind], first  * sizeof(sample_arr[0]));
            memcpy(&local_sample_arr[first], &sample_arr[0], second * sizeof(sample_arr[0]));
         }

         Classify_Window(local_sample_arr, decision);

         {
            ScopedLock<Mutex> lock(decision_lock);
            latest_decision = decision;
            decision_fresh  = true;
            if (decision.new_alert) alert_pending = true;   // never lose an alert
         }
      }
   }

   // Public
   uint8_t Init_Threads() {
      {
         ScopedLock<Mutex> lock(data_lock);
         thread_flags.clear();
         sample_full       = false;
         sample_buffer_ind = 0;
         sample_count      = 0;
         overrun_count     = 0;
         memset(sample_arr, 0, sizeof(sample_arr));
      }

      if (consumer_thread.start(IMU_consumer_thread) != osOK) {
         return THREAD_ERR_CONSUMER_START;
      }

      if (producer_thread.start(IMU_production_thread) != osOK) {
         return THREAD_ERR_PRODUCER_START;
      }

      Imu::Get_Instance().Attach_Data_Ready(On_Imu_Data_Ready);

      thread_flags.set(DATA_READY_FLAG);

      return THREAD_OK;
   }

   bool Take_Decision(Decision &out, bool &alert) {
      ScopedLock<Mutex> lock(decision_lock);
      if (!decision_fresh) return false;
      out   = latest_decision;
      alert = alert_pending;
      decision_fresh = false;
      alert_pending  = false;
      return true;
   }

   #ifdef DEBUG
      uint32_t Get_Producer_Wakeups() { return producer_wakeups; }
      uint32_t Get_Consumer_Wakeups() { return consumer_wakeups; }
      
      void Get_Thread_Stats(uint32_t &prod, uint32_t &cons, uint32_t &overruns) {
         prod     = producer_wakeups;
         cons     = consumer_wakeups;
         overruns = overrun_count;
      }
   #endif
}