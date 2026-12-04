#pragma once
#include <cstdint>

namespace soundtouch { class SoundTouch; }

// PitchSafe: pitch-preserving time-stretch of the emulated audio when the
// emulation speed differs from 1.0, using SoundTouch (LGPL 2.1, see
// src/pitchsafe/LGPL-2.1.txt). Inactive paths never touch the samples.
class PitchSafeStretcher
{
public:
	PitchSafeStretcher();
	~PitchSafeStretcher();

	// (Re)configure for the given output sample rate; no-op if unchanged.
	void configure(int sampleRate);
	// Feed inputFrames of interleaved int16 stereo samples and stretch them
	// by tempo. Writes up to outCapacityFrames to out, returns frames written.
	int process(const int16_t *input, int inputFrames, double tempo, int16_t *out, int outCapacityFrames);
	// Drop buffered samples; call when stretch mode is left.
	void reset();

private:
	void applyPreset();

	soundtouch::SoundTouch *st{};
	int sampleRate_{};
	double tempo_{1.};
	bool active_{};
};
