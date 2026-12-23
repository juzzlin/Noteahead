# Noteahead design notes

## Project file format (NAHD)

A project is an XML file, `.nahd`. These rules keep it readable, diffable and the same on every
machine.

### Numbers

- **Integers wherever a value has a fixed range.**
  - A device or effect parameter is saved as its knob position scaled onto the integer range
    written beside it: `value="6430" min="0" max="10000"` is 64.3 % of the knob's travel. Loading
    reads `value`, `min` and `max`. `scale` is only a divisor some effects use to read the integer in
    their own units; loading ignores it.
  - Any other value normalized to 0…1 (or -1…1) is saved as an integer with **10000 for 1**,
    through `Utils::Xml::normalizedToXml()` and `readNormalizedAttribute()`. This covers send
    levels (`level="940"`), the Min/Max of a modulator's MIDI target (`min="8000"`) and the range
    of a device's MIDI mapping.
  - MIDI values are saved in MIDI's own integers: CC 0–127, pitch bend in whole percent.
- **Decimals only where a value has no grid of its own.** Parameter automation positions
  (`value0`/`value1`) and the nodes of a drawn automation curve are saved with 12 significant
  digits, so that a drawn curve comes back exactly as it was drawn rather than snapped onto a grid.
- **Never in the system's locale.** Numbers are written with `QString::number()` and read with
  `QString::toInt()`/`toDouble()`, which always use a decimal point. Never use `QLocale`,
  `std::stod`/`std::stof`, `printf`-style formatting or streams for anything that goes into a
  project: in a Finnish or German locale they write and read a decimal comma.
  `xml_serialization_test` runs a round trip in the Finnish locale to hold this.

### Compatibility

- A project must keep loading in every later version. A new attribute defaults to the old
  behaviour, and is omitted when it holds the default.
- When a value's format changes, write it under a new attribute name and keep reading the old one.
  Reusing the name would make an old value ambiguous: `value="1"` could be a whole send level in an
  old file or 1/10000 of one in a new file. Example: sends are written as `level` and an older
  `value` is still read.
- Parameter keys are generic, and renamed keys are registered as legacy names; see `CLAUDE.md`.
- A broken file fails to open, it never hangs. The deserializers read until the end element of
  what they read, which a truncated file does not have, so `NahdXmlReader::readNext()` throws once
  the XML has an error. A new loop over the reader needs nothing more; one that catches and goes on
  reading must stop at `hasError()`.

### Elements and attributes

Element and attribute names are defined once, in `Constants::NahdXml`. A name in a saved file is
frozen, misspellings included (`ColumMuted`). Attributes marked *optional* are left out when they
hold their default, and an element that holds nothing is usually left out too.

