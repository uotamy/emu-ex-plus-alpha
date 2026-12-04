#include "PitchSafe.hh"
#include <SoundTouch.h>
#include <algorithm>

// Settings follow the values proven in the snes9x-pitchsafe project:
// low-latency game preset, pitch locked, 16-bit integer samples.

PitchSafeStretcher::PitchSafeStretcher() : st{new soundtouch::SoundTouch} {}

PitchSafeStretcher::~PitchSafeStretcher() { delete st; }

void PitchSafeStretcher::applyPreset()
{
	st->setSetting(SETTING_USE_AA_FILTER, 1);
	st->setSetting(SETTING_AA_FILTER_LENGTH, 32);
	st->setSetting(SETTING_USE_QUICKSEEK, 1);
	st->setSetting(SETTING_SEQUENCE_MS, 32);
	st->setSetting(SETTING_SEEKWINDOW_MS, 12);
	st->setSetting(SETTING_OVERLAP_MS, 8);
}

void PitchSafeStretcher::configure(int sampleRate)
{
	if(sampleRate == sampleRate_ || sampleRate <= 0)
		return;
	sampleRate_ = sampleRate;
	st->clear();
	st->setSampleRate(sampleRate);
	st->setChannels(2);
	st->setPitchSemiTones(0.); // strict pitch lock
	st->setRate(1.);
	st->setTempo(tempo_);
	applyPreset();
	active_ = false;
}

int PitchSafeStretcher::process(const int16_t *input, int inputFrames, double tempo, int16_t *out, int outCapacityFrames)
{
	tempo = std::clamp(tempo, 0.25, 4.0);
	if(!active_ || tempo != tempo_)
	{
		st->clear();
		st->setTempo(tempo);
		tempo_ = tempo;
		active_ = true;
	}
	st->putSamples(input, inputFrames);
	int total{};
	while(total < outCapacityFrames)
	{
		auto got = (int)st->receiveSamples(out + (size_t)total * 2, outCapacityFrames - total);
		if(!got)
			break;
		total += got;
	}
	return total;
}

void PitchSafeStretcher::reset()
{
	if(active_)
	{
		st->clear();
		active_ = false;
	}
}
