#pragma once

#include <Arduino.h>
#include "pins.h"

enum EncoderButtonEvent : uint8_t {
  ENC_BTN_NONE = 0,
  ENC_BTN_SHORT,
  ENC_BTN_LONG,
};

namespace detail {
volatile int8_t  encSubSteps = 0;
volatile int16_t encDetents  = 0;
volatile uint8_t encPrevAB   = 0;

// Standard Gray-code quadrature transition table (in RAM so ISR never touches flash)
const int8_t QEM_TABLE[16] = {
   0, -1,  1,  0,
   1,  0,  0, -1,
  -1,  0,  0,  1,
   0,  1, -1,  0
};

inline void IRAM_ATTR onEncoderEdge() {
  uint8_t ab = ((uint8_t)digitalRead(PIN_ENC_CLK) << 1) | (uint8_t)digitalRead(PIN_ENC_DT);
  uint8_t idx = (encPrevAB << 2) | ab;
  encPrevAB = ab;
  int8_t delta = QEM_TABLE[idx];
  if (delta == 0) return;
#if ENC_INVERT_DIR
  delta = -delta;
#endif
  encSubSteps += delta;
  if (encSubSteps >= 4) {
    encDetents++;
    encSubSteps = 0;
  } else if (encSubSteps <= -4) {
    encDetents--;
    encSubSteps = 0;
  }
}

bool     btnRawLast       = HIGH;
bool     btnStableState   = HIGH;
bool     btnLongFired     = false;
uint32_t btnDebounceMs    = 0;
uint32_t btnPressedAtMs   = 0;

constexpr uint32_t BTN_DEBOUNCE_MS   = 35;
constexpr uint32_t BTN_LONG_PRESS_MS = 600;
} // namespace detail

inline void encoderInit() {
  pinMode(PIN_ENC_CLK, INPUT_PULLUP);
  pinMode(PIN_ENC_DT, INPUT_PULLUP);
  pinMode(PIN_ENC_SW, INPUT_PULLUP);

  detail::encPrevAB = ((uint8_t)digitalRead(PIN_ENC_CLK) << 1) | (uint8_t)digitalRead(PIN_ENC_DT);
  detail::btnRawLast = digitalRead(PIN_ENC_SW);
  detail::btnStableState = detail::btnRawLast;

  attachInterrupt(digitalPinToInterrupt(PIN_ENC_CLK), detail::onEncoderEdge, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_DT), detail::onEncoderEdge, CHANGE);
}

inline int16_t encoderReadDetents() {
  noInterrupts();
  int16_t d = detail::encDetents;
  detail::encDetents = 0;
  interrupts();
  return d;
}

inline EncoderButtonEvent encoderPollButton(uint32_t nowMs) {
  bool raw = digitalRead(PIN_ENC_SW);
  if (raw != detail::btnRawLast) {
    detail::btnRawLast = raw;
    detail::btnDebounceMs = nowMs;
  }

  if ((nowMs - detail::btnDebounceMs) >= detail::BTN_DEBOUNCE_MS && raw != detail::btnStableState) {
    detail::btnStableState = raw;
    if (raw == LOW) {
      detail::btnPressedAtMs = nowMs;
      detail::btnLongFired = false;
    } else {
      if (!detail::btnLongFired) {
        return ENC_BTN_SHORT;
      }
    }
  }

  if (detail::btnStableState == LOW && !detail::btnLongFired &&
      (nowMs - detail::btnPressedAtMs) >= detail::BTN_LONG_PRESS_MS) {
    detail::btnLongFired = true;
    return ENC_BTN_LONG;
  }

  return ENC_BTN_NONE;
}
