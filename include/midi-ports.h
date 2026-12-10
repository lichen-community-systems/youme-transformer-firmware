// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include "tusb.h"
#include "midi-merger.h"
#include "midi-output.h"
#include "midi-receiver.h"
#include "midi-source.h"
#include "midi-splitter.h"
#include "uart-midi-port.h"
#include "usb-midi-device-port.h"
#include "usb-midi-host-port.h"
#include "usb-midi-packet.h"
#include "utils/callback.hpp"

struct MidiPorts {
    static constexpr size_t SYSEX_BUFFER_SIZE = 32;
    static constexpr size_t USB_DEVICE_READ_BUFFER_SIZE = 4;

    static_assert(SYSEX_BUFFER_SIZE + 1 <= MidiMerger::MAX_ENTRY_LENGTH,
        "A merger entry must be large enough to fit a SysEx chunk and an End of Exclusive message.");
    static_assert(MidiSource::queueSpaceNeededToParse(
        USB_DEVICE_READ_BUFFER_SIZE, SYSEX_BUFFER_SIZE) <=
        MidiMerger::QUEUE_SIZE,
        "A merger queue must be large enough for the MIDI parsed from a full USB device read buffer.");
    static_assert(MidiSource::queueSpaceNeededToParse(
        USBMidiPacket::MAX_MIDI_SIZE, SYSEX_BUFFER_SIZE) <=
        MidiMerger::QUEUE_SIZE,
        "A merger queue must be large enough to fit the MIDI data contained in a USB MIDI packet.");

    using UARTPort = UARTMidiPort<SYSEX_BUFFER_SIZE>;
    using USBDevicePort =
        USBMidiDevicePort<SYSEX_BUFFER_SIZE, USB_DEVICE_READ_BUFFER_SIZE>;
    using USBHostPort = USBMidiHostPort<SYSEX_BUFFER_SIZE>;

    UARTPort uartPort;
    USBDevicePort usbDevicePort;
    USBHostPort usbHostPort;

    MidiMerger uartOutput;
    MidiMerger usbDeviceOutput;
    MidiMerger usbHostOutput;

    MidiSplitter uartSplitter;
    MidiSplitter usbDeviceSplitter;
    MidiSplitter usbHostSplitter;

    MidiReceiver usbHostReceivers[CFG_TUH_MIDI][USB_MIDI_HOST_MAX_CABLES] = {};

    MidiPorts() = default;
    MidiPorts(const MidiPorts&) = delete;

    static MidiReceiver receiverFor(MidiSplitter& splitter) {
        return MidiReceiver{
            utils::bind<&MidiSplitter::receiveMessage>(&splitter),
            utils::bind<&MidiSplitter::receiveSysex>(&splitter),
            utils::bind<&MidiSplitter::hasRoomToParse>(&splitter)};
    }

    void init(UARTConfig uartConfig, uint8_t usbHostDPPin,
        MidiReceiver uartReceiver, MidiReceiver usbDeviceReceiver,
        MidiReceiver usbHostReceiver, MidiReceiver allInputs) {
        uartOutput.output =
            MidiOutput{utils::bind<&UARTPort::write>(&uartPort)};
        usbDeviceOutput.output =
            MidiOutput{utils::bind<&USBDevicePort::write>(&usbDevicePort)};
        usbHostOutput.output =
            MidiOutput{utils::bind<&USBHostPort::write>(&usbHostPort)};

        uartSplitter.init(uartReceiver, allInputs);
        usbDeviceSplitter.init(usbDeviceReceiver, allInputs);
        usbHostSplitter.init(usbHostReceiver, allInputs);

        for (size_t device = 0; device < CFG_TUH_MIDI; device++) {
            for (size_t cable = 0; cable < USB_MIDI_HOST_MAX_CABLES; cable++) {
                usbHostReceivers[device][cable] =
                    receiverFor(usbHostSplitter);
            }
        }

        uartPort.init(receiverFor(uartSplitter), uartConfig);
        usbDevicePort.init(receiverFor(usbDeviceSplitter));
        usbHostPort.init(usbHostDPPin, usbHostReceivers);
    }

    void start() {
        usbDevicePort.start();
        usbHostPort.start();
    }

    void tick() {
        uartPort.tick();
        usbDevicePort.tick();
        usbHostPort.tick();
        uartOutput.tick();
        usbDeviceOutput.tick();
        usbHostOutput.tick();
    }
};