```text
Project                    fileFormatVersion applicationName applicationVersion createdDate
                           applicationCommit(optional) applicationCommitDirty(optional)
├─ Song                    beatsPerMinute linesPerBeat timeSpent(optional, seconds)
│  ├─ Metadata
│  │  ├─ Tags / Tag        name value
│  │  ├─ ExportTags / Tag  name value
│  │  ├─ Notes             text content (optional)
│  │  └─ RenderSettings    format sampleRate bitDepth oversampleFactor fastRender
│  │                       normalizeEnabled normalizeLevelTenthsDb trimEnabled trimMinutes
│  │                       trimSeconds fadeOutEnabled fadeOutSeconds fadeOutTenths
│  │                       silenceEnabled silenceSeconds silenceTenths analyzeEnabled
│  ├─ SongSettings         autoNoteOffOffset autoNoteOffSyncEnabled autoNoteOffSyncDenominator
│  ├─ PlayOrder / Position index pattern skipped(optional)
│  ├─ Mixer
│  │  ├─ ColumMuted, ColumSoloed            track column
│  │  ├─ TrackMuted, TrackSoloed            index
│  │  ├─ ColumnVelocityScale                track column value
│  │  └─ TrackVelocityScale                 index value
│  ├─ Automation
│  │  ├─ MidiCcAutomation  controller eventsPerBeat lineOffset comment enabled
│  │  ├─ PitchBendAutomation               eventsPerBeat lineOffset comment enabled
│  │  └─ ParameterAutomation               mode(optional: relative) eventsPerBeat lineOffset
│  │                                       comment enabled
│  │     each with:
│  │     ├─ Location       pattern track column
│  │     ├─ Target         owner ownerId parameter (ParameterAutomation only)
│  │     ├─ Interpolation  line0 line1 value0 value1 curve(optional)
│  │     │  └─ Node        line value (only for a Drawn curve)
│  │     └─ Modulation     type(SineWave, Random) cycles amplitude offset inverted (optional)
│  ├─ Devices
│  │  ├─ Device            slot name typeName category typeId uuid octave(optional)
│  │  │  ├─ MidiMappings / MidiMapping     kind(optional: cc) controller target min max
│  │  │  ├─ InsertEffects  enabled
│  │  │  │  └─ Effect      typeId type id enabled, holding Parameters
│  │  │  ├─ Parameters / Parameter         see below
│  │  │  └─ device-specific children:
│  │  │     ├─ Voices / Voice index, holding InsertEffects      (Drum Synth, drum pads)
│  │  │     ├─ Pads / Pad index note, holding InsertEffects     (Sampler)
│  │  │     ├─ Samples / Sample note path                       (Sampler)
│  │  │     ├─ Members / Member slot                            (Sub Mixer)
│  │  │     ├─ Lfos / Lfo index owner ownerId parameter min max (LFO)
│  │  │     ├─ Pads / Pad index axis(0 = x, 1 = y) owner ownerId parameter min max (XY Pad)
│  │  │     └─ phrase attribute on Device                       (Speech)
│  │  └─ MasterEffects
│  │     ├─ InsertEffects  enabled, holding Effect
│  │     └─ SendEffects    enabled, holding Effect
│  │        ├─ Send        deviceSlot subIndex(optional) effectSlot level
│  │        └─ SendChains / SendChain index, holding InsertEffects
│  ├─ SideChain / SideChainSettings        track enabled sourceTrack sourceColumn lookahead release
│  │  └─ Target            enabled controller targetValue releaseValue
│  ├─ AudioRecorder        latestRecordingFilePath latestRecordingStartTick latestRecordingEndTick
│  └─ Patterns / Pattern   index name lineCount trackCount
│     └─ Tracks / Track    index name lineCount columnCount columnIndices(optional)
│        ├─ Instrument     portName channel group
│        │  └─ InstrumentSettings          see below
│        └─ Columns / Column               index name lineCount
│           ├─ Lines / Line                index (only lines that hold something)
│           │  ├─ NoteData  type(noteOn, noteOff, none) note velocity delay pan
│           │  └─ LineEvent, holding InstrumentSettings
│           ├─ AudioClips / AudioClip      see below
│           └─ ColumnSettings              delay transpose midiDelay* chordNote1..3Offset/Velocity/Delay
│                                          arpeggiatorEnabled arpeggiatorPattern
│                                          arpeggiatorEventsPerBeat
├─ PerformancePanel / Element              type sourceId
└─ Data                    path, base64 content of an embedded sample
```

- **Parameter**: `name valueType value`, where `valueType` is `float`, `int` or `bool`. A `float`
  also has `min max default scale`; see *Numbers* above.
- **InstrumentSettings**: `patch bankEnabled bankLsb bankMsb bankByteOrderSwapped transpose
  drumTrack sendMidiClock sendTransport delay velocityJitter velocityKeyTrack
  velocityKeyTrackOffset`, the auto note-off attributes of `SongSettings`, and `MidiCcSetting`
  children (`enabled controller value`). Optional settings are left out when unset.
