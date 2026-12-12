// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint32_t
#include <cstdio> // snprintf
#include <cstring> // strlen, strstr
#include <unity.h>
#include "js-log.h"
#include "microtoner-script.h"
#include "script-fixture.h"

static void configure(uint32_t notesPerOctave, bool multitimbral) {
    char src[256];
    snprintf(src, sizeof(src), "configure(settings(%u, 2, %s));",
        (unsigned int) notesPerOctave, multitimbral ? "true" : "false");
    evalScript(src);
}

static void assertConfigureFails(const char* settings, const char* message) {
    char src[256];
    snprintf(src, sizeof(src), "configure(%s);", settings);
    jsLog_clear();
    JSValue result = js.eval(src, strlen(src));
    TEST_ASSERT_TRUE(JS_IsException(result));
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(jsLog_text(), message), jsLog_text());
}

void setUp(void) {
    loadScript(MICROTONER_SCRIPT, sizeof(MICROTONER_SCRIPT) - 1,
        MICROTONER_SCRIPT_NAME);
    evalScript("function settings(notesPerOctave, pitchBendRange, "
        "multitimbral) { return {notesPerOctave: notesPerOctave, "
        "pitchBendRange: pitchBendRange, centralInputNote: 60, "
        "centralOutputNote: 60, multitimbral: multitimbral}; }");
}

void tearDown(void) {}

void test_microtoner_bendsAndRetunesNoteOnInMonotimbralMode(void) {
    configure(5, false);

    RECEIVE("usbHost", 0x90, 61, 64);

    assertSent("usbDevice 224,102,76; usbDevice 144,62,64");
}

void test_microtoner_roundsNotesBelowTheCentralNoteDown(void) {
    configure(24, false);

    RECEIVE("usbHost", 0x90, 59, 64);

    assertSent("usbDevice 224,0,80; usbDevice 144,59,64");
}

void test_microtoner_endsSoundingNoteBeforeNextNoteOnInMonotimbralMode(void) {
    configure(12, false);
    RECEIVE("usbHost", 0x90, 60, 64);
    clearSent();

    RECEIVE("usbHost", 0x90, 62, 64);

    assertSent("usbDevice 128,60,0; usbDevice 224,0,64; usbDevice 144,62,64");
}

void test_microtoner_retunesNoteOffOfSoundingKeyInMonotimbralMode(void) {
    configure(24, false);
    RECEIVE("usbHost", 0x90, 61, 64);
    clearSent();

    RECEIVE("usbHost", 0x80, 61, 64);

    assertSent("usbDevice 128,60,64");
}

void test_microtoner_ignoresNoteOffOfOtherKeysInMonotimbralMode(void) {
    configure(24, false);
    RECEIVE("usbHost", 0x90, 60, 64);
    RECEIVE("usbHost", 0x90, 61, 64);
    clearSent();

    RECEIVE("usbHost", 0x80, 60, 64);

    assertSent("");
}

void test_microtoner_doesNotEndReleasedNoteAgainInMonotimbralMode(void) {
    configure(12, false);
    RECEIVE("usbHost", 0x90, 60, 64);
    RECEIVE("usbHost", 0x80, 60, 64);
    clearSent();

    RECEIVE("usbHost", 0x90, 62, 64);

    assertSent("usbDevice 224,0,64; usbDevice 144,62,64");
}

void test_microtoner_treatsNoteOnWithoutVelocityAsNoteOff(void) {
    configure(12, false);
    RECEIVE("usbHost", 0x90, 60, 64);
    clearSent();

    RECEIVE("usbHost", 0x90, 60, 0);
    RECEIVE("usbHost", 0x90, 62, 64);

    assertSent("usbDevice 144,60,0; usbDevice 224,0,64; usbDevice 144,62,64");
}

void test_microtoner_ignoresMessagesOtherThanNotesAndPolyPressure(void) {
    configure(12, false);
    RECEIVE("usbHost", 0x90, 60, 64);
    clearSent();

    RECEIVE("usbHost", 0xB0, 60, 64);
    RECEIVE("usbHost", 0xC0, 60);
    RECEIVE("usbHost", 0xD0, 60);
    RECEIVE("usbHost", 0xE0, 60, 64);
    RECEIVE("usbHost", 0xF8);

    assertSent("");
}

void test_microtoner_ignoresKeysOutsideTheMIDINoteRange(void) {
    configure(1, false);

    RECEIVE("usbHost", 0x90, 54, 64);
    RECEIVE("usbHost", 0x90, 66, 64);
    RECEIVE("usbHost", 0x80, 66, 64);

    assertSent("");
}

