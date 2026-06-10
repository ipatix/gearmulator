#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "types.h"

namespace psxLib
{
	class Patch
	{
	public:
		std::string m_name;
		int m_patchNumber;
		std::vector<uint8_t> m_rawData;
	};
}
