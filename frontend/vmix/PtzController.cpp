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

#include "PtzController.hpp"

#include <algorithm>

namespace obs::vmix {
namespace {

bool IsValidPanDirection(PtzPanDirection dir) noexcept
{
	return dir == PtzPanDirection::Left || dir == PtzPanDirection::Right || dir == PtzPanDirection::Stop;
}

bool IsValidTiltDirection(PtzTiltDirection dir) noexcept
{
	return dir == PtzTiltDirection::Up || dir == PtzTiltDirection::Down || dir == PtzTiltDirection::Stop;
}

} // namespace

std::vector<uint8_t> PtzController::WrapViscaCommand(const std::vector<uint8_t> &payload)
{
	const uint16_t len = static_cast<uint16_t>(payload.size());
	const uint32_t seq = nextSequence_++;

	std::vector<uint8_t> packet;
	packet.reserve(8 + payload.size());

	// VISCA-over-IP command header: type 0x0100, length (BE16), sequence (BE32).
	packet.push_back(0x01);
	packet.push_back(0x00);
	packet.push_back(static_cast<uint8_t>((len >> 8) & 0xFF));
	packet.push_back(static_cast<uint8_t>(len & 0xFF));
	packet.push_back(static_cast<uint8_t>((seq >> 24) & 0xFF));
	packet.push_back(static_cast<uint8_t>((seq >> 16) & 0xFF));
	packet.push_back(static_cast<uint8_t>((seq >> 8) & 0xFF));
	packet.push_back(static_cast<uint8_t>(seq & 0xFF));

	packet.insert(packet.end(), payload.begin(), payload.end());
	return packet;
}

std::optional<std::vector<uint8_t>> PtzController::EncodePanTilt(PtzPanDirection panDir, uint8_t panSpeed,
								 PtzTiltDirection tiltDir, uint8_t tiltSpeed)
{
	if (!IsValidPanDirection(panDir) || !IsValidTiltDirection(tiltDir)) {
		return std::nullopt;
	}
	if (panSpeed < kViscaMinPanSpeed || panSpeed > kViscaMaxPanSpeed) {
		return std::nullopt;
	}
	if (tiltSpeed < kViscaMinTiltSpeed || tiltSpeed > kViscaMaxTiltSpeed) {
		return std::nullopt;
	}

	const std::vector<uint8_t> payload = {
		0x81,
		0x01,
		0x06,
		0x01,
		panSpeed,
		tiltSpeed,
		static_cast<uint8_t>(panDir),
		static_cast<uint8_t>(tiltDir),
		0xFF,
	};
	return WrapViscaCommand(payload);
}

std::optional<std::vector<uint8_t>> PtzController::EncodeHome()
{
	return WrapViscaCommand({0x81, 0x01, 0x06, 0x04, 0xFF});
}

std::optional<std::vector<uint8_t>> PtzController::EncodeZoom(PtzZoomDirection direction, uint8_t speed)
{
	uint8_t code = 0x00;
	switch (direction) {
	case PtzZoomDirection::Stop:
		code = 0x00;
		break;
	case PtzZoomDirection::Tele:
		if (speed > kViscaMaxZoomSpeed) {
			return std::nullopt;
		}
		code = static_cast<uint8_t>(0x20u | speed);
		break;
	case PtzZoomDirection::Wide:
		if (speed > kViscaMaxZoomSpeed) {
			return std::nullopt;
		}
		code = static_cast<uint8_t>(0x30u | speed);
		break;
	default:
		return std::nullopt;
	}

	return WrapViscaCommand({0x81, 0x01, 0x04, 0x07, code, 0xFF});
}

std::optional<std::vector<uint8_t>> PtzController::EncodePresetStore(uint8_t presetIndex)
{
	if (presetIndex > kViscaMaxPresetIndex) {
		return std::nullopt;
	}
	return WrapViscaCommand({0x81, 0x01, 0x04, 0x3F, 0x01, presetIndex, 0xFF});
}

std::optional<std::vector<uint8_t>> PtzController::EncodePresetRecall(uint8_t presetIndex)
{
	if (presetIndex > kViscaMaxPresetIndex) {
		return std::nullopt;
	}
	return WrapViscaCommand({0x81, 0x01, 0x04, 0x3F, 0x02, presetIndex, 0xFF});
}

bool PtzController::SetPresetLabel(std::string_view sourceUuid, uint8_t presetIndex, std::string_view label)
{
	if (sourceUuid.empty() || presetIndex > kViscaMaxPresetIndex || label.empty()) {
		return false;
	}
	presets_[std::string(sourceUuid)][presetIndex] = std::string(label);
	return true;
}

std::optional<std::string_view> PtzController::GetPresetLabel(std::string_view sourceUuid, uint8_t presetIndex) const
{
	const auto srcIt = presets_.find(std::string(sourceUuid));
	if (srcIt == presets_.end()) {
		return std::nullopt;
	}
	const auto presetIt = srcIt->second.find(presetIndex);
	if (presetIt == srcIt->second.end()) {
		return std::nullopt;
	}
	return presetIt->second;
}

bool PtzController::RemovePreset(std::string_view sourceUuid, uint8_t presetIndex)
{
	const auto srcIt = presets_.find(std::string(sourceUuid));
	if (srcIt == presets_.end()) {
		return false;
	}
	return srcIt->second.erase(presetIndex) > 0;
}

std::vector<PtzPresetEntry> PtzController::ListPresets(std::string_view sourceUuid) const
{
	std::vector<PtzPresetEntry> out;
	const auto srcIt = presets_.find(std::string(sourceUuid));
	if (srcIt == presets_.end()) {
		return out;
	}

	out.reserve(srcIt->second.size());
	for (const auto &entry : srcIt->second) {
		out.push_back(PtzPresetEntry{entry.first, entry.second});
	}
	std::sort(out.begin(), out.end(),
		  [](const PtzPresetEntry &a, const PtzPresetEntry &b) { return a.index < b.index; });
	return out;
}

} // namespace obs::vmix
