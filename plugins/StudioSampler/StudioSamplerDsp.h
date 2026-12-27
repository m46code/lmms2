/*
 * StudioSamplerDsp.h - Clean-room C++17 FL-style Sampler & Granulizer DSP engine
 *
 * Features:
 *   - Classic FL-style SMP knobs: CRF (loop crossfade), Trim, In/Out fades, Pogo,
 *     Stereo Delay, Ring Mod (Mix/Freq), Boost/Clip, Tilt EQ, Swap Stereo,
 *     Reverse Polarity, Ping-Pong Loop, Time-Stretch modes.
 *   - 6-stage AHDSR envelopes (Delay, Attack, Hold, Decay, Sustain, Release, Amount)
 *     for Volume, Filter Cut (Mod X), Pitch, and Mod Y + LFO with Delay/Attack/Global.
 *   - Granulizer Mode (SamplerMode::Granulizer): Grain Attack/Hold/Spacing (-300..+300%),
 *     Wave Spacing (-300..+300% incl. reverse), Randomness %, Pan Spread, Start %,
 *     Loop, Freeze/Hold, Key To mapping (Pitch/Percent/Step/Transient), Hann windowing.
 *   - Pure C++17, zero Qt / LMMS dependency; Windows 10 MSVC / MinGW-w64 safe (pure ASCII).
 */

