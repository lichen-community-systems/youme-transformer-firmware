// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t, uint64_t
#include <cstring> // size_t, strlen, memcpy, strstr
#include <unity.h>
#include "clock.h"
#include "fake-midi-output.h"
#include "js-engine.h"
#include "js-fixture.h"
#include "js-log.h"
#include "js-midi.h"
#include "js-stdlib.h"
#include "midi-stream.h"
#include "script-console.h"
#include "script-outputs.h"
#include "utils/callback.hpp"

char consoleText[128];
size_t consoleLength;
// Microseconds.
uint64_t fakeTime;

static uint64_t readFakeClock(void) {
    fakeTime += 1000;
    return fakeTime;
}

void setUp(void) {
    consoleText[0] = '\0';
    consoleLength = 0;
    fakeTime = 0;
    jsLog_clear();
    js.init(Clock{utils::bind<readFakeClock>()});
}

void tearDown(void) {}

static void recordConsoleText(const char* text, size_t size) {
    size_t space = sizeof(consoleText) - 1 - consoleLength;
    size_t length = size < space ? size : space;
    memcpy(consoleText + consoleLength, text, length);
    consoleLength += length;
    consoleText[consoleLength] = '\0';
}

static MidiStream streamTo(FakeMidiOutput& output) {
    return MidiStream{utils::bind<&FakeMidiOutput::write>(&output)};
}

static void sendTo(enum js_midi_output output, const char* src) {
    JSGCRef dataRef;
    JSValue* data = JS_PushGCRef(js.ctx, &dataRef);
    *data = js.eval(src, strlen(src), "test", JS_EVAL_RETVAL);
    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(*data), jsLog_text());

    JSValue result = js_sendMIDI(js.ctx, output, 1, data);

    JS_PopGCRef(js.ctx, &dataRef);
    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(result), jsLog_text());
}

void test_JSEngine_applyFn_passesArgumentsInOrder(void) {
    evalScript("function f(a, b, c) { globalThis.result = [a, b, c].join(','); }");
    JSValue args[] = {
        JS_NewInt32(js.ctx, 1), JS_NewInt32(js.ctx, 2), JS_NewInt32(js.ctx, 3)
    };

    js.applyFn("f", args);

    assertGlobalString("result", "1,2,3");
}

void test_JSEngine_applyFn_passesMessageEvent(void) {
    evalScript("function onMIDI(event) { globalThis.result = "
        "[event.data.length, event.data[0], event.data[1]].join(' '); }");
    const uint8_t bytes[] = {0xC2, 0x05};
    JSValue args[] = {
        JSMidi::messageEvent(js.ctx, bytes, sizeof(bytes), 0, "trs")
    };

    js.applyFn("onMIDI", args);

    assertGlobalString("result", "2 194 5");
}

void test_JSEngine_applyFn_reportsExceptions(void) {
    evalScript("function f(a) { throw new Error('boom ' + a); }");
    JSValue args[] = {JS_NewInt32(js.ctx, 7)};

    JSValue result = js.applyFn("f", args);

    TEST_ASSERT_TRUE(JS_IsException(result));
    TEST_ASSERT_NOT_NULL(strstr(jsLog_text(), "boom 7"));
}

void test_JSEngine_applyFn_reportsAFailedArgument(void) {
    evalScript("function f(a) {}");
    JSValue args[] = {JS_ThrowTypeError(js.ctx, "%s", "no argument")};

    JSValue result = js.applyFn("f", args);

    TEST_ASSERT_TRUE(JS_IsException(result));
    TEST_ASSERT_NOT_NULL(strstr(jsLog_text(), "no argument"));
}

void test_JSEngine_applyFn_ignoresMissingFunction(void) {
    JSValue args[] = {JS_NewInt32(js.ctx, 1)};

    JSValue result = js.applyFn("missing", args);

    TEST_ASSERT_TRUE(JS_IsUndefined(result));
    TEST_ASSERT_EQUAL_STRING("", jsLog_text());
}

void test_JSEngine_eval_reportsLineAndColumnOfSyntaxError(void) {
    const char* src = "var a = 1;\nvar b = ;";

    JSValue result = js.eval(src, strlen(src), "script.js");

    TEST_ASSERT_TRUE(JS_IsException(result));
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(jsLog_text(), "script.js:2:9"),
        jsLog_text());
}

void test_JSEngine_eval_interruptsLoadingAfterOneSecond(void) {
    const char* src = "for (;;) {}";
    uint64_t start = fakeTime;

    JSValue result = js.eval(src, strlen(src));

    TEST_ASSERT_TRUE(JS_IsException(result));
    TEST_ASSERT_NOT_NULL(strstr(jsLog_text(), "interrupted"));
    TEST_ASSERT_UINT64_WITHIN(3000, 1000000, fakeTime - start);
}