- **Targets** (`Target`, `Lfo`, XY `Pad`): `owner` is `effect`, `device` or `midi`. For `midi`,
  `ownerId` is the port and `parameter` is `channel:controller` or `channel:pb`; `min` and `max`
  appear only on a MIDI target whose range is not the whole of it.
- **Curves**: `curve` is `Linear` (left out), `Exponential`, `Logarithmic`, `EaseIn`, `EaseOut`,
  `EaseInOut` or `Drawn`.
- **AudioClip** (in the `AudioClips` of a `Column`): `id filePath name line delay startFrame
  frameCount sampleRate gainTenths fadeInFrames fadeOutFrames`. Frames are the file's own; a
  negative `startFrame` is silence before the file. `gainTenths` is in tenths of a decibel. `delay`,
  the gain and the fades are optional.
- **Unknown devices**: a `Device` this version cannot create is written back as it was read, so
  saving never loses what a newer version made.

Other files use the same elements under another root:

- **Exported device or effect settings**: `Settings` (with the `Project` attributes), holding one
  `Device`, `Effect` or `InsertEffects` and any `Data` a Sampler embeds.
- **User presets**: `Preset fileFormatVersion applicationName applicationVersion createdDate typeId
  name`, holding `Parameters`.

Every root element carries the same application attributes, written by
`writeApplicationAttributes()` in `src/common/xml/`. `applicationVersion` and `applicationCommit` say
which build last saved the file, so that a song can be reproduced or debugged with that code; the
commit is the full hash and is left out when the build did not know it, and
`applicationCommitDirty="true"` is written only when the build had uncommitted changes. The commit
is looked up at build time by `cmake/GitRevision.cmake`.

## Effects and devices as plugins

Every effect and device lives in a folder of its own in `src/plugins/`. The steps for adding one
are in `CONTRIBUTING.md`; this is why it is built the way it is.

- **A folder, not a list.** Adding an effect used to mean editing a dozen lists across the tree:
  the factory, the gallery, the controller, `Main.qml`, the launcher and the build files. Now
  nothing outside the folder names it, except one `add_subdirectory()`, so the shared classes no
  longer grow with every plugin.
- **Layers still hold.** A folder mixes layers, but each file is built into the library of its own
  layer, so domain code in a folder can no more reach the view than the rest of the domain can.
- **Registration is generated, not static.** The libraries are static, so a self-registering
  global object would be dropped by the linker. CMake instead writes one function per kind and
  layer that calls every plugin's `register...()` function by name.
  - The effects and devices get separate files, so that a binary that uses only effects does not
    link every device.
  - The domain half fills `EffectFactory` and `DeviceFactory`. The view half fills
    `PluginCatalog`: gallery entries, dialog files, summaries, QML types and, for a device, its
    dialog model.
- **Dialogs are created on first open.** `PluginDialogHost` loads a plugin's dialog from the file
  the catalog names and keeps it. Plugin dialogs keep their old resource path, `view/qml/Dialogs/`,
  so their relative imports and translation contexts did not change when they moved.
- **Dialog models hold what is not a parameter.** Each effect's response curves, meter readings
  and multi-parameter actions are in its own `EffectDialogModel`, which looks its effect up through
  the rack controller every time. A slot can change under an open dialog, so a model never keeps
  the effect it was opened for. Device dialog models are one per device type, and the rack hands
  them the device being opened.
- **Rack controllers are split by subject.** Parameter keys come from the `NahdXml` singleton. The
  mixer, the meters, the MIDI mappings and the sends each have a controller of their own, so
  `EffectRackController` and `DeviceRackController` keep only the rack.
- **Unchanged sample rates are not pushed per block.** Racks and per-voice effect paths call
  `Effect::ensureSampleRate()` rather than virtual `setSampleRate()` on every block. `m_appliedSampleRate`
  starts unset (`0.0`) so freshly constructed effects (such as `Delay` and `LufsMeter`) still receive
  their initial 48 kHz rate once, while subsequent blocks at the same rate skip reconfiguring and do
  not clear streaming analysis state between blocks.

