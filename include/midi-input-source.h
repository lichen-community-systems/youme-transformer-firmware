// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "midi-receiver.h"
#include "midi-source.h"
#include "utils/callback.hpp"

struct MidiInputSource {
    MidiSource source;
    MidiReceiver receiver;

    MidiInputSource() = default;
    MidiInputSource(const MidiInputSource&) = delete;

    void init(const MidiSource& config) {
        source = config;
        receiver = MidiReceiver{
            utils::bind<&MidiSource::writeMessage>(&source),
            utils::bind<&MidiSource::writeSysex>(&source),
            utils::bind<&MidiSource::hasRoomToParse>(&source)};
    }
};
