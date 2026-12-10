// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include "signaletic-midi-parser.h"
#include "midi-merger.h"
#include "utils/callback.hpp"

struct MidiSource {
    static constexpr size_t MAX_DESTINATIONS = 3;

    uint8_t id;
    MidiMerger* destinations[MAX_DESTINATIONS] = {};
    utils::Callback<void(const uint8_t* message, size_t size)> onMessage = {};

    static constexpr size_t queueSpaceNeededToParse(size_t numInputBytes,
        size_t sysexChunkSize) {
        // An input byte can complete a two-byte message, such as a Program Change with running status.
        size_t spacePerInputByte = MidiMerger::ENTRY_HEADER_SIZE + 2;
        // The input can complete a SysEx chunk that started with earlier input and then end the SysEx message with an End of Exclusive appended by the merger.
        size_t sysexSpace = 2 * MidiMerger::ENTRY_HEADER_SIZE + sysexChunkSize + 1;
        return numInputBytes * spacePerInputByte + sysexSpace;
    }

    bool hasRoomToParse(size_t numInputBytes, size_t sysexChunkSize) const {
        size_t queueSpace = queueSpaceNeededToParse(numInputBytes, sysexChunkSize);
        for (const MidiMerger* destination : destinations) {
            if (destination != nullptr &&
                !destination->hasRoom(queueSpace, numInputBytes)) {
                return false;
            }
        }

        return true;
    }

    void writeMessage(sig_MidiMessage message) {
        for (MidiMerger* destination : destinations) {
            if (destination != nullptr) {
                destination->writeMessage(id, message.bytes, message.size);
            }
        }

        onMessage(message.bytes, message.size);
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
