#include "psxController.h"

#include <cstring>

#include "psxPluginProcessor.h"
#include "psxLib/sysexRemoteControl.h"

#include "jucePluginLib/parameter.h"

namespace psxJucePlugin
{
	namespace
	{
		// Page 0 params are real device params whose index == device-specific
		// ParamNumber. Page 1 params are plugin-only (Balance, Volume, etc.) that
		// do not exist in firmware and ride the custom F0 7D SetParam transport.
		constexpr uint8_t g_paramPagePatch      = 0;
		constexpr uint8_t g_paramPagePluginOnly = 1;

		// Roland device ID. Each unit uses (Rx MIDI channel - 1) in 0x00..0x0F.
		// We default to 0 for now and will make this configurable once the system
		// parameter page is wired up.
		constexpr uint8_t g_deviceId = 0;
	}

	Controller::Controller(Processor& _p)
		: pluginLib::Controller(_p, "")
	{
	    registerParams(_p, [](const uint8_t _part, const bool _isNonPartExclusive)
	    {
			if(_isNonPartExclusive)
				return juce::String();
			char temp[2] = {static_cast<char>('A' + _part),0};
		    return juce::String(temp);
	    });

		// Roland sysex bandwidth is limited and rapid knob movements (e.g. dragging in
		// the editor) can flood the firmware's MIDI input buffer — the SRV-330 then
		// shows "SysEx overflow" on the LCD. Cap each parameter to ~25 changes/sec
		// (same rate je8086 uses for the same reason).
		auto& params = getExposedParameters();
		for (const auto& it : params)
		{
			for (auto* p : it.second)
				p->setRateLimitMilliseconds(1000 / 25);
		}

		// Pull the firmware's current edit-buffer state into our JUCE parameters so the
		// editor reflects whatever's loaded right now. Once the patch manager handles
		// program changes by writing a program dump to the edit buffer, this same
		// request gets repeated after each dump to read the resulting state back.
		requestEditBuffer();

		// Mirror plugin-only parameter changes the device emits (Balance / Volume /
		// AlgorithmNumber / etc.) into the matching JUCE parameter. The device pushes
		// these on construction and after setState so the host learns its mixer state.
		m_paramChangedListener.set(m_sysexRemote.evParamChanged,
			[this](const uint8_t _page, const uint8_t _index, const int32_t _value)
		{
			const auto& params = findSynthParam(0, _page, _index);
			for (auto* p : params)
				p->setValueFromSynth(_value, pluginLib::Parameter::Origin::PresetChange);
		});

		Controller::onStateLoaded();
	}

	Controller::~Controller() = default;

	void Controller::RefreshTimer::timerCallback()
	{
		stopTimer();
	}

	void Controller::onStateLoaded()
	{
		requestEditBuffer();
	}

	void Controller::requestEditBuffer()
	{
	}

	void Controller::sendParameterChange(const pluginLib::Parameter& _parameter, pluginLib::ParamValue _value, pluginLib::Parameter::Origin _origin)
	{
		const auto& desc = _parameter.getDescription();

		if (desc.page == g_paramPagePatch)
		{
            // TODO remove
			// SDE / SDX: protocol modules not yet implemented.
			return;
		}

		if (desc.page == g_paramPagePluginOnly)
		{
			std::vector<synthLib::SMidiEvent> events;
			psxLib::SysexRemoteControl::sendSysexParameter(events,
				static_cast<uint8_t>(desc.page),
				static_cast<uint8_t>(desc.index),
				static_cast<uint8_t>(_value));
			// sendSysexParameter tags events MidiEventSource::Internal — that source is
			// only routed to the editor in the default MIDI matrix, so events never
			// reach the device. We're on the editor side sending host->device, retag
			// as Editor so the matrix routes correctly.
			for (auto& ev : events)
			{
				ev.source = synthLib::MidiEventSource::Editor;
				sendMidiEvent(ev);
			}
			return;
		}
	}

	bool Controller::buildCurrentPatchSysex(std::vector<uint8_t>& _out) const
	{
        // TODO implement
        return false;
	}

	void Controller::loadUserPatch(const std::vector<uint8_t>& _romPatch)
	{
        // TODO
	}

	bool Controller::parseSysexMessage(const pluginLib::SysEx& _sysex, synthLib::MidiEventSource _source)
	{
		return false;
	}
}
