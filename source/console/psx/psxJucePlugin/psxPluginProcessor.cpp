#include "psxPluginProcessor.h"

#include "psxController.h"

#include "psxLib/device.h"

#include "synthLib/deviceException.h"

namespace psxJucePlugin
{
	Processor::Processor(const BusesProperties& _busesProperties,
	                     const juce::PropertiesFile::Options& _configOptions,
	                     const pluginLib::Processor::Properties& _properties)
		: jucePluginEditorLib::Processor(_busesProperties, _configOptions, _properties)
	{
		getController();

		const auto latencyBlocks = getConfig().getIntValue("latencyBlocks", static_cast<int>(getPlugin().getLatencyBlocks()));
		Processor::setLatencyBlocks(latencyBlocks);
	}

	Processor::~Processor()
	{
		destroyEditorState();
	}

	synthLib::Device* Processor::createDevice()
	{
		synthLib::DeviceCreateParams p;
		getRemoteDeviceParams(p);
		return new psxLib::Device(p);
	}

	void Processor::getRemoteDeviceParams(synthLib::DeviceCreateParams& _params) const
	{
		pluginLib::Processor::getRemoteDeviceParams(_params);
	}

	pluginLib::Controller* Processor::createController()
	{
		return new Controller(*this);
	}

	int Processor::getNumPrograms()
	{
		return static_cast<int>(m_patches.size());
	}

	int Processor::getCurrentProgram()
	{
		return m_currentProgram;
	}

	void Processor::setCurrentProgram(int _index)
	{
		if (_index < 0 || _index >= static_cast<int>(m_patches.size()))
			return;

		m_currentProgram = _index;

		const auto& p = m_patches[_index];

		// Send a raw 7-bit PC for the device's program-number display. Routing program
		// changes through the patch manager (with proper Bank Select handling for the
		// upper banks and a program-dump → edit-buffer → param-readback flow) is the
		// correct long-term approach but isn't wired up yet. For programs >= 128 the
		// LCD will show the wrong slot; that's a known limitation until the patch
		// manager owns this path.
		getPlugin().addMidiEvent(synthLib::SMidiEvent(synthLib::MidiEventSource::Internal, 0xc0, p.m_patchNumber, 0));
	}

	const juce::String Processor::getProgramName(int _index)
	{
		if (_index < 0 || _index >= static_cast<int>(m_patches.size()))
			return {};

		return m_patches[_index].m_name;
	}

	double Processor::getTailLengthSeconds() const
	{
		return INFINITY;
	}
}
