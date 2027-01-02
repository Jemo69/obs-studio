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

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace obs::vmix {

inline constexpr uint8_t kOverlaySlotCount = 8;
inline constexpr uint32_t kOverlayChannelBase = 7;
inline constexpr uint8_t kStingerBankCount = 8;
inline constexpr uint32_t kMaxOverlayDurationMs = 10000;

enum class OverlayTransitionType : uint8_t {
	Cut = 1,
	Fade = 2,
	Slide = 3,
	Stinger = 4,
};

enum class OverlayEventType : uint8_t {
	OverlayIn = 1,
	OverlayOut = 2,
};

struct OverlayTransitionSpec {
	OverlayTransitionType type = OverlayTransitionType::Cut;
	uint32_t durationMs = 0;
	uint8_t stingerIndex = 1;

	bool operator==(const OverlayTransitionSpec &other) const noexcept
	{
		return type == other.type && durationMs == other.durationMs && stingerIndex == other.stingerIndex;
	}
};

struct OverlaySlotState {
	bool active = false;
	std::string sourceUuid;
	OverlayTransitionSpec transition;
};

struct OverlayEvent {
	OverlayEventType type = OverlayEventType::OverlayIn;
	uint8_t slot = 0;
	uint32_t channel = 0;
	std::string sourceUuid;
	OverlayTransitionSpec transition;
};

struct OverlayChannelBackend {
	std::function<bool(uint32_t channel, std::string_view sourceUuid, const OverlayTransitionSpec &transition)> show;
	std::function<void(uint32_t channel, const OverlayTransitionSpec &transition)> hide;
};

class OverlayEngine {
public:
	using EventHandler = std::function<void(const OverlayEvent &event)>;

	explicit OverlayEngine(OverlayChannelBackend backend);

	static constexpr std::optional<uint32_t> ChannelForSlot(uint8_t slot) noexcept
	{
		if (slot < 1 || slot > kOverlaySlotCount) {
			return std::nullopt;
		}
		return kOverlayChannelBase + static_cast<uint32_t>(slot - 1);
	}

	bool Show(uint8_t slot, std::string_view sourceUuid, const OverlayTransitionSpec &spec = {});
	bool Hide(uint8_t slot);
	bool Toggle(uint8_t slot, std::string_view sourceUuid, const OverlayTransitionSpec &spec = {});
	size_t ClearAll();

	std::optional<OverlaySlotState> GetSlot(uint8_t slot) const;
	bool IsActive(uint8_t slot) const;
	size_t ActiveCount() const noexcept;

	void SetEventHandler(EventHandler handler);

private:
	OverlayChannelBackend backend_;
	EventHandler eventHandler_;
	std::array<OverlaySlotState, kOverlaySlotCount> slots_{};
};

} // namespace obs::vmix