## Stereo width

Every device has a Width next to Pan, on the Mixer rows and on a Sub Mixer. It narrows the device
from 100 % down to mono.

- **It narrows towards the pan position, not the centre.** Most devices apply pan inside
  themselves, some per voice, so the engine only ever sees a signal that is already panned. Plain
  mid/side width would pull that back to the middle: a hard-left sound at 0 % would come out of
  the centre. `PanAwareWidth` folds the signal along the direction of the constant-power pan law
  instead, so 0 % is mono where the device is panned, and at centre pan it is exactly mid/side
  width.
- **The engine applies it, straight after the device renders.** That is before the insert rack,
  next to where the devices apply pan, which is also where the WING has it. Both send taps and the
  inserts get the narrowed signal, and a stereo insert such as a chorus can widen it again. The
  Panner insert has a width of its own for narrowing what the inserts produce.
- **100 % leaves the signal untouched, bit for bit.** The stage is skipped there, so a project
  saved before Width existed renders exactly as it did. A change of width is ramped over one
  buffer, so moving the knob does not click.
- **The knob stops at 100 %; widening is left to effects.** The formula keeps working past 100 %,
  but there it only boosts whatever lies across the pan direction: mid/side widening at centre
  pan, and nothing at all for a mono source or one panned hard, which is what many devices
  put out. Widening that is worth having has to make width the source does not have, or spread
  it with care, so it belongs to the inserts:
  - **Stereo Widener** splits the signal into three bands and widens each on its own terms, so the
    low end can stay narrow while the top is spread.
  - **Dimension** makes a side signal out of the centre, from two copies detuned a few cents apart,
    so it widens a mono source too.
  - **Doubler** adds a copy a few milliseconds late, like a second take, without detuning.
- **Widening on the strip later means a new key.** A parameter is loaded relative to the `min`
  and `max` saved next to it, so `value="10000" max="10000"` is the top of the range whatever that
  range is. Extending `stereoWidth` past 10000 would make every saved 100 % load as the new top.
  The new range has to go under a new key, with `stereoWidth` as its legacy name and a converter
  that scales the old value onto it.
- **Right-click puts the knob in the middle, 50 %,** like every other knob.

## Drums

What the drum devices share, and why. Drum Synth V2, 909 and 808 and FM Drums are `DrumPadDevice`s
with a pad per voice; Kick 808, Kick 909, Kick Synth and Snare Synth are single drums.

- **Knob scales follow what a device copies.** Where a device copies a hardware panel (Kick 808,
  Kick 909, Drum Synth 808 and 909), its sound knobs read 0–10 as printed on the machine, and the
  fits are measured at those marks. Our own designs read in percent. Real units beat both: seconds
  for an envelope, Hz for a filter, dB for a gain. The scale is only the readout: every knob is
  still saved as its 0…1 position, so changing a readout never changes a project.
- **A drum strikes after the old hit has faded.** A pad has one voice, so a hit during the last
  one's tail reuses the envelope still riding on it. `DrumAmpEnvelope` walks the level to zero over
  1 ms before the new attack, and `DrumStrike` holds the engine's strike back until then. Striking
  at once would play the new attack into the fade and then jump back to full level: a click on
  every retrigger, loudest on a kick.
- **A single drum's envelope is bypassed at its defaults.** Sustain at full with no attack or
  release is no envelope at all, so the device skips it. An existing project, saved before the
  envelope existed, plays exactly as before, and so does a retrigger without one.
- **The waveform is a hit rendered on a copy.** `DrumHitPreview` and `DrumVoicePreview` copy the
  device through its own XML, so striking the copy never touches the one in the rack. The hit is
  rendered twice, with the envelope to know how long it is heard and without it for the picture,
  so the envelope is drawn over the drum rather than counted twice. The playhead counts the frames
  played since the strike, and the view polls it only while the dialog is open.
