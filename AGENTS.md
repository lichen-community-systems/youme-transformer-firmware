# YouMe Transformer Firmware Agent Guide

## Build and test

Before building, initialize the submodules, as described in [Clone and Update Required Submodules](README.md#clone-and-update-required-submodules). Run the commands in this section from the repository root.

The flake's development shell provides the tools that the project's scripts need. Run each build and test command in it. If direnv has not loaded the shell, run the command through `nix develop`, for example:

```sh
nix develop --command ./run-tests.sh
```

To build without Nix, install the toolchain and set its environment variables, as described in [Compiling the YouMe Transformer Firmware](README.md#compiling-the-youme-transformer-firmware). A build directory keeps the toolchain it was configured with, so run `./clean.sh` when switching between the Nix shell and a local toolchain.

Build and test through the project scripts. Do not call a compiler directly.

Run the host tests. The script passes its arguments to `ctest`, and `-V` prints the result of each test.

```sh
./run-tests.sh
```

[Measure the host test coverage](README.md#measure-the-host-tests-coverage):

```sh
./measure-coverage.sh
```

Compile the firmware. The script passes its arguments to CMake: `-DCMAKE_BUILD_TYPE=Release` selects a release build, `-DPICO_DEOPTIMIZED_DEBUG=1` selects an unoptimized debug build, and `-DBUILT_IN_SCRIPT=path/to/script.js` selects the script that the build compiles into the firmware, which is described in [The Built-in Script](README.md#the-built-in-script). The CMake build also regenerates the Micro QuickJS headers, which is described in [Generating the Micro QuickJS Headers](README.md#generating-the-micro-quickjs-headers).

```sh
./compile.sh
```

Remove the build directories:

```sh
./clean.sh
```

A change is complete only when the firmware compiles without new compiler warnings and every host test passes. Both builds compile the project source code with `-Wall`, `-Wextra`, `-Wpedantic`, `-Wdouble-promotion`, `-Wshadow`, `-Wconversion`, and `-Wsign-conversion`. The host tests run under AddressSanitizer and UndefinedBehaviorSanitizer. Sanitizer errors will cause a test to fail.

After changing `flake.nix`, evaluate it on every platform:

```sh
nix flake check --no-build --all-systems
```

Nix includes only files tracked by Git in the flake, so tell the developer which new files to stage.

Add build tools to the flake's development shell, not to the `Dockerfile`. The Docker image runs its commands in that shell.

### Flash

Flash the board only when the developer asks. Flashing with a debug probe requires an RP2350-compatible OpenOCD at `PICO_OPENOCD_PATH`, which the Nix shell does not provide. Flash a compiled build with a debug probe:

```sh
./flash-firmware.sh build/youme-transformer.elf
```

To flash over USB with picotool instead, pass `--usb`. The script restarts the running firmware in BOOTSEL mode, and if the firmware doesn't respond, it asks the developer to put the board in BOOTSEL mode. If more than one board is connected, set `PICO_BOARD_SERIAL` to the board's USB serial number.

```sh
./flash-firmware.sh --usb build/youme-transformer.elf
```

On macOS, compile, flash, and open the board's USB serial console in `tio`:

```sh
./flash-and-monitor.sh
```

Load a script onto the board only when the developer asks. The script builds a tool that stores the script on the board and prints each reply. Pass `--clear` instead of a path to remove the stored script:

```sh
./load-youme-script.sh scripts/transpose.js
```

### Web page

`tools/web/` contains a web page that stores a script on a board with Web MIDI. Its JavaScript implements the SysEx protocol separately from the firmware's C++, so a change to the protocol must be made in both, and each test suite must check the examples in `docs/sysex-protocol.md`. `./run-tests.sh` runs its tests with Node's test runner, and `npm test` in `tools/web/` runs them alone. Serve the page from `tools/web/`:

```sh
npm start
```

## Test-driven method

Implement functionality test-first. Write one test at a time, watch it fail, and make it pass before writing the next. Tests assert observable behaviour, such as a function's return value or the messages that a parser passes to its callbacks, and never internal state.

The host tests use the Unity framework in `lib/unity`. Each `tests/test-*.c` or `tests/test-*.cpp` file builds into its own test program, with its own `main()`. Add the source files under test to the `firmware-host` library in `tests/CMakeLists.txt`. Keep code that needs tests separate from code that calls the Pico SDK or TinyUSB, so that it builds on the host.

Code that calls Micro QuickJS' API can be built on the host. The host tests compile Micro QuickJS with `DEBUG_GC`, which moves every object at each allocation. As a result, tests will fail if code uses a `JSValue` after its object is moved. `src/js-stdlib.c` calls the Pico SDK, so it can't be used on the host. Instead, host tests use Micro QuickJS's `mqjs` REPL standard library instead of the firmware's. JavaScript in the tests cannot, as a result, call firmware functions such as `midiOutputs.trs.send()`. The host tests compile `src/js-engine-bindings.cpp`, so a test can call `js_sendMIDI()` and `js_write_console()` directly. `jsLog_text()` returns text written by the engine and `console.log` since the last `jsLog_clear()`. Text written by the engine also reaches the `ScriptConsole` passed to `JSEngine::init()`.

### Test procedure

1. Add a test function whose body passes vacuously, such as `TEST_PASS();`, and register it in `main()` with `RUN_TEST`. Run `./run-tests.sh -V`, and confirm that the test appears in the output. Unity runs only registered tests, so this step catches a missing `RUN_TEST`.
2. Replace the vacuous body with assertions about the expected behaviour, then run the tests and watch the new test fail. A compile error counts as a failure when the function under test is not yet declared in the header.
3. Write the minimum implementation that makes the test pass.
4. Refactor only after the test passes.

If the behaviour already exists, for example when you add tests before a refactor, the test may pass at step 2. Say so when you report the work.

When every host test passes, compile the firmware.

## Third-party and generated code

Each directory in `lib/` is a third-party submodule. Do not change files in `lib/`. To change the MIDI parser, change it in the signaletic-midi-parser repository first, and then update `lib/signaletic-midi-parser`.

The CMake build generates `include/js-stdlib-table.h` and `include/mquickjs_atom.h`. Do not edit them. To change the JavaScript standard library, edit `src/code-generation/generate-js-stdlib.c` and run the build.

## Code conventions

New code should match the style of the existing code. Where existing code does not follow one of these rules, new code nonetheless should. For anything these rules do not cover, follow the formatting of the surrounding file.

### Formatting

- Indent with four spaces.
- Write pointer declarations as `float* foo`, not `float *foo`.
- Use single spaces between tokens. Do not align declarations, `=` signs, values, or comments across lines.
- Keep functions small, and build larger functions from helpers. Separate functions with a blank line.

### Naming

- Do not encode units in identifier names. Name a variable `timeout`, not `timeoutMs`, and give its unit in a unit note, as described in [Documentation](#documentation).
- In C++, name types in UpperCamelCase, and functions and variables in lowerCamelCase.
- `src/js-stdlib.c` implements Micro QuickJS bindings and uses Micro QuickJS's `js_` snake_case names.

Name a function for what it does, and reserve `tick()` for one kind of function:

- `tick()` is called once per loop iteration, returns nothing, takes at most the current time, and changes only its component's own state or performs its component's own operations.
- A function that answers a question about its component, and changes nothing, is named as the question, such as `isNoteOff(message)` or `hasReceiver()`.
- A function that changes its component's state and returns a result is named for the result, with a verb that shows the change, such as `takeDueEvent(now)` or `nextMessage(...)`. In C++, mark it `[[nodiscard]]`, because a discarded result is lost. Keep the change and the result in one function when the caller must act on the result.
- A function that acts on another component's data is named for what it does with the data, such as `check(status)` or `follow(clock)`.

### Types

- Use fixed-width types such as `int16_t` and `uint32_t` instead of platform-dependent types such as `short`, `long`, and `int`. Use a platform-dependent type only where the language or a library's API requires one, such as the return type of `main()` or the `int*` arguments used by Micro QuickJS's `JS_ToInt32()`. The ARM toolchain defines `int32_t` as `long`, so an `int32_t*` cannot be passed where an API takes an `int*`.
- In C, declare structs as `struct foo {}`. Use `typedef` only when it is necessary.
- In C++, declare types with `struct`, not `class`, and keep their members public.
- In C++, give a value that may be absent the type `std::optional`, instead of reserving a value such as `-1` or `0xFF` to mean that there is none. A pointer already uses `nullptr` to mean none. Read an optional with `*` after checking it, or with `value_or()`. Do not call `value()`, because the firmware is compiled without exceptions, so `value()` on an empty optional aborts the program.
- In C++, when a caller needs the reason that a value is absent, return a `utils::Result` from lichen-cpp. Its `value` is a `std::optional`, and its `status` is the operation's status, which is `Ok` when the operation succeeds.
- Use 32-bit `float` for audio samples. Use `double` in the audio path only when `float` cannot meet a specific quality requirement.

### Includes

- Include the header for each definition a file uses instead of relying on transitive includes. A source file may rely on the headers included by its own header file, such as `src/js-stdlib.c` on `include/js-stdlib.h`. A library's umbrella header, such as `tusb.h` or `pico/stdlib.h`, counts as declaring the library's definitions. C++ files include Micro QuickJS through `js-stdlib.h`.
- Follow each standard library `#include` with a comment on the same line that lists the definitions the file uses from it, such as `#include <cstdint> // uint8_t, SIZE_MAX`.

### C modules

A C module has a header in `include/` and a source file in `src/`, such as `include/js-stdlib.h` and `src/js-stdlib.c`.

- Stateless functions do not keep state or allocate memory.
- A stateful object keeps its state in a struct with an UpperCamelCase name, such as `struct sig_MidiParser` in `lib/signaletic-midi-parser`. The caller allocates the struct. The object's `_init(self, ...)` function zeroes the state and stores configuration, and does not allocate memory. The object's other functions update the state.

#### Inline functions

Define small stateless functions, and the small functions of stateful objects, as inline so that the compiler can inline calls to them from any file. For a module with the header `include/foo.h` and the source file `src/foo.c`:

1. Declare the function with `inline` in `include/foo.h`, above the banner comment that marks the inline definitions.
2. Define the function body with `inline` in `include/foo.h`, below the banner. Every function definition follows every declaration, so a function can call any declared function.
3. Declare the function with `extern inline`, without a body, in `src/foo.c`.

The `extern inline` declaration makes `src/foo.c` contain the function's only external definition. Callers use the external definition when the compiler does not inline a call, such as at `-O0`. No other file may declare an inline function with `extern`.

Every declaration of an inline function in the header must include `inline`. If one declaration omits it, every file that includes the header contains an external definition, and linking fails with duplicate symbols.

C and C++ files both include these headers, so an inline function's body must compile as both C11 and C++20:

- Do not rely on implicit conversion from `void*`. C++ does not convert it implicitly.
- Refer only to functions, objects, and macros provided by the header. C does not allow an inline definition to refer to an identifier declared `static`, so define constants that are used by inline functions as macros or enumeration constants.
- Do not define `static` variables.

Larger functions, and helpers called only from `src/foo.c`, can instead have a plain declaration in `include/foo.h` and an `extern inline` definition in `src/foo.c`. The compiler can then inline them within `src/foo.c` only.

This pattern requires C99 or later inline semantics. Do not compile with `-std=gnu89` or `-fgnu89-inline`.

### Micro QuickJS bindings

Micro QuickJS's garbage collector moves objects whenever the engine allocates, which is described in [Memory handling](lib/mquickjs/README.md#memory-handling). Treat any API call as able to allocate unless `lib/mquickjs/mquickjs.h` says otherwise.

- Do not keep a `JSValue` in a C variable across a call that can allocate. Register it with `JS_PushGCRef`, and release registrations with `JS_PopGCRef` in the reverse order.
- In a C function that JavaScript calls, read each argument from `argv` when it is needed, instead of copying it. The engine updates `argv` when objects move.
- Use a string from `JS_ToCStringLen` or `JS_ToCString` before the next call that can allocate.
- Call JavaScript functions through `JSEngine::applyFn`, which registers its arguments and reports uncaught exceptions.
- Check each API result with `JS_IsException`. A C function that JavaScript calls returns `JS_EXCEPTION` to pass an error on.

### Comments

- Write comments with `//`. Use `/* ... */` only for a comment inside an expression, such as `(1u << 24) /* FZ */`.
- Put a comment on the line above the declaration or statement it describes. Do not use trailing comments, except after a standard library `#include`, as described in [Includes](#includes).
- Do not add section-header comments. A blank line is enough to separate functions. The one exception is the banner in a C module's header that marks where the inline function definitions begin.

Write only the comments that are allowed by [Documentation](#documentation).

## Constraints in code

In C and C++, express calling rules in the code where practical. Write a doc comment only for a constraint that cannot be expressed in code. An execution context is the situation that code runs in: a core, the main loop, an interrupt handler, or TinyUSB's callbacks.

- Components declare what they need from other components as role types ("views" of components that provide a partial or use-specific subset of a component's functionality), values, or references to whole components that they use broadly. A component never depends on which components use it.
- A role type is a small struct of `utils::Callback`s from lichen-cpp, defined in its own header and named for its role in the domain, such as `MidiOutput`, rather than for a mechanism.
- The application builds each role from the component that provides the required functionality. That component never includes the role's header. A role for one execution context is built only from that context's struct.
- Bind a role's callback to a component's method with `utils::bind<&Type::method>(&component)`, and to a free or static function with `utils::bind<function>()`. Tests bind fakes the same way.
- `init()` initializes a component from configuration, hardware, and dependencies. An initialization function stores dependencies without calling them, and does not call other components. It may return a value produced during initialization, such as the board's ID, which a dependent component takes in its own `init()` function.
- Separate allocation from initialization. Do not write a constructor with a body. A default member initializer gives only a constant value, such as `= {}` or a callback bound to a static function, and never refers to another member. `init()` does the rest of the initialization. A struct that deletes its copy constructor declares `X() = default;` so that it can still be allocated statically.
- If `init()` can fail, it returns a status and is marked `[[nodiscard]]`. Its caller passes the status on from its own `init()`, or reports it at start-up.
- Start-up is the point where dependencies are injected. Every component is initialized before any component is started. Start-up launches cores, starts the USB stacks, and starts timers. Components call each other only after start-up is complete. Start-up itself may use a component once the component is initialized.
- Declare each subsystem's components and roles in one struct, bound at compile time.
- When more than one execution context uses something, such as a queue between the cores or a component called by both an interrupt handler and the main loop, give it one nested struct for each context, named for the context, with only that context's operations. Store each struct once, pass it by reference, and give each context's entry function only its own structs. Delete the copy constructor of a struct that contains a queue's reader or writer, or whose functions are bound as callbacks.
- Keep components statically allocated, with public members, and add no templates for these rules.

## Documentation

Write only these:

- The commands needed to build, flash, and use the firmware, each with a one-clause lead-in.
- Doc comments for constraints that cannot be expressed in code, as described in [Constraints in code](#constraints-in-code). Examples include values that must match another component, hardware limits, lifetimes, the context of an entry point that cannot take parameters, such as an interrupt handler or a TinyUSB callback, and intended behaviour that looks like a bug. Use one sentence for each.
- A one-line unit note, such as `// Microseconds.`, where a name does not make the unit obvious.
- The comment after each standard library `#include`, as described in [Includes](#includes).
- A reference for each interface used by programs outside the firmware, such as the SysEx protocol in `docs/sysex-protocol.md`. Write only its essential details, such as message formats, byte values, and examples, and leave explanations and other prose to the developer. Give each format an example, and use prose only for what the examples cannot show. Give each part of the reference its own heading. Put each sequence of messages in a code block, with one message per line. Update it when the interface changes.

Do not write doc comments or documentation that describe how code works or what it does, even where neighbouring declarations have them. Keep the firmware's architecture out of this repository's documentation.

These rules limit what you add. They do not apply to comments and documentation that already exist:

- Keep existing comments and documentation, even where they describe how code works. Do not remove, reword, or move them unless the developer asks.
- If a change makes an existing comment inaccurate, change only the inaccurate words, and tell the developer what you changed.
- When you delete code, delete the comments that describe only that code.
- Comments that you added earlier in the same task do not count as existing.

## Writing documents and comments

Describe how things work now and what to do. When you revise a document or comment, replace the old wording instead of describing what changed. Do not write "This replaces the earlier approach" or "Previously this section said X." Leave comparisons with earlier designs out of READMEs, plans, specs, and comments. Decision records such as ADRs, changelogs, and postmortems may discuss earlier choices.

Explain the reason for an implementation only when the reason is a constraint. Discuss alternatives with the developer while a decision is open.

Follow the purpose of a request about form, not only its wording. When the developer asks for a format, such as tables, use it for the content that it suits, and give the rest the form that suits it. Tell the developer where you did.

- Use concrete nouns and verbs, such as "includes" rather than "carries" and "provides" rather than "exposes". Keep technical terms that make the meaning clearer.
- Do not write sentences that repeat a heading, command, or nearby explanation. Do not write comments that restate the next line of code.
- Put prerequisites before commands. Say where to run each command and what each argument or environment variable selects. Put each step of a multi-step procedure in its own code block. Check paths and examples against the implementation.
- Do not put comments in console examples. Describe the command in the sentence before its code block.
- Use a table only for data that has the same fields in every row, such as byte values, message formats, or examples. Write rules, procedures, and explanations as sentences or lists. Do not put a rule in a table's row or column heading.
- Distinguish what is intended from what has been tested. A successful build does not show that the firmware works.
- Explain each thing in one place, and link to it from elsewhere.
- When the developer says a passage is unclear, restructure it rather than rewording it, and check whether nearby sections have the same problem.
- Use the serial comma: "words, images, and credits."
- In Markdown files, GitHub issues, pull request descriptions, and comments, put each paragraph and each list item on a single line. Do not wrap lines at a fixed width. Reflow an existing wrapped paragraph only when you revise it.
- Use only ASCII characters in documentation and code comments. Write "section", "by", "->", and "--" instead of symbols such as `§`, `×`, `→`, and `—`.

### Sentence structure

Ascribe an action only to the component, program, or person that performs it, never to a condition, measurement, or data structure. Use the passive voice when the actor doesn't matter, such as in a description of a data format. Put a condition in an "if" or "when" clause, which may come first. Refer to other documents in the passive voice: "which is described in [Generating the Micro QuickJS Headers]", not "which [Generating the Micro QuickJS Headers] describes." Keep sentences short. Define each term in its own sentence, and avoid long chains of qualifications.

- Not "A full buffer triggers a chunk callback," but "When the SysEx buffer is full and another byte arrives, the parser passes the buffer's contents to the chunk callback."
- Not "Unmounted ports drop writes," but "If the USB device port is not mounted, its `write()` function discards the bytes without counting them as dropped."

### Describing code

Describe what code does for a reader who has not seen it, not how it is written. Reread each description without the code open, and rewrite any phrase that only makes sense with it open.

- Say what a value means, not the name of the variable that contains it. Not "the parser's `runningStatusByte`," but "the status byte of the most recent channel message."
- Give each condition or consequence its own sentence, rather than chaining a function's checks in the order it runs them. Not "It dispatches realtime bytes immediately and drops data bytes without a running status," but "The parser passes each realtime byte to the message callback as soon as it arrives. Data bytes that arrive when there is no running status are discarded."
- Pair each action with what causes it. Not "The parser starts or ends SysEx messages," but "The parser starts a SysEx message when it receives `0xF0`, and ends it when it receives End of Exclusive or another non-realtime status byte."

### Word choice

- Avoid jargon such as "load-bearing". Use a plain word such as "essential", or state the consequence.
- Use "codec" only for audio, video, image, or similar media formats.
- Avoid "owns", "owned by", and "ownership", except for memory ownership in languages that define it, such as Rust, and for money, property, and rights such as copyright. Use the verb that describes the relationship, such as contains, declares, defines, runs, handles, decides, or is responsible for.
- Do not use "holds" or "carries" to mean "contains". Use "contains" or a more specific verb.
- Do not use "hand-off" as a noun. Name the thing, such as a channel or a queue, or use the verb "hand off".

## Git

Leave staging and committing to the developer unless they ask. When you stage, name each path. Do not run `git add -A` or stage files broadly.

When the developer asks for a commit, use the commit message they provide. Do not write commit messages, even when asked to.

Check moves and renames with read-only commands such as `git status`, `git diff`, and `ls`. If the index must record a rename, such as a moved directory or a submodule, stage only that path and tell the developer.
