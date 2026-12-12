// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "clock.h"
#include "console.h"
#include "midi-ports.h"
#include "midi-receiver.h"
#include "midi-stream.h"
#include "output-pins.h"
#include "pico-output-pins.h"
#include "script-host.h"
#include "script-loader.h"
#include "script-outputs.h"
#include "script-ports.h"
#include "script.h"
#include "status-lights.h"
#include "terminal.h"
#include "uart-midi-port.h"
#include "usb-midi-device-port.h"
#include "usb-midi-host-port.h"
#include "usb-serial-terminal.h"
#include "utils/callback.hpp"

#define CPU_CLOCK_SPEED_KHZ 240000

#define MIDI_UART_NUM 1
#define MIDI_UART_TX_GPIO 4
#define MIDI_UART_RX_GPIO 5
#define USB_HOST_DP_GPIO 12
#define MAIN_LED_GPIO 25
#define NOTE_LED_GPIO 24

MidiPorts midiPorts;
ScriptPorts scriptPorts;
ScriptHost scriptHost;
Console console;
StatusLights statusLights;
USBMidiDevicePortCallbacks& usbMidiDevicePortCallbacks =
    midiPorts.usbDevicePort.callbacks;
USBMidiHostPortCallbacks& usbMidiHostPortCallbacks =
    midiPorts.usbHostPort.callbacks;

int main() {
    set_sys_clock_khz(CPU_CLOCK_SPEED_KHZ, true);

    UARTConfig uartConfig = {
        .uartNum = MIDI_UART_NUM,
        .txGPIO = MIDI_UART_TX_GPIO,
        .rxGPIO = MIDI_UART_RX_GPIO
    };

    statusLights.init(OutputPins{utils::bind<PicoOutputPins::configure>(),
        utils::bind<PicoOutputPins::write>()}, MAIN_LED_GPIO, NOTE_LED_GPIO);
    midiPorts.init(uartConfig, USB_HOST_DP_GPIO,
        ScriptPorts::receiverFor(scriptPorts.uartInput),
        ScriptPorts::receiverFor(scriptPorts.usbDeviceInput),
        ScriptPorts::receiverFor(scriptPorts.usbHostInput),
        MidiReceiver{utils::bind<&StatusLights::showNotes>(&statusLights)});
    scriptPorts.init(midiPorts.uartOutput, midiPorts.usbDeviceOutput,
        midiPorts.usbHostOutput, Script{utils::bind<&ScriptHost::receiveMessage>(&scriptHost)},
        MidiStream{utils::bind<&ScriptLoader::receiveSysex>(
            &scriptHost.loader)});
    console.init(Terminal{utils::bind<USBSerialTerminal::isConnected>(),
        utils::bind<USBSerialTerminal::write>()});
    scriptHost.init(Clock{utils::bind<time_us_64>()}, console,
        ScriptOutputs{
            MidiStream{utils::bind<&ScriptPorts::Source::write>(
                &scriptPorts.uartSource)},
            MidiStream{utils::bind<&ScriptPorts::Source::write>(
                &scriptPorts.usbDeviceSource)},
            MidiStream{utils::bind<&ScriptPorts::Source::write>(
                &scriptPorts.usbHostSource)}},
        MidiStream{utils::bind<&ScriptPorts::Source::write>(
            &scriptPorts.replySource)});

    statusLights.start();
    midiPorts.start();
    statusLights.showScriptStatus(scriptHost.start());

    while (true) {
        midiPorts.tick();
        console.tick();
        statusLights.tick(time_us_64());
    }

    return 0;
}
