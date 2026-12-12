// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <unity.h>
#include "script-fixture.h"
#include "transpose-script.h"

void setUp(void) {
    loadScript(TRANSPOSE_SCRIPT, sizeof(TRANSPOSE_SCRIPT) - 1,
        TRANSPOSE_SCRIPT_NAME);
}

void tearDown(void) {}

void test_transposeScript_transposesNoteOnUpAnOctave(void) {
    RECEIVE("usbDevice", 0x93, 60, 64);

    assertSent("usbDevice 147,72,64");
}

void test_transposeScript_transposesNoteOffAndPolyPressure(void) {
    RECEIVE("usbDevice", 0x80, 60, 0);
    RECEIVE("usbDevice", 0xA0, 60, 30);

    assertSent("usbDevice 128,72,0; usbDevice 160,72,30");
}

void test_transposeScript_passesOtherMessagesUnchanged(void) {
    RECEIVE("usbDevice", 0xB0, 60, 64);
    RECEIVE("usbDevice", 0xC0, 5);
    RECEIVE("usbDevice", 0xE0, 0, 64);
    RECEIVE("usbDevice", 0xF8);

    assertSent("usbDevice 176,60,64; usbDevice 192,5; usbDevice 224,0,64; "
        "usbDevice 248");
}

void test_transposeScript_sendsEachMessageBackToItsInput(void) {
    RECEIVE("trs", 0x90, 60, 64);
    RECEIVE("usbHost", 0xB0, 1, 2);

    assertSent("trs 144,72,64; usbHost 176,1,2");
}

void test_transposeScript_ignoresNotesTransposedOutOfRange(void) {
    RECEIVE("usbDevice", 0x90, 120, 64);
    RECEIVE("usbDevice", 0x80, 120, 0);

    assertSent("");
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_transposeScript_transposesNoteOnUpAnOctave);
    RUN_TEST(test_transposeScript_transposesNoteOffAndPolyPressure);
    RUN_TEST(test_transposeScript_passesOtherMessagesUnchanged);
    RUN_TEST(test_transposeScript_sendsEachMessageBackToItsInput);
    RUN_TEST(test_transposeScript_ignoresNotesTransposedOutOfRange);

    return UNITY_END();
}
