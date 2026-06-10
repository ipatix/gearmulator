#pragma once

#include <vector>
#include <array>

#include "baseLib/event.h"

#include "synthLib/midiTypes.h"

namespace synthLib
{
	struct SMidiEvent;
}

namespace psxLib
{
	class SysexRemoteControl
	{
	public:
		baseLib::Event<std::array<bool,24>> evLedsChanged;
		baseLib::Event<uint16_t> evButtonsChanged;
		baseLib::Event<uint8_t, uint8_t, int32_t> evParamChanged; // page, index, value — plugin-only params (Roland params go via native DT1)

		enum class CommandType : uint8_t
		{
			Buttons,		// UI => device
			Rotary,
			Leds,
			SetParam
		};

		static void createSysexHeader(synthLib::SysexBuffer& _dst, uint8_t _cmd);
		static void createSysexHeader(synthLib::SysexBuffer& _dst, CommandType _cmd);

		static void sendSysexButtons(std::vector<synthLib::SMidiEvent>& _dst, uint16_t _buttonStates);
		static void sendSysexLeds(std::vector<synthLib::SMidiEvent>& _dst, const std::array<bool,24>& _ledStates);

		// Emit a SetParam F0 7D message for a plugin-only parameter (page 1) into _dst.
		// The device side calls this on construction and after setState so the host
		// learns the device's current value for Balance / Volume / etc.; the host
		// side calls it from sendParameterChange when the user moves a knob, so the
		// device-side evParamChanged listener applies the new value to its mixer.
		static void sendSysexParameter(std::vector<synthLib::SMidiEvent>& _dst, uint8_t _page, uint8_t _index, uint8_t _value);

		bool receive(const synthLib::SMidiEvent& _input) const;
		bool receive(const synthLib::SysexBuffer& _input) const;
	private:
	};
}
