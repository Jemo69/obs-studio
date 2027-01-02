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

#include "AudioBusMatrix.hpp"

namespace obs::vmix {

std::optional<AudioBus> AudioBusMatrix::BusFromName(std::string_view name) noexcept
{
	if (name == "M" || name == "Master") {
		return AudioBus::Master;
	}
	if (name == "A") {
		return AudioBus::A;
	}
	if (name == "B") {
		return AudioBus::B;
	}
	if (name == "C") {
		return AudioBus::C;
	}
	if (name == "D") {
		return AudioBus::D;
	}
	if (name == "E") {
		return AudioBus::E;
	}
	if (name == "F") {
		return AudioBus::F;
	}
	if (name == "G") {
		return AudioBus::G;
	}
	return std::nullopt;
}

std::string_view AudioBusMatrix::BusName(AudioBus bus) noexcept
{
	switch (bus) {
	case AudioBus::Master:
		return "M";
	case AudioBus::A:
		return "A";
	case AudioBus::B:
		return "B";
	case AudioBus::C:
		return "C";
	case AudioBus::D:
		return "D";
	case AudioBus::E:
		return "E";
	case AudioBus::F:
		return "F";
	case AudioBus::G:
		return "G";
	}
	return "";
}

bool AudioBusMatrix::SetBusEnabled(AudioBus bus, bool enabled) noexcept
{
	if (!IsValidBus(bus) || (bus == AudioBus::Master && !enabled)) {
		return false;
	}

	const uint8_t bit = BusBit(bus);
	if (enabled) {
		enabledBusMask_ = static_cast<uint8_t>(enabledBusMask_ | bit);
	} else {
		enabledBusMask_ = static_cast<uint8_t>(enabledBusMask_ & ~bit);
	}
	return true;
}

bool AudioBusMatrix::IsBusEnabled(AudioBus bus) const noexcept
{
	const uint8_t bit = BusBit(bus);
	return bit != 0 && (enabledBusMask_ & bit) != 0;
}

bool AudioBusMatrix::ApplyBusPreset(std::string_view preset) noexcept
{
	uint8_t nextMask = BusBit(AudioBus::Master);

	if (preset == "M") {
		nextMask = BusBit(AudioBus::Master);
	} else if (preset == "AB") {
		nextMask = static_cast<uint8_t>(nextMask | BusBit(AudioBus::A) | BusBit(AudioBus::B));
	} else if (preset == "CD") {
		nextMask = static_cast<uint8_t>(nextMask | BusBit(AudioBus::C) | BusBit(AudioBus::D));
	} else if (preset == "DE") {
		nextMask = static_cast<uint8_t>(nextMask | BusBit(AudioBus::D) | BusBit(AudioBus::E));
	} else if (preset == "ABCD") {
		nextMask = static_cast<uint8_t>(nextMask | BusBit(AudioBus::A) | BusBit(AudioBus::B) |
						BusBit(AudioBus::C) | BusBit(AudioBus::D));
	} else if (preset == "DEFG") {
		nextMask = static_cast<uint8_t>(nextMask | BusBit(AudioBus::D) | BusBit(AudioBus::E) |
						BusBit(AudioBus::F) | BusBit(AudioBus::G));
	} else if (preset == "ALL") {
		nextMask = kAllAudioBusBits;
	} else {
		return false;
	}

	enabledBusMask_ = nextMask;
	return true;
}

bool AudioBusMatrix::RegisterSource(std::string_view sourceUuid, uint8_t initialBusMask)
{
	if (sourceUuid.empty()) {
		return false;
	}
	sourceBusMasks_[std::string(sourceUuid)] = initialBusMask;
	return true;
}

bool AudioBusMatrix::RemoveSource(std::string_view sourceUuid)
{
	return sourceBusMasks_.erase(std::string(sourceUuid)) > 0;
}

bool AudioBusMatrix::HasSource(std::string_view sourceUuid) const
{
	return sourceBusMasks_.find(std::string(sourceUuid)) != sourceBusMasks_.end();
}

bool AudioBusMatrix::SetSourceBus(std::string_view sourceUuid, AudioBus bus, bool enabled)
{
	if (!IsValidBus(bus)) {
		return false;
	}

	auto it = sourceBusMasks_.find(std::string(sourceUuid));
	if (it == sourceBusMasks_.end()) {
		return false;
	}

	const uint8_t bit = BusBit(bus);
	if (enabled) {
		it->second = static_cast<uint8_t>(it->second | bit);
	} else {
		it->second = static_cast<uint8_t>(it->second & ~bit);
	}
	return true;
}

bool AudioBusMatrix::IsSourceOnBus(std::string_view sourceUuid, AudioBus bus) const
{
	const uint8_t bit = BusBit(bus);
	return bit != 0 && (GetSourceBusMask(sourceUuid) & bit) != 0;
}

uint8_t AudioBusMatrix::GetSourceBusMask(std::string_view sourceUuid) const
{
	const auto it = sourceBusMasks_.find(std::string(sourceUuid));
	if (it == sourceBusMasks_.end()) {
		return 0;
	}
	return it->second;
}

uint8_t AudioBusMatrix::GetEffectiveMixerMask(std::string_view sourceUuid) const
{
	return static_cast<uint8_t>(GetSourceBusMask(sourceUuid) & enabledBusMask_);
}

bool AudioBusMatrix::ApplyMixMinus(AudioBus bus, std::string_view excludedSourceUuid)
{
	if (!IsValidBus(bus) || bus == AudioBus::Master || excludedSourceUuid.empty()) {
		return false;
	}
	if (!HasSource(excludedSourceUuid)) {
		return false;
	}

	const uint8_t bit = BusBit(bus);
	for (auto &entry : sourceBusMasks_) {
		if (entry.first == excludedSourceUuid) {
			entry.second = static_cast<uint8_t>(entry.second & ~bit);
		} else {
			entry.second = static_cast<uint8_t>(entry.second | bit);
		}
	}
	return true;
}

} // namespace obs::vmix
