// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint> // uint8_t
#include "midi-input.h"

#define SYSEX_CHUNK_SIZE 4

MidiInput<SYSEX_CHUNK_SIZE> input;

#define FEED(...) do { \
    const uint8_t bytes[] = {__VA_ARGS__}; \
    input.parse(bytes, sizeof(bytes), 0); \
} while (0)
