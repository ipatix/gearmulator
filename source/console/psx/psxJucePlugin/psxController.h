#pragma once

#include <array>
#include <optional>

#include "baseLib/event.h"

#include "jucePluginLib/controller.h"

#include "psxLib/sysexRemoteControl.h"
#include "psxLib/types.h"

#include "juce_events/juce_events.h"

namespace psxJucePlugin
{
	class Processor;

	class Controller : public pluginLib::Controller
	{
	public:
		Controller(Processor& _processor);
		~Controller() override;

		void onStateLoaded() override;

		uint8_t getPartCount() const override
		{
			return 1;
		}

		// Snapshot the current edit-buffer state as a 425-byte ROM-format patch. Builds
		// from the last-loaded program block (algorithm + slot list) overlaid with the
		// live JUCE parameter values, so the dump captures any user edits since load.
		// Returns false if no patch has been loaded yet.
		bool buildCurrentPatchSysex(std::vector<uint8_t>& _out) const;

		// Write a user patch (ROM-format bytes) to the firmware's User Slot 1 via the
		// documented Roland Individual-Programs DT1 stream, then send a Program Change
		// to slot 1 to load it into the edit buffer. The firmware-side handshake is
		// the only documented way to get an arbitrary patch (algorithm included) into
		// the active state — the OM is explicit that algorithm only switches via PC.
		// JUCE parameters mirror the new state via applyRomPatch.
		void loadUserPatch(const std::vector<uint8_t>& _romPatch);

		void sendParameterChange(const pluginLib::Parameter& _parameter, pluginLib::ParamValue _value, pluginLib::Parameter::Origin _origin) override;
		bool parseSysexMessage(const pluginLib::SysEx&, synthLib::MidiEventSource) override;

		using pluginLib::Controller::sendSysEx;

	private:
		// Ask the firmware to send back the program currently loaded in the edit buffer
		// (= user slot 0). The response arrives as a stream of DT1 segments which
		// parseSysexMessage assembles and decodes back into JUCE parameters.
		void requestEditBuffer();

		// Fires the pending edit-buffer refresh; restarting startTimer before it
		// elapses naturally debounces a burst of front-panel button presses into a
		// single refresh, and the timer auto-stops when the Controller is destroyed.
		class RefreshTimer : public juce::Timer
		{
		public:
			explicit RefreshTimer(Controller& _owner) : m_owner(_owner) {}
			void timerCallback() override;
		private:
			Controller& m_owner;
		};
		RefreshTimer m_refreshTimer{*this};

		// Host-side parser for the device's F0 7D plugin-internal sysex protocol.
		// Receives incoming SetParam messages emitted by Device::emitPluginOnly-
		// Parameters and forwards them to the matching page-1 JUCE parameter.
		psxLib::SysexRemoteControl m_sysexRemote;
		baseLib::EventListener<uint8_t, uint8_t, int32_t> m_paramChangedListener;
	};
}
