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

#include "OverlayEngine.hpp"

#include <algorithm>
#include <utility>

namespace obs::vmix {
namespace {

std::optional<OverlayTransitionSpec> NormalizeTransition(const OverlayTransitionSpec &spec) noexcept
{
	OverlayTransitionSpec out = spec;

	switch (out.type) {
	case OverlayTransitionType::Cut:
		out.durationMs = 0;
		return out;
	case OverlayTransitionType::Fade:
	case OverlayTransitionType::Slide:
		out.durationMs = std::min(out.durationMs, kMaxOverlayDurationMs);
		return out;
	case OverlayTransitionType::Stinger:
		if (out.stingerIndex < 1 || out.stingerIndex > kStingerBankCount) {
			return std::nullopt;
		}
		out.durationMs = std::min(out.durationMs, kMaxOverlayDurationMs);
		return out;
	}

	return std::nullopt;
}

} // namespace

OverlayEngine::OverlayEngine(OverlayChannelBackend backend) : backend_(std::move(backend)) {}

bool OverlayEngine::Show(uint8_t slot, std::string_view sourceUuid, const OverlayTransitionSpec &spec)
{
	const std::optional<uint32_t> channel = ChannelForSlot(slot);
	if (!channel || sourceUuid.empty() || !backend_.show) {
		return false;
	}

	const std::optional<OverlayTransitionSpec> normalized = NormalizeTransition(spec);
	if (!normalized) {
		return false;
	}

	OverlaySlotState &state = slots_[slot - 1];
	const bool sourceChanged = !state.active || state.sourceUuid != sourceUuid;
	if (!sourceChanged && state.transition == *normalized) {
		return true;
	}

	if (!backend_.show(*channel, sourceUuid, *normalized)) {
		return false;
	}

	const bool hadPrevious = state.active;
	const std::string prevSource = state.sourceUuid;
	const OverlayTransitionSpec prevTransition = state.transition;

	state.active = true;
	state.sourceUuid.assign(sourceUuid);
	state.transition = *normalized;

	if (eventHandler_ && sourceChanged) {
		if (hadPrevious) {
			eventHandler_(OverlayEvent{
				OverlayEventType::OverlayOut,
				slot,
				*channel,
				prevSource,
				prevTransition,
			});
		}
		eventHandler_(OverlayEvent{
			OverlayEventType::OverlayIn,
			slot,
			*channel,
			state.sourceUuid,
			state.transition,
		});
	}

	return true;
}

bool OverlayEngine::Hide(uint8_t slot)
{
	const std::optional<uint32_t> channel = ChannelForSlot(slot);
	if (!channel) {
		return false;
	}

	OverlaySlotState &state = slots_[slot - 1];
	if (!state.active) {
		return false;
	}

	const std::string prevSource = state.sourceUuid;
	const OverlayTransitionSpec prevTransition = state.transition;

	if (backend_.hide) {
		backend_.hide(*channel, prevTransition);
	}

	state = OverlaySlotState{};

	if (eventHandler_) {
		eventHandler_(OverlayEvent{
			OverlayEventType::OverlayOut,
			slot,
			*channel,
			prevSource,
			prevTransition,
		});
	}

	return true;
}

bool OverlayEngine::Toggle(uint8_t slot, std::string_view sourceUuid, const OverlayTransitionSpec &spec)
{
	const std::optional<uint32_t> channel = ChannelForSlot(slot);
	if (!channel || sourceUuid.empty()) {
		return false;
	}

	const OverlaySlotState &state = slots_[slot - 1];
	if (state.active && state.sourceUuid == sourceUuid) {
		return Hide(slot);
	}

	return Show(slot, sourceUuid, spec);
}

size_t OverlayEngine::ClearAll()
{
	size_t cleared = 0;
	for (uint8_t slot = 1; slot <= kOverlaySlotCount; ++slot) {
		if (Hide(slot)) {
			++cleared;
		}
	}
	return cleared;
}

std::optional<OverlaySlotState> OverlayEngine::GetSlot(uint8_t slot) const
{
	if (!ChannelForSlot(slot)) {
		return std::nullopt;
	}
	return slots_[slot - 1];
}

bool OverlayEngine::IsActive(uint8_t slot) const
{
	const std::optional<OverlaySlotState> state = GetSlot(slot);
	return state.has_value() && state->active;
}

size_t OverlayEngine::ActiveCount() const noexcept
{
	size_t count = 0;
	for (const OverlaySlotState &state : slots_) {
		if (state.active) {
			++count;
		}
	}
	return count;
}

void OverlayEngine::SetEventHandler(EventHandler handler)
{
	eventHandler_ = std::move(handler);
}

} // namespace obs::vmix
