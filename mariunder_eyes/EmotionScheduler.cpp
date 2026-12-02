/***************************************************
 * EmotionScheduler.cpp
 ****************************************************/

#include "EmotionScheduler.h"

// Define static member
EmotionScheduler* EmotionScheduler::_instance = nullptr;

// Mood lives in RTC memory: kept through deep sleep, reset when power is removed
RTC_DATA_ATTR int8_t EmotionScheduler::s_mood = 0;
