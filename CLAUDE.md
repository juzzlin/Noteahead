# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

# Claude Instructions for Noteahead

Noteahead is a MIDI tracker and sequencer for Linux, written in **Qt/QML** and **C++20**.

## Build & Test

- **Initial configure**: `cd build && cmake -GNinja ..` (from repo root: `cmake -GNinja -B build`)
- **Build**: `cmake --build build`
- **Run tests**: `ctest --test-dir build`
- **Run a single test**: `ctest --test-dir build -R <test_name>` (e.g., `-R xml_serialization_test`)
- **Create Debian package**: `cd build && cpack -G DEB`

Always build and run tests after making changes. Fix all failures before reporting done.

## Architecture

The codebase is split into five layers. Logic must never leak upward (domain knows nothing about application or view).

### `src/domain/` — Pure business logic, no Qt/UI dependencies

- **`tracker/`** — Core data model: `Song` → `Track` → `Pattern` → `Column` → `Line` → `NoteData`. Also: `Event`, `ColumnSettings`, `Instrument`, `InstrumentSettings`, `Interpolator`, `PlayOrder`, `Arpeggiator`.
- **`devices/`** — The `Device` base, `DrumPadDevice` and `DeviceFactory`. The devices themselves are plugins; see `src/plugins/`.
- **`effects/`** — The `Effect` base, `EffectRack` and `EffectFactory`. The effects themselves are plugins; see `src/plugins/`.
- **`dsp/`** — Heavy DSP components (chorus, clipper, compressor, EQ, reverb, ADSR, LFO, filters, oscillators).
- **`midi/`** — MIDI data types (`MidiCcData`, `PitchBendData`, `MidiNoteData`).

### `src/application/` — Orchestration; bridges domain and view

- **`service/`** — High-level services: `EditorService` (editing, undo/redo), `PlayerService`/`PlayerWorker` (playback thread), `MidiService`, `MixerService`, `AudioService`, `RenderService`, `SelectionService`, `AutomationService`, `SideChainService`, etc.
- **`models/`** — `QAbstractListModel` subclasses for QML: `NoteColumnModel` (tracker rows), `TrackSettingsModel`, `ColumnSettingsModel`, `MidiCcAutomationsModel`, etc.
- **`command/`** — Undo/Redo via `Command` interface, `CompositeCommand`, `NoteEditCommand`, `AutomationCommand`, `UndoStack`. All note edits in `EditorService` push commands here.

### `src/infra/` — External system adapters

- **`xml/`** — `ProjectReader`/`ProjectWriter` wrapping Qt XML. Serialization entry points for `Song`.
- **`midi/`** — RtMidi backend, MIDI file export/import.
- **`audio/`** — RtAudio/JACK backend, audio recording.

### `src/view/` — Pure presentation; no logic

- **`controllers/`** — Thin `QObject` bridges exposing domain services to QML via `Q_INVOKABLE` and `Q_PROPERTY` (e.g., `EffectRackController`, `DeviceRackController`). The per-device `<Device>DialogModel` classes that live in the plugin folders derive from `DeviceDialogModel`, which is here. Logic stays in services; controllers only translate.
- **`qml/`** — All QML. `Main.qml` is the root. `UiService.qml` is a QML singleton that orchestrates dialog visibility via signals — all dialog open requests flow through it. Dialogs live in `qml/Dialogs/`. The tracker editor lives in `qml/Editor/`.

### `src/plugins/` — Effects and devices in folders of their own

