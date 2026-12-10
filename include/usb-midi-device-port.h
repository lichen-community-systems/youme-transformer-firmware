// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t, uint32_t
#include "pico/time.h"
#include "tusb.h"
#include "midi-input.h"
#include "midi-port.h"
#include "midi-receiver.h"
#include "usb-midi-writer.h"
#include "utils/callback.hpp"

struct USBMidiDevicePortCallbacks {
    utils::Callback<void()> resetInput = {};

    // The parser is reset whenever a host configures the device because TinyUSB's RP2350 driver doesn't report unmounts.
    void onMount() {
        resetInput();
    }
};

// The application binds this to its USB device port callbacks
// because TinyUSB's callbacks do not take parameters.
extern USBMidiDevicePortCallbacks& usbMidiDevicePortCallbacks;

template<size_t sysexBufferSize = 32,
    size_t readBufferSize = 4>
struct USBMidiDevicePort: public MidiPort<sysexBufferSize, readBufferSize> {
    USBMidiDevicePortCallbacks callbacks = {};
    USBMidiWriter writer = {{utils::bind<writeStream>(),
        utils::bind<writePacket>(), utils::bind<isConnected>()}};

    USBMidiDevicePort() = default;
    USBMidiDevicePort(const USBMidiDevicePort&) = delete;

    static size_t writeStream(const uint8_t* bytes, size_t size) {
        // TODO: Handle virtual cables correctly.
        // For now, just write MIDI data to the first virtual cable.
        return tud_midi_stream_write(0, bytes, (uint32_t) size);
    }

    static bool writePacket(const uint8_t packet[4]) {
        return tud_midi_packet_write(packet);
    }

    static bool isConnected() {
        return tud_midi_mounted();
    }

    void init(MidiReceiver midiReceiver) {
        this->input.init(midiReceiver);
        callbacks.resetInput =
            utils::bind<&MidiInput<sysexBufferSize>::reset>(&this->input);
    }

    void start() {
        tud_init(0);
    }

    void tick() {
        tud_task();
        read();
    }

    void read() {
        while (this->input.hasRoomToParse(readBufferSize)) {
            size_t bytesRead = tud_midi_stream_read(this->readBuffer,
                readBufferSize);
            if (bytesRead == 0) {
                return;
            }

            this->input.parse(this->readBuffer, bytesRead, time_us_32());
        }
    }

    size_t write(const uint8_t* buffer, size_t numBytes) {
        return writer.write(buffer, numBytes);
    }
};
