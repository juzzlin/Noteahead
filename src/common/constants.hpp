// This file is part of Noteahead.
// Copyright (C) 2024 Jussi Lind <jussi.lind@iki.fi>
//
// Noteahead is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
// Noteahead is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Noteahead. If not, see <http://www.gnu.org/licenses/>.

#ifndef CONSTANTS_HPP
#define CONSTANTS_HPP

#include <chrono>
#include <cstdint>
#include <optional>

#include <QString>
#include <QStringList>

namespace noteahead::Constants {

using namespace std::chrono_literals;

QString applicationName();

//! Resource path of the example song embedded in the binary.
QString exampleSongPath();
//! Resource path of the song template @p name embedded in the binary, e.g. "Template-EDM".
QString templatePath(QString name);
QString applicationVersion();
//! The Git commit this build was made from, in full, if the build could find it out
std::optional<QString> applicationCommit();
//! Whether this build had uncommitted changes on top of applicationCommit()
bool applicationCommitDirty();
//! The version with the build's commit, e.g. "13.0.0-e39e56a2". See versionWithCommit().
QString applicationVersionWithCommit();
//! @p version with the short hash of @p commit and, if @p dirty, a "-dirty" flag: "13.0.0-e39e56a2-dirty".
//! Just @p version when the commit is unknown.
QString versionWithCommit(const QString & version, const std::optional<QString> & commit, bool dirty);

QString copyright();

QString license();

QString fileFormatVersion();
QString fileFormatExtension();
QString deviceSettingsExtension();
//! Extension of a single exported rack effect.
QString effectSettingsExtension();
//! Extension of a whole exported effect rack. Kept apart from a single effect's so that the two
//! kinds of file cannot be handed to each other's importer, which would silently do nothing.
QString effectRackSettingsExtension();
//! Extension of a single user preset: a device's or effect's parameters under a name of the
//! user's own. Kept apart from the settings extensions above, which carry a whole device or
//! effect rather than only what a preset is allowed to write.
QString presetFileExtension();
QString midiFileExtension();

QString qSettingsCompanyName();
QString qSettingSoftwareName();
QString webSiteUrl();

//! Where the version check asks for the latest release: GitHub's API, which answers in JSON and
//! leaves drafts and pre-releases out.
QString latestReleaseApiUrl();
//! The release's page, for the user to go to.
QString releasePageUrl(QString version);

//! How long a version check is good for: at most one request a day, however often the
//! application is started.
constexpr std::chrono::hours versionCheckInterval()
{
    return std::chrono::hours { 24 };
}

//! The startup check waits this long, so that it never competes with loading the project.
constexpr std::chrono::seconds versionCheckStartupDelay()
{
    return std::chrono::seconds { 5 };
}

constexpr const char * smokeTestOption()
{
    return "--smoke-test";
}

//! Renders a project without the UI and exits; see CommandLineRenderService.
constexpr const char * renderOption()
{
    return "--render";
}

//! How long --smoke-test keeps the UI running before it quits.
constexpr std::chrono::seconds smokeTestDuration()
{
    return std::chrono::seconds { 3 };
}

constexpr std::chrono::seconds versionCheckTimeout()
{
    return std::chrono::seconds { 10 };
}

//! Directory holding the user's own presets, under the application's configuration directory. One
//! subdirectory per device or effect type, so that no type can ever be offered another's presets.
QString userPresetDirectoryName();
QString magicMasterProfileDirectoryName();

//! Appended to a user preset's name in a preset dropdown. The user's own patches sit in the same
//! numbering as the factory ones, so this is what tells the two apart.
QString userPresetMarker();

size_t defaultPatternLineCount();
size_t defaultTrackCount();

// How many note columns the editor shows side by side at most. Narrow editors show fewer,
// down to minVisibleUnitCount(), so that the track headers stay readable.
quint64 defaultVisibleUnitCount();
quint64 minVisibleUnitCount();

// A song always keeps at least this many tracks, regardless of how many of them fit on screen.
quint64 minTrackCount();

size_t deviceRackSize();
size_t effectRackSize();

//! The Performance Panel's height until it is resized, in pixels.
int defaultPerformancePanelHeight();

int transposeMin();
int transposeMax();

QString samplerDeviceName();
QString synthDeviceName();
QString wavetableSynthDeviceName();
QString bassSynthDeviceName();
QString bassSynthTdDeviceName();
QString bassSynthTdV2DeviceName();
QString drumSynthDeviceName();
QString drumSynthV2DeviceName();
QString juSynthDeviceName();
QString juSynth08DeviceName();
QString pianoSynthDeviceName();
QString pianoSynthV2DeviceName();
QString pianoSynthV3DeviceName();
QString kick808DeviceName();
QString kickSynthDeviceName();
QString kickSynthEdmDeviceName();
QString kickSynthFmDeviceName();
QString kick909DeviceName();
QString electricBassDeviceName();
QString pianoSynthAcousticDeviceName();
QString synth5DeviceName();
QString synthDDeviceName();
QString synthSawDeviceName();
QString snareSynthDeviceName();
QString stereoPercussionsDeviceName();
QString subMixerDeviceName();
QString stringVoiceDeviceName();
QString stringVoiceV2DeviceName();
QString stringVoiceV3DeviceName();
QString stringVoiceV4DeviceName();
QString stringEnsembleDeviceName();
QString speechDeviceName();
QString speechV2DeviceName();
QString fmSynthDeviceName();
QString fmDrumsDeviceName();
QString drumSynth808DeviceName();
QString drumSynth909DeviceName();
QString lfoDeviceName();
QString xyPadDeviceName();
QString noiseFxDeviceName();
QString spaceFxDeviceName();

QString internalDevicePortPrefix();
double defaultSampleRate();

//! Real-time priority requested for the audio callback thread. The playback worker threads sit one
//! step below it, so they can never preempt the thread that is waiting for them.
int audioCallbackRealTimePriority();

//! Added to the lookahead the backend's own behaviour asks for, in milliseconds.
//!
//! An event can only be placed in audio that has not been rendered yet. How far ahead that is comes
//! from the backend and is measured rather than guessed; this covers the jitter in the player
//! thread getting to the event at all. Too small is not a failure: the event is applied at the first
//! frame left, which is exactly what happened before any of this existed.
int playbackScheduleMarginMs();

//! Variable the PulseAudio protocol reads the stream's target latency from.
QString pulseLatencyEnvironmentVariable();

//! How many buffers' worth of latency the PulseAudio stream asks for, matching the number of
//! buffers the stream itself is opened with.
int pulseLatencyBufferCount();

constexpr float minEffectLevel()
{
    return 0.001f;
}

//! Level the Device Rack's meter marker sits at, in dBFS: where a gain staged device should be
//! reading. -18 is the EBU R128 reference; -20 (SMPTE), -14 and -12 are the other common choices,
//! which is why this is a setting rather than a fixed line.
constexpr int defaultGainStagingTargetDb()
{
    return -18;
}

//! Share of the distance to the gain staging target that each step of Gain Stage covers, in percent.
//! A step is taken every gainStagingIntervalMs(); much faster than this overshoots, since the RMS
//! reading it follows lags 300 ms behind.
constexpr int defaultGainStagingSpeedPercent()
{
    return 20;
}

//! Interval of the steps Gain Stage takes while its button is held.
constexpr int gainStagingIntervalMs()
{
    return 100;
}

//! Minutes without input or playback after which the session timer stops counting.
constexpr int defaultIdleTimeoutMinutes()
{
    return 5;
}

constexpr int minIdleTimeoutMinutes()
{
    return 1;
}

constexpr int maxIdleTimeoutMinutes()
{
    return 60;
}

//! Which reading the Mixer's OUT region shows on every strip: an id from the view list in
//! OutputMeter.qml, stored as a string rather than an index so that reordering that list cannot
//! silently change what an existing installation shows. "level" is the unweighted post-fader level,
//! which is the one that answers headroom and energy; "loudness" is the K-weighted LUFS reading.
QString defaultMixerOutputMeterView();

//! Milliseconds a note-off precedes the next note-on on the same column, unless the song or the
//! channel says otherwise. Real MIDI hardware needs the gap to retrigger. This is both the fallback
//! for a song that stores no offset and the value new songs are seeded with, so the two cannot drift
//! apart. Long enough for hardware to notice, short enough to stay well inside a single line.
constexpr std::chrono::milliseconds defaultAutoNoteOffOffset()
{
    return 25ms;
}

constexpr float uiInternalScaling()
{
    return 1000.0f;
}

//! Longest delay or fade an LFO's engagement envelope can be set to, in seconds. The knobs that set
//! it are cubic, so the short times vibrato actually needs keep most of the travel.
constexpr double maxLfoEnvelopeTimeSeconds()
{
    return 5.0;
}

//! Where unity gain sits on a fader's 0..1 throw. Everything above it is boost, so the usable
//! range is -inf .. maxFaderBoostDb(). Chosen so the taper below unity is the linear-amplitude
//! one faders had before the boost range existed, just compressed into the lower part of the throw.
//! How automations are drawn over the tracker lines.
//!
//! Curve plots each automation as its own vertical trace across the column, value on the horizontal
//! axis; Tint is the older single blended background colour per line.
enum class AutomationDisplayMode
{
    Tint = 0,
    Curve = 1
};

constexpr int defaultAutomationDisplayMode()
{
    return static_cast<int>(AutomationDisplayMode::Curve);
}

//! How the per-column volume meter is drawn in the tracker.
//!
//! Gradient is the continuous red/yellow/green bar; Lines is a ladder of thin accent-coloured
//! rungs in the same footprint.
enum class VolumeMeterStyle
{
    Gradient = 0,
    Lines = 1
};

constexpr int defaultVolumeMeterStyle()
{
    return static_cast<int>(VolumeMeterStyle::Gradient);
}

//! How the notes played are drawn in the bottom bar.
//!
//! Gradient colours each note by its pitch, red through yellow to green; Accent draws them all in
//! the accent color.
enum class NoteAnimationStyle
{
    Gradient = 0,
    Accent = 1
};

constexpr int defaultNoteAnimationStyle()
{
    return static_cast<int>(NoteAnimationStyle::Accent);
}

//! Width of an automation curve in the tracker, in tenths of a pixel. Stored as tenths because the
//! useful range is finer than a whole pixel, matching how the render settings store their level.
constexpr int defaultAutomationCurveThicknessTenths()
{
    return 15;
}

constexpr float faderUnityPosition()
{
    return 0.75f;
}

//! How far a fader can be pushed past unity, in dB.
constexpr float maxFaderBoostDb()
{
    return 10.0f;
}

//! Highest MIDI CC value an internal device's fader accepts.
//!
//! 127 keeps meaning unity, so every stored automation value means exactly what it always did; the
//! values above it are what reaches into the boost range. External gear stays on the MIDI 1.0
//! range — PropertyService is what decides which of the two a port gets.
constexpr int faderMaxMidiCcValue()
{
    return static_cast<int>(127.0f / faderUnityPosition() + 1.0f);
}

static_assert(faderMaxMidiCcValue() > 127 && faderMaxMidiCcValue() <= 255, "The fader's CC range has to extend past MIDI 1.0 and still fit in a byte");

//! MIDI CC controller the tracker's pan column writes to.
constexpr uint8_t panMidiCcController()
{
    return 10;
}

namespace Language {

//! Qt locale names of the languages shipped with the application, in the order the selector lists
//! them. Must stay in sync with the TS list in src/CMakeLists.txt: a name here without a matching
//! .qm resource leaves the selector offering a language that silently does nothing.
QStringList supportedLanguages();

//! The language's name in that language itself, as language menus conventionally show it. Not
//! translated: a reader looking for their own language recognises it in its own spelling.
QString nativeLanguageName(const QString & language);

//! Resource path prefix the application's own .qm files are embedded under, sans language suffix.
QString translationsResourceBase();

//! Language used by the untranslated source strings, and the fallback when nothing else matches.
QString sourceLanguage();

} // namespace Language

namespace RackEffectType {
QString reverb();
QString compressor();
QString compressor2A();
QString compressor76();
QString compressorVca();
QString multibandCompressor();
QString delay();
QString dimension();
QString doubler();
QString earlyReflections();
QString chorus();
QString clipper();
QString drive();
QString analogFuzz();
QString bassGrinder();
QString saturator();
QString tubeStage();
QString waveDesigner();
QString stereoEnhancer();
QString stereoExciter();
QString stereoWidener();
QString stereoFieldMeter();
QString limiter();
QString endless();
QString panner();
QString autoPanner();
QString autoDucker();
QString autoFilter();
QString phaser();
QString eq8BandParametric();
QString eq32BandGraphical();
QString eq8BandParametricLegacy();
QString vintagePassiveEq();
QString airBandEq();
QString simpleEq();
QString allPassFilter();
QString lufsMeter();
QString dbtpMeter();
QString rta();
QString monitor();
QString phaseScope();
QString dynamicEq();
QString ambience();
QString reverb224();
QString crossfeed();
QString reference();
QString gain();
QString gate();
QString bitCrusher();
QString flanger();
QString tremolo();
QString roomMics();
QString resonanceTamer();
QString analogBus();
QString truePeakLimiter();
QString magicMaster();
QString shimmerReverb();
QString deEsser();
} // namespace RackEffectType

//! What a Performance Panel element shows. Saved in projects: never rename.
namespace PanelElementType {
QString xyPad();
QString rta();
QString lufsMeter();
QString dbtpMeter();
QString stereoFieldMeter();
QString magicMaster();
} // namespace PanelElementType

namespace NahdXml {

QString xmlKeyFileFormatVersion();

QString xmlKeyApplicationName();
QString xmlKeyApplicationVersion();
QString xmlKeyApplicationCommit();
QString xmlKeyApplicationCommitDirty();

QString xmlKeyCreatedDate();

QString xmlKeyTypeName();

QString xmlKeyBankEnabled();
QString xmlKeyBankLsb();
QString xmlKeyBankMsb();
QString xmlKeyBankByteOrderSwapped();

QString xmlKeyBeatsPerMinute();

QString xmlKeyChannel();
QString xmlKeyGroup();

QString xmlKeyColumn();
QString xmlKeyColumns();
QString xmlKeyColumnCount();
//! Live column indices in order. Written only when they are not the plain 0..columnCount-1.
QString xmlKeyColumnIndices();
QString xmlKeyColumnSettings();

QString xmlKeyChordNote1Offset();
QString xmlKeyChordNote1Velocity();
QString xmlKeyChordNote1Delay();
QString xmlKeyChordNote2Offset();
QString xmlKeyChordNote2Velocity();
QString xmlKeyChordNote2Delay();
QString xmlKeyChordNote3Offset();
QString xmlKeyChordNote3Velocity();
QString xmlKeyChordNote3Delay();
QString xmlKeyArpeggiatorEnabled();
QString xmlKeyArpeggiatorPattern();
QString xmlKeyArpeggiatorEventsPerBeat();

QString xmlKeyController();
QString xmlKeyEnabled();

QString xmlKeyCutoff();
QString xmlKeyHpfCutoff();

QString xmlKeyDelay();
QString xmlKeyMidiDelayEnabled();
QString xmlKeyMidiDelayLines();
QString xmlKeyMidiDelayFeedback();
QString xmlKeyMidiDelayMaxRepetitions();
QString xmlKeyTranspose();
QString xmlKeyDrumTrack();

QString xmlKeyVelocityJitter();
QString xmlKeyVelocityKeyTrack();
QString xmlKeyVelocityKeyTrackOffset();
QString xmlKeyAutoNoteOffOffset();
QString xmlKeyAutoNoteOffSyncEnabled();
QString xmlKeyAutoNoteOffSyncDenominator();
QString xmlKeyIndex();

QString xmlKeyInstrument();
QString xmlKeyInstrumentSettings();

QString xmlKeySendMidiClock();
QString xmlKeySendTransport();

QString xmlKeyPlayOrder();
QString xmlKeyPatternAttr();
QString xmlKeyPosition();
QString xmlKeySkipped();
//! A track or a column muted at one play order position, as a child of its Position
QString xmlKeyMutedTrack();
QString xmlKeyMutedColumn();
QString xmlKeyLength();
QString xmlKeyTimeSpent();

QString xmlKeyLine();
QString xmlKeyLineEvent();
QString xmlKeyLines();
QString xmlKeyLineCount();
QString xmlKeyLinesPerBeat();

QString xmlKeyLookahead();
QString xmlKeyParameters();
QString xmlKeyMidiCcSetting();
QString xmlKeyMidiSideChain();

QString xmlKeyMixer();
QString xmlKeyMasterEffects();
QString xmlKeyMasterCalibration();
QString xmlKeyMasterProfile();
QString xmlKeySourceTrackCount();
QString xmlKeyContour();
QString xmlKeyMbVoicing();
QString xmlKeyStereoVoicing();
QString xmlKeyClipperVoicing();
QString xmlKeyTargetLufs();
QString xmlKeyTargetLra();
QString xmlKeyHasMeasuredSpectrum();
QString xmlKeyMeasuredSpectrum();
QString xmlKeyAutoEq();
QString xmlKeyPeakNotches();
QString xmlKeyMultibandRefRms();
QString xmlKeyMeasuredInputLufs();
QString xmlKeyInsertEffects();
QString xmlKeySendEffects();
QString xmlKeySendChains();
QString xmlKeySendChain();
QString xmlKeyEffect();
QString xmlKeySend();
QString xmlKeyDeviceSlot();
QString xmlKeyEffectSlot();
QString xmlKeySubIndex();

QString xmlKeyAudioRecorder();
QString xmlKeyLatestRecordingFilePath();
QString xmlKeyLatestRecordingStartTick();
QString xmlKeyLatestRecordingEndTick();

QString xmlKeyAutomation();

QString xmlKeyMidiCcAutomation();
QString xmlKeyPitchBendAutomation();
QString xmlKeyParameterAutomation();
QString xmlKeyAutomationTarget();
QString xmlKeyOwner();
QString xmlKeyOwnerId();
QString xmlKeyParameterName();
QString xmlKeyInterpolation();
QString xmlKeyLocation();
QString xmlKeyId();
QString xmlKeyUuid();
QString xmlKeyLine0();
QString xmlKeyLine1();
QString xmlKeyValue0();
QString xmlKeyValue1();
QString xmlKeyCurve();
//! A drawn automation's node, inside its Interpolation
QString xmlKeyNode();
QString xmlKeyNodeLine();
QString xmlKeyComment();
QString xmlKeyComposer();
QString xmlKeyExportTags();
QString xmlKeyMetadata();
QString xmlKeyNotes();
QString xmlKeyRenderSettings();
QString xmlKeySongSettings();
QString xmlKeyFormat();
QString xmlKeySampleRate();
QString xmlKeyBitDepth();
QString xmlKeyDitherMode();
QString xmlKeyOversampleFactor();
QString xmlKeyNormalize();
QString xmlKeyNormalizeEnabled();
QString xmlKeyNormalizeLevelTenthsDb();
QString xmlKeyTrimEnabled();
QString xmlKeyTrimMinutes();
QString xmlKeyTrimSeconds();
QString xmlKeyLeadInEnabled();
QString xmlKeyLeadInSeconds();
QString xmlKeyLeadInTenths();
QString xmlKeyFadeInEnabled();
QString xmlKeyFadeInSeconds();
QString xmlKeyFadeInTenths();
QString xmlKeyFadeOutEnabled();
QString xmlKeyFadeOutSeconds();
QString xmlKeyFadeOutTenths();
QString xmlKeySilenceEnabled();
QString xmlKeySilenceSeconds();
QString xmlKeySilenceTenths();
QString xmlKeyAnalyzeEnabled();
QString xmlKeyFastRender();
QString xmlKeyTags();
QString xmlKeyTag();
QString xmlKeyTitle();
QString xmlKeyArtist();
QString xmlKeyAlbum();
QString xmlKeyDate();
QString xmlKeyGenre();
QString xmlKeyTrackNumber();

QString xmlKeyModulation();
QString xmlKeyCycles();
QString xmlKeyAmplitude();

QString xmlKeyInverted();
QString xmlKeyOffset();

QString xmlKeyColumnAttr();
QString xmlKeyColumnMuted();
QString xmlKeyColumnSoloed();
QString xmlKeyColumnVelocityScale();
QString xmlKeyTrackAttr();
QString xmlKeyTrackMuted();
QString xmlKeyTrackSoloed();
QString xmlKeyTrackVelocityScale();

QString xmlKeyName();

QString xmlKeyNone();
QString xmlKeyNote();
QString xmlKeyPads();
QString xmlKeyNoteOn();
QString xmlKeyNoteOff();
QString xmlKeyNoteData();

QString xmlKeySlot();
//! Device slots in the order the rack draws them. Written only when they are not the plain 0..rackSize-1.
QString xmlKeySlotOrder();
QString xmlKeyMembers();
QString xmlKeyMember();
QString xmlKeyMidiMappings();
QString xmlKeyMidiMapping();
QString xmlKeyKind();
QString xmlKeyPan();
QString xmlKeyReverbSend();
QString xmlKeyReverbSend1();
QString xmlKeyReverbSend2();
QString xmlKeyReverbSend3();
QString xmlKeyReverbSend4();

QString xmlKeyPatch();

QString xmlKeyPattern();
QString xmlKeyPatterns();
QString xmlKeyPerformancePanel();
QString xmlKeyPanelElement();
QString xmlKeySourceId();

QString xmlKeyPortName();

QString xmlKeyRelease();
QString xmlKeyReleaseValue();
QString xmlKeyEventsPerBeat();
QString xmlKeyLineOffset();

QString xmlKeyTrack();
QString xmlKeyTracks();

QString xmlKeyTrackCount();

QString xmlKeyTargetValue();

QString xmlKeyType();
QString xmlKeyValue();

QString xmlKeyVelocity();
QString xmlKeyVolume();
QString xmlKeyFader();
QString xmlKeyExpression();
QString xmlKeyGain();
QString xmlKeyInputGain();

QString xmlKeyProject();
QString xmlKeySettings();
QString xmlKeySong();

QString xmlKeySourceColumn();
QString xmlKeySourceTrack();
QString xmlKeySideChain();
QString xmlKeySideChainTarget();
QString xmlKeySideChainSettings();

QString xmlKeyDevices();
QString xmlKeyDevice();
QString xmlKeyCategory();
QString xmlKeyParameter();
QString xmlKeyParameterValueType();
QString xmlKeyMin();
QString xmlKeyMax();
QString xmlKeyDefault();
QString xmlKeyScale();
QString xmlKeySampler();
QString xmlKeySynth();
QString xmlKeyOscillator();
QString xmlKeyWaveform();
QString xmlKeyLevel();
QString xmlKeyShape();
QString xmlKeyPitch();
QString xmlKeySync();
QString xmlKeyOctave();
//! A device muted from its Mixer row, as an attribute of its Device
QString xmlKeyMuted();
//! A device soloed from its Mixer row, as an attribute of its Device
QString xmlKeySoloed();
QString xmlKeyMultiType();
QString xmlKeyMultiKeyTrack();
QString xmlKeyMultiLpfCutoff();
QString xmlKeyMultiLpfResonance();
QString xmlKeyMultiLpfSlope();
QString xmlKeyMultiHpfCutoff();
QString xmlKeyMultiHpfSlope();
QString xmlKeyMultiEngine();
QString xmlKeyMultiOctave();
QString xmlKeyVpmType();
QString xmlKeyVpmRatioOffset();
QString xmlKeyVpmFeedback();
QString xmlKeyVpmNoiseDepth();
QString xmlKeyVpmShapeModInt();
QString xmlKeyVpmModAttack();
QString xmlKeyVpmModDecay();
QString xmlKeyVpmModKeyTrack();
QString xmlKeyVoiceMode();
QString xmlKeyMode();
QString xmlKeyStereoMode();
QString xmlKeyStereoLink();
QString xmlKeyLinearPhase();
QString xmlKeyAutoGain();
QString xmlKeyStereoPhase();
//! Every device's stereo width. Not "width", which Noise FX already uses for a parameter of its own.
QString xmlKeyStereoWidth();
QString xmlKeyBaseRate();
QString xmlKeyRate();
QString xmlKeyPhrase();
QString xmlKeyGlide();
QString xmlKeyFormantShift();
QString xmlKeyBreathiness();
QString xmlKeyConsonantLevel();
QString xmlKeySibilance();
QString xmlKeyVoiceType();
QString xmlKeyVoiceEngine();
QString xmlKeyOpenQuotient();
QString xmlKeyVoicePerturbation();
QString xmlKeyIntonation();
QString xmlKeyTriggerMode();
QString xmlKeySyncMode();
QString xmlKeySyncLength();
QString xmlKeySyncDivision();
QString xmlKeyDepth();
QString xmlKeyDynamics();
QString xmlKeyEnvironment();
QString xmlKeyRoom();
QString xmlKeyDetune();
QString xmlKeyFeedback();
QString xmlKeyRateDivider();
QString xmlKeyWidth();
QString xmlKeyMix();
QString xmlKeyThreshold();
QString xmlKeyRatio();
QString xmlKeyRange();
QString xmlKeyKnee();
QString xmlKeyMakeup();
QString xmlKeyPeakReduction();
QString xmlKeyCeiling();
QString xmlKeyBoost();
QString xmlKeyFreeze();
QString xmlKeyGated();
QString xmlKeyHold();
QString xmlKeyHoldTime();
QString xmlKeyInvertLeft();
QString xmlKeyInvertRight();
QString xmlKeyMonoBassFrequency();
QString xmlKeyDcBlock();
QString xmlKeyDetectorSource();
QString xmlKeyDetectorFilter();
QString xmlKeyListen();
QString xmlKeyPadParameterPrefix();
QString xmlKeyDrive();
QString xmlKeyDriveDb();
QString xmlKeyFuzz();
QString xmlKeyBias();
QString xmlKeyBlend();
QString xmlKeySplitFreq();
QString xmlKeyColor();
QString xmlKeySize();
QString xmlKeyDamping();
QString xmlKeyDiffusion();
QString xmlKeyEarlyLate();
QString xmlKeyProgram();
QString xmlKeyBassDecay();
QString xmlKeyMidDecay();
QString xmlKeyTrebleDecay();
QString xmlKeyEnhance();
QString xmlKeyConverters();
QString xmlKeyPreDelay();
QString xmlKeyVoiceDepth();
QString xmlKeyPortamento();
QString xmlKeyPanSpread();
QString xmlKeyPanSpreadMode();
QString xmlKeyVoiceBalance();
QString xmlKeyVoiceUpperMale8();
QString xmlKeyPitchBendRange();
QString xmlKeyResonance();
QString xmlKeyResonanceEnabled();
QString xmlKeyFilterType();
QString xmlKeyFilterSlope();
QString xmlKeyLpfSlope();
QString xmlKeyHpfSlope();
QString xmlKeyKeyTrack();
QString xmlKeyAttack();
QString xmlKeyAttackTime();
QString xmlKeyDecay();
QString xmlKeySustain();
QString xmlKeyReleaseTime();
QString xmlKeyIntensity();
//! Where an XY pad stands on one axis: what a recorded take automates.
QString xmlKeyPadPosition();
QString xmlKeyTarget();
QString xmlKeyDelayType();
QString xmlKeyDelayTime();
QString xmlKeyDelayFeedback();
QString xmlKeyDelayDepth();
QString xmlKeyDelayMix();
QString xmlKeyChorusRate();
QString xmlKeyChorusDepth();
QString xmlKeyChorusDelay();
QString xmlKeyChorusWidth();
QString xmlKeyChorusMix();
QString xmlKeyPitchLfoDepth();
QString xmlKeyFilterLfoDepth();
QString xmlKeyEnvPolarity();
QString xmlKeyPulseWidth();
QString xmlKeyPwmSource();
QString xmlKeySawEnabled();
QString xmlKeyPulseEnabled();
QString xmlKeyVcaMode();
QString xmlKeyChorusMode();
QString xmlKeyDelaySync();
QString xmlKeyDelaySyncDivision();
QString xmlKeyDelayFeedbackLpf();
QString xmlKeyDelayFeedbackHpf();
QString xmlKeyOscillatorDrift();
QString xmlKeyOscillatorInstability();
QString xmlKeyVoiceTolerance();
QString xmlKeyFilterDrive();
QString xmlKeyCrossModDepth();

QString xmlKeyBandType(size_t bandIndex);
QString xmlKeyBandFreq(size_t bandIndex);
QString xmlKeyBandGain(size_t bandIndex);
QString xmlKeyBandQ(size_t bandIndex);
QString xmlKeyBandSlope(size_t bandIndex);
QString xmlKeyBandThreshold(size_t bandIndex);
QString xmlKeyBandRatio(size_t bandIndex);
QString xmlKeyBandKnee(size_t bandIndex);
QString xmlKeyBandAttack(size_t bandIndex);
QString xmlKeyBandRelease(size_t bandIndex);
QString xmlKeyBandMakeup(size_t bandIndex);
QString xmlKeyBandBypass(size_t bandIndex);
QString xmlKeyBandSolo(size_t bandIndex);
QString xmlKeyBandWidth(size_t bandIndex);
QString xmlKeyCrossoverFreq(size_t crossoverIndex);

QString xmlKeyAmount();
QString xmlKeyBassGain();
QString xmlKeyBassFreq();
QString xmlKeyMidGain();
QString xmlKeyMidFreq();
QString xmlKeyMidQ();
QString xmlKeyHighGain();
QString xmlKeyHighFreq();
QString xmlKeyPeak();
QString xmlKeyZeroFill();
QString xmlKeyTimbre();
QString xmlKeyHarmonics();
QString xmlKeySolo();
QString xmlKeySelectivity();
QString xmlKeySharpness();
QString xmlKeyFocus();
QString xmlKeySpread();
QString xmlKeyMonoBass();
QString xmlKeyMonoFreq();
QString xmlKeyLowFreq();
QString xmlKeyLowBoost();
QString xmlKeyLowAtten();
QString xmlKeyHighBoostFreq();
QString xmlKeyHighBoost();
QString xmlKeyBandwidth();
QString xmlKeyHighAttenFreq();
QString xmlKeyHighAtten();

QString xmlKeyAirFreq();
QString xmlKeyAirGain();

QString xmlKeyVco1Waveform();
QString xmlKeyVco1Octave();
QString xmlKeyVco1Pitch();
QString xmlKeyVco1Shape();
QString xmlKeyVco1Roundness();
QString xmlKeyVco1Sync();
QString xmlKeyPhaseRandomness();
QString xmlKeySideChainSourceDevice();
QString xmlKeySideChainHpf();
QString xmlKeySideChainLpf();

QString xmlKeyVco2Waveform();
QString xmlKeyVco2Octave();
QString xmlKeyVco2Pitch();
QString xmlKeyVco2Shape();
QString xmlKeyVco2Roundness();
QString xmlKeyVco2Sync();
QString xmlKeyVco2Ring();

QString xmlKeyVco3Waveform();
QString xmlKeyVco3Octave();
QString xmlKeyVco3Pitch();
QString xmlKeyVco3Shape();
QString xmlKeyVco3Roundness();
QString xmlKeyVco3Sync();
QString xmlKeyVco4Waveform();
QString xmlKeyVco4Octave();
QString xmlKeyVco4Pitch();
QString xmlKeyVco4Shape();
QString xmlKeyVco4Roundness();
QString xmlKeyVco4Sync();

QString xmlKeyOsc1Pos();
QString xmlKeyOsc1Octave();
QString xmlKeyOsc1Pitch();
QString xmlKeyOsc1Level();

QString xmlKeyOsc2Pos();
QString xmlKeyOsc2Octave();
QString xmlKeyOsc2Pitch();
QString xmlKeyOsc2Level();
QString xmlKeyOsc2Sync();
QString xmlKeyOsc2Ring();

QString xmlKeyOsc3Pos();
QString xmlKeyOsc3Octave();
QString xmlKeyOsc3Pitch();
QString xmlKeyOsc3Level();
QString xmlKeyOsc3Sync();
QString xmlKeyOsc3Ring();

QString xmlKeyNoiseLevel();
QString xmlKeyNoiseEnabled();
QString xmlKeyNoiseModulation();
QString xmlKeyNoiseTarget();
QString xmlKeyNoiseAttack();
QString xmlKeyNoiseDecay();
QString xmlKeyNoiseCurve();
QString xmlKeyNoiseFilterMode();
QString xmlKeyNoiseCutoff();
QString xmlKeyNoiseResonance();

QString xmlKeyLpfCutoff();
QString xmlKeyLpfResonance();
QString xmlKeyHpfCutoff();

//! Per-oscillator tone filters, indexed from zero. Each VCO has a low pass and a high pass of its
//! own, ahead of the mix and of the filter section the whole voice runs through.
QString xmlKeyVcoLpfCutoff(size_t vcoIndex);
QString xmlKeyVcoHpfCutoff(size_t vcoIndex);
QString xmlKeyVcoLpfResonance(size_t vcoIndex);
QString xmlKeyVcoLpfSlope(size_t vcoIndex);
QString xmlKeyVcoHpfSlope(size_t vcoIndex);

QString xmlKeyAmpAttack();
QString xmlKeyAmpDecay();
QString xmlKeyAmpHold();
QString xmlKeyAmpSustain();
QString xmlKeyAmpRelease();
QString xmlKeyAmpVelocitySensitivity();
QString xmlKeyAmpCurve();

QString xmlKeyModelMorph();
QString xmlKeyCharacter();
QString xmlKeySpectralTilt();
QString xmlKeyHarmonicLimit();
QString xmlKeyOddEven();
QString xmlKeyUnisonWidth();
QString xmlKeyUnisonBlend();
QString xmlKeyFilterWidth();
QString xmlKeyFilterEnvAmount();
QString xmlKeyVelocityToFilter();
QString xmlKeyFilterAttack();
QString xmlKeyFilterDecay();
QString xmlKeyFilterSustain();
QString xmlKeyFilterRelease();
QString xmlKeyFilterCurve();
QString xmlKeyMod1Rate();
QString xmlKeyMod1Amount();
QString xmlKeyMod2Rate();
QString xmlKeyMod2Amount();
QString xmlKeySubWaveform();
QString xmlKeyPhaseMode();
QString xmlKeyUnisonVoices();
QString xmlKeyFilterModel();
QString xmlKeyMod1Source();
QString xmlKeyMod1Waveform();
QString xmlKeyMod1Dest();
QString xmlKeyMod2Source();
QString xmlKeyMod2Waveform();
QString xmlKeyMod2Dest();
QString xmlKeyOscOctave();

QString xmlKeyModAttack();
QString xmlKeyModDecay();
QString xmlKeyModIntensity();
QString xmlKeyModSustain();
QString xmlKeyModTarget();
QString xmlKeyModCurve();

QString xmlKeyLfoWaveform();
QString xmlKeyLfoMode();
QString xmlKeyLfoRate();
QString xmlKeyLfoIntensity();
QString xmlKeyLfoTarget();
QString xmlKeyLfoDelay();
QString xmlKeyLfoFade();
QString xmlKeyLfo2Waveform();
QString xmlKeyLfo2Mode();
QString xmlKeyLfo2Rate();
QString xmlKeyLfo2Intensity();
QString xmlKeyLfo2Target();
QString xmlKeyLfo2Delay();
QString xmlKeyLfo2Fade();
QString xmlKeyLfoRateDivider();
QString xmlKeyLfo2RateDivider();
QString xmlKeyLfoFreeRun();
QString xmlKeyLfo2FreeRun();
QString xmlKeyWavetableIndex();

//! FM operator parameters. @p operatorIndex is zero based; the keys count from one, the way the
//! operators are numbered everywhere a user sees them.
QString xmlKeyOperatorWaveform(size_t operatorIndex);
QString xmlKeyOperatorEnabled(size_t operatorIndex);
QString xmlKeyOperatorRatio(size_t operatorIndex);
QString xmlKeyOperatorDetune(size_t operatorIndex);
QString xmlKeyOperatorLevel(size_t operatorIndex);
QString xmlKeyOperatorVelocitySensitivity(size_t operatorIndex);
QString xmlKeyOperatorKeyScale(size_t operatorIndex);
QString xmlKeyOperatorAttack(size_t operatorIndex);
QString xmlKeyOperatorDecay(size_t operatorIndex);
QString xmlKeyOperatorSustain(size_t operatorIndex);
QString xmlKeyOperatorCurve(size_t operatorIndex);

QString xmlKeyAlgorithm();

QString xmlKeyMultiMode();
QString xmlKeyMultiShape();
QString xmlKeyMultiLevel();

QString xmlKeyMixLevel1();
QString xmlKeyMixLevel2();
QString xmlKeyMixLevel3();
QString xmlKeyMixLevel4();

QString xmlKeyPreset();
QString xmlKeyTypeId();

QString xmlKeyBassSynth();
QString xmlKeySubLevel();
QString xmlKeySubOctave();
QString xmlKeyEnvMod();
QString xmlKeyAccent();
QString xmlKeySlide();
QString xmlKeyDistDrive();
QString xmlKeyDistTone();
QString xmlKeyDistLevel();

QString xmlKeySample();
QString xmlKeySamples();
QString xmlKeyVoice();
QString xmlKeyVoices();
QString xmlKeySamplePath();
QString xmlKeyChannelMode();
QString xmlKeyChromaticMode();
QString xmlKeyEmbedWaveData();
QString xmlKeyStartOffset();
QString xmlKeyEndOffset();
QString xmlKeyReverse();
QString xmlKeyLoop();
QString xmlKeyLoopStart();
QString xmlKeyChokeGroup();
QString xmlKeyMono();

QString xmlKeyData();

QString xmlKeyDrumSynth();
QString xmlKeyPad();
QString xmlKeyTune();
QString xmlKeyClick();
QString xmlKeyClickTune();
QString xmlKeySnappy();
//! A drum machine channel's switch between its two voices, as the RD-8's tom/conga ones
QString xmlKeyVoiceSwitch();
//! RD-9 bass drum decay range switch: true for Enhanced (RD-9), false for Authentic (TR-909)
QString xmlKeyEnhancedDecay();
QString xmlKeySnareDecay();
QString xmlKeySnareTension();
QString xmlKeySnareBuzz();
QString xmlKeyHeadTension();
QString xmlKeyBody();
QString xmlKeyCrack();
QString xmlKeyPunch();
QString xmlKeyWireWidth();
QString xmlKeyPitchDrop();
QString xmlKeyFrontHead();
QString xmlKeyFrontTune();
QString xmlKeyShell();
QString xmlKeyMicPosition();
QString xmlKeyRing();
QString xmlKeyRingDecay();
QString xmlKeyBeaterLevel();
QString xmlKeyBeaterTune();
QString xmlKeyBeaterDecay();
QString xmlKeyBeaterSpread();
QString xmlKeyBeaterDrop();
QString xmlKeyBeaterEnabled();
QString xmlKeyBodyLevel();
QString xmlKeyBodyEnabled();
QString xmlKeyClickLevel();
QString xmlKeyClickEnabled();
QString xmlKeyClickNoise();
QString xmlKeyClickTone();
QString xmlKeyClickLength();
QString xmlKeyDriveMode();
QString xmlKeyPitchCurve();
QString xmlKeyPolarity();
//! What a Kick Synth EDM layer's parameter keys start with: "layerA_" for the first layer
QString xmlKeyLayerPrefix(size_t layer);
QString xmlKeyNeckPickup();
QString xmlKeyBridgePickup();
QString xmlKeyTone();
QString xmlKeyPitchDepth();
QString xmlKeyPitchDecay();

QString xmlKeyFrequency();
QString xmlKeyQ();
QString xmlKeyStages();

QString xmlKeyBrightness();
QString xmlKeyInharmonicity();
QString xmlKeyHardness();
QString xmlKeyStringDetune();
QString xmlKeyStretch();
QString xmlKeyRichness();
QString xmlKeyDoubleDecay();

QString xmlKeyLufsMeter();
QString xmlKeyDbTpMeter();

QString xmlKeyBandCount();
QString xmlKeyDbRange();
QString xmlKeyShowPinkNoise();
QString xmlKeyPinkNoiseLevel();
QString xmlKeySpeed();
QString xmlKeyZoom();
QString xmlKeyShowGuides();
QString xmlKeyFftRate();
QString xmlKeyGraphStyle();

QString embeddedDataPathPrefix();
QString embeddedDataFileSuffix();

QString xmlValueFalse();
QString xmlValueTrue();
QString xmlValueInt();
QString xmlValueBool();
QString xmlValueFloat();
QString xmlValueSineWave();
QString xmlValueHalfSine();
QString xmlValueDevice();
QString xmlValueMidi();
//! The message part of a MIDI pitch bend target's key, as in "2:pb".
QString xmlValuePitchBendKey();
QString xmlValueEffect();
QString xmlValueRelative();
QString xmlValueRandom();
QString xmlValueLinear();
QString xmlValueExponential();
QString xmlValueLogarithmic();
QString xmlValueEaseIn();
QString xmlValueEaseOut();
QString xmlValueEaseInOut();
QString xmlValueDrawn();
QString xmlValueSamplers();
QString xmlValueSynths();
QString xmlValueMixers();
QString xmlValueModulators();
QString xmlValueDrums();

QString xmlKeyStringsBalance();
QString xmlKeyStringsLevel8();
QString xmlKeyStringsLevel4();
QString xmlKeyStringsUpper();
QString xmlKeyStringsLower();
QString xmlKeyStringsTone();
QString xmlKeyStringsAttack();
QString xmlKeyStringsRelease();
QString xmlKeyVoiceMale8();
QString xmlKeyVoiceMale4();
QString xmlKeyVoiceFemale8();
QString xmlKeyVoiceFemale4();
QString xmlKeyVoiceAttack();
QString xmlKeyVoiceRelease();
QString xmlKeyVibratoRate();
QString xmlKeyVibratoDepth();
QString xmlKeyVibratoDelay();
QString xmlKeyEnsembleEnabled();
QString xmlKeyEnsembleMode();
QString xmlKeyVocoderEnabled();
QString xmlKeyVocoderSidechain();

QString xmlKeyContrabass();
QString xmlKeyCello();
QString xmlKeyViola();
QString xmlKeyViolin();
QString xmlKeyTrumpet();
QString xmlKeyHorn();
QString xmlKeyVolumeBass();
QString xmlKeyPhaserEnabled();
QString xmlKeyPhaserColor();
QString xmlKeyPhaserRate();
QString xmlKeyVelocitySensitivity();
QString xmlKeyModVelocitySensitivity();
QString xmlKeyFade();
QString xmlKeyPhase();
QString xmlKeySmoothing();
QString xmlKeyRetrigger();
QString xmlKeyModulationMode();
QString xmlKeyLfo();
QString xmlKeyLfos();
QString xmlKeyAxis();
QString xmlKeyReturnTime();
QString xmlKeyFaderPosition();
QString xmlKeySendTap();
QString xmlKeyGainStagingTrim();
QString xmlKeyGainStagingMode();

QString xmlKeyCrossMod();
QString xmlKeyVco1Range();
QString xmlKeyVco1Level();
QString xmlKeyVco2Range();
QString xmlKeyVco2CoarseTune();
QString xmlKeyVco2FineTune();
QString xmlKeyVco2Level();
QString xmlKeyPitchEnvDepth();
QString xmlKeyPitchEnvTarget();
QString xmlKeyVcfEnvSource();
QString xmlKeyVcfSlope();
QString xmlKeyVcaLfoDepth();
QString xmlKeyEnv1Attack();
QString xmlKeyEnv1Decay();
QString xmlKeyEnv1Sustain();
QString xmlKeyEnv1Release();
QString xmlKeyEnv1KeyFollow();
QString xmlKeyEnv2Attack();
QString xmlKeyEnv2Decay();
QString xmlKeyEnv2Sustain();
QString xmlKeyEnv2Release();
QString xmlKeyEnv2KeyFollow();
QString xmlKeyUnisonDetune();
QString xmlKeyDelayLevel();
QString xmlKeyStart();
QString xmlKeyEnd();
QString xmlKeySampleHoldRate();
QString xmlKeyCrackle();
QString xmlKeyPlayToEnd();
QString xmlKeyRingMod();
QString xmlKeyWobble();
QString xmlKeyModMix();
QString xmlKeyModDepth();
QString xmlKeyModSource1();
QString xmlKeyModSource2();
QString xmlKeyOscillatorModulation();
QString xmlKeyFilterModulation();
QString xmlKeyVco3Range();
QString xmlKeyVco3Level();
QString xmlKeyVco3KeyboardControl();
QString xmlKeyVco1On();
QString xmlKeyVco2On();
QString xmlKeyVco3On();
QString xmlKeyNoiseOn();
QString xmlKeyFeedbackOn();
QString xmlKeyKeyboardControl1();
QString xmlKeyKeyboardControl2();
QString xmlKeyEnv1DecaySwitch();
QString xmlKeyEnv2DecaySwitch();
QString xmlKeyNotePriority();
QString xmlKeyRoomWidth();
QString xmlKeyRoomDepth();
QString xmlKeyRoomHeight();
QString xmlKeyWallMaterial();
QString xmlKeyFloorMaterial();
QString xmlKeyCeilingMaterial();
QString xmlKeySourceX();
QString xmlKeySourceY();
//! A mic pair's controls, the pair numbered from zero
QString xmlKeyMicX(size_t micIndex);
QString xmlKeyMicY(size_t micIndex);
QString xmlKeyMicSpacing(size_t micIndex);
QString xmlKeyMicAngle(size_t micIndex);
QString xmlKeyMicPattern(size_t micIndex);
QString xmlKeyMicLevel(size_t micIndex);

QString xmlKeyAnalog();
QString xmlKeyAspect();
QString xmlKeyColorDrive();
QString xmlKeyColorMix();
QString xmlKeyColorMode();
QString xmlKeyDriveA();
QString xmlKeyDriveN();
QString xmlKeyEqEnabled();
QString xmlKeyEqGentle();
QString xmlKeyEqPre();
QString xmlKeyEqProfile();
QString xmlKeyLowCutMode();
QString xmlKeyLowGain();
QString xmlKeyRouting();
QString xmlKeyVintage();
QString xmlKeyAutoRelease();
QString xmlKeySubCleanEnabled();
QString xmlKeyMultibandEnabled();
QString xmlKeyStereoEnabled();
QString xmlKeyClipperEnabled();
QString xmlKeyLimiterEnabled();
QString xmlKeyTruePeak();
QString xmlKeyEngine();
QString xmlKeyStereoOffset();
QString xmlKeyShimmer();
QString xmlKeyPitchRandom();
QString xmlKeyDecayRandom();
QString xmlKeyColorRandom();
QString xmlKeyLevelRandom();
QString xmlKeyTimingRandom();
QString xmlKeySteps();
QString xmlKeyPulses();
QString xmlKeyRotate();
QString xmlKeyStepMaskLow();
QString xmlKeyStepMaskHigh();
QString xmlKeyProbability();
QString xmlKeyRatchet();

QString xmlKeyVco2SawEnabled();
QString xmlKeyVco2TriangleEnabled();
QString xmlKeyVco2PulseEnabled();
QString xmlKeyVco2PulseWidth();
QString xmlKeyVco2KeyboardControl();
QString xmlKeyPolyModFilterEnv();
QString xmlKeyPolyModOscB();
QString xmlKeyPolyModFreqA();
QString xmlKeyPolyModPwA();
QString xmlKeyPolyModFilter();
QString xmlKeyLfoSawEnabled();
QString xmlKeyLfoTriangleEnabled();
QString xmlKeyLfoSquareEnabled();
QString xmlKeyWheelModFreqA();
QString xmlKeyWheelModFreqB();
QString xmlKeyWheelModPwA();
QString xmlKeyWheelModPwB();
QString xmlKeyUnison();

} // namespace NahdXml
} // namespace noteahead::Constants

#endif // CONSTANTS_HPP
