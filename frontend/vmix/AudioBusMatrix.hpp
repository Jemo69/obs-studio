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

inline constexpr size_t kAudioBusCount = 8;
inline constexpr uint8_t kAllAudioBusBits = 0xFF;

enum class AudioBus : uint8_t {
	Master = 1,
	A = 2,
	B = 3,
	C = 4,
	D = 5,
	E = 6,
	F = 7,
	G = 8,
};

class AudioBusMatrix {
public:
	static constexpr bool IsValidBus(AudioBus bus) noexcept
	{
		const uint8_t value = static_cast<uint8_t>(bus);
		return value >= 1 && value <= kAudioBusCount;
	}

	static constexpr uint8_t BusBit(AudioBus bus) noexcept
	{
		if (!IsValidBus(bus)) {
			return 0;
		}
		return static_cast<uint8_t>(1u << (static_cast<uint8_t>(bus) - 1u));
	}

	static std::optional<AudioBus> BusFromName(std::string_view name) noexcept;
	static std::string_view BusName(AudioBus bus) noexcept;

	bool SetBusEnabled(AudioBus bus, bool enabled) noexcept;
	bool IsBusEnabled(AudioBus bus) const noexcept;
	uint8_t EnabledBusMask() const noexcept { return enabledBusMask_; }
	bool ApplyBusPreset(std::string_view preset) noexcept;

	bool RegisterSource(std::string_view sourceUuid, uint8_t initialBusMask = BusBit(AudioBus::Master));
	bool RemoveSource(std::string_view sourceUuid);
	bool HasSource(std::string_view sourceUuid) const;

	bool SetSourceBus(std::string_view sourceUuid, AudioBus bus, bool enabled);
	bool IsSourceOnBus(std::string_view sourceUuid, AudioBus bus) const;
	uint8_t GetSourceBusMask(std::string_view sourceUuid) const;
	uint8_t GetEffectiveMixerMask(std::string_view sourceUuid) const;

	// Routes every registered source except excludedSourceUuid onto an aux bus (A..G).
	bool ApplyMixMinus(AudioBus bus, std::string_view excludedSourceUuid);

private:
	uint8_t enabledBusMask_ = BusBit(AudioBus::Master);
	std::unordered_map<std::string, uint8_t> sourceBusMasks_{};
};

} // namespace obs::vmix