- **Kick 808 and the 808 kit's kick are one engine.** Drum Synth 808 plays `Kick808Engine` with the
  RD-8's Tuning range and Pitch Depth and Pitch Decay fixed at Kick 808's defaults. Kick 808 adds
  those two knobs, Glide, Key Track and Tuning over ±2 octaves. With Key Track on, Kick 808 follows
  the note column: one octave up is twice every frequency on an analyzer.

## Magic Master

Six-stage automatic mastering chain built for the master insert bus, and how it fits the plugin
architecture without breaking it.

- **Capability interfaces keep the plugin boundary intact.** Nothing outside `src/plugins/effects/magic_master/`
  names `MagicMaster`. Instead, it implements three narrow domain interfaces — `SongContextConsumer`,
  `MasterCalibrationConsumer` and `LoudnessMeterResettable` — so `Application`, `RenderService`,
  `RenderWorker` and `DeviceService` drive song-context updates, offline calibration and loudness
  meter resets through base types alone.
- **One limiter engine serves two effects.** The standalone True Peak Limiter and Magic Master's
  Stage 6 both wrap `TruePeakLimiterCore` (4x ITU-R BS.1770 polyphase FIR + Catmull-Rom lookahead
  detection, S-curve attack smoothing and BPM-synced auto release), keeping peak-limiting behaviour
  identical between the two.
- **Profiles voice the full mastering chain, not only Auto EQ.** Each `EqProfile` reads from a
  single `ProfileVoicing` table covering the 7-band Auto EQ musical target contour (aligned with
  real mastered warmth and high-frequency rolloff rather than flat pink noise; 0.25 dB deadband,
  `CalibratedEqSlope = 0.85` / `LiveEqSlope = 0.75`; `EqMode` selects `Default` (`±4.5 / ±6.0 dB`
  with Sub/Air boost capped at `+3.0 / +2.5 dB` and LowMid cut capped at `-3.0 dB`, downward Sub/Air
  cuts retaining full headroom), `Gentle` (half the slope and half the caps), or `Wide` (`WideEqCaps`:
  `±6.0 / ±9.0 dB` with `+5.0 dB` Sub boost, `-5.0 dB` LowMid cut, and `+4.0 dB` Air boost for mixes far
  from the target without overshooting closer ones)), Multiband
  low attack/ratio/push/threshold balance (running cleanly as Stage 2 before Auto EQ with neutral
  ratio-matched band makeup and a +4 dB crest alignment on the Peak-detected High band), Stereo &
  Air mid/high width trim and HF sheen level, and Soft Clipper ceiling offset and knee. Running
  Multiband before Auto EQ lets Multiband act directly on the calibrated input spectrum without EQ
  compensation heuristics and lets Auto EQ shape final tonal balance cleanly.
- **Post-EQ 3-Band Tone EQ shapes output weight at steady loudness.** A lightweight 3-band EQ
  (`Low` Pultec-style 75 Hz low shelf with a proportional -0.28x mud-clearance dip at 220 Hz on
  positive boost, `Mid` 1.1 kHz bell, `High` 6.5 kHz high shelf, ±6 dB) sits directly
  after Stage 3 Auto EQ and before Stage 4 Stereo & Air, bypassing cleanly when settled at
  0.0 dB. Both Auto EQ and Tone EQ compute static ITU-R BS.1770-4 K-weighted compensation via
  `AutoGain::kWeightedCompensationDb()` so switching presets or adjusting knobs preserves LUFS
  loudness without reducing bass-punch contrast. Factory presets dial in both `EqProfile` and
  Tone EQ offsets without altering the user's exempt gain-staging controls.