- **`effects/<name>/`** and **`devices/<name>/`** — Everything one effect or device consists of: its domain C++ (presets and helpers included), any application or view C++ of its own (a device's controller, a preview, a renderer), its `<Name>Dialog.qml` with section files, and its tests, one folder each in `unit_tests/`.
- Each file is still built into the library of its layer, so the layer rules above apply inside a folder as well. The folder's `CMakeLists.txt` is one `noteahead_add_effect()` or `noteahead_add_device()` call listing `DOMAIN_SOURCES`, `APPLICATION_SOURCES`, `VIEW_SOURCES` and `QML_FILES`; the functions are in `src/plugins/CMakeLists.txt`.
- What several effects or devices share stays in its layer: `Effect`, `EffectRack`, `Device`, `DrumPadDevice`, the factories and all of `dsp/`.

### `src/common/` — Shared constants and utilities

- **`constants/<topic>_keys.hpp/.cpp`** — XML key strings and application-wide constants, split by topic so that a change rebuilds only what uses it: `application`, `audio`, `language`, `song`, `ui`, `plugin_type` (device names and effect type strings used outside their plugin), `project` (XML keys of the project file's core structure) and `parameter` (parameter keys shared by several plugins). There is no header that includes them all; include only the ones a file needs.
- A key only one plugin uses lives in that plugin's `<name>_keys.hpp/.cpp`, in the same `Constants` namespaces. When a second plugin needs it, move it to `parameter_keys`. Never define the same key twice, and never hardcode key strings outside the `_keys` files.

## Data Flow

**Editing**: User input → `EditorService` → `NoteEditCommand` pushed to `UndoStack` → `Song`/`Column`/`NoteData` mutated → `NoteColumnModel` notified → QML ListView re-renders.

**Playback**: `PlayerService` calls `Song::renderToEvents()` → flat `EventList` → `PlayerWorker::initialize()` → `PlayerWorker` thread loops over tick-keyed `EventMap` → `MidiService` sends MIDI / `MixerService` drives internal devices.

**Tracker cell display**: Each cell in `NoteColumnModel` renders as a single formatted string via `DataRole::Line`. Sub-column focus is tracked by `DataRole::LineColumn` (0 = note, 1–3 = velocity digits, 4–5 = delay digits, 6–8 = pan digits; `EditorService::maxLineColumn()` is the last one). The QML `NoteColumn_LineDelegate` uses pixel-offset rectangles to highlight the focused sub-column.

## XML Serialization

- The project file's number formats and compatibility rules are in `DESIGN.md`: integers for anything with a fixed range (10000 for 1 when normalized), decimals only for automation positions and drawn nodes, and never the system's locale.
- Parameter XML keys must be **generic** (no device/effect prefix). E.g., `"lpfCutoff"`, not `"synthLpfCutoff"`.
- When renaming a key, register the old name(s) as legacy names in the `Parameter` constructor's `LegacyNameList`. `ParameterContainer` maps legacy names at deserialization time.
- Every renamed key must have a corresponding legacy-name round-trip test in `xml_serialization_test`.
- A file's root element gets its application name, version and Git commit from `writeApplicationAttributes()` (`src/common/xml/`). The commit comes from `cmake/GitRevision.cmake` at build time, through `Constants::applicationCommit()`; never write those attributes by hand.

## Adding a New Rack Effect (checklist)

1. Create `src/plugins/effects/<name>/<name>.hpp/.cpp` inheriting from `Effect`. Implement `type()`, `typeId()`, `typeIdString()` (static), `processSample(double&, double&)` (protected), `sync()` and `reset()`; override `processBlock(AudioContext&)` only for work that cannot be done a frame at a time (lookahead, side-chains, transforms). `Effect::process()` is not virtual: it applies Mix, Solo, bypass and send mode around the effect's own work. Register `Parameter` objects in the constructor, Mix through `addMixParameter(default, MixLaw)` and Solo through `addSoloParameter()`. `Gain` is the smallest template.
2. Add `src/plugins/effects/<name>/CMakeLists.txt` with `noteahead_add_effect(DOMAIN_SOURCES <name>.cpp <name>.hpp QML_FILES <Name>Dialog.qml)`, and `add_subdirectory(effects/<name>)` to `src/plugins/CMakeLists.txt` (alphabetical). New `dsp/` sources go in `src/domain/CMakeLists.txt`; `src/domain/dsp/CMakeLists.txt` builds a library nothing links.
3. Add the effect's own `xmlKey<Name>()` constant(s) to `Constants::NahdXml` and its type string to `Constants::RackEffectType` in `<name>_keys.hpp/.cpp` in its folder, listed in `DOMAIN_SOURCES`. The type string goes to `plugin_type_keys` instead if code outside the folder uses it. Reuse existing generic keys where they fit — e.g. `xmlKeyBandGain(i)`, `xmlKeyGain()`.
4. Register the effect from its folder. `<name>_registration.cpp` (in `DOMAIN_SOURCES`) defines `register<Name>Effect()`, which calls `EffectFactory::registerEffect()` with `typeIdString()`. `<name>_view_registration.cpp` (in `VIEW_SOURCES`) defines `register<Name>EffectView()`, which adds the `PluginCatalog` entry: gallery name, category, `keywords`, `type()` string and dialog file. The calls to both are generated from the file names, so no list elsewhere names the effect. `keywords` are the English search terms the name and category do not already say (what it does, how it sounds, the hardware it models); the controller tests fail on an entry without any or with one its name or category already contains. A new effect has no type-string or legacy registrations; those exist only for projects saved before type ids. `Gain` is the smallest example.
5. Give the catalog entry a `summary` function, the one-line parameter summary the rack lists show; translate its words with `EffectSummary::tr()`. Nothing is added to `EffectRackController`: the dialog reads parameter keys from the `NahdXml` singleton (add a key to `NahdXmlKeys` if no dialog has needed it yet) and a discrete parameter's top from `effectRackController.parameterMaximum()`. When the dialog needs more than parameters (a response curve, a meter reading, an action that sets several parameters), add a `<Name>DialogModel` subclassing `EffectDialogModel` to the effect's folder, register it from the catalog entry's `registerQmlTypes`, and create it in the dialog with `rack: effectRackController` and `effectIndex: root.effectIndex`. `Eq8BandParametricDialogModel` is the example.
6. Add `<Name>Dialog.qml` to the effect's folder following the *Dialog sizing* rules below; it is listed in step 2's `QML_FILES`. It is created on first use by `PluginDialogHost` from the catalog's dialog file, so it is not instantiated in `Main.qml` and has no branch in `EffectDialogLauncher.qml`. It has to size itself, since nothing else does.
7. Add the effect's tests in `unit_tests/<name>_test/` in its folder, with their own `CMakeLists.txt`. `noteahead_add_effect()` adds every such folder.
8. Add a round-trip case to `xml_serialization_test`, a gallery case to `effect_rack_controller_test`, and a `CHANGELOG` entry under *New features*.

## Adding a New Device (checklist)

1. Create `src/plugins/devices/<name>/<name>_device.hpp/.cpp` inheriting from `Device`. Implement `name()`, `category()`, `typeName()`, `typeId()`, `typeIdString()` (static), the `processMidi*` methods (MIDI CC arrives through `processDeviceMidiCc()`, not `processMidiCc()`, which `Device` owns so that no device can miss the CCs every device has; advertise the device's own CCs from `deviceMidiCcControllers()`), `processAudio(AudioContext &)`, `hasActiveAudio()`, `reset()`/`resetDeviceAudio()` (the device's own state; `Device::resetAudio()` resets the insert rack and then calls it, so no device can leave its inserts out of a render's reset), `serializeToXml()`/`deserializeFromXml()` (including `serializeMidiMappingsToXml()` and the `<MidiMappings>` branch) and `syncParameters()`. Register `Parameter` objects in the constructor. `PianoSynthDevice` is the smallest complete template.
2. Add `src/plugins/devices/<name>/CMakeLists.txt` with a `noteahead_add_device()` call listing the folder's files under `DOMAIN_SOURCES`, `VIEW_SOURCES` and `QML_FILES`, and `add_subdirectory(devices/<name>)` to `src/plugins/CMakeLists.txt` (alphabetical). New `dsp/` sources go in `src/domain/CMakeLists.txt`; `src/domain/dsp/CMakeLists.txt` builds a library nothing links.
3. Add `<name>DeviceName()` and any new `Constants::NahdXml` keys to `<name>_keys.hpp/.cpp` in the device's folder, listed in `DOMAIN_SOURCES`. The name goes to `plugin_type_keys` instead if code outside the folder uses it. Reuse existing generic keys where they fit.
4. Register the device from its folder. `<name>_registration.cpp` (in `DOMAIN_SOURCES`) defines `register<Name>Device()`, which calls `DeviceFactory::registerDevice()`. `<name>_view_registration.cpp` (in `VIEW_SOURCES`) defines `register<Name>DeviceView()`, which adds the `PluginCatalog` entry: gallery name, category, `keywords`, dialog file, the controller's context-property name, its factory, and any QML types to register. The calls to both are generated from the file names. `keywords` follow the effect rules in step 4 of the effect checklist. `createDialogModel` is given the device service. A controller that needs a service that only exists later (`AudioService`) or a service set after construction gets it from `connectServices`, and one whose lists are built with `tr()` overrides `DeviceDialogModel::retranslate()`. `Kick808Device` is the simplest example, `SamplerDevice` the one with `connectServices`.
5. Add `<name>_dialog_model.hpp/.cpp` to the device's folder, a `DeviceDialogModel` subclass (one `Q_PROPERTY` per parameter; `int` scaled by `Constants::uiInternalScaling()` for continuous, `bool` for switches), listed under `VIEW_SOURCES`.
6. Nothing to add to `DeviceRackController` or `Application`. The gallery reads the catalog, `openDevice()` emits `pluginDeviceDialogRequested()` with the dialog file, and `Application` creates the controller and exposes it under its context-property name.
7. The dialog reaches its dialog model through the context property the catalog entry names (`<name>Controller`, kept from before the rename) and takes its title from its `displayName`.
8. Add `<Name>Dialog.qml` plus its section files to the device's folder, following the *Dialog sizing* rules below, and list them under `QML_FILES`. `PluginDialogHost` creates the dialog on first use, so it is not instantiated in `Main.qml`.
9. Add the device's tests in `unit_tests/<name>_test/` in its folder, with their own `CMakeLists.txt`.
10. Add a project-level round-trip case to `xml_serialization_test` (it covers the factory registration too) and a `CHANGELOG` entry under *New features*.

## Translations

- Translation sources live in `src/translations/noteahead_<locale>.ts`, one per language, checked in.
- Only `lrelease` runs at build time; the `.qm` files are embedded at `:/translations/`. Regenerate
  the sources deliberately with `ninja update_translations`, never as part of a normal build.
- `lupdate` must be the Qt 6 one. On a system with `qtchooser` the `lupdate` on `PATH` is Qt 5's,
  whose QML parser drops strings from files it cannot parse. The CMake target resolves it from the
  `Qt6::lupdate` imported target for this reason.
- Always generate with `-locations none -no-ui-lines -no-obsolete`. Location comments make
  translation merges conflict on every unrelated edit.
- Every user-facing string must be wrapped in `qsTr()` in QML or `tr()` in C++. Never put `qsTr()`
  inside a template literal: Qt 6.4's parser does not extract from those. Use `+` concatenation.
- Adding a language means adding its `.ts` to the `TS` list in `src/CMakeLists.txt` **and** its
  locale to `Constants::Language::supportedLanguages()`. `language_service_test` fails otherwise.
- `QQmlApplicationEngine::retranslate()` only refreshes pure translation bindings. A `model: { ... }`
  JS block containing `qsTr()` must read `languageService.activeLanguage` to declare the dependency,
  and translated strings built in C++ need their notify signal re-emitted from
  `Application::retranslateUi()`.
- Do not translate unit strings (`"0 ms"`, `"12 dB/oct"`), pan sides (`" L"`, `" R"`) or device and
  effect names. Audio jargon conventionally stays in English even in localized DAWs.

## Coding Standards

- C++20; all code in the `noteahead` namespace.
- `const` everywhere applicable. All non-mutating methods must be `const`.
- Smart pointers only; no raw `new`/`delete`.
- `=` for local variable initialization; `{}` for class instantiation only.
- Naming:
  - `PascalCase`: types and enum values.
  - `camelCase`: functions, locals, parameters, plain-struct fields and `constexpr` locals.
  - `m_camelCase`: class data members.
  - `PascalCase`: named constants at namespace or class scope, such as `MaxSweepSeconds`. No `k`
    prefix, no `ALL_CAPS` (except `TAG`) and no `s_`.
  - `snake_case`: C++ file names.
  - Unit-bearing values say their unit: `cutoffHz`, `gainDb`, `decaySeconds`. A bare name means the
    0..1 knob position.
  - Accessors are `cutoff()`/`setCutoff()`, never `getX()`.
- Post-increment (`i++`) for loop counters.
- No string literals duplicated — centralize in the `_keys` files (see `src/common/`).
- All implementation in `.cpp`; headers contain declarations only.
- `#ifndef FILENAME_HPP` header guards, not `#pragma once`.
- Use `std::format` for string formatting; use `if`-with-initializer for map lookups.
- Format all C++ with `.clang-format` at the repo root.

## Unit Tests

- Each test in its own subdirectory with its own `CMakeLists.txt` calling `noteahead_add_unit_test(...)` (see `cmake/UnitTests.cmake`): under the plugin's `unit_tests/` for an effect's or device's own tests, under `src/unit_tests/` for everything else.
- Test headers (`.hpp`): include `<QObject>` only — never `QtTest`.
- Test sources (`.cpp`): include `"unit_tests/runner/test_runner.hpp"` (plus specific headers like `<QSignalSpy>` as needed; never `<QtTest>`).
- Do not manually include `.moc` files; rely on CMake's automatic MOC.
- Tests must run headlessly: CI has no display. Use `NOTEAHEAD_GUILESS_TEST_MAIN(<suite_name>, <TestClass>)` unless the test needs a `QGuiApplication` (QPainter, fonts, windows); then use `NOTEAHEAD_GUI_TEST_MAIN(<suite_name>, <TestClass>)` and pass `GUI` to `noteahead_add_unit_test(...)` so CTest sets `QT_QPA_PLATFORM=offscreen`.
- Test function naming: `test_<subject>_<variant>_<condition>` (variant goes after subject, not merged into it).

## QML Dialog Pattern

All dialogs follow the same pattern:
1. Dialog QML file in `src/view/qml/Dialogs/`, or in its plugin folder for an effect or device.
2. Instantiated (lazily or eagerly) in `Main.qml`.
3. Opened by connecting to a signal on `UiService.qml` (the singleton).
4. `UiService` exposes `Q_INVOKABLE` request methods called from controllers or other QML.

Never open a dialog directly from a controller — always route through `UiService`.

### Dialog sizing

The application runs at 1024x768 at the smallest (`Constants.minWindowWidth/minWindowHeight`), so a dialog must fit that. Rules:

- Size the dialog in **its own file**, as a fraction of the window: `width: parent ? parent.width * Constants.largeDialogScale : <design width>`. Never repeat the size in `Main.qml` — the instantiation there only sets `anchors.centerIn`.
- Put anything that can grow taller than the dialog in a `ScrollView` (`clip: true`, `ScrollBar.vertical.policy: AsNeeded`, `ScrollBar.horizontal.policy: AlwaysOff`), and size its content by `width: <view>.availableWidth`.
- A child that must keep its size inside a layout has to say so: without `Layout.minimumHeight` the layout takes the whole deficit of a short dialog out of it. `VirtualKeyboard` declares its own.
- `AnimatedDialog` sets `clip: true` for everyone, so anything still too big is cut inside the dialog instead of painted over the window. Don't repeat it per dialog.

## Thread Safety

`PlayerWorker` runs in a dedicated thread. Communicate with it only via Qt signals/slots with `Qt::QueuedConnection`, or under the mutex guarded in `PlayerWorker`. Never access domain objects directly from the UI thread while playback is running.

## Git

- Imperative tense in commit messages ("Add", "Fix", "Update" — not "Added", "Fixed").
- First line under 50 characters.
