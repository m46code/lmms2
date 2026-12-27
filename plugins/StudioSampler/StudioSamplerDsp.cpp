/*
 * StudioSamplerDsp.cpp - Clean-room C++17 FL-style Sampler & Granulizer DSP implementation
 *
 * Pure ASCII string literals for Windows 10 MSVC without /utf-8.
 */

#include "StudioSamplerDsp.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace lmms::sampler
{

namespace
{
constexpr double kPi = 3.14159265358979323846;
constexpr std::size_t kMaxDelaySamples = 8192;

double parseD(const std::map<std::string, std::string>& m, const char* key, double fallback)
{
	auto it = m.find(key);
	if (it == m.end()) { return fallback; }
	try { return std::stod(it->second); }
	catch (...) { return fallback; }
}

int parseI(const std::map<std::string, std::string>& m, const char* key, int fallback)
{
	auto it = m.find(key);
	if (it == m.end()) { return fallback; }
	try { return std::stoi(it->second); }
	catch (...) { return fallback; }
}

} // namespace

StudioSamplerDsp::StudioSamplerDsp()
{
	m_voices.resize(32);
	m_delayBufL.assign(kMaxDelaySamples, 0.0f);
	m_delayBufR.assign(kMaxDelaySamples, 0.0f);
}

void StudioSamplerDsp::prepare(double sampleRate, double bpm)
{
	m_sampleRate = std::max(8000.0, sampleRate);
	m_bpm = std::clamp(bpm, 20.0, 300.0);
	std::fill(m_delayBufL.begin(), m_delayBufL.end(), 0.0f);
	std::fill(m_delayBufR.begin(), m_delayBufR.end(), 0.0f);
	m_delayWriteIdx = 0;
	allNotesOff();
}

void StudioSamplerDsp::setBpm(double bpm)
{
	m_bpm = std::clamp(bpm, 20.0, 300.0);
}

void StudioSamplerDsp::loadSample(const std::vector<float>& monoSamples)
{
	m_samples = monoSamples;
	m_params.startSample = 0;
	m_params.endSample = m_samples.size();
	m_params.loopStartSample = 0;
	m_params.loopEndSample = m_samples.size();
	allNotesOff();
}

void StudioSamplerDsp::setParams(const SamplerParams& params)
{
	m_params = params;
	if (m_params.endSample == 0 || m_params.endSample > m_samples.size())
	{
		m_params.endSample = m_samples.size();
	}
	if (m_params.startSample >= m_params.endSample && !m_samples.empty())
	{
		m_params.startSample = m_params.endSample - 1;
	}
	m_params.maxPolyphony = std::clamp<std::size_t>(m_params.maxPolyphony, 1, m_voices.size());
	m_params.timeStretchRatio = std::clamp(m_params.timeStretchRatio, 0.25, 4.0);
	m_params.loopCrossfade01 = std::clamp(m_params.loopCrossfade01, 0.0, 1.0);
	m_params.trim01 = std::clamp(m_params.trim01, 0.0, 1.0);
	m_params.fadeIn01 = std::clamp(m_params.fadeIn01, 0.0, 1.0);
	m_params.fadeOut01 = std::clamp(m_params.fadeOut01, 0.0, 1.0);
	m_params.pogo = std::clamp(m_params.pogo, -1.0, 1.0);
	m_params.stereoDelayMs = std::clamp(m_params.stereoDelayMs, -50.0, 50.0);
	m_params.ringModMix = std::clamp(m_params.ringModMix, 0.0, 1.0);
	m_params.ringModFreqHz = std::clamp(m_params.ringModFreqHz, 20.0, 4000.0);
	m_params.boostClip = std::clamp(m_params.boostClip, 0.0, 1.0);
	m_params.tiltEqDb = std::clamp(m_params.tiltEqDb, -6.0, 6.0);
	m_params.panShift = std::clamp(m_params.panShift, -1.0, 1.0);

	m_params.granular.grainAttackMs = std::clamp(m_params.granular.grainAttackMs, 1.0, 500.0);
	m_params.granular.grainHoldMs = std::clamp(m_params.granular.grainHoldMs, 1.0, 1000.0);
	m_params.granular.grainSpacingPercent = std::clamp(m_params.granular.grainSpacingPercent, -300.0, 300.0);
	m_params.granular.waveSpacingPercent = std::clamp(m_params.granular.waveSpacingPercent, -300.0, 300.0);
	m_params.granular.randomnessPercent = std::clamp(m_params.granular.randomnessPercent, 0.0, 100.0);
	m_params.granular.panSpread = std::clamp(m_params.granular.panSpread, 0.0, 1.0);
	m_params.granular.startPercent = std::clamp(m_params.granular.startPercent, 0.0, 100.0);
}

std::size_t StudioSamplerDsp::snapToZeroCrossing(std::size_t index, std::size_t window) const
{
	if (m_samples.size() < 2) { return 0; }
	const std::size_t center = std::min(index, m_samples.size() - 1);
	const std::size_t lo = (center > window) ? (center - window) : 1;
	const std::size_t hi = std::min(m_samples.size() - 1, center + window);

	std::size_t bestIdx = center;
	std::size_t bestDist = window + 1;
	for (std::size_t i = lo; i <= hi; ++i)
	{
		const float a = m_samples[i - 1];
		const float b = m_samples[i];
		if ((a <= 0.0f && b >= 0.0f) || (a >= 0.0f && b <= 0.0f))
		{
			const std::size_t dist = (i > center) ? (i - center) : (center - i);
			if (dist < bestDist)
			{
				bestDist = dist;
				bestIdx = i;
			}
		}
	}
	return bestIdx;
}

void StudioSamplerDsp::applyNormalize(float targetPeak)
{
	if (m_samples.empty()) { return; }
	float peak = 0.0f;
	for (float s : m_samples) { peak = std::max(peak, std::abs(s)); }
	if (peak < 1e-6f) { return; }
	const float gain = targetPeak / peak;
	for (float& s : m_samples) { s *= gain; }
}

void StudioSamplerDsp::applyReverse()
{
	std::reverse(m_samples.begin(), m_samples.end());
}

void StudioSamplerDsp::applyFadeIn(std::size_t lengthSamples)
{
	const std::size_t len = std::min(lengthSamples, m_samples.size());
	for (std::size_t i = 0; i < len; ++i)
	{
		m_samples[i] *= static_cast<float>(static_cast<double>(i) / static_cast<double>(std::max<std::size_t>(1, len)));
	}
}

void StudioSamplerDsp::applyFadeOut(std::size_t lengthSamples)
{
	const std::size_t len = std::min(lengthSamples, m_samples.size());
	const std::size_t start = m_samples.size() - len;
	for (std::size_t i = 0; i < len; ++i)
	{
		const double frac = 1.0 - static_cast<double>(i) / static_cast<double>(std::max<std::size_t>(1, len));
		m_samples[start + i] *= static_cast<float>(frac);
	}
}

void StudioSamplerDsp::applySoftClipBoost(float drive)
{
	const float d = std::clamp(drive, 0.1f, 20.0f);
	const float norm = std::tanh(d);
	for (float& s : m_samples)
	{
		s = std::tanh(s * d) / norm;
	}
}

void StudioSamplerDsp::applyTiltEq(double tiltDb)
{
	if (m_samples.size() < 2) { return; }
	const double db = std::clamp(tiltDb, -6.0, 6.0);
	const double alpha = db / 12.0;
	double prev = 0.0;
	for (float& s : m_samples)
	{
		const double x = static_cast<double>(s);
		const double lp = 0.15 * x + 0.85 * prev;
		const double hp = x - lp;
		prev = lp;
		s = static_cast<float>(x + alpha * (hp - lp));
	}
}

double StudioSamplerDsp::nextRandSigned()
{
	m_rngState = m_rngState * 1664525u + 1013904223u;
	return (static_cast<double>(m_rngState >> 8) / 8388608.0) - 1.0;
}

double StudioSamplerDsp::grainWindow(double phase01, double attackFrac)
{
	const double p = std::clamp(phase01, 0.0, 1.0);
	const double att = std::clamp(attackFrac, 0.05, 0.5);
	if (p < att)
	{
		return 0.5 * (1.0 - std::cos(kPi * (p / att)));
	}
	if (p > 1.0 - att)
	{
		return 0.5 * (1.0 - std::cos(kPi * ((1.0 - p) / att)));
	}
	return 1.0;
}

void StudioSamplerDsp::noteOn(int midiNote, double velocity)
{
	if (m_samples.empty()) { return; }

	// Choke groups (Cut / Cut By)
	if (m_params.cutByGroup > 0)
	{
		for (auto& v : m_voices)
		{
			if (v.active && v.cutGroup == m_params.cutByGroup)
			{
				v.active = false;
			}
		}
	}

	// Mono mode cuts all existing voices
	if (m_params.mono)
	{
		for (auto& v : m_voices) { v.active = false; }
	}

	// Pick free slot or steal oldest
	VoiceState* slot = nullptr;
	std::size_t activeCount = 0;
	VoiceState* oldest = nullptr;
	for (auto& v : m_voices)
	{
		if (v.active)
		{
			++activeCount;
			if (!oldest || v.ageOrder < oldest->ageOrder) { oldest = &v; }
		}
		else if (!slot)
		{
			slot = &v;
		}
	}
	if (!slot || activeCount >= m_params.maxPolyphony)
	{
		slot = oldest ? oldest : &m_voices[0];
	}

	const double semi = static_cast<double>(midiNote - m_params.rootNote + m_params.semitoneShift)
	                  + m_params.fineCents / 100.0;
	const double pitchRatio = std::pow(2.0, semi / 12.0);
	const double len = static_cast<double>(m_samples.size());
	const double gStart = (m_params.granular.startPercent / 100.0) * len;

	slot->active = true;
	slot->midiNote = midiNote;
	slot->cutGroup = m_params.cutGroup;
	slot->velocity = std::clamp(velocity, 0.0, 1.0);
	slot->phase = static_cast<double>(m_params.startSample);
	slot->phaseInc = pitchRatio / m_params.timeStretchRatio;
	slot->direction = 1.0;
	slot->releasing = false;
	slot->envTimeSec = 0.0;
	slot->relStartLevel = 1.0;
	slot->relTimeSec = 0.0;
	slot->lfoPhase = m_params.lfo.global ? m_globalLfoPhase : 0.0;
	slot->shValue = 0.0;
	slot->rmPhase = 0.0;
	slot->svfIc1 = 0.0;
	slot->svfIc2 = 0.0;
	slot->ageOrder = ++m_voiceCounter;

	// Granular Key To mapping
	slot->grainAgeSamples = 0.0;
	slot->grainPitchRate = (m_params.granular.keyTo == GranularKeyTo::Pitch) ? pitchRatio : 1.0;
	if (m_params.granular.keyTo == GranularKeyTo::Percent)
	{
		const double normKey = std::clamp(static_cast<double>(midiNote - 24) / 72.0, 0.0, 1.0);
		slot->grainCursor = normKey * len;
	}
	else if (m_params.granular.keyTo == GranularKeyTo::Step)
	{
		const int stepIdx = std::max(0, midiNote - m_params.rootNote) % 16;
		slot->grainCursor = (static_cast<double>(stepIdx) / 16.0) * len;
	}
	else if (m_params.granular.keyTo == GranularKeyTo::Transient)
	{
		const int slotIdx = std::max(0, midiNote - m_params.rootNote) % 8;
		slot->grainCursor = (static_cast<double>(slotIdx) / 8.0) * len;
	}
	else
	{
		slot->grainCursor = gStart;
	}
	slot->grainPos = slot->grainCursor;
	slot->grainPan = nextRandSigned() * m_params.granular.panSpread;
}

void StudioSamplerDsp::noteOff(int midiNote)
{
	for (auto& v : m_voices)
	{
		if (v.active && !v.releasing && v.midiNote == midiNote)
		{
			v.relStartLevel = evalAdsr(m_params.volEnv, v);
			v.releasing = true;
			v.relTimeSec = 0.0;
		}
	}
}

void StudioSamplerDsp::allNotesOff()
{
	for (auto& v : m_voices) { v.active = false; }
}

std::size_t StudioSamplerDsp::activeVoiceCount() const
{
	std::size_t n = 0;
	for (const auto& v : m_voices) { if (v.active) { ++n; } }
	return n;
}

double StudioSamplerDsp::evalAdsr(const AdsrParams& env, const VoiceState& v) const
{
	const double del = std::max(0.0, env.delayMs) * 0.001;
	const double att = std::max(0.0005, env.attackMs * 0.001);
	const double hld = std::max(0.0, env.holdMs) * 0.001;
	const double dec = std::max(0.0005, env.decayMs * 0.001);
	const double sus = std::clamp(env.sustain, 0.0, 1.0);
	const double rel = std::max(0.0005, env.releaseMs * 0.001);

	if (v.releasing)
	{
		const double frac = v.relTimeSec / rel;
		return (frac >= 1.0) ? 0.0 : v.relStartLevel * (1.0 - frac);
	}
	const double t = v.envTimeSec;
	if (t < del) { return 0.0; }
	const double ta = t - del;
	if (ta < att) { return ta / att; }
	const double th = ta - att;
	if (th < hld) { return 1.0; }
	const double td = th - hld;
	if (td < dec) { return 1.0 - (1.0 - sus) * (td / dec); }
	return sus;
}

double StudioSamplerDsp::evalLfo(VoiceState& v, double dt)
{
	const double rateHz = m_params.lfo.tempoSync
		? (m_bpm / 60.0) / std::max(0.0625, m_params.lfo.syncBeats)
		: std::max(0.01, m_params.lfo.rateHz);
	const double prev = v.lfoPhase;
	v.lfoPhase += rateHz * dt;
	if (v.lfoPhase >= 1.0)
	{
		v.lfoPhase -= std::floor(v.lfoPhase);
		v.shValue = nextRandSigned();
	}
	double raw = 0.0;
	switch (m_params.lfo.shape)
	{
	case LfoShape::Sine: raw = std::sin(2.0 * kPi * v.lfoPhase); break;
	case LfoShape::Triangle: raw = 1.0 - 4.0 * std::abs(v.lfoPhase - 0.5); break;
	case LfoShape::Saw: raw = 2.0 * v.lfoPhase - 1.0; break;
	case LfoShape::Square: raw = (v.lfoPhase < 0.5) ? 1.0 : -1.0; break;
	case LfoShape::SampleAndHold:
		if (prev == 0.0 && v.shValue == 0.0) { v.shValue = nextRandSigned(); }
		raw = v.shValue;
		break;
	}
	double fade = 1.0;
	const double del = std::max(0.0, m_params.lfo.delayMs) * 0.001;
	const double att = std::max(0.0, m_params.lfo.attackMs) * 0.001;
	if (v.envTimeSec < del) { fade = 0.0; }
	else if (att > 1e-6 && v.envTimeSec < del + att) { fade = (v.envTimeSec - del) / att; }
	return raw * m_params.lfo.amount * fade;
}

double StudioSamplerDsp::sampleInterpolated(double pos) const
{
	if (m_samples.empty()) { return 0.0; }
	const std::size_t n = m_samples.size();
	if (pos < 0.0) { return 0.0; }
	const std::size_t i0 = static_cast<std::size_t>(pos);
	if (i0 >= n) { return 0.0; }
	const std::size_t i1 = std::min(i0 + 1, n - 1);
	const double frac = pos - static_cast<double>(i0);
	return static_cast<double>(m_samples[i0]) * (1.0 - frac) + static_cast<double>(m_samples[i1]) * frac;
}

double StudioSamplerDsp::sampleWithCrossfade(const VoiceState&, double pos) const
{
	double s = sampleInterpolated(pos);
	if (!m_params.loopEnabled || m_params.loopCrossfade01 <= 1e-4) { return s; }
	const double lStart = static_cast<double>(m_params.loopStartSample);
	const double lEnd = static_cast<double>(m_params.loopEndSample > m_params.loopStartSample
		? m_params.loopEndSample : m_samples.size());
	const double lLen = std::max(1.0, lEnd - lStart);
	const double xfLen = std::min(lLen * 0.45, lLen * m_params.loopCrossfade01 * 0.5);
	if (xfLen > 1.0 && pos >= lEnd - xfLen && pos <= lEnd)
	{
		const double t = (pos - (lEnd - xfLen)) / xfLen;
		const double head = sampleInterpolated(lStart + (pos - (lEnd - xfLen)));
		s = s * (1.0 - t) + head * t;
	}
	return s;
}

double StudioSamplerDsp::processFilter(VoiceState& v, double x, double cutoffHz)
{
	if (m_params.filterMode == FilterMode::Off) { return x; }
	const double fc = std::clamp(cutoffHz, 20.0, m_sampleRate * 0.45);
	const double q = std::clamp(m_params.resonance, 0.5, 16.0);
	const double g = std::tan(kPi * fc / m_sampleRate);
	const double k = 1.0 / q;
	const double a1 = 1.0 / (1.0 + g * (g + k));
	const double a2 = g * a1;
	const double a3 = g * a2;
	const double v3 = x - v.svfIc2;
	const double v1 = a1 * v.svfIc1 + a2 * v3;
	const double v2 = v.svfIc2 + a2 * v.svfIc1 + a3 * v3;
	v.svfIc1 = 2.0 * v1 - v.svfIc1;
	v.svfIc2 = 2.0 * v2 - v.svfIc2;

	switch (m_params.filterMode)
	{
	case FilterMode::LowPass: return v2;
	case FilterMode::BandPass: return v1;
	case FilterMode::HighPass: return x - k * v1 - v2;
	case FilterMode::Notch: return x - k * v1;
	default: return x;
	}
}

void StudioSamplerDsp::processGranularBlock(float* left, float* right, std::size_t frames)
{
	const double dt = 1.0 / m_sampleRate;
	const double bufLen = static_cast<double>(m_samples.size());
	const double attackSamples = std::max(8.0, m_params.granular.grainAttackMs * 0.001 * m_sampleRate);
	const double holdSamples = std::max(8.0, m_params.granular.grainHoldMs * 0.001 * m_sampleRate);
	const double grainLen = attackSamples * 2.0 + holdSamples;
	const double attackFrac = attackSamples / std::max(1.0, grainLen);
	const double grainSpaceScale = std::clamp(m_params.granular.grainSpacingPercent / 100.0, -3.0, 3.0);
	const double waveSpaceScale = std::clamp(m_params.granular.waveSpacingPercent / 100.0, -3.0, 3.0);
	const double grainStepDir = (grainSpaceScale < 0.0) ? -1.0 : 1.0;

	for (std::size_t i = 0; i < frames; ++i)
	{
		double sumL = 0.0;
		double sumR = 0.0;

		if (bufLen > 1.0)
		{
			for (auto& v : m_voices)
			{
				if (!v.active) { continue; }
				const double volEnv = evalAdsr(m_params.volEnv, v);
				if (v.releasing && volEnv <= 1e-5)
				{
					v.active = false;
					continue;
				}
				const double gPhase = v.grainAgeSamples / std::max(1.0, grainLen);
				const double win = grainWindow(gPhase, attackFrac);
				double s = sampleInterpolated(v.grainPos) * win * volEnv * v.velocity;

				// Advance inside current grain (negative grainSpacing reverses grain playback)
				v.grainPos += v.grainPitchRate * grainStepDir;
				if (v.grainPos < 0.0 || v.grainPos >= bufLen)
				{
					v.grainPos = m_params.granular.loop
						? std::fmod(std::fmod(v.grainPos, bufLen) + bufLen, bufLen)
						: std::clamp(v.grainPos, 0.0, bufLen - 1.0);
				}

				v.grainAgeSamples += 1.0;
				if (v.grainAgeSamples >= grainLen)
				{
					v.grainAgeSamples = 0.0;
					if (!m_params.granular.freezeHold)
					{
						const double advance = grainLen * waveSpaceScale * 0.5;
						const double jitter = nextRandSigned() * (m_params.granular.randomnessPercent / 100.0) * grainLen * 0.5;
						v.grainCursor += advance + jitter;
						if (m_params.granular.loop)
						{
							v.grainCursor = std::fmod(std::fmod(v.grainCursor, bufLen) + bufLen, bufLen);
						}
						else
						{
							v.grainCursor = std::clamp(v.grainCursor, 0.0, bufLen - 1.0);
						}
					}
					v.grainPos = v.grainCursor;
					v.grainPan = nextRandSigned() * m_params.granular.panSpread;
				}

				if (m_params.filterMode != FilterMode::Off)
				{
					const double lfo = evalLfo(v, dt);
					const double fc = m_params.cutoffHz * std::pow(2.0, lfo * 1.5);
					s = processFilter(v, s, fc);
				}

				const double pan = std::clamp(v.grainPan + m_params.panShift, -1.0, 1.0);
				const double panL = std::sqrt(0.5 * (1.0 - pan));
				const double panR = std::sqrt(0.5 * (1.0 + pan));
				sumL += s * panL;
				sumR += s * panR;

				v.envTimeSec += dt;
				if (v.releasing) { v.relTimeSec += dt; }
			}
		}

		if (m_params.reversePolarity)
		{
			sumL = -sumL;
			sumR = -sumR;
		}
		if (m_params.swapStereo)
		{
			std::swap(sumL, sumR);
		}
		if (m_params.boostClip > 1e-4)
		{
			const double d = 1.0 + m_params.boostClip * 6.0;
			sumL = std::tanh(sumL * d) / std::tanh(d);
			sumR = std::tanh(sumR * d) / std::tanh(d);
		}
		left[i] = static_cast<float>(sumL);
		right[i] = static_cast<float>(sumR);
	}
}

void StudioSamplerDsp::processBlock(float* left, float* right, std::size_t frames)
{
	if (m_params.mode == SamplerMode::Granulizer)
	{
		processGranularBlock(left, right, frames);
		return;
	}

	const double dt = 1.0 / m_sampleRate;
	const std::size_t endIdx = (m_params.endSample > 0) ? m_params.endSample : m_samples.size();
	const double lStart = static_cast<double>(m_params.loopStartSample);
	const double lEnd = static_cast<double>(m_params.loopEndSample > m_params.loopStartSample
		? m_params.loopEndSample : endIdx);
	const double levelLin = std::pow(10.0, m_params.levelShiftDb / 20.0);
	const std::size_t delaySamp = static_cast<std::size_t>(std::min(
		static_cast<double>(kMaxDelaySamples - 1),
		std::abs(m_params.stereoDelayMs) * 0.001 * m_sampleRate));

	for (std::size_t i = 0; i < frames; ++i)
	{
		double sumL = 0.0;
		double sumR = 0.0;
		for (auto& v : m_voices)
		{
			if (!v.active) { continue; }
			const double volEnv = evalAdsr(m_params.volEnv, v);
			if (v.releasing && volEnv <= 1e-5)
			{
				v.active = false;
				continue;
			}
			const double lfo = evalLfo(v, dt);
			const double fEnv = evalAdsr(m_params.filterEnv, v) * m_params.filterEnv.amount;
			const double pEnv = evalAdsr(m_params.pitchEnv, v) * m_params.pitchEnv.amount;

			// Pogo pitch bend character (rapid drop or rise during attack)
			const double pogoMod = m_params.pogo * std::exp(-v.envTimeSec * 12.0);
			const double pitchMult = std::pow(2.0, pogoMod + pEnv * 0.5 + lfo * 0.08);

			double s = sampleWithCrossfade(v, v.phase);
			if (m_params.drive > 1e-4)
			{
				const double d = 1.0 + m_params.drive * 4.0;
				s = std::tanh(s * d) / std::tanh(d);
			}
			// Ring Modulator
			if (m_params.ringModMix > 1e-4)
			{
				const double carrier = std::sin(2.0 * kPi * v.rmPhase);
				v.rmPhase += m_params.ringModFreqHz * dt;
				if (v.rmPhase >= 1.0) { v.rmPhase -= 1.0; }
				s = s * (1.0 - m_params.ringModMix) + (s * carrier) * m_params.ringModMix;
			}
			const double fc = m_params.cutoffHz * std::pow(2.0, (fEnv - 0.5) * 2.0 + lfo * 1.5);
			s = processFilter(v, s, fc);
			s *= volEnv * v.velocity * levelLin;

			const double pan = std::clamp(m_params.panShift, -1.0, 1.0);
			sumL += s * std::sqrt(0.5 * (1.0 - pan));
			sumR += s * std::sqrt(0.5 * (1.0 + pan));

			v.phase += v.phaseInc * pitchMult * v.direction;
			if (m_params.loopEnabled && lEnd > lStart)
			{
				if (m_params.pingPongLoop)
				{
					if (v.phase >= lEnd) { v.phase = lEnd - 0.001; v.direction = -1.0; }
					else if (v.phase <= lStart) { v.phase = lStart + 0.001; v.direction = 1.0; }
				}
				else if (v.phase >= lEnd)
				{
					v.phase = lStart + std::fmod(v.phase - lStart, lEnd - lStart);
				}
			}
			else if (v.phase >= static_cast<double>(endIdx) || v.phase < 0.0)
			{
				v.active = false;
			}

			v.envTimeSec += dt;
			if (v.releasing) { v.relTimeSec += dt; }
		}

		// Stereo Haas Delay
		m_delayBufL[m_delayWriteIdx] = static_cast<float>(sumL);
		m_delayBufR[m_delayWriteIdx] = static_cast<float>(sumR);
		if (delaySamp > 0)
		{
			const std::size_t rIdx = (m_delayWriteIdx + kMaxDelaySamples - delaySamp) % kMaxDelaySamples;
			if (m_params.stereoDelayMs > 0.0) { sumR = m_delayBufR[rIdx]; }
			else { sumL = m_delayBufL[rIdx]; }
		}
		m_delayWriteIdx = (m_delayWriteIdx + 1) % kMaxDelaySamples;

		if (m_params.reversePolarity) { sumL = -sumL; sumR = -sumR; }
		if (m_params.swapStereo) { std::swap(sumL, sumR); }
		if (m_params.boostClip > 1e-4)
		{
			const double d = 1.0 + m_params.boostClip * 6.0;
			sumL = std::tanh(sumL * d) / std::tanh(d);
			sumR = std::tanh(sumR * d) / std::tanh(d);
		}
		left[i] = static_cast<float>(sumL);
		right[i] = static_cast<float>(sumR);
	}
}

std::map<std::string, std::string> StudioSamplerDsp::exportLmxParams() const
{
	auto f = [](double v) {
		std::ostringstream oss;
		oss << v;
		return oss.str();
	};
	return {
		{"mode", std::to_string(static_cast<int>(m_params.mode))},
		{"rootNote", std::to_string(m_params.rootNote)},
		{"semitoneShift", std::to_string(m_params.semitoneShift)},
		{"fineCents", f(m_params.fineCents)},
		{"crf", f(m_params.loopCrossfade01)},
		{"trim", f(m_params.trim01)},
		{"fadeIn", f(m_params.fadeIn01)},
		{"fadeOut", f(m_params.fadeOut01)},
		{"pogo", f(m_params.pogo)},
		{"stereoDelayMs", f(m_params.stereoDelayMs)},
		{"ringModMix", f(m_params.ringModMix)},
		{"ringModFreqHz", f(m_params.ringModFreqHz)},
		{"boostClip", f(m_params.boostClip)},
		{"tiltEqDb", f(m_params.tiltEqDb)},
		{"swapStereo", m_params.swapStereo ? "1" : "0"},
		{"reversePolarity", m_params.reversePolarity ? "1" : "0"},
		{"pingPongLoop", m_params.pingPongLoop ? "1" : "0"},
		{"stretchMode", std::to_string(static_cast<int>(m_params.stretchMode))},
		{"mono", m_params.mono ? "1" : "0"},
		{"portaMs", f(m_params.portaMs)},
		{"gran.attackMs", f(m_params.granular.grainAttackMs)},
		{"gran.holdMs", f(m_params.granular.grainHoldMs)},
		{"gran.grainSpacing", f(m_params.granular.grainSpacingPercent)},
		{"gran.waveSpacing", f(m_params.granular.waveSpacingPercent)},
		{"gran.rand", f(m_params.granular.randomnessPercent)},
		{"gran.panSpread", f(m_params.granular.panSpread)},
		{"gran.start", f(m_params.granular.startPercent)},
		{"gran.loop", m_params.granular.loop ? "1" : "0"},
		{"gran.freeze", m_params.granular.freezeHold ? "1" : "0"},
		{"gran.keyTo", std::to_string(static_cast<int>(m_params.granular.keyTo))},
		{"volEnv.delayMs", f(m_params.volEnv.delayMs)},
		{"volEnv.attackMs", f(m_params.volEnv.attackMs)},
		{"volEnv.holdMs", f(m_params.volEnv.holdMs)},
		{"volEnv.decayMs", f(m_params.volEnv.decayMs)},
		{"volEnv.sustain", f(m_params.volEnv.sustain)},
		{"volEnv.releaseMs", f(m_params.volEnv.releaseMs)},
		{"volEnv.amount", f(m_params.volEnv.amount)},
		{"lfo.delayMs", f(m_params.lfo.delayMs)},
		{"lfo.attackMs", f(m_params.lfo.attackMs)},
		{"lfo.global", m_params.lfo.global ? "1" : "0"}
	};
}

bool StudioSamplerDsp::importLmxParams(const std::map<std::string, std::string>& m)
{
	if (m.empty()) { return false; }
	SamplerParams p = m_params;
	p.mode = (parseI(m, "mode", 0) != 0) ? SamplerMode::Granulizer : SamplerMode::Standard;
	p.rootNote = parseI(m, "rootNote", p.rootNote);
	p.semitoneShift = parseI(m, "semitoneShift", p.semitoneShift);
	p.fineCents = parseD(m, "fineCents", p.fineCents);
	p.loopCrossfade01 = parseD(m, "crf", p.loopCrossfade01);
	p.trim01 = parseD(m, "trim", p.trim01);
	p.fadeIn01 = parseD(m, "fadeIn", p.fadeIn01);
	p.fadeOut01 = parseD(m, "fadeOut", p.fadeOut01);
	p.pogo = parseD(m, "pogo", p.pogo);
	p.stereoDelayMs = parseD(m, "stereoDelayMs", p.stereoDelayMs);
	p.ringModMix = parseD(m, "ringModMix", p.ringModMix);
	p.ringModFreqHz = parseD(m, "ringModFreqHz", p.ringModFreqHz);
	p.boostClip = parseD(m, "boostClip", p.boostClip);
	p.tiltEqDb = parseD(m, "tiltEqDb", p.tiltEqDb);
	p.swapStereo = (parseI(m, "swapStereo", 0) != 0);
	p.reversePolarity = (parseI(m, "reversePolarity", 0) != 0);
	p.pingPongLoop = (parseI(m, "pingPongLoop", 0) != 0);
	p.stretchMode = static_cast<TimeStretchMode>(std::clamp(parseI(m, "stretchMode", 0), 0, 3));
	p.mono = (parseI(m, "mono", 0) != 0);
	p.portaMs = parseD(m, "portaMs", p.portaMs);
	p.granular.grainAttackMs = parseD(m, "gran.attackMs", p.granular.grainAttackMs);
	p.granular.grainHoldMs = parseD(m, "gran.holdMs", p.granular.grainHoldMs);
	p.granular.grainSpacingPercent = parseD(m, "gran.grainSpacing", p.granular.grainSpacingPercent);
	p.granular.waveSpacingPercent = parseD(m, "gran.waveSpacing", p.granular.waveSpacingPercent);
	p.granular.randomnessPercent = parseD(m, "gran.rand", p.granular.randomnessPercent);
	p.granular.panSpread = parseD(m, "gran.panSpread", p.granular.panSpread);
	p.granular.startPercent = parseD(m, "gran.start", p.granular.startPercent);
	p.granular.loop = (parseI(m, "gran.loop", 1) != 0);
	p.granular.freezeHold = (parseI(m, "gran.freeze", 0) != 0);
	p.granular.keyTo = static_cast<GranularKeyTo>(std::clamp(parseI(m, "gran.keyTo", 0), 0, 3));
	p.volEnv.delayMs = parseD(m, "volEnv.delayMs", p.volEnv.delayMs);
	p.volEnv.attackMs = parseD(m, "volEnv.attackMs", p.volEnv.attackMs);
	p.volEnv.holdMs = parseD(m, "volEnv.holdMs", p.volEnv.holdMs);
	p.volEnv.decayMs = parseD(m, "volEnv.decayMs", p.volEnv.decayMs);
	p.volEnv.sustain = parseD(m, "volEnv.sustain", p.volEnv.sustain);
	p.volEnv.releaseMs = parseD(m, "volEnv.releaseMs", p.volEnv.releaseMs);
	p.volEnv.amount = parseD(m, "volEnv.amount", p.volEnv.amount);
	p.lfo.delayMs = parseD(m, "lfo.delayMs", p.lfo.delayMs);
	p.lfo.attackMs = parseD(m, "lfo.attackMs", p.lfo.attackMs);
	p.lfo.global = (parseI(m, "lfo.global", p.lfo.global ? 1 : 0) != 0);
	setParams(p);
	return true;
}

} // namespace lmms::sampler