void test_JSEngine_applyFn_interruptsCallAfterFiftyMilliseconds(void) {
    evalScript("function f() { try { for (;;) {} } "
        "catch (e) { globalThis.caught = true; } }");
    JSValue args[] = {JS_NewInt32(js.ctx, 0)};
    uint64_t start = fakeTime;

    JSValue result = js.applyFn("f", args);

    TEST_ASSERT_TRUE(JS_IsException(result));
    TEST_ASSERT_NOT_NULL(strstr(jsLog_text(), "interrupted"));
    TEST_ASSERT_UINT64_WITHIN(3000, 50000, fakeTime - start);
    evalScript("globalThis.result = String(globalThis.caught);");
    assertGlobalString("result", "undefined");
}

void test_JSEngine_applyFn_callsFunctionsAfterInterruption(void) {
    evalScript("function loop() { for (;;) {} } "
        "function f(a) { globalThis.result = 'called ' + a; }");
    JSValue loopArgs[] = {JS_NewInt32(js.ctx, 0)};
    js.applyFn("loop", loopArgs);
    JSValue args[] = {JS_NewInt32(js.ctx, 2)};

    JSValue result = js.applyFn("f", args);

    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(result), jsLog_text());
    assertGlobalString("result", "called 2");
}

void test_JSEngine_run_startsScriptInNewContext(void) {
    evalScript("var previous = 1;");
    const char* src = "var result = typeof previous;";

    JSValue result = js.run(src, strlen(src), "script.js");

    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(result), jsLog_text());
    assertGlobalString("result", "undefined");
}

void test_jsSendMIDI_writesToTheEnginesStreamForEachOutput(void) {
    static FakeMidiOutput toTRS;
    static FakeMidiOutput toUSBDevice;
    static FakeMidiOutput toUSBHost;
    js.init(Clock{utils::bind<readFakeClock>()},
        ScriptOutputs{streamTo(toTRS), streamTo(toUSBDevice),
            streamTo(toUSBHost)});

    sendTo(JS_MIDI_OUTPUT_TRS, "[0xF8]");
    sendTo(JS_MIDI_OUTPUT_USB_DEVICE, "[0xFA]");
    sendTo(JS_MIDI_OUTPUT_USB_HOST, "[0xFC]");

    ASSERT_OUTPUT(toTRS, 0xF8);
    ASSERT_OUTPUT(toUSBDevice, 0xFA);
    ASSERT_OUTPUT(toUSBHost, 0xFC);
}

void test_jsWriteConsole_writesToTheEnginesConsole(void) {
    js.init(Clock{utils::bind<readFakeClock>()}, ScriptOutputs{},
        ScriptConsole{utils::bind<recordConsoleText>()});

    js_write_console(JS_GetContextOpaque(js.ctx), "text", 4);

    TEST_ASSERT_EQUAL_STRING("text", consoleText);
}

void test_JSEngine_eval_reportsExceptionsOnTheConsole(void) {
    js.init(Clock{utils::bind<readFakeClock>()}, ScriptOutputs{},
        ScriptConsole{utils::bind<recordConsoleText>()});
    const char* src = "var b = ;";

    JSValue result = js.eval(src, strlen(src), "script.js");

    TEST_ASSERT_TRUE(JS_IsException(result));
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(consoleText, "script.js:1:9"),
        consoleText);
    TEST_ASSERT_EQUAL_CHAR('\n', consoleText[consoleLength - 1]);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_JSEngine_applyFn_passesArgumentsInOrder);
    RUN_TEST(test_JSEngine_applyFn_passesMessageEvent);
    RUN_TEST(test_JSEngine_applyFn_reportsExceptions);
    RUN_TEST(test_JSEngine_applyFn_reportsAFailedArgument);
    RUN_TEST(test_JSEngine_applyFn_ignoresMissingFunction);
    RUN_TEST(test_JSEngine_eval_reportsLineAndColumnOfSyntaxError);
    RUN_TEST(test_JSEngine_eval_interruptsLoadingAfterOneSecond);
    RUN_TEST(test_JSEngine_applyFn_interruptsCallAfterFiftyMilliseconds);
    RUN_TEST(test_JSEngine_applyFn_callsFunctionsAfterInterruption);
    RUN_TEST(test_JSEngine_run_startsScriptInNewContext);
    RUN_TEST(test_jsSendMIDI_writesToTheEnginesStreamForEachOutput);
    RUN_TEST(test_jsWriteConsole_writesToTheEnginesConsole);
    RUN_TEST(test_JSEngine_eval_reportsExceptionsOnTheConsole);

    return UNITY_END();
}
