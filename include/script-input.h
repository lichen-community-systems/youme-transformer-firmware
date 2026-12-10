// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include "signaletic-midi-parser.h"
#include "midi-merger.h"
#include "midi-source.h"
#include "midi-stream.h"
#include "script.h"

struct ScriptInput {
    static constexpr size_t MAX_OUTPUTS = 3;

    const char* name = "";
    const MidiMerger* outputs[MAX_OUTPUTS] = {};
    Script script = {};
    MidiStream sysex = {};

    ScriptInput() = default;
    ScriptInput(const ScriptInput&) = delete;

    void init(const char* inputName,
        const MidiMerger* const (&outputMergers)[MAX_OUTPUTS],
        Script targetScript, MidiStream sysexStream) {
        name = inputName;
        for (size_t i = 0; i < MAX_OUTPUTS; i++) {
            outputs[i] = outputMergers[i];
        }
        script = targetScript;
        sysex = sysexStream;
    }

    void receiveMessage(sig_MidiMessage message) {
        script.onMIDI(name, message.bytes, message.size);
    }

    void receiveSysex(const uint8_t* sysexData, size_t size,
        sig_MidiSysexState state) {
        (void) state;
        sysex.write(sysexData, size);
    }

    bool hasRoomToParse(size_t numInputBytes, size_t sysexChunkSize) const {
        size_t queueSpace = MidiSource::queueSpaceNeededToParse(numInputBytes,
            sysexChunkSize);
        for (const MidiMerger* output : outputs) {
            if (output != nullptr &&
                !output->hasRoom(queueSpace, numInputBytes)) {
                return false;
            }
        }

        return true;
    }
};
