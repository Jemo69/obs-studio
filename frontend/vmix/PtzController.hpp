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

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace obs::vmix {

inline constexpr uint8_t kViscaMinPanSpeed = 1;
inline constexpr uint8_t kViscaMaxPanSpeed = 24;
inline constexpr uint8_t kViscaMinTiltSpeed = 1;
inline constexpr uint8_t kViscaMaxTiltSpeed = 20;
inline constexpr uint8_t kViscaMaxZoomSpeed = 7;
inline constexpr uint8_t kViscaMaxPresetIndex = 127;

enum class PtzPanDirection : uint8_t {
	Left = 1,
	Right = 2,
	Stop = 3,
};

enum class PtzTiltDirection : uint8_t {
	Up = 1,
	Down = 2,
	Stop = 3,
};

enum class PtzZoomDirection : uint8_t {
	Stop = 1,
	Tele = 2,
	Wide = 3,
};

struct PtzPresetEntry {
	uint8_t index = 0;
	std::string label;
};

class PtzController {
public:
	std::optional<std::vector<uint8_t>> EncodePanTilt(PtzPanDirection panDir, uint8_t panSpeed,
							  PtzTiltDirection tiltDir, uint8_t tiltSpeed);
	std::optional<std::vector<uint8_t>> EncodeHome();
	std::optional<std::vector<uint8_t>> EncodeZoom(PtzZoomDirection direction, uint8_t speed = 0);
	std::optional<std::vector<uint8_t>> EncodePresetStore(uint8_t presetIndex);
	std::optional<std::vector<uint8_t>> EncodePresetRecall(uint8_t presetIndex);

	bool SetPresetLabel(std::string_view sourceUuid, uint8_t presetIndex, std::string_view label);
	std::optional<std::string_view> GetPresetLabel(std::string_view sourceUuid, uint8_t presetIndex) const;
	bool RemovePreset(std::string_view sourceUuid, uint8_t presetIndex);
	std::vector<PtzPresetEntry> ListPresets(std::string_view sourceUuid) const;

	uint32_t NextSequenceNumber() const noexcept { return nextSequence_; }

private:
	std::vector<uint8_t> WrapViscaCommand(const std::vector<uint8_t> &payload);

	uint32_t nextSequence_ = 1;
	std::unordered_map<std::string, std::unordered_map<uint8_t, std::string>> presets_{};
};

} // namespace obs::vmix
