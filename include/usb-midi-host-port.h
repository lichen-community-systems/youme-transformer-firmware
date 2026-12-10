// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t, uint32_t
#include "pico/time.h"
#include "pio_usb.h"
#include "tusb.h"
#include "class/midi/midi_host.h"
#include "midi-input.h"
#include "midi-receiver.h"
#include "usb-midi-packet.h"
#include "usb-midi-writer.h"
#include "utils/callback.hpp"

// TODO: Provide a way for users to map USB devices and cables to parsers.
#define USB_MIDI_HOST_MAX_CABLES 4

struct USBMidiHostPortCallbacks {
    utils::Callback<void()>
        resetInputs[CFG_TUH_MIDI][USB_MIDI_HOST_MAX_CABLES] = {};

    void onUnmount(uint8_t device) {
        for (uint8_t cable = 0; cable < USB_MIDI_HOST_MAX_CABLES; cable++) {
            resetInputs[device][cable]();
        }
    }
};

// The application binds this to its USB host port's callbacks,
// because TinyUSB's callbacks do not take parameters.
extern USBMidiHostPortCallbacks& usbMidiHostPortCallbacks;

template<size_t sysexBufferSize = 32>
struct USBMidiHostPort {
    MidiInput<sysexBufferSize> inputs[CFG_TUH_MIDI][USB_MIDI_HOST_MAX_CABLES];
    USBMidiHostPortCallbacks callbacks = {};
    USBMidiWriter writer = {{utils::bind<writeStream>(),
        utils::bind<writePacket>(), utils::bind<isConnected>(),
        utils::bind<flush>()}};
    uint8_t usbDPPin = 0;

    USBMidiHostPort() = default;
    USBMidiHostPort(const USBMidiHostPort&) = delete;

    static size_t writeStream(const uint8_t* bytes, size_t size) {
        // TODO: Handle virtual cables correctly.
        // For now, just write MIDI data to the first device's
        // first virtual cable.
        return tuh_midi_stream_write(0, 0, bytes, (uint32_t) size);
    }

    static bool writePacket(const uint8_t packet[4]) {
        return tuh_midi_packet_write(0, packet);
    }

    static bool isConnected() {
        return tuh_midi_mounted(0);
    }

    static void flush() {
        tuh_midi_write_flush(0);
    }

    void init(uint8_t dpPin, const MidiReceiver
        (&receivers)[CFG_TUH_MIDI][USB_MIDI_HOST_MAX_CABLES]) {
        usbDPPin = dpPin;
        for (uint8_t device = 0; device < CFG_TUH_MIDI; device++) {
            for (uint8_t cable = 0; cable < USB_MIDI_HOST_MAX_CABLES; cable++) {
                inputs[device][cable].init(receivers[device][cable]);
                callbacks.resetInputs[device][cable] =
                    utils::bind<&MidiInput<sysexBufferSize>::reset>(
                        &inputs[device][cable]);
            }
        }
    }

    void start() {
        pio_usb_configuration_t pioUSBConfig = PIO_USB_DEFAULT_CONFIG;
        pioUSBConfig.pin_dp = usbDPPin;
        tuh_configure(1,
            TUH_CFGID_RPI_PIO_USB_CONFIGURATION, &pioUSBConfig);
        tuh_init(1);
    }

    void tick() {
        tuh_task();
        read();
    }

    void read() {
        for (uint8_t device = 0; device < CFG_TUH_MIDI; device++) {
            if (tuh_midi_mounted(device)) {
                readDevice(device);
            }
        }
    }

    bool hasRoomForPacket(uint8_t device) const {
        for (uint8_t cable = 0; cable < USB_MIDI_HOST_MAX_CABLES; cable++) {
            const MidiInput<sysexBufferSize>& input = inputs[device][cable];
            if (!input.hasRoomToParse(USBMidiPacket::MAX_MIDI_SIZE)) {
                return false;
            }
        }

        return true;
    }

    void readDevice(uint8_t device) {
        uint8_t packet[4];

        while (hasRoomForPacket(device) &&
            tuh_midi_packet_read(device, packet)) {
            uint8_t cable = USBMidiPacket::cable(packet);
            if (cable < USB_MIDI_HOST_MAX_CABLES) {
                inputs[device][cable].parse(packet + 1,
                    USBMidiPacket::midiSize(packet), time_us_32());
            }
        }
    }

    size_t write(const uint8_t* buffer, size_t numBytes) {
        return writer.write(buffer, numBytes);
    }
};
