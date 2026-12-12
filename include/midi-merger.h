// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include <cstring> // memcpy, memmove
#include <optional> // optional, nullopt
#include "midi-output.h"

struct MidiMerger {
    enum EntryKind : uint8_t {
        MESSAGE,
        SYSEX_CHUNK,
        SYSEX_END
    };

    static constexpr uint8_t END_OF_EXCLUSIVE = 0xF7;
    static constexpr size_t ENTRY_HEADER_SIZE = 3;
    static constexpr size_t MAX_ENTRY_LENGTH = 255;
    static constexpr size_t QUEUE_SIZE = 256;
    static constexpr size_t REALTIME_QUEUE_SIZE = 16;

    struct Queue {
        uint8_t bytes[QUEUE_SIZE];
        size_t size;
        size_t headOffset;

        bool isEmpty() const {
            return size == 0;
        }

        size_t freeSpace() const {
            return QUEUE_SIZE - size;
        }

        [[nodiscard]] bool push(uint8_t source, EntryKind kind,
            const uint8_t* data,
            size_t length, bool appendEndOfExclusive = false) {
            size_t entryLength = length + (appendEndOfExclusive ? 1 : 0);
            if (entryLength > MAX_ENTRY_LENGTH ||
                ENTRY_HEADER_SIZE + entryLength > freeSpace()) {
                return false;
            }

            uint8_t* entry = bytes + size;
            entry[0] = source;
            entry[1] = kind;
            entry[2] = (uint8_t) entryLength;
            if (length > 0) {
                memcpy(entry + ENTRY_HEADER_SIZE, data, length);
            }
            if (appendEndOfExclusive) {
                entry[ENTRY_HEADER_SIZE + length] = END_OF_EXCLUSIVE;
            }

            size += ENTRY_HEADER_SIZE + entryLength;
            return true;
        }

        uint8_t headSource() const {
            return bytes[0];
        }

        EntryKind headKind() const {
            return (EntryKind) bytes[1];
        }

        size_t headLength() const {
            return bytes[2];
        }

        const uint8_t* headRemaining() const {
            return bytes + ENTRY_HEADER_SIZE + headOffset;
        }

        size_t headRemainingSize() const {
            return headLength() - headOffset;
        }

        void consume(size_t numBytes) {
            headOffset += numBytes;
            if (headOffset == headLength()) {
                pop();
            }
        }

        void pop() {
            removeAt(0);
            headOffset = 0;
        }

        void removeAt(size_t offset) {
            size_t entrySize = ENTRY_HEADER_SIZE + bytes[offset + 2];
            memmove(bytes + offset, bytes + offset + entrySize,
                size - offset - entrySize);
            size -= entrySize;
        }

        /**
         * @return whether the end of the SysEx message was removed
         */
        [[nodiscard]] bool removeLeadingSysex() {
            while (!isEmpty() && headKind() == SYSEX_CHUNK) {
                pop();
            }

            if (!isEmpty() && headKind() == SYSEX_END) {
                pop();
                return true;
            }

            return false;
        }

        [[nodiscard]] Queue extractEntriesFrom(uint8_t source) {
            Queue extracted = {};
            size_t offset = 0;
            while (offset < size) {
                const uint8_t* entry = bytes + offset;
                size_t entrySize = ENTRY_HEADER_SIZE + entry[2];
                if (entry[0] != source) {
                    offset += entrySize;
                    continue;
                }

                memcpy(extracted.bytes + extracted.size, entry, entrySize);
                extracted.size += entrySize;
                removeAt(offset);
            }

            return extracted;
        }
    };

    MidiOutput output;
    Queue ownerQueue = {};
    Queue waitingQueue = {};
    uint8_t realtimeBytes[REALTIME_QUEUE_SIZE] = {};
    size_t numRealtimeBytes = 0;
    std::optional<uint8_t> owner = std::nullopt;
    bool isSysexOpen = false;
    bool needsEndOfExclusive = false;
    uint8_t discardedSysexSources[32] = {};
    size_t numBytesDropped = 0;

    static constexpr size_t queueSpaceNeededToParse(size_t numInputBytes,
        size_t sysexChunkSize) {
        // An input byte can complete a two-byte message, such as a Program Change with running status.
        size_t spacePerInputByte = ENTRY_HEADER_SIZE + 2;
        // The input can complete a SysEx chunk that started with earlier input and then end the SysEx message with an End of Exclusive appended by the merger.
        size_t sysexSpace = 2 * ENTRY_HEADER_SIZE + sysexChunkSize + 1;
        return numInputBytes * spacePerInputByte + sysexSpace;
    }

    bool hasRoomToParse(size_t numInputBytes, size_t sysexChunkSize) const {
        size_t queueSpace = queueSpaceNeededToParse(numInputBytes,
            sysexChunkSize);
        return ownerQueue.freeSpace() >= queueSpace &&
            waitingQueue.freeSpace() >= queueSpace &&
            REALTIME_QUEUE_SIZE - numRealtimeBytes >= numInputBytes;
    }

