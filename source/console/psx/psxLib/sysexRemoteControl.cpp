#include "sysexRemoteControl.h"

#include "synthLib/midiTypes.h"

namespace psxLib
{
	enum class ButtonType;

	static constexpr uint8_t g_manufacturerId = 0x7d;	// 0x7D is explicitly reserved by the MIDI Manufacturers Association for "non-commercial/educational use"

	static constexpr uint8_t g_headerSize = 3;	// 0xf0, manufacturerId, command
	static constexpr uint8_t g_footerSize = 1;	// 0xf7

	void SysexRemoteControl::createSysexHeader(synthLib::SysexBuffer& _dst, uint8_t _cmd)
	{
		_dst.assign({0xf0, g_manufacturerId, _cmd});
	}

	void SysexRemoteControl::createSysexHeader(synthLib::SysexBuffer& _dst, CommandType _cmd)
	{
		createSysexHeader(_dst, static_cast<uint8_t>(_cmd));
	}

	void SysexRemoteControl::sendSysexButtons(std::vector<synthLib::SMidiEvent>& _dst, const uint16_t _buttonStates)
	{
		auto& ev = _dst.emplace_back(synthLib::MidiEventSource::Internal);

		createSysexHeader(ev.sysex, CommandType::Buttons);

		ev.sysex.push_back((_buttonStates >> 12) & 0xf);
		ev.sysex.push_back((_buttonStates >> 8) & 0xf);
		ev.sysex.push_back((_buttonStates >> 4) & 0xf);
		ev.sysex.push_back(_buttonStates & 0xf);

		ev.sysex.push_back(0xf7);

		_dst.emplace_back(ev);
	}

	void SysexRemoteControl::sendSysexLeds(std::vector<synthLib::SMidiEvent>& _dst, const std::array<bool,24>& _ledStates)
	{
		auto& ev = _dst.emplace_back(synthLib::MidiEventSource::Internal);

		createSysexHeader(ev.sysex, CommandType::Leds);

		for(size_t i=0; i<24; ++i)
			ev.sysex.push_back(_ledStates[i] ? 1 : 0);

		ev.sysex.push_back(0xf7);
		_dst.emplace_back(ev);
	}

	void SysexRemoteControl::sendSysexParameter(std::vector<synthLib::SMidiEvent>& _dst, const uint8_t _page, const uint8_t _index, const uint8_t _value)
	{
		auto& ev = _dst.emplace_back(synthLib::MidiEventSource::Internal);

		createSysexHeader(ev.sysex, CommandType::SetParam);

		ev.sysex.push_back((_page  >> 4) & 0xf);
		ev.sysex.push_back( _page        & 0xf);
		ev.sysex.push_back((_index >> 4) & 0xf);
		ev.sysex.push_back( _index       & 0xf);
		ev.sysex.push_back((_value >> 4) & 0xf);
		ev.sysex.push_back( _value       & 0xf);

		ev.sysex.push_back(0xf7);
	}

	bool SysexRemoteControl::receive(const synthLib::SMidiEvent& _input) const
	{
		if (_input.sysex.empty())
			return false;

		return receive(_input.sysex);
	}

	bool SysexRemoteControl::receive(const synthLib::SysexBuffer& _input) const
	{
		if(_input.size() < g_headerSize + g_footerSize)
			return false;

		size_t i=1;

		if(_input[i++] != g_manufacturerId)
			return false;

		const auto cmd = _input[i++];

		switch (static_cast<CommandType>(cmd))
		{
		case CommandType::Buttons:
			{
				if(_input.size() != g_headerSize + g_footerSize + 4) // + 4 nibbles
					return false;
				uint32_t buttons = 0;
				for(uint32_t b=0; b<4; ++b)
				{
					const uint32_t n = _input[i++];
					buttons = (buttons<<4) | n;
				}
				evButtonsChanged(static_cast<uint16_t>(buttons));
			}
			return true;
		case CommandType::Rotary:
			return true;

		case CommandType::SetParam:
			{
				if(_input.size() != g_headerSize + g_footerSize + 6) // + 6 nibbles
					return false;
				uint8_t paramPage = 0;
				for(uint32_t b=0; b<2; ++b)
				{
					const uint32_t n = _input[i++];
					paramPage = (paramPage<<4) | n;
				}
				uint8_t paramIndex = 0;
				for(uint32_t b=0; b<2; ++b)
				{
					const uint32_t n = _input[i++];
					paramIndex = (paramIndex<<4) | n;
				}
				uint8_t paramValue = 0;
				for(uint32_t b=0; b<2; ++b)
				{
					const uint32_t n = _input[i++];
					paramValue = (paramValue<<4) | n;
				}
				
				evParamChanged(paramPage, paramIndex, static_cast<int32_t>(paramValue));
			}
			return true;

		case CommandType::Leds:
			{
				if(_input.size() != g_headerSize + g_footerSize + 24) // + 24 nibbles
					return false;
				std::array<bool,24> ledStates{};
				for(size_t j=0; j<24; ++j)
				{
					ledStates[j] = _input[i++] != 0;
				}
				evLedsChanged(ledStates);
			}
			return true;

		default:
			return false;
		}
	}
}
