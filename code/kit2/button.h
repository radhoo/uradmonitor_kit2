/**
 *  File:           button.h
 *  Version:        1.3
 *  Date:           Sep 06, 2026 (rev 3: replaced the boot-grace time window with a deterministic check — swallow the first release only if the button was already held down at begin(), no matter how long that hold then lasts)
 *  License:        Apache License 2.0
 *  Copyright:
 *    (C) 2009 - 2014 Radu Motisan, radu.motisan@gmail.com
 *    (C) 2014 - 2026 MAGNASCI SRL, www.magnasci.com
 *
 *  Description:    Small reusable short/long-press detector for one
 *                  active-low front-panel push button (idle = HIGH,
 *                  pressed = LOW — the electrical convention used by
 *                  both buttons on the uRADMonitor KIT2). Centralizes
 *                  the falling-edge/rising-edge timing that used to be
 *                  duplicated inline in uradmonitor::loop() for each
 *                  button, so both buttons can support long-press
 *                  detection without copy-pasting the bookkeeping.
 *                  Part of the uRADMonitor KIT2 open source project.
 *
 *  www.uradmonitor.com
 *
 *  Licensed under the Apache License, Version 2.0 (the "License");
 *  you may not use this file except in compliance with the License.
 *  You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 *  Unless required by applicable law or agreed to in writing, software
 *  distributed under the License is distributed on an "AS IS" BASIS,
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or
 *  implied. See the License for the specific language governing
 *  permissions and limitations under the License.
 *
 *  uRADMonitor® is a registered trademark of Magnasci SRL.
 */

#pragma once

#include <Arduino.h>

class Button {
public:
  enum class Event : uint8_t { NONE, SHORT_PRESS, LONG_PRESS };

  /**
   * begin
   * One-time setup, call from init()/setup(). `longPressMs` is the hold
   * duration that counts as "long". `ignoreFirstRelease` should only be
   * set for a button that is also a physical power/latch switch: on the
   * uRADMonitor KIT2, button2 both engages the hardware soft-latch that
   * powers the board on *and* is read here as a plain GPIO for menu
   * navigation.
   *
   * Whether to swallow the first release is decided right here, once,
   * from the pin's actual level at this exact moment — not from a
   * guessed time budget. If the pin reads LOW (pressed) as begin() runs,
   * that is unambiguous proof a power-on hold is already in progress:
   * this object never saw that press's falling edge (it started before
   * firmware was even running), so it cannot know how long it's already
   * been held, and the release that eventually ends it is guaranteed to
   * be the tail of that power-on gesture, not a menu/shutdown request —
   * whether that takes 2 seconds or 20. That single release is swallowed
   * unconditionally, with no held-duration math applied to it at all.
   * If the pin instead reads HIGH (idle) as begin() runs — e.g. the
   * board is powered over USB and nobody is holding this button — there
   * is no boot-hold in progress, nothing ambiguous to swallow, and the
   * very first later press is timed normally like any other.
   *
   * An earlier revision tried to approximate this with a fixed
   * "boot grace window" (swallow the first release only if it happened
   * within N seconds of startup) instead of checking the pin state
   * directly. That failed whenever the real power-on hold + boot
   * sequence (WiFi bring-up included) ran long: the swallow window
   * expired before the user let go, so their power-on release landed as
   * an ordinary, very-long "press" and could misfire a long-press
   * action immediately after boot. Reading the pin at begin() removes
   * the guesswork: there is no window to outrun.
   */
  void begin(uint8_t pin, uint32_t longPressMs, bool ignoreFirstRelease = false) {
    m_pin = pin;
    m_longPressMs = longPressMs;
    pinMode(m_pin, INPUT);
    // Read the real starting level instead of assuming HIGH (idle).
    // Assuming wrong here would make the very first poll() see a
    // phantom edge that was never a real press, offsetting every
    // press/release pairing that follows it.
    m_last = digitalRead(m_pin);
    m_swallowNextRelease = ignoreFirstRelease && (m_last == LOW);
  }

  /**
   * poll
   * Call once per loop() iteration. Returns SHORT_PRESS or LONG_PRESS
   * exactly once per physical press, on release (comparing how long it
   * was held against longPressMs); NONE the rest of the time, including
   * for the swallowed power-on release described above.
   */
  Event poll() {
    bool state = digitalRead(m_pin);
    Event ev = Event::NONE;

    if (m_last == HIGH && state == LOW) {
      // falling edge: press started
      m_pressStartMs = millis();
    } else if (m_last == LOW && state == HIGH) {
      // rising edge: released
      if (m_swallowNextRelease) {
        m_swallowNextRelease = false; // tail of the power-on hold — see begin()'s comment
      } else {
        uint32_t heldMs = millis() - m_pressStartMs;
        // A hold longer than any sane deliberate button press (tens of
        // seconds) means m_pressStartMs was never set by a real press
        // for this release — e.g. begin() ran while the pin was already
        // held down for some external reason and this wasn't the
        // swallowed release either. Treat it as a bad reading rather
        // than a long press, instead of shutting something down on a
        // bogus multi-second "hold".
        if (heldMs <= 30000UL)
          ev = (heldMs >= m_longPressMs) ? Event::LONG_PRESS : Event::SHORT_PRESS;
      }
    }

    m_last = state;
    return ev;
  }

  bool isPressed() const { return m_last == LOW; }

private:
  uint8_t   m_pin = 0;
  uint32_t  m_longPressMs = 0;
  bool      m_swallowNextRelease = false;
  bool      m_last = HIGH;
  uint32_t  m_pressStartMs = 0;
};