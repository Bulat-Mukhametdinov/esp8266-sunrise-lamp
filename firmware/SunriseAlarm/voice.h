#pragma once

#include <Arduino.h>
#include <core_esp8266_i2s.h>
#include <pgmspace.h>
#include <math.h>
#include "pins.h"
#include "voice_data.h"

namespace voice_detail {

const int8_t IMA_INDEX_TABLE[16] PROGMEM = {
  -1, -1, -1, -1, 2, 4, 6, 8,
  -1, -1, -1, -1, 2, 4, 6, 8
};

const uint16_t IMA_STEP_TABLE[89] PROGMEM = {
  7, 8, 9, 10, 11, 12, 13, 14, 16, 17,
  19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
  50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
  130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
  337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
  876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
  2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
  5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
  15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};

inline void writeSilenceFrames(uint16_t frames) {
  for (uint16_t i = 0; i < frames; i++) {
    i2s_write_lr(0, 0);
    if ((i & 0x3F) == 0x3F) yield();
  }
}

inline int16_t scaleSample(int32_t sample, uint8_t volumePercent) {
  // Quadratic curve feels natural for bedside night-time listening
  float v = constrain(volumePercent, 1, 100) / 100.0f;
  float gain = v * v;
  int32_t scaled = (int32_t)(sample * gain);
  if (scaled > 32767) return 32767;
  if (scaled < -32768) return -32768;
  return (int16_t)scaled;
}

inline bool voiceBegin() {
  i2s_set_bits(16);
  if (!i2s_rxtx_begin(false, true)) {
    return false;
  }
  i2s_set_rate(VOICE_SAMPLE_RATE);
  digitalWrite(PIN_AMP_SD, HIGH);
  writeSilenceFrames(240); // ~15 ms wake-up silence to avoid DAC click
  return true;
}

inline void voiceEnd() {
  writeSilenceFrames(800); // ~50 ms flush before shutdown
  digitalWrite(PIN_AMP_SD, LOW);
  i2s_end();
  // Restore GPIO3 (RX) to UART0 RX so Serial CLI keeps working after speech
  pinMode(3, SPECIAL);
  while (Serial.available()) Serial.read();
}

inline void playClip(VoiceWord w, uint8_t volumePercent) {
  if (w >= VW_COUNT) return;
  VoiceClip clip;
  memcpy_P(&clip, &VOICE_CLIPS[w], sizeof(VoiceClip));

  int32_t predictor = 0;
  int8_t  stepIndex = 0;
  uint32_t sampleIdx = 0;

  for (uint16_t b = 0; b < clip.byteLen && sampleIdx < clip.sampleCount; b++) {
    uint8_t packed = pgm_read_byte(&clip.data[b]);
    for (uint8_t half = 0; half < 2 && sampleIdx < clip.sampleCount; half++) {
      uint8_t nibble = (half == 0) ? (packed & 0x0F) : ((packed >> 4) & 0x0F);
      uint16_t step = pgm_read_word(&IMA_STEP_TABLE[stepIndex]);
      int32_t vpdiff = step >> 3;
      if (nibble & 4) vpdiff += step;
      if (nibble & 2) vpdiff += step >> 1;
      if (nibble & 1) vpdiff += step >> 2;
      if (nibble & 8) predictor -= vpdiff;
      else            predictor += vpdiff;

      if (predictor > 32767) predictor = 32767;
      else if (predictor < -32768) predictor = -32768;

      stepIndex += (int8_t)pgm_read_byte(&IMA_INDEX_TABLE[nibble]);
      if (stepIndex < 0) stepIndex = 0;
      else if (stepIndex > 88) stepIndex = 88;

      int16_t out = scaleSample(predictor, volumePercent);
      i2s_write_lr(out, out);

      sampleIdx++;
      if ((sampleIdx & 0x3F) == 0) yield();
    }
  }
}

inline void playGapMs(uint16_t ms) {
  uint32_t frames = ((uint32_t)VOICE_SAMPLE_RATE * ms) / 1000UL;
  writeSilenceFrames((uint16_t)frames);
}

inline void playTone(float freqHz, uint16_t durationMs, uint8_t volumePercent) {
  uint32_t totalFrames = ((uint32_t)VOICE_SAMPLE_RATE * durationMs) / 1000UL;
  uint32_t fadeFrames = VOICE_SAMPLE_RATE / 100; // 10 ms fade
  float phaseStep = 2.0f * PI * freqHz / VOICE_SAMPLE_RATE;
  float phase = 0.0f;

  for (uint32_t i = 0; i < totalFrames; i++) {
    float env = 1.0f;
    if (i < fadeFrames) env = (float)i / fadeFrames;
    else if (i > totalFrames - fadeFrames) env = (float)(totalFrames - i) / fadeFrames;
    int32_t raw = (int32_t)(sinf(phase) * 14000.0f * env);
    int16_t out = scaleSample(raw, volumePercent);
    i2s_write_lr(out, out);
    phase += phaseStep;
    if (phase >= 2.0f * PI) phase -= 2.0f * PI;
    if ((i & 0x3F) == 0x3F) yield();
  }
}

inline VoiceWord numberWord1To19(uint8_t n) {
  return (VoiceWord)(VW_ONE + (n - 1));
}

inline VoiceWord tensWord(uint8_t tens) {
  switch (tens) {
    case 2: return VW_TWENTY;
    case 3: return VW_THIRTY;
    case 4: return VW_FORTY;
    case 5: return VW_FIFTY;
    default: return VW_TWENTY;
  }
}

inline uint8_t appendNumber(VoiceWord* seq, uint8_t idx, uint8_t n) {
  if (n == 0) {
    seq[idx++] = VW_ZERO;
  } else if (n <= 19) {
    seq[idx++] = numberWord1To19(n);
  } else {
    seq[idx++] = tensWord(n / 10);
    if (n % 10 != 0) {
      seq[idx++] = numberWord1To19(n % 10);
    }
  }
  return idx;
}

} // namespace voice_detail

