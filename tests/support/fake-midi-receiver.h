// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint> // uint8_t
#include <cstring> // size_t, memcpy
#include <unity.h>
#include "midi-receiver.h"
#include "signaletic-midi-parser.h"
#include "utils/callback.hpp"

enum ReceivedKind {
    RECEIVED_MESSAGE,
    RECEIVED_SYSEX_IN_PROGRESS,
    RECEIVED_SYSEX_ENDED,
    RECEIVED_SYSEX_CUT_OFF
};

struct ReceivedEvent {
    ReceivedKind kind;
    uint8_t bytes[8];
    size_t size;
};

struct FakeMidiReceiver {
    static constexpr size_t MAX_EVENTS = 8;

    ReceivedEvent events[MAX_EVENTS] = {};
    size_t numEvents = 0;
    bool hasRoom = true;
    size_t checkedNumInputBytes = 0;
    size_t checkedSysexChunkSize = 0;

    static ReceivedKind kindOf(sig_MidiSysexState state) {
        switch (state) {
            case sig_MidiSysexState_IN_PROGRESS:
                return RECEIVED_SYSEX_IN_PROGRESS;
            case sig_MidiSysexState_ENDED:
                return RECEIVED_SYSEX_ENDED;
            default:
                return RECEIVED_SYSEX_CUT_OFF;
        }
    }

    void record(ReceivedKind kind, const uint8_t* bytes, size_t size) {
        TEST_ASSERT_LESS_THAN_size_t(MAX_EVENTS, numEvents);
        TEST_ASSERT_LESS_OR_EQUAL_size_t(sizeof(events[0].bytes), size);

        ReceivedEvent& event = events[numEvents];
        event.kind = kind;
        memcpy(event.bytes, bytes, size);
        event.size = size;
        numEvents++;
    }

    void receiveMessage(sig_MidiMessage message) {
        record(RECEIVED_MESSAGE, message.bytes, message.size);
    }

    void receiveSysex(const uint8_t* sysexData, size_t size,
        sig_MidiSysexState state) {
        record(kindOf(state), sysexData, size);
    }

    bool hasRoomToParse(size_t numInputBytes, size_t sysexChunkSize) {
        checkedNumInputBytes = numInputBytes;
        checkedSysexChunkSize = sysexChunkSize;
        return hasRoom;
    }

    MidiReceiver receiver() {
        return MidiReceiver{
            utils::bind<&FakeMidiReceiver::receiveMessage>(this),
            utils::bind<&FakeMidiReceiver::receiveSysex>(this),
            utils::bind<&FakeMidiReceiver::hasRoomToParse>(this)};
    }
};

inline void assertEvent(const FakeMidiReceiver& receiver, size_t index,
    ReceivedKind kind, const uint8_t* bytes, size_t size) {
    TEST_ASSERT_LESS_THAN_size_t(receiver.numEvents, index);

    const ReceivedEvent& event = receiver.events[index];
    TEST_ASSERT_EQUAL_INT32(kind, event.kind);
    TEST_ASSERT_EQUAL_size_t(size, event.size);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(bytes, event.bytes, size);
}

#define ASSERT_EVENT(receiver, index, kind, ...) do { \
    const uint8_t expected[] = {__VA_ARGS__}; \
    assertEvent((receiver), (index), (kind), expected, sizeof(expected)); \
} while (0)
