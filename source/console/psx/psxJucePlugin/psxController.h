#pragma once

#include <array>
#include <optional>

#include "baseLib/event.h"

#include "jucePluginLib/controller.h"

#include "psxLib/sysexRemoteControl.h"
#include "psxLib/types.h"

#include "juce_events/juce_events.h"

namespace psxLib { namespace srv330 { struct ProgramBlock; } }

namespace psxJucePlugin
{
	class Processor;

	class Controller : public pluginLib::Controller
	{
	public:
		Controller(Processor& _processor, psxLib::DeviceType _model);
		~Controller() override;

		psxLib::DeviceType getModel() const { return m_model; }

		void onStateLoaded() override;

		uint8_t getPartCount() const override
		{
			return 1;
		}

		// Decode a factory ROM patch (per-device raw byte format) and push the parameter values
		// to BOTH the JUCE parameters (so the editor reflects the patch) and the device temp
		// buffer (so the firmware applies them to the audio). Currently SRV-330 only.
		void applyRomPatch(const std::vector<uint8_t>& _rawPatch);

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

		// Schedule an edit-buffer refresh _delayMs in the future. The SRV-330 firmware does
		// not transmit on front-panel edits, so the editor calls this after every panel
		// button press to pull the firmware's resulting state back. Repeated calls within
		// the delay window coalesce — only the most recent schedule actually fires. The
		// poll bypasses the V55 firmware (the device wrapper serves it from RAM), so it's
		// cheap and the delay can be short.
		void requestEditBufferDelayed(int _delayMs = 500);

		void sendParameterChange(const pluginLib::Parameter& _parameter, pluginLib::ParamValue _value, pluginLib::Parameter::Origin _origin) override;
		bool parseSysexMessage(const pluginLib::SysEx&, synthLib::MidiEventSource) override;

		using pluginLib::Controller::sendSysEx;

	private:
		// Ask the firmware to send back the program currently loaded in the edit buffer
		// (= user slot 0). The response arrives as a stream of DT1 segments which
		// parseSysexMessage assembles and decodes back into JUCE parameters.
		void requestEditBuffer();

		// Apply a fully-received program block (decoded by parseSysexMessage from the
		// firmware's RQ1 reply) to the JUCE parameters. Origin=PresetChange so the
		// values do not get re-sent to the synth.
		void applyProgramBlock(const psxLib::srv330::ProgramBlock& _block);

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

		const psxLib::DeviceType m_model;

		// Accumulator for program-block DT1 segments coming back from the firmware.
		// Initialised to 0xFF so that bytes we haven't received yet read as
		// EndOfParameterList — partial decodes terminate cleanly at the boundary.
		std::array<uint8_t, psxLib::srv330::kProgramBlockStride> m_pendingProgram{};
		uint32_t m_pendingProgramBaseAddress = 0;
		bool     m_pendingProgramActive      = false;

		// Last patch loaded into the edit buffer (ROM, factory preset, or user patch).
		// buildCurrentPatchSysex layers live JUCE values on top of this so saving the
		// current state captures the algorithm + the parameter slots that belong to it,
		// without dragging in stale slots from a previous algorithm.
		std::optional<psxLib::srv330::ProgramBlock> m_lastLoadedBlock;

		RefreshTimer m_refreshTimer{*this};

		// Host-side parser for the device's F0 7D plugin-internal sysex protocol.
		// Receives incoming SetParam messages emitted by Device::emitPluginOnly-
		// Parameters and forwards them to the matching page-1 JUCE parameter.
		psxLib::SysexRemoteControl m_sysexRemote;
		baseLib::EventListener<uint8_t, uint8_t, int32_t> m_paramChangedListener;
	};
}
