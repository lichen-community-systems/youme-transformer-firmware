// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint> // uint8_t, uint64_t
#include "output-pins.h"

struct LED {
    // Microseconds.
    static constexpr uint64_t BLINK_HALF_PERIOD = 250000;

    OutputPins pins = {};
    uint8_t pin = 0;
    bool isLit = false;
    bool isBlinking = false;

    void init(uint8_t ledPin, OutputPins outputPins) {
        pin = ledPin;
        pins = outputPins;
        isLit = false;
        isBlinking = false;
    }

    void start() {
        pins.configure(pin);
        pins.write(pin, false);
    }

    void on() {
        isBlinking = false;
        light(true);
    }

    void off() {
        isBlinking = false;
        light(false);
    }

    void blink() {
        isBlinking = true;
    }

    void tick(uint64_t now) {
        if (isBlinking) {
            light((now / BLINK_HALF_PERIOD) % 2 == 0);
        }
    }

    void light(bool lit) {
        if (lit != isLit) {
            isLit = lit;
            pins.write(pin, lit);
        }
    }
};
