#include "psxPluginProcessor.h"

#include "psxController.h"

#include "psxLib/device.h"

#include "synthLib/deviceException.h"

namespace psxJucePlugin
{
	Processor::Processor(const BusesProperties& _busesProperties,
	                     const juce::PropertiesFile::Options& _configOptions,
	                     const pluginLib::Processor::Properties& _properties,
	                     const psxLib::DeviceType _model)
		: jucePluginEditorLib::Processor(_busesProperties, _configOptions, _properties)
		, m_model(_model)
	{
		// Discover ROMs first so getRemoteDeviceParams() (called transitively via
		// getController() → createDevice()) can hand the right ROM to the device.
		auto allRoms = psxLib::RomLoader::findROMs();
		for (auto& rom : allRoms)
		{
			if (!rom.isValid() || rom.getDeviceType() != m_model)
				continue;

			for (const auto& p : rom.getFactoryPatches())
				m_patches.push_back(p);

			m_roms.push_back(std::move(rom));
		}

		getController();

		const auto latencyBlocks = getConfig().getIntValue("latencyBlocks", static_cast<int>(getPlugin().getLatencyBlocks()));
		Processor::setLatencyBlocks(latencyBlocks);

		getPlugin().setMidiClockEnabled(false);
	}

	Processor::~Processor()
	{
		destroyEditorState();
	}

	synthLib::Device* Processor::createDevice()
	{
		synthLib::DeviceCreateParams p;
		getRemoteDeviceParams(p);
		auto* d = new psxLib::Device(p);
		if (!d->isValid())
			throw synthLib::DeviceException(synthLib::DeviceError::FirmwareMissing, "A firmware rom (.bin) is required, but was not found.");
		return d;
	}

	void Processor::getRemoteDeviceParams(synthLib::DeviceCreateParams& _params) const
	{
		pluginLib::Processor::getRemoteDeviceParams(_params);

		if (m_roms.empty())
			throw synthLib::DeviceException(synthLib::DeviceError::FirmwareMissing, "A firmware rom (.bin) is required, but was not found.");

		const auto& rom = m_roms.front();
		_params.romData = rom.getData();
		_params.romName = rom.getName();
	}

	pluginLib::Controller* Processor::createController()
	{
		return new Controller(*this, m_model);
	}

	bool Processor::dumpDeviceRam(const std::string& _filename)
	{
		auto* dev = dynamic_cast<psxLib::Device*>(m_device.get());
		return dev && dev->dumpRam(_filename);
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

		if (auto* ctrl = dynamic_cast<Controller*>(&getController()))
			ctrl->applyRomPatch(p.m_rawData);
	}

	const juce::String Processor::getProgramName(int _index)
	{
		if (_index < 0 || _index >= static_cast<int>(m_patches.size()))
			return {};

		return m_patches[_index].m_name;
	}

	int Processor::findFirstProgramByAlgorithm(uint8_t _algorithm) const
	{
		// Algorithm byte lives at offset 18 of every ROM patch (see srv330patch.h).
		// Scan in m_patches order so the editor lands on the lowest preset slot
		// that uses the requested algorithm — typically a "neutral" template.
		for (size_t i = 0; i < m_patches.size(); ++i)
		{
			const auto& raw = m_patches[i].m_rawData;
			if (raw.size() > psxLib::srv330::kRomAlgorithmByte &&
			    raw[psxLib::srv330::kRomAlgorithmByte] == _algorithm)
			{
				return static_cast<int>(i);
			}
		}
		return -1;
	}

	double Processor::getTailLengthSeconds() const
	{
		return INFINITY;
	}
}
