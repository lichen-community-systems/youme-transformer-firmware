// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include "signaletic-midi-parser.h"
#include "midi-merger.h"

struct MidiSource {
    static constexpr size_t MAX_DESTINATIONS = 3;

    uint8_t id;
    MidiMerger* destinations[MAX_DESTINATIONS] = {};

    void writeMessage(sig_MidiMessage message) {
        for (MidiMerger* destination : destinations) {
            if (destination != nullptr) {
                destination->writeMessage(id, message.bytes, message.size);
            }
        }
    }

    void writeSysex(const uint8_t* sysexData, size_t size,
        sig_MidiSysexState state) {
        for (MidiMerger* destination : destinations) {
            if (destination == nullptr) {
                continue;
            }

            if (state == sig_MidiSysexState_IN_PROGRESS) {
                destination->writeSysexChunk(id, sysexData, size);
            } else {
                destination->endSysex(id, sysexData, size);
            }
        }
    }
};
