#include "AudioHost.hpp"

#include <cstdint>
#include <cstdio>

// SIO slot assignments lifted from sxxStandaloneTest — these are properties of
// the SXX-330 hardware topology, not of the DSP program.
constexpr int IN_L  = 3;
constexpr int IN_R  = 23;
constexpr int OUT_L = 0;
constexpr int OUT_R = 20;

class TestRunner : public AudioHostClient
{
public:
	CSPTranspiled0 csp0;
	CSPTranspiled1 csp1;
	WavRead wave;
	uint64_t sample = 0;

	explicit TestRunner(const char* _wavPath)
		: wave(_wavPath)
	{
	}

	bool update() override { return true; }

	void step() override
	{
		float l = 0.0f;
		float r = 0.0f;

		if (wave.getNumSamples())
		{
			l = wave.getSamples()[sample * wave.getNumChannels()];
			r = (wave.getNumChannels() == 2) ? wave.getSamples()[sample * wave.getNumChannels() + 1] : l;
			sample = (sample + 1) % wave.getNumSamples();
		}

        // TODO actually do something with the audio
        float outL = l;
        float outR = r;

		audioHost->PostSample(outL, outR);
	}
};

int main(int argc, char** argv)
{
	const char* wavPath = (argc > 1) ? argv[1] : "input_guit.wav";

	TestRunner testRunner(wavPath);
	AudioHost host(&runner, 44100, 512, 2);

	// AudioHost::AudioHost() blocks until update() returns false. We never
	// return false — the process dies when you ctrl-C — so runner leaks, which
	// is fine for a short-lived dev tool.
	return 0;
}
