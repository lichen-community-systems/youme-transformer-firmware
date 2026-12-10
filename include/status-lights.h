// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint> // uint8_t, uint64_t
#include "signaletic-midi-parser.h"
#include "led.h"
#include "output-pins.h"
#include "script-startup.h"

struct StatusLights {
    LED mainLED;
    LED noteLED;

    StatusLights() = default;
    StatusLights(const StatusLights&) = delete;

    void init(OutputPins pins, uint8_t mainPin, uint8_t notePin) {
        mainLED.init(mainPin, pins);
        noteLED.init(notePin, pins);
    }

    void start() {
        mainLED.start();
        noteLED.start();
    }

    void showNotes(sig_MidiMessage message) {
        if (sig_MidiParser_isNoteOn(message.bytes, message.size)) {
            noteLED.on();
        } else if (sig_MidiParser_isNoteOff(message.bytes, message.size)) {
            noteLED.off();
        }
    }

    void showScriptStatus(StoredScriptStatus status) {
        if (ScriptStartup::isFailure(status)) {
            mainLED.blink();
        } else {
            mainLED.on();
        }
    }

    void tick(uint64_t now) {
        mainLED.tick(now);
    }
};
