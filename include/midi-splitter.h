// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include "signaletic-midi-parser.h"
#include "midi-receiver.h"

struct MidiSplitter {
    MidiReceiver first = {};
    MidiReceiver second = {};

    MidiSplitter() = default;
    MidiSplitter(const MidiSplitter&) = delete;

    void init(MidiReceiver firstReceiver, MidiReceiver secondReceiver) {
        first = firstReceiver;
        second = secondReceiver;
    }

    void receiveMessage(sig_MidiMessage message) {
        first.receiveMessage(message);
        second.receiveMessage(message);
    }

    void receiveSysex(const uint8_t* sysexData, size_t size,
        sig_MidiSysexState state) {
        first.receiveSysex(sysexData, size, state);
        second.receiveSysex(sysexData, size, state);
    }

    bool hasRoomToParse(size_t numInputBytes, size_t sysexChunkSize) const {
        return first.hasRoomToParse(numInputBytes, sysexChunkSize) &&
            second.hasRoomToParse(numInputBytes, sysexChunkSize);
    }
};
