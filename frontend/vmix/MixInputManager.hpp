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

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace obs::vmix {

inline constexpr uint8_t kMinMixIndex = 2;
inline constexpr uint8_t kMaxMixIndex = 16;

struct MixState {
	uint8_t index = 0;
	std::string name;
	std::string previewUuid;
	std::string programUuid;
};

class MixInputManager {
public:
	static constexpr bool IsValidMixIndex(uint8_t index) noexcept
	{
		return index >= kMinMixIndex && index <= kMaxMixIndex;
	}

	bool CreateMix(uint8_t index, std::string_view name, std::string_view initialProgramUuid,
		       std::string_view initialPreviewUuid = {});
	bool RemoveMix(uint8_t index);

	bool SetPreview(uint8_t index, std::string_view sourceUuid);
	bool SetProgram(uint8_t index, std::string_view sourceUuid);
	bool Cut(uint8_t index);

	std::optional<MixState> GetMix(uint8_t index) const;
	size_t MixCount() const noexcept { return mixes_.size(); }

private:
	std::unordered_map<uint8_t, MixState> mixes_{};
};

} // namespace obs::vmix
