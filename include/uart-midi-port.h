// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t, UINT8_MAX
#include "midi_uart_lib.h"
#include "pico/time.h"
#include "midi-port.h"
#include "midi-receiver.h"

struct UARTConfig {
    uint8_t uartNum;
    uint8_t txGPIO;
    uint8_t rxGPIO;
};

static const UARTConfig DEFAULT_UART_CONFIG = {
    .uartNum = 1,
    .txGPIO = 6,
    .rxGPIO = 7
};

template<size_t sysexBufferSize = 32,
    size_t readBufferSize = 4>
struct UARTMidiPort: public MidiPort<sysexBufferSize, readBufferSize> {
    void* midi_uart;

    void init(MidiReceiver midiReceiver,
        UARTConfig uartConfig = DEFAULT_UART_CONFIG) {
        this->midi_uart = midi_uart_configure(
            uartConfig.uartNum, uartConfig.txGPIO, uartConfig.rxGPIO);
        this->input.init(midiReceiver);
    }

    void tick() {
        read();
    }

    inline size_t readBlock() {
        return midi_uart_poll_rx_buffer(midi_uart,
            this->readBuffer, readBufferSize);
    }

    void read() {
        size_t numBytesRead = readBlock();

        while (numBytesRead > 0) {
            this->input.parse(this->readBuffer, numBytesRead, time_us_32());

            numBytesRead = readBlock();
        }
    }

    // The UART library can write at most UINT8_MAX bytes per call.
    size_t write(const uint8_t* buffer, size_t numBytes) {
        uint8_t length = numBytes > UINT8_MAX ? UINT8_MAX : (uint8_t) numBytes;
        size_t bytesWritten = midi_uart_write_tx_buffer(midi_uart, buffer,
            length);
        midi_uart_drain_tx_buffer(midi_uart);

        return bytesWritten;
    }
};
