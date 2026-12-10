// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t, uint32_t
#include "signaletic-midi-parser.h"
#include "midi-receiver.h"

template<size_t sysexBufferSize>
struct MidiInput {
    static_assert(sysexBufferSize > 0, "The parser must have a non-zero SysEx buffer size.");

    uint8_t sysexBuffer[sysexBufferSize] = {0};
    struct sig_MidiParser parser = {};
    MidiReceiver receiver = {};

    MidiInput() = default;
    MidiInput(const MidiInput&) = delete;

    void init(MidiReceiver midiReceiver) {
        receiver = midiReceiver;
        sig_MidiParser_init(&parser, sysexBuffer, sysexBufferSize);
    }

    bool hasRoomToParse(size_t numInputBytes) const {
        return receiver.hasRoomToParse(numInputBytes, sysexBufferSize);
    }

    // Time is in microseconds.
    void parse(const uint8_t* bytes, size_t size, uint32_t time) {
        const uint8_t* cursor = bytes;
        struct sig_MidiEvent event;
        while (sig_MidiParser_nextEvent(&parser, &cursor, bytes + size, time,
            &event)) {
            dispatch(event);
        }
    }

    void reset() {
        struct sig_MidiEvent event;
        if (sig_MidiParser_reset(&parser, &event)) {
            dispatch(event);
        }
    }

    void dispatch(const struct sig_MidiEvent& event) {
        if (event.type == sig_MidiEventType_MESSAGE) {
            receiver.receiveMessage(event.message);
            return;
        }

        receiver.receiveSysex(event.sysexData, event.sysexSize,
            event.sysexState);
    }
};
