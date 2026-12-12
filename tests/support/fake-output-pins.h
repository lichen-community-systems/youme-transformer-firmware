// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint> // uint8_t
#include <cstring> // size_t
#include <unity.h>
#include "output-pins.h"
#include "utils/callback.hpp"

struct FakeOutputPins {
    static constexpr size_t NUM_PINS = 32;

    bool isConfigured[NUM_PINS] = {};
    bool isHigh[NUM_PINS] = {};
    size_t numWrites[NUM_PINS] = {};

    void configure(uint8_t pin) {
        TEST_ASSERT_LESS_THAN_size_t(NUM_PINS, pin);

        isConfigured[pin] = true;
    }

    void write(uint8_t pin, bool high) {
        TEST_ASSERT_LESS_THAN_size_t(NUM_PINS, pin);

        isHigh[pin] = high;
        numWrites[pin]++;
    }

    OutputPins pins() {
        return OutputPins{utils::bind<&FakeOutputPins::configure>(this),
            utils::bind<&FakeOutputPins::write>(this)};
    }
};
