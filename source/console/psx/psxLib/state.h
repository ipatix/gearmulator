#pragma once

#include <cstdint>

#include "miditypes.h"
#include "types.h"

namespace psxLib
{
	class State
	{
	public:
		// Defaults match the JSON page-1 "default" fields in
		// parameterDescriptions_srv330.json so a fresh plugin instance has the
		// device-side mixer state and the host-side JUCE parameter agreeing
		// before any user interaction.
		float m_WetAmount = 64.0f / 127.0f;	// Balance default 64
		float m_Volume    = 90.0f / 127.0f;	// Volume default 90

		uint8_t ramState[0x20000] = { 0 };
	};
}
