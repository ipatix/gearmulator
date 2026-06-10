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
		          const pluginLib::Processor::Properties& _properties,
		          psxLib::DeviceType _model);
		~Processor() override;

		psxLib::DeviceType getModel() const { return m_model; }

	    synthLib::Device* createDevice() override;
		void getRemoteDeviceParams(synthLib::DeviceCreateParams& _params) const override;

	    pluginLib::Controller* createController() override;

		// Debug helper for active-parameter-table discovery. Writes the V55 emulator's
		// 512 KB RAM region to _filename. Diff two dumps taken before/after a single
		// front-panel parameter edit to locate the parameter's storage offset.
		bool dumpDeviceRam(const std::string& _filename);

		int getNumPrograms() override;
		int getCurrentProgram() override;
		void setCurrentProgram(int _index) override;
		const juce::String getProgramName(int _index) override;

		// Per the operating manual, the SRV-330 binds each algorithm to a Program
		// Number — there's no "set algorithm" command in firmware. The editor's
		// algorithm dropdown therefore loads the first factory preset that uses
		// the requested algorithm. Returns the m_patches index or -1 if none.
		int findFirstProgramByAlgorithm(uint8_t _algorithm) const;

		const std::vector<psxLib::Patch>& getPatches() const { return m_patches; }

		double getTailLengthSeconds() const override;

	private:
		JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Processor)

		const psxLib::DeviceType m_model;
		std::vector<psxLib::Rom> m_roms;
		std::vector<psxLib::Patch> m_patches;
		int m_currentProgram = 0;
	};
}
