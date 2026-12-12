// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint> // uint8_t
#include <cstring> // size_t
#include <unity.h>
#include "clock.h"
#include "js-fixture.h"
#include "js-log.h"
#include "js-midi.h"
#include "js-stdlib.h"
#include "utils/callback.hpp"

#define RECEIVE(input, ...) do { \
    const uint8_t bytes[] = {__VA_ARGS__}; \
    receive(input, bytes, sizeof(bytes)); \
} while (0)

// The fake send() must reject the bytes that JSMidi::send() rejects.
inline constexpr char FAKE_MIDI_OUTPUTS[] = "var sent = [];"
    "function fakeOutput(name) { return { send: function (data) {"
    "var bytes = []; for (var i = 0; i < data.length; i++) {"
    "var byte = data[i];"
    "if (typeof byte !== 'number' || byte !== Math.floor(byte) ||"
    "byte < 0 || byte > 255) {"
    "throw new TypeError('send() only accepts 8-bit bytes'); }"
    "bytes.push(byte); } sent.push(name + ' ' + bytes.join(','));"
    "} }; }"
    "var midiOutputs = { trs: fakeOutput('trs'),"
    "usbDevice: fakeOutput('usbDevice'), usbHost: fakeOutput('usbHost') };";

inline void loadScript(const char* src, size_t size, const char* name) {
    jsLog_clear();
    js.init(Clock{utils::bind<readStoppedClock>()});
    evalScript(FAKE_MIDI_OUTPUTS);
    evalScript(src, size, name);
}

inline void receive(const char* input, const uint8_t* bytes, size_t size) {
    JSValue args[] = {
        JSMidi::messageEvent(js.ctx, bytes, size, 0, input)
    };

    JSValue result = js.applyFn("onMIDI", args);
    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(result), jsLog_text());
}

inline void assertSent(const char* expected) {
    evalScript("globalThis.result = sent.join('; ');");
    assertGlobalString("result", expected);
}

inline void clearSent(void) {
    evalScript("sent = [];");
}