- **Gain staging is explicit and exempt from presets.** An automatic loudness servo drifts between
  breakdowns and drops, so Threshold and Ceiling are user-set while Short-Term/Integrated LUFS and
  True Peak are display-only. `Effect::presetExemptValues()` is virtual so `MagicMaster` exempts
  `threshold`, `ceiling`, `inputGain`, `truePeak`, `eqGentle` and `resonanceEnabled` alongside side-chain routing:
  loading factory or user presets switches mastering profiles, stage toggles and post-compressor
  Tone EQ without disturbing gain staging or Tame/Auto EQ mode/True-Peak preferences, while `.nahd` save
  and load still persist every parameter normally.
- **Input Trim is set once, by Analyze Song.** The ±18 dB `inputGain` stage sits in front of every
  other stage, so the chain sees a mix at a known level whatever the device faders add up to.
  Analyze Song measures the input and sets it to bring the mix to `TargetCalibratedInputLufs`
  (-16 LUFS), capped so that the input peak stays under `CalibratedInputPeakCapDb` (-1 dBFS); the
  multiband reference levels are shifted by the trim. The calibration pass before a Master Mix
  export leaves the trim alone, so an export never moves a knob the user may have set by hand.
- **Auto EQ's embedded resonance tamer is surgical and independently bypassable.** Stage 3's
  `SpectralPeakDetector` + `TrackingBellBank` focuses on upper-mid/high harshness (`1200–11000 Hz`,
  `4` bells, `Q = 9.0`, `40 ms` attack, `180 ms` release, `1.5–2.0 dB` max depth halved by
  `Gentle`) so lead fundamentals and low-mid body are left untouched. Its `resonanceEnabled` (`Tame`)
  toggle bypasses the tamer independently of the 7-band Auto EQ and resets its detector, bell bank
  and telemetry immediately when turned off.
- **Song context is pushed at song boundaries, not per line.** `SongContextAnalyzer` summarizes
  the song (lowest pitched bass note, arrangement density, BPM, synth types, side-chain ducking
  and pan/width/stereo inserts) when the song, BPM or effect rack changes and before playback or
  rendering. Stages fall back to live audio detection whenever no song context or calibration is
  present.
- **Offline calibration persists with the song and refreshes before Master Mix export.** Clicking
  Analyze Song — or starting a Master Mix export in `RenderWorker` — runs an offline pre-pass with
  `setCalibrationBypass(true)` to measure the 7-band relative spectrum (`measuredBandRelDb`, aligned
  1:1 with `SpectrumAnalyzer`) and multiband reference RMS into `MasterCalibration`. Keeping the
  measured spectrum lets switching the EQ profile retarget the locked 7-band curve immediately
  without re-scanning. `EffectRack` serializes `<MasterCalibration>` inside `.nahd` project XML
  through `MasterCalibrationConsumer` (never in exported effect presets) and `RenderService` marks
  the project modified when `Analyze Song` applies a valid calibration so calibrated playback
  survives save/reload, while Master Mix exports still run a fresh calibration pass beforehand so
  subsequent song edits never leave stale calibration in rendered audio.
- **Latency tracks only active stages.** Stage 5 (4x Soft Clipper) adds a 1-sample 4x alignment
  delay so its oversampling chain lands on an exact integer frame count
  (`ClipperOversampleLatencyFrames = 69`), and Stage 6 adds
  `TruePeakLimiterCore::latencyFramesFor(sampleRate, 4.0)`. `latencyFrames()` sums only enabled
  stages and reports `0` while calibration bypass is active so offline pre-passes stay aligned.

## Space FX

Four-voice trance sweep, riser, reverse-crash, formant and shimmer texture synthesizer, split
between reusable domain DSP cores and the device plugin.

- **Shared domain cores are built for reuse.** `ShimmerReverbCore`, `SpaceModulator` and
  `VocalFormantFilter` live in `src/domain/dsp/` rather than inside
  `src/plugins/devices/space_fx/`. `ShimmerReverbCore` already carries rack-level controls
  (`preDelayMs`, `modDepth`, `modRateHz`, `width`, `freeze`) so a standalone Shimmer Reverb rack
  effect can wrap the same core directly.
