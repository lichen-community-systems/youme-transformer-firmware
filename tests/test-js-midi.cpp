// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t
#include <cstring> // size_t, strlen
#include <unity.h>
#include "clock.h"
#include "fake-midi-output.h"
#include "js-fixture.h"
#include "js-log.h"
#include "js-midi.h"
#include "js-stdlib.h"
#include "midi-stream.h"
#include "utils/callback.hpp"

#define ASSERT_SENDS(src, ...) do { \
    const uint8_t expected[] = {__VA_ARGS__}; \
    assertSends(src, expected, sizeof(expected)); \
} while (0)

FakeMidiOutput sent;

void setUp(void) {
    jsLog_clear();
    js.init(Clock{utils::bind<readStoppedClock>()});
}

void tearDown(void) {}

static MidiStream sentStream(void) {
    sent = FakeMidiOutput{};
    return MidiStream{utils::bind<&FakeMidiOutput::write>(&sent)};
}

static JSValue sendValueOf(const char* src) {
    JSGCRef dataRef;
    JSValue* data = JS_PushGCRef(js.ctx, &dataRef);
    *data = js.eval(src, strlen(src), "test", JS_EVAL_RETVAL);
    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(*data), jsLog_text());

    JSValue result = JSMidi::send(js.ctx, 1, data, sentStream());

    JS_PopGCRef(js.ctx, &dataRef);

    return result;
}

static void assertSends(const char* src, const uint8_t* expected,
    size_t size) {
    JSValue result = sendValueOf(src);

    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(result), jsLog_text());
    TEST_ASSERT_EQUAL_size_t_MESSAGE(size, sent.size, src);
    TEST_ASSERT_EQUAL_HEX8_ARRAY_MESSAGE(expected, sent.bytes, size, src);
}

static void assertSendRejects(const char* src) {
    JSValue result = sendValueOf(src);

    TEST_ASSERT_TRUE_MESSAGE(JS_IsException(result), src);
    TEST_ASSERT_EQUAL_size_t_MESSAGE(0, sent.size, src);
}

void test_JSMidi_messageEventContainsDataTimeStampAndInput(void) {
    const uint8_t bytes[] = {0x90, 0x3C, 0x00};
    JSValue event = JSMidi::messageEvent(js.ctx, bytes, sizeof(bytes), 12.5,
        "usbHost");
    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(event), jsLog_text());
    JS_SetPropertyStr(js.ctx, JS_GetGlobalObject(js.ctx), "event", event);

    evalScript("globalThis.result = [event.data instanceof Uint8Array, "
        "event.data.length, event.data[0], event.data[1], event.data[2], "
        "event.timeStamp, event.input].join(' ');");

    assertGlobalString("result", "true 3 144 60 0 12.5 usbHost");
}

void test_JSMidi_messageEventReportsAllocationFailure(void) {
    evalScript("var list = null; function fill() { "
        "try { while (true) { list = {next: list, error: null}; } } "
        "catch (e) { list.error = e; } }");
    evalScript("fill();");
    const uint8_t bytes[] = {0x90, 0x3C, 0x40};

    JSValue event = JSMidi::messageEvent(js.ctx, bytes, sizeof(bytes), 0, "trs");

    TEST_ASSERT_TRUE(JS_IsException(event));
}

void test_JSMidi_sendWritesTheBytesOfArraysAndTypedArrays(void) {
    ASSERT_SENDS("[0x90, 60, 100]", 0x90, 0x3C, 0x64);
    ASSERT_SENDS("new Uint8Array([0xC0, 5])", 0xC0, 0x05);
    ASSERT_SENDS("new Float64Array([0xC0, 5])", 0xC0, 0x05);
}

void test_JSMidi_sendWritesArrayLongerThanOneBatch(void) {
    uint8_t expected[40];
    for (size_t i = 0; i < sizeof(expected); i++) {
        expected[i] = (uint8_t) i;
    }

    assertSends("(function () { var bytes = []; "
        "for (var i = 0; i < 40; i++) { bytes.push(i); } return bytes; })()",
        expected, sizeof(expected));
}

void test_JSMidi_sendRejectsValuesThatAreNotArraysOfBytes(void) {
    assertSendRejects("144");
    assertSendRejects("[0x90, 60, 300]");
    assertSendRejects("[0x90, 60, -1]");
    assertSendRejects("[0x90, 60, 1.5]");
    assertSendRejects("[0x90, 60, '100']");
    assertSendRejects("new Float64Array([0x90, 60, 1.5])");
}

void test_JSMidi_sendRejectsACallWithoutData(void) {
    JSGCRef unpassedRef;
    JSValue* unpassed = JS_PushGCRef(js.ctx, &unpassedRef);
    *unpassed = js.eval("[0xF8]", 6, "test", JS_EVAL_RETVAL);

    JSValue result = JSMidi::send(js.ctx, 0, unpassed, sentStream());

    JS_PopGCRef(js.ctx, &unpassedRef);
    TEST_ASSERT_TRUE(JS_IsException(result));
    TEST_ASSERT_EQUAL_size_t(0, sent.size);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_JSMidi_messageEventContainsDataTimeStampAndInput);
    RUN_TEST(test_JSMidi_messageEventReportsAllocationFailure);
    RUN_TEST(test_JSMidi_sendWritesTheBytesOfArraysAndTypedArrays);
    RUN_TEST(test_JSMidi_sendWritesArrayLongerThanOneBatch);
    RUN_TEST(test_JSMidi_sendRejectsValuesThatAreNotArraysOfBytes);
    RUN_TEST(test_JSMidi_sendRejectsACallWithoutData);

    return UNITY_END();
}