inline void voiceInit() {
  pinMode(PIN_AMP_SD, OUTPUT);
  digitalWrite(PIN_AMP_SD, LOW);
}

inline void speakTime(uint8_t hour, uint8_t minute, uint8_t volumePercent, bool use24h) {
  hour %= 24;
  minute %= 60;

  VoiceWord seq[8];
  uint8_t count = 0;
  seq[count++] = VW_ITS;

  if (!use24h) {
    if (hour == 0 && minute == 0) {
      seq[count++] = VW_MIDNIGHT;
    } else if (hour == 12 && minute == 0) {
      seq[count++] = VW_NOON;
    } else {
      uint8_t h12 = hour % 12;
      if (h12 == 0) h12 = 12;
      seq[count++] = voice_detail::numberWord1To19(h12);

      if (minute == 0) {
        seq[count++] = VW_OCLOCK;
      } else if (minute < 10) {
        seq[count++] = VW_OH;
        seq[count++] = voice_detail::numberWord1To19(minute);
      } else {
        count = voice_detail::appendNumber(seq, count, minute);
      }
      seq[count++] = (hour < 12) ? VW_AM : VW_PM;
    }
  } else {
    if (hour == 0 && minute == 0) {
      seq[count++] = VW_MIDNIGHT;
    } else {
      count = voice_detail::appendNumber(seq, count, hour);
      if (minute == 0) {
        seq[count++] = VW_OCLOCK;
      } else if (minute < 10) {
        seq[count++] = VW_OH;
        seq[count++] = voice_detail::numberWord1To19(minute);
      } else {
        count = voice_detail::appendNumber(seq, count, minute);
      }
    }
  }

  if (!voice_detail::voiceBegin()) return;
  for (uint8_t i = 0; i < count; i++) {
    voice_detail::playClip(seq[i], volumePercent);
    if (i + 1 < count) voice_detail::playGapMs(65);
  }
  voice_detail::voiceEnd();
}

inline void speakClockError(uint8_t volumePercent) {
  if (!voice_detail::voiceBegin()) return;
  voice_detail::playTone(520.0f, 120, volumePercent);
  voice_detail::playGapMs(60);
  voice_detail::playTone(380.0f, 160, volumePercent);
  voice_detail::voiceEnd();
}
