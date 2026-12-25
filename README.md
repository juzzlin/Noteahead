# Noteahead

![Build Status](https://github.com/juzzlin/Noteahead/actions/workflows/ci.yml/badge.svg)

Noteahead is a pattern-based MIDI sequencer and music production environment for Linux, built around the tracker workflow: fast, keyboard-driven editing with the whole song in front of you. It is easy to pick up, stable enough to trust with a live set, and fast.

It is also a complete studio. 35+ internal instruments, LFO and XY Pad modulators, a performance panel, a virtual device rack with per-device insert effects and sends, a mixer view, 55+ rack effects and analyzers, and a sample-accurate offline renderer take a song from the first note to a finished master without ever leaving the application. Point it outwards instead and it drives a room full of MIDI hardware with the same precision — or does both at once, in the same song.

Noteahead is written in Qt/QML/C++20 on top of RtMidi back-end + RtAudio. It builds with CMake and uses CTest + Qt Test framework for unit tests.

<table>
  <tr><td colspan="4"><img src="/screenshots/7.0.0/Noteahead.png" width="100%"></td></tr>
  <tr>
    <td><img src="/screenshots/13.0.0/Synth.png" width="100%"></td>
    <td><img src="/screenshots/13.0.0/BassSynth.png" width="100%"></td>
    <td><img src="/screenshots/3.1.0/DrumSynth.png" width="100%"></td>
    <td><img src="/screenshots/7.4.0/Sampler.png" width="100%"></td>
  </tr>
  <tr>
    <td><img src="/screenshots/3.1.0/TrackSettings.png" width="100%"></td>
    <td><img src="/screenshots/3.1.0/MidiSettings.png" width="100%"></td>
    <td><img src="/screenshots/3.1.0/AudioSettings.png" width="100%"></td>
    <td><img src="/screenshots/3.1.0/AudioRenderer.png" width="100%"></td>
  </tr>
  <tr>
    <td><img src="/screenshots/6.0.0/DeviceRack.png" width="100%"></td>
    <td><img src="/screenshots/3.1.0/EffectRack.png" width="100%"></td>
    <td><img src="/screenshots/7.0.0/Mixer.png" width="100%"></td>
    <td><img src="/screenshots/0.6.0/Noteahead_3.png" width="100%"></td>
  </tr>
  <tr>
    <td><img src="/screenshots/5.0.0/RTA.png" width="100%"></td>
    <td><img src="/screenshots/5.0.0/LoudnessAnalysisReport.png" width="100%"></td>
    <td><img src="/screenshots/6.0.0/PatternPeek.png" width="100%"></td>
    <td><img src="/screenshots/6.0.0/Theme.png" width="100%"></td>
  </tr>
  <tr>
    <td><img src="/screenshots/7.5.0/FmSynth.png" width="100%"></td>
    <td><img src="/screenshots/7.2.0/Speech.png" width="100%"></td>
    <td><img src="/screenshots/7.2.0/Overview.png" width="100%"></td>
    <td><img src="/screenshots/8.1.0/FileAnalyzer.png" width="100%"></td>
  </tr>
  <tr>
    <td><img src="/screenshots/10.0.0/JuSynth.png" width="100%"></td>
    <td><img src="/screenshots/11.0.0/JuSynth08.png" width="100%"></td>
    <td><img src="/screenshots/11.0.0/DynamicEQ.png" width="100%"></td>
    <td><img src="/screenshots/12.0.0/PerformancePanel.png" width="100%"></td>
  </tr>
  <tr>
    <td><img src="/screenshots/12.0.0/XYPad.png" width="100%"></td>
    <td><img src="/screenshots/12.0.0/RecordedAutomationCurves.png" width="100%"></td>
    <td><img src="/screenshots/13.0.0/RoomMics.png" width="100%"></td>
    <td><img src="/screenshots/13.0.0/SongOverview.png" width="100%"></td>
  </tr>
  <tr>
    <td><img src="/screenshots/13.0.0/Kick909.png" width="100%"></td>
    <td><img src="/screenshots/13.0.0/DrumSynth909.png" width="100%"></td>
    <td><img src="/screenshots/13.0.0/Kick808.png" width="100%"></td>
    <td><img src="/screenshots/13.0.0/DrumSynth808.png" width="100%"></td>
  </tr>
  <tr>
    <td><img src="/screenshots/13.0.0/KickSynth.png" width="100%"></td>
    <td><img src="/screenshots/13.0.0/SnareSynth.png" width="100%"></td>
    <td><img src="/screenshots/13.0.0/DrumSynthV2.png" width="100%"></td>
    <td><img src="/screenshots/14.0.0/ResonanceTamer.png" width="100%"></td>
  </tr>
  <tr>
    <td><img src="/screenshots/14.0.0/MagicMaster.png" width="100%"></td>
    <td><img src="/screenshots/14.0.0/Synth5.png" width="100%"></td>
    <td><img src="/screenshots/14.0.0/WavetableSynth.png" width="100%"></td>
    <td><img src="/screenshots/14.0.0/MixingOverview.png" width="100%"></td>
  </tr>
</table>

##
## What you can do with it

**Produce entire songs in the box.** 35+ internal instruments cover a lot of ground: a six-voice virtual analog Synth, a Prophet-5-style five-voice Synth 5, a Juno-60-style JU Synth, a Jupiter-8-style JU Synth 08, a Model D-style mono Synth D, a 16-voice polyphonic Synth Saw with four morphable saw models, an eight-voice Wavetable Synth, a four-operator FM Synth, an acid Bass Synth and two TB-303-style machines (Bass Synth TD and the circuit-modeled Bass Synth TD V2), a physically modelled Electric Bass, two Drum Synths, a TR-808-style Drum Synth 808, a TR-909-style Drum Synth 909 and an FM drum machine, physically modelled Kick and Snare Synths, a two-layer Kick Synth EDM, a four-operator Kick Synth FM, a 16-pad Sampler, four physically modelled pianos, one of them a concert grand, a TR-808-style Kick 808, a TR-909-style Kick 909, five vintage string machines after the VP-330/VC340 and the Solina, two formant speech synths, Noise FX for risers, sweeps and impacts, Space FX for trance sweeps, reverse crash builds, vocal formant swells and cosmic shimmer textures, and Stereo Percussions for the subtle percussion that widens a mix. Each one sits in a slot of the Virtual Device Rack with its own insert effects, sends, fader, level meter and clip LED, and the LFO and XY Pad devices can move any of their controls, or any effect's.

**Mix and master without leaving the application.** All rack effects and analyzers are available both on the master bus and as per-device inserts: EQs including an 8-band parametric with Mid/Side, a 32-band graphical and a dynamic EQ, a resonance tamer, reverbs including a Lexicon 224-style Reverb 224, a 480L-inspired Reverb Random Hall and a shimmer reverb, an ambience, an early-reflections room and a Room Mics studio model, single-band and multiband compression, a gate, lookahead and true-peak limiters, Magic Master, transient shaping, saturation and tube stages, a bit crusher, chorus, flanger, phaser and tremolo, an auto filter — plus LUFS, true-peak, RTA and goniometer metering, and reference monitoring to tell you where you stand. Every internal instrument, reverb and delay has built-in LPF and HPF shaping so you rarely need an extra EQ just to clean up lows or highs. Side-chaining Auto Ducker, any of the compressors, Multiband Compressor or Dynamic EQ takes a single dropdown pick — and because send buses have their own insert chains, ducking a reverb or delay tail takes two clicks. The Mixer view puts every device side by side as channel strips, with gain, fader, pan, stereo width, mute and solo, and the Mixing Overview audits the gain staging, EQ balance, dynamics and routing of the whole mix.

**Sequence external gear.** Noteahead began as a MIDI brain and is still a very good one. Ports are hot-plugged, every track routes to its own port and channel, and CC and pitch bend automation, an arpeggiator, chords, step recording and MIDI side-chaining are all there. Internal and external instruments live happily in the same song.

**Finish and ship.** The offline renderer writes a master mix or per-track stems to WAV or FLAC with sample-accurate timing, up to 4x oversampling, optional normalization, trim, fade out and tail silence, and a LUFS/LRA/dBTP loudness report, also from the command line for scripts and batch jobs. Songs export as SMF Type 1 too, automations included.

### Easy, stable and fast

**Easy to use.** Editing is driven from the keyboard, values are plain decimals rather than hex, parameter automations work in real units (Hz, ms, dB) rather than cryptic hex effect codes, and edits have undo and redo. Every internal instrument, reverb and delay has built-in LPF/HPF, and side-chaining any compressor, ducker, dynamic EQ or send-bus tail is a dropdown choice. Gain Stage and Mixing Overview take the guesswork out of balancing a mix, each instrument and effect opens in a dialog of its own with presets and a category-sorted gallery, and the whole interface is translated into ten languages.

**Stable.** Noteahead is built to be trusted with a live set and a finished song. Its 278 automated test suites run on every commit, covering everything from the DSP of each instrument to the project file format, and a project saved by any earlier version still opens.

**Fast.** Noteahead is native C++20 (~6–10 MB `.deb` with 35+ instruments and 55+ effects built in), so it starts instantly with no external plugin scanning or bridging overhead. Latency stays minimal: output goes directly through native JACK, ALSA or PulseAudio, and DSP is zero-latency across all instruments and nearly all effects (only lookahead limiters and optional linear-phase modes add latency, which offline rendering compensates automatically). Playback runs in its own thread on precomputed timestamps, realtime audio scales across CPU cores with idle-device CPU settling and per-device DSP load and dropout metering, and offline or CLI rendering uses them all.

### Who it is for

If you already think in patterns and rows rather than in a piano roll, you will be at home in minutes. If you own hardware synths and want a precise, reliable Linux sequencer to drive them, that is exactly where Noteahead started. And if you want neither — just to write music on Linux with open source software and a plain-text project format you can keep in Git — it does that too.

My own setup runs Noteahead on Ubuntu 24.04 LTS with all gear connected via USB-MIDI hubs. Synths are routed to an external digital mixer connected to the PC via USB.

However, these days I write complete songs with nothing but Noteahead's own instruments, which the demos below are there to prove.

##
## Example Tracks and Videos

Demo and tutorial videos:

- [Simple beat creation in Noteahead with the internal Drum Synth](https://www.youtube.com/watch?v=kQ8nfE7uGGs)

A short synth demo:

- [Noteahead Synth Demo 1: I So Threw Up That Day (SoundCloud)](https://soundcloud.com/arctic-music-project/noteahead-synth-demo-1)

Full songs with Noteahead's built-in synths and drums only:

- [Arctic Music Project - Halla (SoundCloud)](https://soundcloud.com/arctic-music-project/halla-2026)

Albums:

- Arctic Music Project - Hypothermia ([Bandcamp](https://arcticmusicproject.bandcamp.com/album/hypothermia), [SoundCloud](https://soundcloud.com/arctic-music-project/sets/hypothermia), [Spotify](https://open.spotify.com/album/272ogN0MW1bwOkdaue2OkH))
- Arctic Music Project - Frozenland ([Bandcamp](https://arcticmusicproject.bandcamp.com/album/frozenland), [SoundCloud](https://soundcloud.com/arctic-music-project/sets/frozenland), [Spotify](https://open.spotify.com/album/2HeT6BtxMmA7Id6acNoevp))

All **Arctic Music Project** songs (sequenced or completely produced with Noteahead):

- [Arctic Music Project](https://www.arcticmusicproject.com)

##
## Features

### Core / Performance
- Sample-Accurate Timing
  - Jitter-free and drift-free internal timing strategy.
- High-Precision Offline Renderer
  - Export songs to WAV or FLAC with sample-accurate timing, preserving all automations and parameters. Master mix or per-track stems, up to 4x oversampling, optional normalization, trim, fade out, tail silence and a loudness report with LUFS, LRA, dBTP and stereo balance, correlation and width. A linear-phase master is put back in time, so the file starts with the song and keeps its length.
  - Renders from the command line too, with no window, audio or MIDI device: `noteahead --render song.nahd` writes the master with the render settings saved in the song, `--output` names the file and `--stems <dir>` writes one file per track instead.
- Native Audio Backend Selector
  - Explicit support for **ALSA**, **PulseAudio**, and **JACK** with optional transport synchronization.
- Scalable Playback Quality
  - Oversampling for realtime playback is selectable (1x/2x/4x) independently of the export, and playback can be spread across CPU cores. Offline rendering always uses all cores.
- Lightweight & Scalable
  - Fully scalable UI with a Debian package size of around 6–10 MB.
- Themable UI
  - Accent and cursor colors, plus an accent blend that pulls the track and automation palette towards the accent hue. Pattern Peek, the automation drawing style (Tint or Curve) and note names spelled with sharps or flats by the song's key are configurable too.
- Session Timer
  - The menu bar shows the time spent on the song, this session and in all. It pauses after an idle timeout and is saved with the project.
- Reproducible Renders
  - Every project, rendered file and recording carries the version and Git commit of the build that made it, e.g. 13.0.0-e39e56a2, so that a song can be played back later with exactly the same code. Shown in Song Metadata, About and `--version`.
- New Version Check
  - The menu bar says when a newer release is out. At most once a day Noteahead asks GitHub's API for the latest release, sending nothing but the request itself; turn it off in Settings and it connects only when you choose Help > Check for New Version.

### Internal Instruments (Virtual Device Rack)
- Virtual Device Rack
  - Central hub for managing multiple independent instances of internal instruments.
  - Per-slot level meter with a gain staging marker, a load readout, and a clip LED that latches on any full-scale output until clicked.
  - Faders run from -inf to +10 dB, with unity three quarters up the throw, on devices, Sampler pads and the drum machines' voices alike.
  - A track without a device gets one from its header icon or its right-click menu, which opens the rack and offers the device just added.
  - Every instrument but the Sampler, the drum machines and the Kick 909, Kick Synth, Kick Synth EDM and Kick Synth FM has an Octave control, -2 to +2, saved with the project.
- Synth
  - Polyphonic VA synthesizer (up to 6 voices) with four oscillators at organ footages (32'..2'), each with a low and a high pass of its own, a digital Multi engine with the minilogue xd's noise types and sixteen VPM phase modulation types, with its own low and high pass, multi-mode filters with Drive, ADSR/Mod EGs, two LFOs that can modulate a single oscillator's pitch and that can be delayed, faded in, slowed by a rate divider and set to Free Run as one LFO for all the voices, Poly/Unison/Dual/Supersaw/Drift/Mono voice modes, Instability, Phase Sync and Phase Randomness, and a built-in Delay with its own filters and a Chorus.
- Wavetable Synth
  - 8-voice wavetable synthesizer with three wavetable oscillators over six tables (Classic Morph, Spectral Additive, Pulse Width, Vocal Formant, Resonant Sweep, Organ Drawbar), each with a waveform preview, hard sync and ring modulation of Oscillators 2 and 3 by the one before, noise generator, cascaded LPF/HPF filters, Amp and Mod EGs with velocity sensitivity, two LFOs with delayed and faded engagement, rate dividers and Free Run, and the shared voice modes with stereo pan spread and Phase Randomness. Features 2× oversampling, portamento, 15+ factory presets and presets of your own.
- FM Synth
  - 8-voice four-operator phase-modulation synthesizer in the shape of Yamaha's four-operator machines. Eight algorithms with feedback on the top operator, eight operator waveforms, and per-operator ratio, detune, level, velocity sensitivity, key scaling and envelope. LPF/HPF, Amp and Mod EGs, two LFOs with delayed and faded engagement, rate dividers and Free Run, and the shared voice modes with Phase Randomness. Ships with 15+ factory presets and a button that assembles a playable patch at random.
- JU Synth
  - Six-voice polysynth after the Juno-60 and JU-06A: one DCO per voice with saw, pulse with PWM, sub and noise, a self-oscillating four-pole ladder filter of its own, one shared ADSR, a free-running LFO with delay, the high pass on the voice sum, and the Juno's Chorus I, II and I+II. Pan Spread, 10+ factory presets and presets of your own.
- JU Synth 08
  - Eight-voice polysynth after the Jupiter-8: two VCOs per voice with cross-modulation, hard sync, pulse-width modulation and noise, a switchable 12 dB / 24 dB resonant ladder filter, a high pass, two ADSRs with key follow, an LFO with six waveforms and delay, a pitch envelope, Poly, Solo and Unison modes, and a built-in stereo delay. 10+ factory presets, Strings and Brass fitted to recordings of the factory patches, and presets of your own.
- Synth 5
  - Five-voice polyphonic synthesizer after the Sequential Circuits Prophet-5: two multi-waveform oscillators per voice with Osc A → Osc B hard sync and Osc B low-frequency / keyboard-off modes, white noise, per-voice audio-rate Poly-Mod (Filter Env and Osc B to Freq A, PW A and Filter), switchable Rev 3 (CEM3320) and Rev 2 (SSM2040) 4-pole resonant low-pass filters, dual exponential ADSRs, global LFO + Wheel-Mod, 5-voice Unison with detune and note priority, glide, a Vintage macro control, dry output, 20+ factory presets (eight fitted to recordings of the Prophet-5 Rev 2 and Rev 3 factory patches) and presets of your own.
- Synth D
  - Monophonic synthesizer after the Behringer Model D: three VCOs with six waveforms over six ranges, OSC 3 free of the keyboard as a modulation source, a mixer that overdrives the filter, Ext In feeding the output back for growl, a transistor ladder with low- and high-pass modes, two ADS contours with their Decay switches, and the Model D's modulation bus with its LFO. Low, high or last note priority, legato or multi-trigger, Pan Spread, an analog section, 20+ factory presets read off the instrument's patch sheets, and presets of your own.
- Synth Saw
  - 16-voice polyphonic sawtooth synthesizer with four morphable saw models (Fourier/Gibbs, Lanczos Smooth, PolyBLEP, Curved Ramp) and a live waveform preview strip, Spectral Tilt and Harmonic Limit shaping, -1 octave Sub oscillator, 1–8 stereo unison layers with Analog Drift, three switchable per-voice stereo non-linear filters (Ladder 24 dB, MS Sallen-Key, SVF 12 dB), curved Amp and Filter envelopes, two internal modulation slots, Poly/Mono/Legato modes, Pan Spread, stereo Scope, 12 factory presets and presets of your own.
- Bass Synth
  - Monophonic acid-style synthesizer with sub-oscillator, resonant 24dB LPF, and TB-303 style accent/slide.
- Bass Synth TD
  - TB-303 / TD-3-MO inspired monophonic acid bass synthesizer kept separate from Bass Synth: asymmetric pitch-dependent square shaper, coupled 18 dB/oct diode ladder filter, exponential envelopes with decoupled VCA decay, post-VCA asymmetric overdrive, true legato slide, accent sweep and 15+ presets.
- Bass Synth TD V2
  - Circuit-modeled (ACB-style) TB-303 / TD-3-MO acid bass synthesizer kept separate from Bass Synth TD: per-stage nonlinear diode ladder solved with Newton-Raphson, RC+diode control circuit with consecutive-accent stacking, EnvMod baseline shift, and independent Amp Decay (30 ms–10 s) with a Link switch, CV-domain pitch slide, BA662-style VCA soft saturation, and 15+ presets.
- Electric Bass
  - Physically modelled 5-string electric bass, played with the fingers. Every note goes to a string and fret as a bassist would play it, overlapping notes become hammer-ons and pull-offs, and Pitch Bend bends. The pluck position, the finger, the strings, two Jazz-style pickups and a passive tone control are modelled per partial, fitted to recordings of a 5-string and a Jazz Bass.
- Drum Synth
  - Multi-engine drum machine with 11 independent voices (Kick, Snare, Toms, etc.) and dedicated per-voice controls.
- Drum Synth V2
  - A second Drum Synth to build on, kept separate so every kit in an existing project keeps playing the original. Adds a Rim voice and an amp envelope per voice — Attack, Hold, Decay and Curve — riding on top of what the voice already plays, so pulling Hold down tightens the drum. Kits of your own are saved and loaded above the pads.
- Drum Synth 808
  - TR-808-style drum machine, every drum modelled on recordings of an RD-8 Mk II with its knobs swept, and given the RD-8's own knobs: Tuning, Tone and Decay on the kick, Tone and Snappy on the snare, Tuning on the toms, Offset on the clap, Tone on the hats, Decay on the open hat and Tone and Decay on the cymbal. The RD-8's switches turn the toms into congas, the rim shot into claves and the clap into maracas. The kick is Kick 808's, on the RD-8's Tuning range. The cowbell plays on the ride's pad, and the twelfth pad plays the cymbal backwards. Init, Mono, Equal and Mono Equal kits, and Drum Synth V2's pads, notes, envelopes, effects and sends.
- Drum Synth 909
  - TR-909-style drum machine, every drum modelled on recordings of an RD-9 with its knobs swept, and given the RD-9's own knobs: Tune, Attack, Decay, Pitch and Pitch Depth on the kick, Tune, Tone and Snappy on the snare, Tune and Decay on the toms and hats, Tune on the cymbals. The hats and cymbals are played as the 909's samples are, so Tune speeds them up. The twelfth pad plays the crash backwards. Init, Mono, Equal and Mono Equal kits, and Drum Synth V2's pads, notes, envelopes, effects and sends.
- FM Drums
  - A drum machine with the same four-operator FM voice on every one of its twelve pads, on Drum Synth V2's notes. Per pad an algorithm, four operators with their own envelopes, feedback, a pitch envelope and filtered noise that can modulate an operator, LPF/HPF, and its own insert effects and sends. Default, Analog and Percussion kits, and any kit's drum loadable onto any pad.
- Sampler
  - 16-pad internal sampler for WAV and FLAC with per-pad pan, fader, LPF/HPF, tuning, an amp envelope with hold and curve, trimming, reverse, loop, normalize and choke groups, plus recording straight onto a pad with a metronome count-in. Pads can be sent to the global send buses one at a time, so a single pad sits in the reverb while the rest of the kit stays dry.
- Piano Synth
  - Physically modelled (waveguide) piano with brightness, decay, inharmonicity, LPF/HPF shaping, release, and stereo pan spread.
- Piano Synth V2
  - A larger physically modelled piano, voiced against a Yamaha CP-80 recording. A bank of resonators, one per partial, so that stiffness, per-partial decay, the two-stage decay of a struck unison and the weakly radiated bass fundamental are each modelled on their own. Hammer Hardness, Richness, Brightness, Inharmonicity, Unison Detune, Double Decay and Stretch Tuning.
- Piano Synth V3
  - A corrected revision of the CP-80 model, kept as a separate device so songs written against V2 keep playing V2. The piezo pickup's alternating sign is preserved through the strike comb, a partial standing in for a unison pair carries the pair's weight, and the stringing is bichord over the whole compass, as a CP-80 is. Adds Velocity Sensitivity, defaulting to half, which lifts softer strikes toward the loud ones without changing their tone.
- Piano Synth Acoustic
  - Physically modelled concert grand, fitted to a recording of the Yamaha CFX across the whole keyboard: the hammer, the strike point, the soundboard, stretch tuning, inharmonicity and the two-stage decay of a key's two or three strings. The sustain pedal lifts the dampers and lets the other strings ring in sympathy, the soft pedal softens the hammers, the top keys have no dampers, and a Stretch knob tunes it to equal temperament for playing with synthesizers.
- Kick808
  - TR-808-style bass drum built on a pulse-excited resonator, sweeping from a short click to a long sub boom. Pitched and monophonic, so Key Track and Glide let it play bass lines as well as drums, with Tuning, Tone, Decay, Drive and a pitch envelope. A note selector sets Tuning to a note.
- Kick 909
  - TR-909-style bass drum, fitted to recordings of a 909 at every combination of Tune, Attack and Decay at 0, 3, 7 and 10: the pitch sweep Tune lengthens, the click and the noise Attack adds, and Decay's changing shape. Adds the RD-9's Pitch and Pitch Depth, measured on one along with its sweep at noon, Drive, an amp envelope, Chromatic mode for tuned kicks, factory presets and presets of your own. A note selector sets Pitch so that the sweep ends on a note.
- Kick Synth
  - Physically modelled acoustic bass drum: a batter head whose pitch drops as the tension of the hit lets go, more on a harder hit, a front head that is ported or solid and tuned against it, a pillow, felt to hard beaters, shell knock, and a mic from inside the drum to outside the front head. Its presets are fitted to recordings of real kicks: a damped and an open 24", a 20" from inside and outside, and a kick tuned high. Tuned up it plays toms, and its presets include techno kicks and toms.
- Snare Synth
  - Physically modelled snare drum synthesizer combining an eight-mode batter membrane with coupled resonant bottom head, non-linear contact snare wire chatter, stick strike dynamics (click, hardness, radial position), shell resonance, drive, and stereo pan spread.
- Kick Synth EDM
  - Synthesized electronic kick of two layers, each a pitched body swept down from Pitch Depth, a beater knock and an attack click, with its own envelope, filters, level and offset. Each section of a layer can be switched off, the body and beater can be tuned to a note, and Copy from A/B duplicates one layer into the other. Soft, Hard, Fold and Tube drive over both, an LFO that moves either layer or both, Chromatic mode for tuned kicks, and 30+ presets, 808 and 909 ones among them.
- Kick Synth FM
  - Four-operator FM kick on the FM Synth's eight algorithms, with a 20-300 Hz Tune that a note selector can set, a pitch envelope, operator feedback, a noise source that modulates an operator, and each operator and the noise switchable on and off. Oversampled Soft, Hard, Fold and Tube drive, LPF and HPF, Chromatic mode anchored at C-3, a live algorithm diagram, 20+ factory presets and presets of your own.
- Stereo Percussions
  - The small percussion that fills out the sides of a mix: twelve synthesized engines (Tick, Shaker, Wood, Metal, Blip, Foley, Rim, Clap, Tambourine, Membrane, FM and Scrape), one per patch, played chromatically. Every hit gets a pan, pitch, decay, color, level and timing of its own, and Width scatters the hits across the stereo field while staying mono-compatible. In Manual mode a note is one hit; in Euclidean and Manual Pattern modes a held note plays a step pattern in time with the song, with probability, ratchets, accents and a playhead. 30+ presets.
- String & Voice
  - Vintage string/choir ensemble inspired by the Roland VP-330 / Behringer VC340, with strings and voice registers, BBD ensemble chorus, and a sidechain vocoder.
- String & Voice V2
  - The same ensemble rebuilt against a recording of the hardware. The Strings section carries the Upper and Lower switches the hardware has, saying which half of the split it sounds on, with Balance for how loud, and a Tone control fitted to that recording instead of V1's 8'/4' levels, which a VC340 does not have. Voices are summed rather than scaled by how many are sounding, so releasing part of a chord no longer lifts the notes still held, and a Velocity Sensitivity control spans both sections at once. V1 is untouched.
- String & Voice V3
  - A further revision against the same recording, kept separate again so V2 is untouched. The register structure follows the hardware's: Lower Male at 8' and 4', Upper Male at 8' with Female at 4', and no Female 8' at all, because a VC340 does not have one.
- String & Voice V4
  - Fourth-generation VC340/VP-330 string, choir and vocoder synthesizer, kept separate from V3. Runs a free-running top-octave divide-down master clock with global vibrato and Pitch Bend Range, dedicated short-delay 3-phase BBD ensembles for Strings (always on) and Voice, RC exponential envelopes with click-free retriggering, a 4-formant vocal bank, a pre-formant 10-band vocoder with Direct Mic / Sibilance, and 10+ factory presets.
- String Ensemble
  - Divide-down string machine in the Solina tradition: twelve master oscillators tapped at 16'/8'/4' by every key, so octaves stay phase-locked and polyphony is unlimited. Bass section (Contrabass, Cello) below the split with its own Volume Bass, upper section (Horn, Viola, Trumpet, Violin) above it, plus Crescendo/Sustain Length, ensemble chorus and a swept phaser.
- Speech
  - Formant speech synthesizer that says a typed phrase, pitched to the notes played. English text is read by a letter-to-sound rule set with stress; anything between slashes is taken as literal phonemes, and an apostrophe marks the stressed syllable. Trigger a whole phrase from one note, a syllable per note, or a sentence per note so that one device carries a whole lyric — free-running, stretched to a set length, or fitted to the note that speaks it. Nine voice types, from Male and Female through Child, Deep and Breathy to Giant, Elder, Alien and Monster, the last of which growls on a doubled glottal period rather than on an unsteady one. Formant Shift, Glide, Sibilance, Breathiness, Intonation and a Portamento that slides between notes played over a line already being spoken.
- Speech V2
  - Second-generation formant speech synth kept separate from Speech, built on a Klatt-style hybrid cascade/parallel vocal tract with nasal pole–zero antiresonance, place-of-articulation consonant–vowel coarticulation, a Liljencrants–Fant (LF) glottal source with return-phase spectral tilt, physiological voicing onset and phrase-final release dynamics, smooth vibrato onset, punctuation-driven boundary intonation and pauses, vowel-centered downstepped pitch accents, consonant microprosody, S-curve diphthongs with Step-mode nucleus sustain, expanded English pronunciation (numbers, contractions, exception lexicon, pre-fortis vowel clipping, alveolar flap and dark L), and MIDI Pitch Bend.
- Noise FX
  - Noise and sound-effect generator for risers, downlifters, sweeps, impacts, wind, crackle, zaps and sirens. Stereo coloured noise blended with a ring-modulated tone through a resonant, saturating filter, a tempo-synced gate and an amp envelope, with two sweeps and an LFO each driving two destinations. Synced to beats, one note fires a riser that ends on the downbeat; Chromatic plays the patch like a sampler, and the Whistle filter mode makes swept wind howl.
- Space FX
  - Four-voice trance space-effects synthesizer combining Cluster, FM Space, Ring Warp, Harmonic and Metal Crash engines with stereo air noise, seven stereo filter modes including continuous 5-vowel Formant morphing and 24 dB/oct resonant LP 24 / BP 24, two BPM-synced sweep envelopes, an LFO with smoothed level modulation for click-free synced pumping, stereo Mod FX (Phaser, Flanger, Comb, Freq Shift), tempo ping-pong delay, and a +12 st Shimmer Reverb (`Init` + 25+ trance presets including resonant chorus sweeps, long reverse crash risers and vocal sweeps).
- Sub Mixer
  - Groups other devices so a whole set is mixed and processed as one entity, with its own insert effects, Volume, Gain and Pan. Members keep their own reverb sends, Sub Mixers can be nested, and Volume/Pan can be ridden from a track over MIDI CC.
- LFO
  - A modulator rather than an instrument: four LFOs, each sweeping any device's or effect's parameter. Free, tempo-synced or one-shot, with a rate divider up to 64, Bipolar/Unipolar/Tremolo modes, delay, fade, phase, smoothing, and restart and velocity from the notes on its own track. It rides on top of the knob's setting, so the knob stays where it was set.
- XY Pad
  - A modulator played by hand: four pads, each axis moving any device's or effect's parameter. The centre of a pad is the knob's own setting, and letting go glides it back over a Return time, or holds it there at 0 ms. When an LFO and a pad move the same parameter, their moves add up, and the target picker says so. Choosing a device for an axis picks the next parameter nothing moves yet, and fills an empty other axis with the one after it: cutoff and resonance on a synth, then the next pair on the next pad.
- Performance Panel
  - A strip under the editor for playing while the song plays, without a dialog in the way: XY pads, RTAs, a slot-free Master L/R & Balance meter, and LUFS, dBTP and Stereo Field meters side by side, in an order set by dragging their title bars, saved with the project. Shown with Ctrl+P or from the View menu; it never takes the keyboard from the editor.
- Phase LEDs
  - A red LED on every device LFO glows with its shape, so its rate and waveform can be read at a glance.
- Dynamic Routing
  - Per-device Effect Sends for flexible mixing.
- Mixer View
  - A permanent horizontal Master strip (L/R peak/RMS meters, L/C/R balance bar and master clip LED) pinned above every device side by side as channel strips, with the same Gain, Fader and Pan as the device's own dialog, Mute and Solo switches (with right-click invert), its meter and clip LED, and shortcuts to the device, its insert rack and its sends.
  - Gain Stage: hold it while a device plays and its Gain moves until the loudest part reads at the gain staging target, by Peak or RMS, with a per-device trim.
- Mixing Overview
  - An audit of the whole mix as an engineer would do it: gain staging, EQ balance, dynamics, routing, stereo phase and the master chain, each finding with a button that jumps to the device or effect concerned. An optional Scan Audio pass renders the song at 1x to measure LUFS, true peak, LRA, spectral tilt and resonances, low-end correlation and per-device clipping and L/R balance. It also flags automations and modulations left without a target after a device or effect was swapped or removed. Under View => Mixing Overview... (Ctrl+Shift+M).
- Song Overview
  - The whole song at a glance: a lane per track with its notes drawn as a piano roll, the play order running across them. A playhead follows the song and lights up each note it reaches with a circle sized by its velocity; clicking a note puts the editor on it. Notes can be moved, lengthened and deleted by dragging, and Shift+drag or Ctrl+click selects several to delete or transpose together. Tracks and columns can be muted at one play order position only, for builds and breakdowns without copying patterns, and what is muted where is marked in red. The play order strip shows the song's key and where it changes.
- Audio Overview
  - A live, pannable 2D signal-flow map of the whole project, drawn as the engine actually runs it: drag to pan freely, Ctrl+wheel to zoom, and trigger Play/Stop directly from the toolbar. Each device shows its track colors, CPU/clip indicators, latest-note animation, real pre/post-fader chain order, and live wire flashes across audio, sidechain, modulation, and per-pad send buses; send effect chains show parameter summaries, clicking any device or effect opens its editor directly, and columns are automatically laid out to minimize crossings.

### Effects Racks
- Master and Per-Device Effect Racks
  - Studio-quality effects hub with support for multiple independent instances. Every effect below is available in both the master rack and each device's insert rack. Effects with built-in presets take presets of your own as well.
- 8-Band Parametric EQ
  - High-precision equalizer with multiple filter types (Bell, Shelf, Cut, Notch) per band and Mid/Side processing modes.
- 32-Band Graphical EQ
  - Third-octave mastering equalizer, 16 Hz to 20 kHz at ±12 dB, whose curve passes through its sliders. Mid/Side modes and an optional Linear Phase mode.
- Vintage Passive EQ
  - Passive "program equalizer" in the EQP-1A tradition, with interacting low Boost/Atten shelves, a high bell Boost with Bandwidth, and a separate high Atten shelf.
- Air Band EQ
  - Six-band parallel-summed "air band" equalizer whose fixed bands (Sub, 40 Hz, 160 Hz, 650 Hz, 2.5 kHz) are taps added back to the dry signal rather than a cascade.
- Simple EQ
  - A single "Sounds Good" knob sweeping a fixed loudness-smile curve: low-shelf body, a gentle low-mid scoop and a high-shelf air lift.
- FDN Reverb
  - High-quality Feedback Delay Network algorithm with 8 studio presets (Hall, Cathedral, etc.), fine-grained controls and a Solo to hear the tail alone.
- Ambience
  - A short, dense space to glue a mix and take the dryness off, rather than a tail to be heard: input diffusion, an early field of irregular reflections and a short tail that drifts slowly so it never rings, with the space's own low and high cut.
- Reverb 224
  - A late-seventies digital reverb after the Lexicon 224: an eight-line tank running at the machine's own 34 kHz behind its 8 kHz band limit and gain-ranging 12-bit converters, with eight programs, separate bass and mid decay times either side of a crossover, a treble decay and a depth control.
- Reverb Random Hall
  - A Lexicon 480L-inspired stereo concert hall reverb with four-stage input diffusion, early reflections, and a four-branch Hadamard tank modulated by non-periodic Spin/Wander random motion to eliminate metallic ringing without chorus warble. Features Shape/Spread onset bloom, two-band RT60 decay (Bass Multiply + Crossover) and HF Damping, Depth, Width, Low/High Cut, optional Vintage 16-bit gain-ranging converter warmth (with 14.5 kHz roll-off), Mix/Solo, and 12 factory presets.
- Endless Reverb
  - Large ambient reverb built on an 8-line modulated Householder FDN with input diffusion, plus a Freeze switch for an infinite tail.
- Shimmer Reverb
  - A long reverb whose tail is shifted up an octave and fed back into itself, so that it blooms into a choir above the source, with Size, Decay, Damping, Shimmer, Pre-Delay, modulation, Width and a Freeze switch.
- Early Reflections
  - The room a sound is in, without a tail: the first arrivals off the walls, with Size, Diffusion, Damping, Pre-Delay, Width and a Solo for hearing only the reflections.
- Room Mics
  - Re-records the signal in a box room: place the stereo source and three stereo mic pairs (Close, Room and Far) by dragging on the room floor plan, choose the wall, floor and ceiling materials from Stone to Audience, and set each pair's polar pattern (Omni, Cardioid, Figure-8), spacing, angle and level. Early reflections are convolved from scattered image sources per octave band and handed over to a diffused FDN tail matched to the room's Eyring decay.
- Compressor
  - Feed-forward compressor with soft-knee interpolation, lookahead support, Peak/RMS detection, side-chain source selection, and real-time gain reduction metering.
  - Like the other compressors, it shows the average gain reduction of the last second heard, with a Match button that sets the makeup gain to put it back.
- Compressor 2A
  - Optical leveler after the LA-2A: Peak Reduction, Gain and Compress/Limit, with a program-dependent two-stage release, a valve output stage and gain reduction metering.
- Compressor 76
  - Feedback FET limiting amplifier after the 1176: Input, Output, microsecond Attack, two-stage Release, Ratio buttons including All-Buttons-In, sidechain Low Cut, Blackface/Blue Stripe character switch, oversampled saturation and gain reduction metering.
- Compressor VCA
  - Feed-forward VCA bus compressor after the SSL G-Bus: stepped Ratio and Attack, Auto, tempo-synced or Manual Release, side-chain Low Cut, Stereo Link, Drive into the VCA and output stages, and parallel Mix.
- Multiband Compressor
  - Three bands split by Linkwitz-Riley crossovers that sum back flat, with per-band threshold, ratio, knee, attack, release, makeup, bypass, solo and gain reduction metering. The side chain source is split by the same crossovers.
- De-Esser
  - Zero-latency vocal and mix sibilance tamer with Split-Band (4th-order Linkwitz-Riley), Bell, and Wideband modes, Relative (level-independent) and Absolute detectors, Linked / Dual Mono / Mid / Side stereo routing, Sidechain and Delta auditioning, live curve and gain-reduction trace, and 10+ factory presets.
- Auto Ducker
  - Side-chain driven level rider with Threshold, Knee, Attack, Hold and Release. Amount is signed, so the same effect ducks the signal out of the way or lifts it with the side chain.
- Gate
  - Noise gate and downward expander in one. Ratio sets how steeply the level falls away below the Threshold, and Range floors it, so a drum can be tightened by twelve dB rather than silenced. Hold and a fixed six dB of hysteresis keep a level sitting near the threshold from rattling the gate open and shut.
- Limiter
  - Lookahead brickwall peak limiter with Threshold, Ceiling, Release and Lookahead controls, a Boost switch for maximum loudness, and gain reduction metering.
- True Peak Limiter
  - 4x inter-sample true-peak lookahead brickwall limiter combining ITU-R BS.1770 polyphase FIR and Catmull-Rom detection with S-curve attack smoothing, Boost, BPM-synced Auto Release, and true-peak hold metering.
- Magic Master
  - EDM-focused six-stage automatic mastering processor (Sub & Phase, 7-band Auto EQ with selectable tonal profiles, Multiband Glue, Stereo & Air, 4x Soft Clipper, boosting True-Peak Limiter) with Threshold and Ceiling controls, an Input Trim that Analyze Song sets to bring the mix to -16 LUFS, display-only LUFS metering, offline Analyze Song calibration, song-context awareness, 20+ gain-staging-preserving presets, and Learned Reference Profiles that learn mastering targets from your own reference tracks.
- Clipper
  - Hard/soft clipper with adjustable threshold and output gain.
- Saturator
  - Multi-mode saturation/distortion for adding harmonics and warmth.
- Tube Stage
  - Valve preamp stage with a Bias control for the operating point, so the same drive can run from nearly symmetric to hard against cutoff, plus Triode/Pentode curves, a tilt Tone control and oversampled shaping.
- Drive
  - Overdrive with Drive amount, dry/wet Mix and output Gain, in Soft (tanh), Hard (clip), Fold (wavefolder) and Dist algorithms.
- Bass Grinder
  - Split-band bass preamp distortion: Split keeps the fundamental out of an asymmetric diode clipper so a kick or a bass stays weighty while the band above it is ground up, with Blend, Drive, a Color voicing and a three-band tone stack.
- Analog Bus
  - Stereo console bus processor with Tight 25/50 Hz HPF, selectable A (American discrete op-amp) and N (British iron transformer) console stages in A, N, A->N or N->A order, expandable Color module slot (Bus 4000, Tape, Vinyl, Lo-Fi 12) with parallel Color Mix, three-band Baxandall + Air Tone EQ (Pre or Post saturation), Vintage high-frequency roll-off, deterministic Analog L/R tolerance/drift, elliptical Aspect widening and measured Auto Gain.
- Analog Fuzz
  - A synth's drive knob rather than a pedal in front of one: the fuzz stage sits inside the filter it overdrives, so the resonance gives way under drive instead of screaming, and the harmonics come out filtered rather than laid on top. Drive, Fuzz, Bias, Cutoff, Resonance, Mix and Output.
- Bit Crusher
  - Word length and sample rate thrown away separately. Fewer bits is grit that follows the signal; a lower rate folds everything above its new Nyquist back down as aliases, which is the metallic half of the sound. Deliberately not oversampled, because unlike every other nonlinear effect here its aliases are the point.
- Wave Designer
  - Transient shaper with Attack and Sustain, level-independent by design, plus Gain, Mix and a gain meter. Not a compressor: it acts on how sharply the signal changes, never on how loud it is.
- Stereo Exciter
  - Aural exciter that distorts the band above Tune and adds the harmonics back, for air and detail that was never in the signal. Odd/even Timbre blend, Harmonics, Mix and a Solo mode.
- Stereo Enhancer
  - Psychoacoustic "psycho EQ" with saturated bass harmonics, a midrange dip, a top band and a side-only Spread that leaves a mono source mono.
- Chorus
  - Stereo chorus with rate, depth, delay, width, and LPF/HPF shaping.
- Delay
  - Studio-standard delay with feedback, tempo sync, and Mono/Ping-Pong/Tape modes.
- Flanger
  - A swept short delay summed back with the dry signal. The fixed time offset combs at harmonically spaced notches and sweeping it drags the whole series along, which the ear follows as one moving resonance — the jet whoosh a phaser cannot do, because its notches are not harmonically related. Bipolar Feedback, since the two polarities comb at different frequencies, plus a Rate Divider up to 64.
- Tremolo
  - Level modulated by an LFO, downward only, so turning Depth up never turns the track up. At a Stereo Phase of 180 degrees the two channels duck in opposition and the sound swings between the speakers while its mono sum stays put — which a panner, moving the sound itself, does not do.
- Auto Filter
  - Cutoff and resonance sweeps that belong to the rack rather than to the instrument. LPF/HPF/BPF/Notch at 12 or 24 dB/oct, two LFOs with the Synth's waveforms and tempo sync (one on the cutoff, one on the resonance), an envelope follower with attack and release, bipolar non-linear intensities, a stereo phase offset for wide sweeps, gain and mix.
- Phaser
  - 2 to 12 all-pass stages, one notch per pair, swept by an LFO with the Synth's waveforms and tempo sync. Centre frequency, Depth, bipolar Feedback, a stereo phase offset defaulting to quadrature, gain and mix, plus a Rate Divider (1 to 64) for sweeps lasting minutes or several bars.
- Panner & Auto Panner
  - Static stereo panning plus an LFO-driven auto panner, the latter with tempo sync and a Rate Divider up to 64 for pans that sweep over several bars.
- Stereo Widener
  - Width set per band, so the bottom can be held in the middle while everything above it opens out.
- Dimension
  - Builds width out of a mono source rather than widening one that already has it.
- Doubler
  - A copy of the part a few milliseconds late, like a second take, for width without detuning. Mono Safe puts the copy in the side signal so the mono sum is untouched; Haas puts it on the right channel. A steep Low Cut keeps every note centred, and Drift lets the delay wander like a tape double.
- Reference & Crossfeed
  - Reference plays the mix as another system would — Car, Club, Phone, Laptop, Hall, Boombox, Earbuds, TV or Nearfield. Crossfeed puts back the far-ear arrival that headphones do not give you. Neither is ever printed into a render.
- Monitor
  - Mono and single-channel fold-downs for checking a mix by ear, also never printed into a render.
- All-Pass Filter
  - Multi-stage all-pass filter for phase shaping.
- Dynamic EQ
  - A single Bell, Low Shelf, High Shelf or Flat band that stays flat until its detector goes over the threshold and then moves by up to its Gain, cutting or boosting. The detector hears this signal or a side chain, through the band only or the full range, in Stereo, Mid or Side, with a level meter and a Listen switch to find the frequency to react to.
- Resonance Tamer
  - Finds narrow peaks that stick out of the spectrum as it plays and cuts only those, with bells that follow them and add no latency. Depth, Selectivity, Sharpness, Focus, a frequency range, Linked, Stereo or Mid/Side, and Delta to hear what is taken out.
- Phase Scope
  - Polarity, channels, width, bass mono, sample-exact delay and gain, with a scope that freezes the signal against a reference, such as the kick against the bass, on every hit and reads out whether the two reinforce or cancel.
- Gain
  - A plain level trim, for gain staging into the rest of the chain.
- Metering & Analysis
  - LUFS loudness meter with a live gated integrated reading, dBTP true-peak meter, a real-time analyzer (RTA), and a Stereo Field Meter with goniometer and correlation.

### Editing & Sequencing
- Keyboard-Driven Workflow
  - Fast, tracker-style editing using decimal values (0-127).
- Advanced Automation
  - Linear, Sine wave, Half Sine and Random modulation for MIDI CCs and Pitch Bend.
- Parameter Automation
  - Drive any instrument's or effect's controls directly, in their own units (Hz, ms, dB) rather than 128 MIDI steps, absolutely or relative to the knob's own setting, from 0% up to 200%. Sampler pads and drum machine drums are targets of their own.
- Automation Curves
  - Every automation is drawn as a vertical curve over its note column, so what moves is seen beside the notes. Curves can be drawn node by node; click one to edit it, right-click to edit or delete it. XY pad moves recorded while playing land here as drawn curves too.
- Pattern-Based Sequencing
  - Flexible play order management with independent pattern lengths.
- Track & Column Management
  - Cut, copy, paste and transpose a column or a track in all patterns at once, in one undo step.
  - Move tracks and note columns left or right, wrapping around the ends, and delete a column. Deleting is a soft delete: adding a column back restores the most recently deleted one with its notes, automations and mixer settings, and the columns left behind keep their own.
- Arpeggiator & Chords
  - Integrated arpeggiator with multiple patterns (Up, Down, Random) and customizable chord offsets.
- MIDI Side-Chain
  - Trigger MIDI CC events based on other tracks or columns.
- Step Recording
  - Record notes directly from a MIDI controller into the editor, at the toolbar's velocity or as played.

### MIDI & Connectivity
- MIDI Mappings
  - Map controller CCs to any device parameter per project, with MIDI Learn. The mod wheel works on every instrument.
- MIDI Hot-Plug
  - Automatic detection and setup of MIDI devices as they go online/offline.
- Virtual MIDI Out
  - Use Noteahead to control other software or external hardware.
- Wide Hardware Support
  - Tested with a vast range of Arturia, Behringer, Korg, Roland, and Yamaha gear.
- Standard MIDI File Import & Export
  - Export to MIDI File Format 1 (SMF Type 1) including automations, and import Standard MIDI Files (notes, velocity, tempo, CC, program/bank changes, and pitch bend with configurable pattern length and quantization).

### Tools
- Audio Recorder
  - Direct-to-disk recording from the selected audio source.
- Calculators
  - Built-in Delay time, Note frequency and dB-to-linear Gain converters.
- Version History
  - Keeps the song's versions as Git commits of the song file alone, on save or with `File => Commit This Version...`.
  - Writes the commit messages from what changed: notes per pattern and track, tracks, devices, effects, parameters, automations.
  - Lists the versions and their changes, and restores one or opens it as a copy.

##
## Some important design choices

### Software framework

Noteahead is written in Qt/QML/C++20, because it's a relevant, stable, and well-known technology stack especially in the Linux-world. Qt also has a very good support for safe threads and it performs well. The MIDI backend is currently based on RtMidi, but the architecture is such that it can be easily changed.

### Tracks and note columns

Only one "instrument" can be set per track (it's possible to change patch on-the-fly, however). I don't like the traditional concept where each note includes the instrument number and can be inserted anywhere. In my opinion this easily leads into a mess and the workflow is clumsy.

All values are entered in decimal format, typically ranging from 0 to 127 to align with the MIDI protocol and also used in many synthesizers. I've never been a fan of the hexadecimal notation commonly used in trackers.

### Internal timing strategy

The song is rendered into events just before playing. Accurate timestamps are calculated for each event beforehand in order to achieve a drifting-free timing. The player thread syncs to these event timestamps.

### Project file format

Noteahead reads and saves to a custom XML-based format. This has several pros:

* It supports more feature than just a simple MIDI-file.
* A plain text project file works well with version control systems like Git. You can immediately see what you have changed in the project. A binary-formatted project file is a black box and a PITA. Noteahead uses this itself: its Version History commits the song to the Git repository it is in.

The file also records the version and Git commit of the Noteahead build that last saved it, so that an old song can be reproduced or debugged with exactly the same code.

Several..? That was only two, come on!

##
## License

Noteahead's source code is licensed under **GNU GPLv3**. See COPYING for the complete license text.

Noteahead contains no samples or recordings of any instrument: every sound is synthesized, its models fitted to measurements. Roland, Behringer, Moog, Yamaha, Korg, Lexicon, Universal Audio and the other company and product names mentioned are trademarks of their respective owners, used only to identify products. Noteahead is not affiliated with or endorsed by any of them.

##
## Install instructions

Currently Debian packages for Ubuntu 24.04 LTS and Ubuntu 26.04 LTS are provided. Installation, for example:

    $ sudo apt install ./noteahead-0.1.0-ubuntu-24.04_amd64.deb

On other distributions, use an AppImage. It carries its own Qt and needs nothing installed
beyond the graphics and audio libraries a desktop already has. JACK is optional: a copy is
bundled and used only if the system has none, so the system's own JACK is always preferred
when it is there.

There are two, named after the Ubuntu release they were built on:

* `24.04` runs on the most systems: it requires glibc 2.38 or newer, which covers
  Ubuntu 24.04, Debian 13 and Fedora 39 onwards.
* `26.04` carries a newer Qt, but requires glibc 2.43 or newer, which covers Ubuntu 26.04 onwards.

    $ chmod +x Noteahead-13.0.0-x86_64-24.04.AppImage
    $ ./Noteahead-13.0.0-x86_64-24.04.AppImage

To build them yourself, run `./scripts/build-appimage-docker` in the project root. It builds one in
an Ubuntu 24.04 and one in an Ubuntu 26.04 container, so the AppImages stay portable whatever the
host happens to be; `IMAGES=ubuntu:24.04` builds only the one. There is also
`./scripts/build-appimage`, which builds directly on the host: quicker to iterate on, but the
result only runs on hosts at least as new as the one that built it.

##
## Build instructions

Currently Noteahead depends on Qt >= 6.4. Actually that's the only thing that defines the Ubuntu version if stock Qt is to be used.

Noteahead is currently being developed on Ubuntu 24.04 LTS and on Ubuntu 26.04 LTS with the stock Qt 6 from repositories.

###
### Build dependencies on Ubuntu (>= 24.04)

Packages needed for building:

    $ sudo apt install build-essential cmake pkg-config ninja-build qt6-base-dev qt6-declarative-dev qt6-tools-dev qt6-l10n-tools librtmidi-dev librtaudio-dev libsndfile-dev libjack-jackd2-dev

**Note**: As we are in the middle of the PipeWire transition, the Jack development files might not be needed.

Additional packages needed to run:

    $ sudo apt install qml6-module-qtcore qml6-module-qtqml qml6-module-qtqml-workerscript qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-dialogs qml6-module-qtquick-layouts qml6-module-qtquick-templates qml6-module-qtquick-window

Noteahead's own translations are compiled into the binary, but the strings Qt itself supplies
(standard dialog buttons and the like) come from Qt's translation catalogues:

    $ sudo apt install qt6-translations-l10n

Without it the application is still fully translated; only those Qt-supplied strings stay in English.

###
### Build and run on CLI

    $ mkdir build && cd build

    $ cmake -GNinja ..

    $ ninja

    $ ./noteahead

The build records the Git commit it is made from, so build from a Git checkout with `git` installed
when you can. Without them it still builds, and a `git archive` tarball still knows its commit;
otherwise pass it yourself with `cmake -DNOTEAHEAD_GIT_COMMIT=<hash> ..`.

Optionally install locally:

    $ ninja install

###
### Run unit tests on CLI

    $ ctest

###
### Updating translations

The translation sources live in `src/translations` as one `.ts` file per language. They are checked
in, and only `lrelease` runs during a normal build, so nothing regenerates them by accident.

After adding or changing a translatable string, rescan the sources:

    $ ninja update_translations

That runs `lupdate` over `src/application`, `src/common`, `src/domain`, `src/infra` and `src/view`,
picking up both `tr()` in C++ and `qsTr()` in QML. It writes without location comments on purpose:
line numbers shift on unrelated edits and turn every translation merge into a conflict.

The target uses the `lupdate` belonging to the Qt this project is configured against, not whatever
is first on `PATH`. On a system with `qtchooser` the one on `PATH` is Qt 5's, whose QML parser
silently drops strings from files it cannot parse.

Translate the `.ts` files with Qt Linguist:

    $ sudo apt install qt6-l10n-tools linguist-qt6

    $ linguist src/translations/noteahead_fi.ts

To add a language, add its `.ts` to the `TS` list in `src/CMakeLists.txt` and its locale name to
`Constants::Language::supportedLanguages()`. `language_service_test` fails if the two disagree.

###
### Create a Debian package

    $ cpack -G DEB

##
## User manual

Noteahead ships with a complete user manual, available in the application under **Help => User Manual...**. It has a table of contents, follows the current theme, and covers everything in detail: the toolbar, the editor columns, every internal device and effect, automations, synchronization, and audio rendering.

The manual source lives in [`src/view/qml/Manual.html`](src/view/qml/Manual.html).

A quick keyboard shortcut reference is also available under **Help => Shortcuts...**, and **Help => What's New...** shows what changed in the current version.

The section below is only a quick start — the manual is the authoritative reference.

##
## Basic usage

### Quick start

**1) Give a track a sound.** Click the settings icon on a track header to open **Track Settings**. A track plays either an external MIDI instrument or one of Noteahead's internal devices:

* **External MIDI**: pick the MIDI output port and channel of your synth or drum machine. Devices are hot-plugged, so they appear as they come online.
* **Internal device**: click **Device Rack...** in the same dialog (also under **View => Device rack...**), press **(+)** on a free slot, pick an instrument from the **Device Gallery** — Synth, Synth 5, Wavetable Synth, FM Synth, JU Synth, JU Synth 08, Synth D, Synth Saw, Bass Synth, Bass Synth TD, Bass Synth TD V2, Electric Bass, Drum Synth, Drum Synth V2, Drum Synth 808, Drum Synth 909, FM Drums, Sampler, Piano Synth, Piano Synth V2, Piano Synth V3, Piano Synth Acoustic, Kick 808, Kick 909, Kick Synth, Kick Synth EDM, Kick Synth FM, Snare Synth, Stereo Percussions, String & Voice, String & Voice V2, String & Voice V3, String & Voice V4, String Ensemble, Speech, Speech V2, Noise FX or Space FX, or the Sub Mixer, LFO or XY Pad — and then select its internal port (e.g. *Noteahead Internal Device 1 (Noteahead Synth)*) back in Track Settings. Nothing external is needed; Noteahead renders these itself.

**2) Set up the track.** Click the track name to rename it. `[+]`/`[-]` in the track header adds or removes note columns.

**3) Sequence.** Press **ESC** to enter edit mode and use your PC keyboard as a virtual "piano": **Z**..**M** is the lower octave (**Z** is "C"), **Q**..**U** the higher one. The **STEP**, **VEL** and **OCT** spinners in the toolbar control the cursor advance, the default velocity and the base octave.

**4) Play.** Press **SPACE** or use the play buttons.

**5) Build the song.** In the *Pattern* section, the **PAT** spinner selects the pattern being edited (increase it to create a new one) and **LEN** sets its length in lines — each pattern can have its own. Click the pattern name to rename it. In the *Song* section, **POS** selects the position in the play order, **PAT** the pattern assigned to it, and **LEN** the song length. Right-click a position button to mark it as skipped.

**6) Mix.** Each device rack slot has **Insert FX** for its own effect rack, **Sends** for the shared send effects, and a fader with a level meter and clip LED for gain staging. **View => Mixer...** shows every device side by side as channel strips for balancing the whole thing at once. The master rack is under **View => Master effect rack...**.

**7) Export.** **File => Render audio...** renders offline to WAV or FLAC, either as a master mix or as per-track stems, with optional normalization and a loudness report. **File => Export MIDI file...** writes an SMF Type 1 file including automations.

### Editor columns

Each note column line has four fields:

    C-4 100 00 064

* **Note**: pitch and octave, or `OFF` for a note off event.
* **Velocity**: `000`..`127`.
* **Delay**: sub-line timing offset for humanizing.
* **Pan**: `000`..`127`, sent as MIDI CC #10, on any note column and on any line, with or without a note. MIDI CC #10 is channel-wide, so if several columns carry a pan value on the same line their average is what gets sent — for independently panned parts use separate tracks or the Panner rack effect.

### Context menu

The main context menu is accessed by right-clicking on the editor view. Its actions are grouped by scope — **Line**, **Column**, **Track**, **Pattern**, **Song** and **Selection** — and cover cut/copy/paste, transposition, note-off insertion, velocity and pan interpolation, MIDI CC and pitch bend automations, and line events such as patch changes. Lines that have an event assigned are rendered in an accent color.

### Most important "special" keys

| Key | Action |
| --- | --- |
| **ESC** | Toggle edit mode |
| **SPACE** | Toggle play mode |
| **INSERT** | Insert an empty line and move subsequent lines down |
| **BACKSPACE** | Delete the current line and pull subsequent lines up |
| **DELETE** | Clear the current event |
| **A** | Insert a note off event |
| **F3** / **F4** | Decrease / increase the current octave |
| **Z**..**M** | Play/insert notes of the lower octave |
| **Q**..**U** | Play/insert notes of the higher octave |
| **Ctrl + Z** / **Ctrl + Y** | Undo / redo |

Song and files:

| Key | Action |
| --- | --- |
| **F5** / **F6** / **F8** | Play / stop / rewind the song |
| **Ctrl + Shift + R** | Toggle audio recording |
| **Ctrl + S** / **Ctrl + A** | Save / save as |
| **Ctrl + R** | Render audio |
| **Ctrl + E** / **Ctrl + I** | Export / import a MIDI file |

Windows and views (each key also closes its own window, and the three rack windows switch to each other):

| Key | Action |
| --- | --- |
| **Ctrl + D** | Device Rack |
| **Ctrl + M** | Mixer |
| **Ctrl + B** | Master effect rack |
| **Ctrl + P** | Toggle the Performance Panel |
| **Ctrl + Shift + O** | Song Overview |
| **Ctrl + Shift + M** | Mixing Overview |
| **Ctrl + +** / **Ctrl + -** / **Ctrl + 0** | Zoom the editor in / out / reset |

Cut/Copy/Paste (also available via right-clicking on the editor):

| Scope | Cut | Copy | Paste |
| --- | --- | --- | --- |
| Selection | **Ctrl + X** | **Ctrl + C** | **Ctrl + V** |
| Column | **Alt + F3** | **Alt + F4** | **Alt + F5** |
| Track | **Shift + F3** | **Shift + F4** | **Shift + F5** |
| Pattern | **Ctrl + F3** | **Ctrl + F4** | **Ctrl + F5** |

Transposition (also available via right-clicking on the editor):

| Scope | -1 semitone | +1 semitone | -12 semitones | +12 semitones |
| --- | --- | --- | --- | --- |
| Column | **Alt + F9** | **Alt + F10** | **Alt + F11** | **Alt + F12** |
| Track | **Shift + F9** | **Shift + F10** | **Shift + F11** | **Shift + F12** |
| Pattern | **Ctrl + F9** | **Ctrl + F10** | **Ctrl + F11** | **Ctrl + F12** |

##
## Real-world test cases

I have tested Noteahead with at least these devices (USB MIDI):

* Arturia Keystep
* Behringer DeepMind 6
* Behringer Model D
* Behringer RD-6
* Behringer RD-8 MK II
* Behringer RD-9
* Behringer Solina String Ensemble
* Behringer TD-3-MO
* Behringer VC340
* Eventide SPACE
* Korg Electribe 2
* Korg KROSS
* Korg Minilogue XD
* Korg Monologue
* Novation Bass Station II
* Roland SP-404 MK II
* Roland TR-8S
* Yamaha CP4

##
## Why am I doing this?

I'm a tracker musician and also a professional software engineer. I don't want to depend on closed source software with closed file formats for my music work, and I can build the tool I want instead. Besides, I like living in the past.

Noteahead is a one-person project that I develop in my free time and give away for free, source code included. I have used it for all of my own music since 2024, and I test every release by making music with it.

It is not a weekend project either. It has been in development since 2020: thousands of commits, roughly half a million lines of C++ and QML, and 278 test suites. Many of the instruments and effects have been fitted by measurement, sweep by sweep, against the real hardware they model. That kind of work takes years, not an afternoon.

### Priorities and feedback

Lately most of the work has gone into the audio engine, the internal instruments and the effects, because that is how I make music now. The MIDI side is stable and in daily use, but it gets new features mostly when someone asks for them. If something you need is missing, please [open an issue](https://github.com/juzzlin/Noteahead/issues) and describe what you are trying to do: a concrete request is the fastest way to get it on the list.

Like any software that is still alive, Noteahead will never be finished. Every release fixes some things and adds others, and constructive feedback is always welcome.
