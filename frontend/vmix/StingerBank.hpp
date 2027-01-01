/******************************************************************************
    Copyright (C) 2027 OBS Studio Contributors

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
******************************************************************************/

#pragma once

#include "OverlayEngine.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace obs::vmix {

enum class StingerAudioFadeStyle : uint8_t {
	FadeOutFadeIn = 1,
	Crossfade = 2,
};

struct StingerSlot {
	bool configured = false;
	std::string sourceUuid;
	uint32_t durationMs = 0;
	uint32_t cutPointMs = 0;
	bool audioMuted = false;
	StingerAudioFadeStyle audioFadeStyle = StingerAudioFadeStyle::FadeOutFadeIn;
};

class StingerBank {
public:
	static constexpr bool IsValidSlot(uint8_t index) noexcept
	{
		return index >= 1 && index <= kStingerBankCount;
	}

	bool Configure(uint8_t index, std::string_view sourceUuid, uint32_t durationMs, uint32_t cutPointMs,
		       bool audioMuted = false, StingerAudioFadeStyle fadeStyle = StingerAudioFadeStyle::FadeOutFadeIn);
	bool Clear(uint8_t index);
	size_t ClearAll();

	std::optional<StingerSlot> Get(uint8_t index) const;
	bool IsConfigured(uint8_t index) const;
	size_t ConfiguredCount() const noexcept;

private:
	std::array<StingerSlot, kStingerBankCount> slots_{};
};

} // namespace obs::vmix
