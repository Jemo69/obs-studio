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
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace obs::vmix {

inline constexpr uint8_t kMaxReplayAngles = 8;
inline constexpr double kMinReplaySpeed = 0.1;
inline constexpr double kMaxReplaySpeed = 1.0;

enum class ReplayTransportState : uint8_t {
	Live = 1,
	Playing = 2,
	Paused = 3,
};

struct ReplayAngleConfig {
	bool configured = false;
	std::string sourceUuid;
	std::string storagePath;
};

struct ReplayClip {
	uint64_t id = 0;
	uint64_t inMs = 0;
	uint64_t outMs = 0;
	uint8_t angleMask = 0;
	std::string label;
};

class ReplayController {
public:
	static constexpr bool IsValidAngle(uint8_t angle) noexcept
	{
		return angle >= 1 && angle <= kMaxReplayAngles;
	}

	bool ConfigureAngle(uint8_t angle, std::string_view sourceUuid, std::string_view storagePath);
	bool ClearAngle(uint8_t angle);
	std::optional<ReplayAngleConfig> GetAngle(uint8_t angle) const;
	uint8_t ConfiguredAngleMask() const noexcept;

	bool StartRecording() noexcept;
	void StopRecording() noexcept;
	bool IsRecording() const noexcept { return recording_; }

	void MarkIn(uint64_t timestampMs) noexcept;
	std::optional<uint64_t> MarkOut(uint64_t timestampMs, uint8_t angleMask, std::string_view label = "");
	std::optional<uint64_t> CreateClipFromLast(uint32_t durationMs, uint64_t nowMs, uint8_t angleMask,
						   std::string_view label = "");

	bool DeleteClip(uint64_t clipId);
	std::optional<ReplayClip> GetClip(uint64_t clipId) const;
	size_t ClipCount() const noexcept { return clips_.size(); }

	bool PlayClip(uint64_t clipId) noexcept;
	bool Pause() noexcept;
	void ReturnToLive() noexcept;
	ReplayTransportState TransportState() const noexcept { return transportState_; }
	std::optional<uint64_t> ActiveClipId() const noexcept { return activeClipId_; }

	bool SetActiveAngle(uint8_t angle) noexcept;
	uint8_t ActiveAngle() const noexcept { return activeAngle_; }

	bool SetPlaybackSpeed(double speed) noexcept;
	double PlaybackSpeed() const noexcept { return playbackSpeed_; }

	void SetQuadView(bool enabled) noexcept { quadView_ = enabled; }
	bool IsQuadView() const noexcept { return quadView_; }

private:
	std::array<ReplayAngleConfig, kMaxReplayAngles> angles_{};
	std::vector<ReplayClip> clips_{};
	uint64_t nextClipId_ = 1;
	std::optional<uint64_t> pendingMarkInMs_{};
	std::optional<uint64_t> activeClipId_{};
	bool recording_ = false;
	bool quadView_ = false;
	uint8_t activeAngle_ = 1;
	double playbackSpeed_ = 1.0;
	ReplayTransportState transportState_ = ReplayTransportState::Live;
};

} // namespace obs::vmix