- **Shimmer Reverb pairs a modulated Householder FDN with a +12 st granular loop.** Audio passes
  through a stereo pre-delay and four stereo all-pass diffusers (`DiffuserLengthsL/R`, scaled from
  44.1 kHz) into an eight-line prime-length Householder FDN (`BaseFdnLengths`) driven by
  coupled-form quadrature oscillators re-normalized every 4096 samples. Dual Hann-windowed +12
  semitone granular pitch shifters (`46 ms` window, `0.25` L/R phase stagger) read the FDN wet
  output through a `220 Hz` HPF / `8.5 kHz` LPF band limiter and cross-inject (`R -> L`,
  `L -> R`) back ahead of the diffusers for stereo bloom. A `75 Hz` tank HPF plus `tanh` soft
  ceilings (`2.5 * tanh(0.4x)` in the FDN loop, `1.8 * tanh(0.55x)` on shimmer return) keep the
  feedback strictly bounded at full decay and shimmer; an additive-friendly mix holds dry at unity
  up to 50 % before cosine-fading above 50 %, and `isSettled()` tracks dry, wet and tank sum.
- **Stereo modulation modes keep an exact Hilbert SSB invariant.** `SpaceModulator` provides five
  append-only persisted modes (`Off`, `Phaser`: 6-stage quadrature all-pass; `Flanger`: `0.4–12 ms`
  quadrature fractional delay; `Comb`: detuned L/R damped delay loop; `FreqShift`: Niemitalo 4+4
  all-pass Hilbert SSB shifter). `FreqShift` uses squared pole radii (`c = a^2`) with the
  1-sample delay placed on Branch A (`HilbertCoeffA`) to hold ~90° quadrature across
  30 Hz–15 kHz, flipping the right-channel shift sign when `depth > 0.05` for opposing stereo
  spirals.
- **Vocal formants morph across five log-spaced vowels.** `VocalFormantFilter` interpolates
  log-frequencies along `U -> O -> A -> E -> I` across three parallel unity-peak `SvfFilter`
  band-pass taps summed with alternating signs (`+F1 - F2 + F3`), `1 / sqrt(Q)` peak compensation,
  a `900 Hz` glottal tilt blend (`0.65` raw + `0.35` tilted so both air noise and rich saw/cluster
  waves retain bright `F2`/`F3` contrast), and ±15 % symmetric L/R formant offset.
- **Per-voice synthesis feeds a deterministic shared FX bus.** Four voices (`Cluster`, `FmSpace`,
  `RingWarp`, `Harmonic`, and `MetalCrash` with deterministic stereo initial partial phases +
  `1.1 kHz` wash HPF, blended with stereo coloured air noise) filter through either two-pole
  `SaturatingSvf` (`LP`, `BP`, `HP`, `Notch`), continuous five-vowel `VocalFormantFilter`, or
  24 dB/oct resonant stages (`LP 24` via `OtaLadderFilter` and `BP 24` via peak-normalized cascaded
  `SaturatingSvf` pairs up to `0.985` resonance), then pass through a per-voice `3 ms` one-pole
  level-modulation smoother so synced quarter-note `Saw` LFO pumping stays click-free. Voices sum
  into `SpaceModulator` → a tempo ping-pong `DelayLine` pair (`6.5 kHz` LP / `140 Hz` HP feedback
  conditioning) → `ShimmerReverbCore` → output `CascadedSvf` LPF/HPF. Shared-bus modulation
  targets (`ModFxRate`, `ModFxDepth`, `Shimmer`) track the newest active voice (`ageOrder`) through
  a `15 ms` one-pole smoother to prevent zipper steps across chords and voice stealing, while
  `hasActiveAudio()` and `resetDeviceAudio()` cover every voice and bus tail for deterministic
  re-renders.