    static bool isRealtime(const uint8_t* bytes, size_t size) {
        return size == 1 && bytes[0] >= 0xF8;
    }

    void writeMessage(uint8_t source, const uint8_t* bytes, size_t size) {
        if (isRealtime(bytes, size)) {
            writeRealtime(bytes[0]);
            return;
        }

        writeEntry(source, MESSAGE, bytes, size);
    }

    void writeSysexChunk(uint8_t source, const uint8_t* bytes, size_t size) {
        writeEntry(source, SYSEX_CHUNK, bytes, size);
    }

    void endSysex(uint8_t source, const uint8_t* bytes, size_t size) {
        writeEntry(source, SYSEX_END, bytes, size);
    }

    void writeRealtime(uint8_t byte) {
        if (numRealtimeBytes == REALTIME_QUEUE_SIZE) {
            numBytesDropped++;
            return;
        }

        realtimeBytes[numRealtimeBytes] = byte;
        numRealtimeBytes++;
        flush();
    }

    static bool lacksEndOfExclusive(EntryKind kind, const uint8_t* bytes,
        size_t size) {
        return kind == SYSEX_END &&
            (size == 0 || bytes[size - 1] != END_OF_EXCLUSIVE);
    }

    static uint8_t sourceMask(uint8_t source) {
        return (uint8_t) (1 << (source % 8));
    }

    bool isDiscardingSysexFrom(uint8_t source) const {
        return discardedSysexSources[source / 8] & sourceMask(source);
    }

    void startDiscardingSysexFrom(uint8_t source) {
        discardedSysexSources[source / 8] |= sourceMask(source);
    }

    void stopDiscardingSysexFrom(uint8_t source) {
        discardedSysexSources[source / 8] &= (uint8_t) ~sourceMask(source);
    }

    void writeEntry(uint8_t source, EntryKind kind, const uint8_t* bytes,
        size_t size) {
        if (isDiscardingSysexFrom(source)) {
            if (kind == SYSEX_CHUNK) {
                return;
            }

            stopDiscardingSysexFrom(source);
            if (kind == SYSEX_END) {
                return;
            }
        }

        bool appendEndOfExclusive = lacksEndOfExclusive(kind, bytes, size);
        bool queued = queueEntry(source, kind, bytes, size,
            appendEndOfExclusive);
        if (!queued && cutSysexFor(source)) {
            queued = queueEntry(source, kind, bytes, size,
                appendEndOfExclusive);
        }

        if (!queued) {
            numBytesDropped += size;
        }

        flush();
    }

    [[nodiscard]] bool queueEntry(uint8_t source, EntryKind kind, const uint8_t* bytes,
        size_t size, bool appendEndOfExclusive) {
        if (!owner) {
            owner = source;
        }

        Queue& queue = owner == source ? ownerQueue : waitingQueue;
        return queue.push(source, kind, bytes, size, appendEndOfExclusive);
    }

    [[nodiscard]] bool cutSysexFor(uint8_t source) {
        bool isOwnerInSysex = isSysexOpen ||
            (!ownerQueue.isEmpty() && ownerQueue.headKind() != MESSAGE);
        if (!owner || owner == source || !isOwnerInSysex) {
            return false;
        }

        if (!ownerQueue.removeLeadingSysex()) {
            startDiscardingSysexFrom(*owner);
        }

        needsEndOfExclusive = needsEndOfExclusive || isSysexOpen;
        isSysexOpen = false;
        flush();
        return true;
    }

    void tick() {
        flush();
    }

    void flush() {
        if (!flushRealtimeBytes()) {
            return;
        }

        if (!flushEndOfExclusive()) {
            return;
        }

        while (flushOwnerQueue() && !isSysexOpen) {
            owner = std::nullopt;
            if (waitingQueue.isEmpty()) {
                return;
            }

            owner = waitingQueue.headSource();
            ownerQueue = waitingQueue.extractEntriesFrom(*owner);
        }
    }

    [[nodiscard]] bool flushRealtimeBytes() {
        if (numRealtimeBytes == 0) {
            return true;
        }

        size_t written = output.write(realtimeBytes, numRealtimeBytes);
        memmove(realtimeBytes, realtimeBytes + written,
            numRealtimeBytes - written);
        numRealtimeBytes -= written;
        return numRealtimeBytes == 0;
    }

    [[nodiscard]] bool flushEndOfExclusive() {
        if (needsEndOfExclusive &&
            output.write(&END_OF_EXCLUSIVE, 1) == 1) {
            needsEndOfExclusive = false;
        }

        return !needsEndOfExclusive;
    }

    [[nodiscard]] bool flushOwnerQueue() {
        while (!ownerQueue.isEmpty()) {
            EntryKind kind = ownerQueue.headKind();
            size_t remaining = ownerQueue.headRemainingSize();
            size_t written = output.write(ownerQueue.headRemaining(), remaining);

            if (written > 0 && kind != MESSAGE) {
                isSysexOpen = true;
            }

            ownerQueue.consume(written);
            if (written < remaining) {
                return false;
            }

            if (kind == SYSEX_END) {
                isSysexOpen = false;
            }
        }

        return true;
    }
};
