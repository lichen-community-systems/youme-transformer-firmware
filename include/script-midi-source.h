// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include "midi-input.h"
#include "midi-input-source.h"
#include "midi-merger.h"
#include "midi-source.h"

template<size_t sysexBufferSize>
struct ScriptMidiSource {
    MidiInputSource source;
    MidiInput<sysexBufferSize> parser;

    ScriptMidiSource() = default;
    ScriptMidiSource(const ScriptMidiSource&) = delete;

    void init(uint8_t sourceID, MidiMerger* output) {
        source.init(MidiSource{sourceID, {output}});
        parser.init(source.receiver);
    }

    void write(const uint8_t* bytes, size_t size) {
        // Nothing reads the time of a script's output yet, so pass 0 for now.
        parser.parse(bytes, size, 0);
    }
};
