// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

import { test } from "node:test";
import assert from "node:assert/strict";
import { buildMessage, Command, readMessage, Status } from "../site/youme-protocol.js";
import { sendScript } from "../site/send-script.js";

const SOURCE = new TextEncoder().encode("var a;");

function receive(input, data) {
    input.dispatchEvent(Object.assign(new Event("midimessage"), {data}));
}

function fakeInput(open = () => Promise.resolve()) {
    return Object.assign(new EventTarget(), {open});
}

function fakeBoard(statuses = {}) {
    const board = {sent: [], input: fakeInput()};
    board.output = {
        send(message) {
            const request = Uint8Array.from(message);
            board.sent.push(request);
            const command = readMessage(request).command;
            const status = statuses[command] ?? Status.SUCCESS;
            setTimeout(() => receive(board.input, buildMessage(command, Uint8Array.of(status))));
        }
    };
    return board;
}

test("sendScript sends each request and reports each reply", async () => {
    const board = fakeBoard();
    const replies = [];

    const succeeded = await sendScript(SOURCE, board.output, board.input,
        (command, status) => replies.push([command, status]));

    assert.equal(succeeded, true);
    assert.deepEqual(board.sent, [
        Uint8Array.of(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x01, 0x00, 0x06, 0x00, 0x00, 0x00, 0xF7),
        Uint8Array.of(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x02, 0x00, 0x76, 0x61, 0x72, 0x20, 0x61, 0x3B, 0xF7),
        Uint8Array.of(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x03, 0x0B, 0x37, 0x0C, 0x7D, 0x7C, 0xF7)
    ]);
    assert.deepEqual(replies, [
        [Command.BEGIN, Status.SUCCESS],
        [Command.DATA, Status.SUCCESS],
        [Command.END, Status.SUCCESS]
    ]);
});

test("sendScript stops at the first reply that isn't success", async () => {
    const board = fakeBoard({[Command.BEGIN]: Status.TOO_LARGE});
    const replies = [];

    const succeeded = await sendScript(SOURCE, board.output, board.input,
        (command, status) => replies.push([command, status]));

    assert.equal(succeeded, false);
    assert.equal(board.sent.length, 1);
    assert.deepEqual(replies, [[Command.BEGIN, Status.TOO_LARGE]]);
});

test("sendScript throws when a request gets no reply", async () => {
    const silentOutput = {send() {}};

    await assert.rejects(
        sendScript(SOURCE, silentOutput, fakeInput(), () => {}, 10),
        {message: "The board didn't reply to the begin request."});
});

test("sendScript throws when the board's input doesn't open", async () => {
    const board = fakeBoard();
    const neverOpens = fakeInput(() => new Promise(() => {}));

    await assert.rejects(
        sendScript(SOURCE, board.output, neverOpens, () => {}, 10),
        {message: "The board's MIDI input didn't open."});
    assert.equal(board.sent.length, 0);
});
