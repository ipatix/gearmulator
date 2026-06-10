#include "device.h"

#include <algorithm>
#include <fstream>
#include <cmath>

#include "synthLib/deviceException.h"
#include "synthLib/midiBufferParser.h"

namespace psxLib
{
	Device::Device(const synthLib::DeviceCreateParams &_params) : synthLib::Device(_params)
	{
		m_sysexRemote.evButtonsChanged.addListener([this](const uint16_t &_buttons) { m_downButtons = _buttons; });

		m_sysexRemote.evParamChanged.addListener([this](const uint8_t _page, const uint8_t _paramIndex, const uint8_t _value) {
			if (_page != 1)
				return;

			switch (_paramIndex)
			{
			case 0:	// Balance
				state.m_WetAmount = static_cast<float>(_value) / 127.0f;
				break;
			case 1:	// Volume
				state.m_Volume = static_cast<float>(_value) / 127.0f;
				break;
			default:
				break;
			}
		});

		// Tell the host about the initial values of the plugin-only mixer parameters
		// (Balance / Volume) so the JUCE knobs reflect the device's actual state
		// before any user interaction. Same pattern je8086 uses for its master
		// volume.
		emitPluginOnlyParameters();
	}

	Device::~Device() = default;

	float Device::getSamplerate() const { return 44100.0f; }

	bool Device::isValid() const
	{
        return true;
	}

	bool Device::getState(std::vector<uint8_t> &_state, synthLib::StateType _type)
	{
        // TODO serialize reverb state
		return true;
	}

	bool Device::setState(const std::vector<uint8_t> &_state, synthLib::StateType _type)
	{
		// Reflect the just-restored mixer state back to the host so the JUCE
		// parameters track. There is no incoming "request" for these — the device
		// is the source of truth.
		emitPluginOnlyParameters();
		return true;
	}

	uint32_t Device::getChannelCountIn()
	{
		return 2;
	}

	uint32_t Device::getChannelCountOut()
	{
		return 2;
	}

	bool Device::setDspClockPercent(uint32_t _percent)
	{
        (void)_percent;
		return false;
	}

	uint32_t Device::getDspClockPercent() const
	{
		return 100;
	}

	uint64_t Device::getDspClockHz() const
	{
		return 1;
	}

	void Device::emitPluginOnlyParameters()
	{
		// Page 1 indices 0..4 — see parameterDescriptions_srv330.json. Only the two
		// the device actually consumes (Balance, Volume) are emitted; the other
		// page-1 entries are no-ops on the device side.
		//const auto balance = static_cast<uint8_t>(std::clamp(state.m_WetAmount * 127.0f + 0.5f, 0.0f, 127.0f));
		//const auto volume  = static_cast<uint8_t>(std::clamp(state.m_Volume    * 127.0f + 0.5f, 0.0f, 127.0f));

		//SysexRemoteControl::sendSysexParameter(m_midiOut, 1, 0, balance);
		//SysexRemoteControl::sendSysexParameter(m_midiOut, 1, 1, volume);
	}

	void Device::readMidiOut(std::vector<synthLib::SMidiEvent> &_midiOut)
	{
		_midiOut.insert(_midiOut.end(), m_midiOut.begin(), m_midiOut.end());
		m_midiOut.clear();
	}

	void Device::processAudio(const synthLib::TAudioInputs &_inputs, const synthLib::TAudioOutputs &_outputs,
							  size_t _samples)
	{
        for (size_t c = 0; c < 2; c++)
        {
            for (size_t i = 0; i < _samples; i++)
            {
                phase += 0.01;
                if (phase > static_cast<float>(M_PI))
                    phase -= static_cast<float>(M_PI);
                const float factor = 0.5f * sinf(phase) + 0.5f;
                _outputs[c][i] = _inputs[c][i] * factor;
            }
        }
	}

	bool Device::sendMidi(const synthLib::SMidiEvent &_ev, std::vector<synthLib::SMidiEvent> &_response)
	{
		if (m_sysexRemote.receive(_ev))
			return true;

        // TODO do something else with the MIDI, not sure if we can actually do something useful with it.
		return true;
	}
} // namespace psxLib