void test_microtoner_tunesEveryChannelBeforeEachNoteOnInMultitimbralMode(void) {
    configure(10, true);

    RECEIVE("usbHost", 0x90, 61, 64);

    assertSent("usbDevice 225,51,70; usbDevice 226,102,76; "
        "usbDevice 227,26,83; usbDevice 228,77,89; usbDevice 229,0,64; "
        "usbDevice 230,0,64; usbDevice 231,0,64; usbDevice 232,0,64; "
        "usbDevice 233,0,64; usbDevice 234,0,64; usbDevice 235,0,64; "
        "usbDevice 236,0,64; usbDevice 237,0,64; usbDevice 238,0,64; "
        "usbDevice 239,0,64; usbDevice 145,61,64");
}

void test_microtoner_retunesNoteOffAndPolyPressureInMultitimbralMode(void) {
    configure(24, true);

    RECEIVE("usbHost", 0x80, 61, 64);
    RECEIVE("usbHost", 0xA0, 59, 32);

    assertSent("usbDevice 129,60,64; usbDevice 161,59,32");
}

void test_microtoner_retunesNotesFromEveryInput(void) {
    configure(24, true);

    RECEIVE("trs", 0x80, 61, 64);
    RECEIVE("usbDevice", 0x80, 61, 64);
    RECEIVE("usbHost", 0x80, 61, 64);

    assertSent("usbDevice 129,60,64; usbDevice 129,60,64; "
        "usbDevice 129,60,64");
}

void test_microtoner_rejectsMultitimbralTuningsThatNeedMoreThan16Channels(void) {
    assertConfigureFails("settings(19, 2, true)", "Multitimbral mode needs "
        "19 channels for 19 notes per octave, but MIDI has 16.");
}

void test_microtoner_rejectsPitchBendRangesBelowOneSemitone(void) {
    assertConfigureFails("settings(24, 0.5, false)",
        "pitchBendRange must be at least 1 semitone.");
}

void test_microtoner_rejectsNotesPerOctaveThatAreNotPositiveIntegers(void) {
    assertConfigureFails("settings(0, 2, false)",
        "notesPerOctave must be a positive integer.");
    assertConfigureFails("settings(5.5, 2, false)",
        "notesPerOctave must be a positive integer.");
}

void test_microtoner_retunesToAnyNotesPerOctaveInMonotimbralMode(void) {
    configure(19, false);

    RECEIVE("usbHost", 0x90, 61, 64);

    assertSent("usbDevice 224,27,84; usbDevice 144,60,64");
}

void test_microtoner_retunesToFiveNotesPerOctaveByDefault(void) {
    RECEIVE("usbHost", 0x90, 61, 64);

    assertSent("usbDevice 224,102,76; usbDevice 144,62,64");
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_microtoner_bendsAndRetunesNoteOnInMonotimbralMode);
    RUN_TEST(test_microtoner_roundsNotesBelowTheCentralNoteDown);
    RUN_TEST(test_microtoner_endsSoundingNoteBeforeNextNoteOnInMonotimbralMode);
    RUN_TEST(test_microtoner_retunesNoteOffOfSoundingKeyInMonotimbralMode);
    RUN_TEST(test_microtoner_ignoresNoteOffOfOtherKeysInMonotimbralMode);
    RUN_TEST(test_microtoner_doesNotEndReleasedNoteAgainInMonotimbralMode);
    RUN_TEST(test_microtoner_treatsNoteOnWithoutVelocityAsNoteOff);
    RUN_TEST(test_microtoner_ignoresMessagesOtherThanNotesAndPolyPressure);
    RUN_TEST(test_microtoner_ignoresKeysOutsideTheMIDINoteRange);
    RUN_TEST(test_microtoner_tunesEveryChannelBeforeEachNoteOnInMultitimbralMode);
    RUN_TEST(test_microtoner_retunesNoteOffAndPolyPressureInMultitimbralMode);
    RUN_TEST(test_microtoner_retunesNotesFromEveryInput);
    RUN_TEST(test_microtoner_rejectsMultitimbralTuningsThatNeedMoreThan16Channels);
    RUN_TEST(test_microtoner_rejectsPitchBendRangesBelowOneSemitone);
    RUN_TEST(test_microtoner_rejectsNotesPerOctaveThatAreNotPositiveIntegers);
    RUN_TEST(test_microtoner_retunesToAnyNotesPerOctaveInMonotimbralMode);
    RUN_TEST(test_microtoner_retunesToFiveNotesPerOctaveByDefault);

    return UNITY_END();
}