#ifndef LMMS_STUDIO_SAMPLER_DSP_H
#define LMMS_STUDIO_SAMPLER_DSP_H

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace lmms::sampler
{

enum class SamplerMode : int
{
	Standard = 0,
	Granulizer
};

enum class TimeStretchMode : int
{
	Resample = 0,
	Stretch,
	Transient,
	Harmonic
};

enum class GranularKeyTo : int
{
	Pitch = 0,
	Percent,
	Step,
	Transient
};

enum class FilterMode : int
{
	Off = 0,
	LowPass,
	BandPass,
	HighPass,
	Notch
};

enum class LfoShape : int
{
	Sine = 0,
	Triangle,
	Saw,
	Square,
	SampleAndHold
};

struct AdsrParams
{
	double attackMs = 5.0;
	double decayMs = 120.0;
	double sustain = 0.85;  // 0..1
	double releaseMs = 150.0;
	double delayMs = 0.0;   // 6-stage AHDSR delay stage
	double holdMs = 0.0;    // 6-stage AHDSR hold stage
	double amount = 1.0;    // -1..+1 modulation depth
};

struct LfoParams
{
	LfoShape shape = LfoShape::Sine;
	double rateHz = 2.0;
	bool tempoSync = false;
	double syncBeats = 1.0; // beats per cycle when tempoSync is true
	double amount = 0.0;    // 0..1
	double delayMs = 0.0;
	double attackMs = 0.0;
	bool global = false;
};

struct GranularParams
{
	double grainAttackMs = 20.0;        // 1..500 ms
	double grainHoldMs = 40.0;          // 1..1000 ms
	double grainSpacingPercent = 100.0; // -300..+300%
	double waveSpacingPercent = 100.0;  // -300..+300% (negative = reverse wave traversal)
	double randomnessPercent = 0.0;     // 0..100%
	double panSpread = 0.0;             // 0..1
	double startPercent = 0.0;          // 0..100%
	bool loop = true;
	bool freezeHold = false;
	GranularKeyTo keyTo = GranularKeyTo::Pitch;
};

struct SamplerParams
{
	SamplerMode mode = SamplerMode::Standard;
	int rootNote = 60;           // MIDI C4
	int semitoneShift = 0;       // -24..+24
	double fineCents = 0.0;      // -100..+100
	double timeStretchRatio = 1.0; // 0.25..4.0
	TimeStretchMode stretchMode = TimeStretchMode::Resample;

	// Trim / loop (sample indices)
	std::size_t startSample = 0;
	std::size_t endSample = 0;
	bool loopEnabled = false;
	bool pingPongLoop = false;
	std::size_t loopStartSample = 0;
	std::size_t loopEndSample = 0;
	double loopCrossfade01 = 0.0; // CRF: 0..1
	double trim01 = 0.0;          // 0..1
	double fadeIn01 = 0.0;        // In: 0..1
	double fadeOut01 = 0.0;       // Out: 0..1

	// Classic FL Studio SMP / precomputed controls
	double pogo = 0.0;            // -1..+1 pitch bend drop
	double stereoDelayMs = 0.0;   // -50..+50 ms Haas stereo offset
	double ringModMix = 0.0;      // 0..1
	double ringModFreqHz = 220.0; // 20..4000 Hz
	double boostClip = 0.0;       // 0..1
	double tiltEqDb = 0.0;        // -6..+6 dB
	bool swapStereo = false;
	bool reversePolarity = false;

	// Choke groups, polyphony & MISC
	int cutGroup = 0;      // 0 = disabled
	int cutByGroup = 0;    // 0 = disabled
	std::size_t maxPolyphony = 16;
	bool mono = false;
	double portaMs = 0.0;
	double levelShiftDb = 0.0;
	double panShift = 0.0; // -1..+1

	// 6-stage AHDSR envelopes + LFO
	AdsrParams volEnv{};
	AdsrParams filterEnv{};
	AdsrParams pitchEnv{};
	AdsrParams modEnv{};
	LfoParams lfo{};

	// Built-in filter
	FilterMode filterMode = FilterMode::LowPass;
	double cutoffHz = 18000.0;
	double resonance = 0.707;
	double drive = 0.0; // 0..1

	// Granulizer mode parameters
	GranularParams granular{};
};

struct VoiceState
{
	bool active = false;
	int midiNote = 60;
	int cutGroup = 0;
	double velocity = 1.0;
	double phase = 0.0;
	double phaseInc = 1.0;
	double direction = 1.0; // +1 forward, -1 reverse (ping-pong)
	bool releasing = false;
	double envTimeSec = 0.0;
	double relStartLevel = 1.0;
	double relTimeSec = 0.0;
	double lfoPhase = 0.0;
	double shValue = 0.0;
	double rmPhase = 0.0;
	double svfIc1 = 0.0;
	double svfIc2 = 0.0;
	std::uint64_t ageOrder = 0;
	// Granular cursor state
	double grainPos = 0.0;
	double grainCursor = 0.0;
	double grainAgeSamples = 0.0;
	double grainPan = 0.0;
	double grainPitchRate = 1.0;
};

class StudioSamplerDsp
{
public:
	StudioSamplerDsp();

	void prepare(double sampleRate, double bpm = 120.0);
	void setBpm(double bpm);
	void loadSample(const std::vector<float>& monoSamples);
	const std::vector<float>& sampleBuffer() const { return m_samples; }

	void setParams(const SamplerParams& params);
	const SamplerParams& params() const { return m_params; }

	// Zero-crossing snap helper (searches +/- window around index)
	std::size_t snapToZeroCrossing(std::size_t index, std::size_t window = 128) const;

	// Precomputed sample FX (non-RT)
	void applyNormalize(float targetPeak = 0.99f);
	void applyReverse();
	void applyFadeIn(std::size_t lengthSamples);
	void applyFadeOut(std::size_t lengthSamples);
	void applySoftClipBoost(float drive = 2.0f);
	void applyTiltEq(double tiltDb); // -6..+6 dB

	// Voice control & rendering
	void noteOn(int midiNote, double velocity = 1.0);
	void noteOff(int midiNote);
	void allNotesOff();
	std::size_t activeVoiceCount() const;

	void processBlock(float* left, float* right, std::size_t frames);
	void processGranularBlock(float* left, float* right, std::size_t frames);

	// .lmx preset key-value adapters
	std::map<std::string, std::string> exportLmxParams() const;
	bool importLmxParams(const std::map<std::string, std::string>& params);

	// Raised-cosine (Hann) grain window helper
	static double grainWindow(double phase01, double attackFrac);

private:
	double evalAdsr(const AdsrParams& env, const VoiceState& v) const;
	double evalLfo(VoiceState& v, double dt);
	double sampleInterpolated(double pos) const;
	double sampleWithCrossfade(const VoiceState& v, double pos) const;
	double processFilter(VoiceState& v, double x, double cutoffHz);
	double nextRandSigned();

	double m_sampleRate = 48000.0;
	double m_bpm = 120.0;
	SamplerParams m_params{};
	std::vector<float> m_samples;
	std::vector<VoiceState> m_voices;
	std::vector<float> m_delayBufL;
	std::vector<float> m_delayBufR;
	std::size_t m_delayWriteIdx = 0;
	std::uint64_t m_voiceCounter = 0;
	std::uint32_t m_rngState = 0x12345678u;
	double m_globalLfoPhase = 0.0;
};

} // namespace lmms::sampler

#endif // LMMS_STUDIO_SAMPLER_DSP_H
