// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint> // uint8_t
#include "midi-merger.h"
#include "midi-ports.h"
#include "midi-receiver.h"
#include "midi-stream.h"
#include "script-input.h"
#include "script-midi-source.h"
#include "script.h"
#include "utils/callback.hpp"

struct ScriptPorts {
    using Source = ScriptMidiSource<MidiPorts::SYSEX_BUFFER_SIZE>;

    enum SourceID : uint8_t {
        SCRIPT_SOURCE,
        REPLY_SOURCE
    };

    ScriptInput uartInput;
    ScriptInput usbDeviceInput;
    ScriptInput usbHostInput;

    Source uartSource;
    Source usbDeviceSource;
    Source usbHostSource;
    Source replySource;

    ScriptPorts() = default;
    ScriptPorts(const ScriptPorts&) = delete;

    static MidiReceiver receiverFor(ScriptInput& input) {
        return MidiReceiver{
            utils::bind<&ScriptInput::receiveMessage>(&input),
            utils::bind<&ScriptInput::receiveSysex>(&input),
            utils::bind<&ScriptInput::hasRoomToParse>(&input)};
    }

    void init(MidiPorts& ports, Script script, MidiStream requests) {
        const MidiMerger* const outputs[ScriptInput::MAX_OUTPUTS] = {
            &ports.uartOutput, &ports.usbDeviceOutput, &ports.usbHostOutput
        };
        uartInput.init("trs", outputs, script, MidiStream{});
        usbDeviceInput.init("usbDevice", outputs, script, requests);
        usbHostInput.init("usbHost", outputs, script, MidiStream{});

        uartSource.init(SCRIPT_SOURCE, &ports.uartOutput);
        usbDeviceSource.init(SCRIPT_SOURCE, &ports.usbDeviceOutput);
        usbHostSource.init(SCRIPT_SOURCE, &ports.usbHostOutput);
        replySource.init(REPLY_SOURCE, &ports.usbDeviceOutput);
    }
};
