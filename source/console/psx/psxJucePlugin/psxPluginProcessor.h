#pragma once

#include "jucePluginEditorLib/pluginProcessor.h"

#include "psxLib/types.h"
#include "psxLib/patch.h"

namespace psxJucePlugin
{
	class Processor : public jucePluginEditorLib::Processor
	{
	public:
		Processor(const BusesProperties& _busesProperties,
		          const juce::PropertiesFile::Options& _configOptions,
		          const pluginLib::Processor::Properties& _properties);
		~Processor() override;

	    synthLib::Device* createDevice() override;
		void getRemoteDeviceParams(synthLib::DeviceCreateParams& _params) const override;

	    pluginLib::Controller* createController() override;

		int getNumPrograms() override;
		int getCurrentProgram() override;
		void setCurrentProgram(int _index) override;
		const juce::String getProgramName(int _index) override;

		const std::vector<psxLib::Patch>& getPatches() const { return m_patches; }

		double getTailLengthSeconds() const override;

	private:
		JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Processor)

		std::vector<psxLib::Patch> m_patches;
		int m_currentProgram = 0;
	};
}
