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

#include "StingerBank.hpp"

namespace obs::vmix {
namespace {

bool IsValidFadeStyle(StingerAudioFadeStyle style) noexcept
{
	return style == StingerAudioFadeStyle::FadeOutFadeIn || style == StingerAudioFadeStyle::Crossfade;
}

} // namespace

bool StingerBank::Configure(uint8_t index, std::string_view sourceUuid, uint32_t durationMs, uint32_t cutPointMs,
			    bool audioMuted, StingerAudioFadeStyle fadeStyle)
{
	if (!IsValidSlot(index) || sourceUuid.empty() || !IsValidFadeStyle(fadeStyle)) {
		return false;
	}
	if (durationMs == 0 || durationMs > kMaxOverlayDurationMs || cutPointMs > durationMs) {
		return false;
	}

	StingerSlot &slot = slots_[index - 1];
	slot.configured = true;
	slot.sourceUuid.assign(sourceUuid);
	slot.durationMs = durationMs;
	slot.cutPointMs = cutPointMs;
	slot.audioMuted = audioMuted;
	slot.audioFadeStyle = fadeStyle;
	return true;
}

bool StingerBank::Clear(uint8_t index)
{
	if (!IsValidSlot(index)) {
		return false;
	}

	StingerSlot &slot = slots_[index - 1];
	if (!slot.configured) {
		return false;
	}

	slot = StingerSlot{};
	return true;
}

size_t StingerBank::ClearAll()
{
	size_t cleared = 0;
	for (uint8_t index = 1; index <= kStingerBankCount; ++index) {
		if (Clear(index)) {
			++cleared;
		}
	}
	return cleared;
}

std::optional<StingerSlot> StingerBank::Get(uint8_t index) const
{
	if (!IsValidSlot(index)) {
		return std::nullopt;
	}
	return slots_[index - 1];
}

bool StingerBank::IsConfigured(uint8_t index) const
{
	const std::optional<StingerSlot> slot = Get(index);
	return slot.has_value() && slot->configured;
}

size_t StingerBank::ConfiguredCount() const noexcept
{
	size_t count = 0;
	for (const StingerSlot &slot : slots_) {
		if (slot.configured) {
			++count;
		}
	}
	return count;
}

} // namespace obs::vmix
