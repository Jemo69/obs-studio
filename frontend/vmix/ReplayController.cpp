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

#include "ReplayController.hpp"

#include <algorithm>
#include <cmath>

namespace obs::vmix {

bool ReplayController::ConfigureAngle(uint8_t angle, std::string_view sourceUuid, std::string_view storagePath)
{
	if (!IsValidAngle(angle) || sourceUuid.empty() || storagePath.empty()) {
		return false;
	}

	ReplayAngleConfig &cfg = angles_[angle - 1];
	cfg.configured = true;
	cfg.sourceUuid.assign(sourceUuid);
	cfg.storagePath.assign(storagePath);

	if ((ConfiguredAngleMask() & (1u << (activeAngle_ - 1u))) == 0) {
		activeAngle_ = angle;
	}
	return true;
}

bool ReplayController::ClearAngle(uint8_t angle)
{
	if (!IsValidAngle(angle)) {
		return false;
	}
	ReplayAngleConfig &cfg = angles_[angle - 1];
	if (!cfg.configured) {
		return false;
	}
	cfg = ReplayAngleConfig{};
	if (ConfiguredAngleMask() == 0) {
		recording_ = false;
	}
	return true;
}

std::optional<ReplayAngleConfig> ReplayController::GetAngle(uint8_t angle) const
{
	if (!IsValidAngle(angle)) {
		return std::nullopt;
	}
	return angles_[angle - 1];
}

uint8_t ReplayController::ConfiguredAngleMask() const noexcept
{
	uint8_t mask = 0;
	for (uint8_t i = 0; i < kMaxReplayAngles; ++i) {
		if (angles_[i].configured) {
			mask = static_cast<uint8_t>(mask | (1u << i));
		}
	}
	return mask;
}

bool ReplayController::StartRecording() noexcept
{
	if (ConfiguredAngleMask() == 0) {
		return false;
	}
	recording_ = true;
	return true;
}

void ReplayController::StopRecording() noexcept
{
	recording_ = false;
}

void ReplayController::MarkIn(uint64_t timestampMs) noexcept
{
	pendingMarkInMs_ = timestampMs;
}

std::optional<uint64_t> ReplayController::MarkOut(uint64_t timestampMs, uint8_t angleMask, std::string_view label)
{
	if (!pendingMarkInMs_ || timestampMs <= *pendingMarkInMs_) {
		return std::nullopt;
	}

	const uint8_t effectiveMask = static_cast<uint8_t>(angleMask & ConfiguredAngleMask());
	if (effectiveMask == 0) {
		return std::nullopt;
	}

	const uint64_t id = nextClipId_++;
	clips_.push_back(ReplayClip{
		id,
		*pendingMarkInMs_,
		timestampMs,
		effectiveMask,
		std::string(label),
	});
	pendingMarkInMs_.reset();
	return id;
}

std::optional<uint64_t> ReplayController::CreateClipFromLast(uint32_t durationMs, uint64_t nowMs, uint8_t angleMask,
							     std::string_view label)
{
	if (durationMs == 0 || nowMs == 0) {
		return std::nullopt;
	}
	const uint8_t effectiveMask = static_cast<uint8_t>(angleMask & ConfiguredAngleMask());
	if (effectiveMask == 0) {
		return std::nullopt;
	}

	const uint64_t inMs = (nowMs > durationMs) ? (nowMs - durationMs) : 0;
	const uint64_t id = nextClipId_++;
	clips_.push_back(ReplayClip{
		id,
		inMs,
		nowMs,
		effectiveMask,
		std::string(label),
	});
	return id;
}

bool ReplayController::DeleteClip(uint64_t clipId)
{
	const auto it = std::find_if(clips_.begin(), clips_.end(),
				     [clipId](const ReplayClip &clip) { return clip.id == clipId; });
	if (it == clips_.end()) {
		return false;
	}
	clips_.erase(it);
	if (activeClipId_ == clipId) {
		ReturnToLive();
	}
	return true;
}

std::optional<ReplayClip> ReplayController::GetClip(uint64_t clipId) const
{
	const auto it = std::find_if(clips_.begin(), clips_.end(),
				     [clipId](const ReplayClip &clip) { return clip.id == clipId; });
	if (it == clips_.end()) {
		return std::nullopt;
	}
	return *it;
}

bool ReplayController::PlayClip(uint64_t clipId) noexcept
{
	const auto it = std::find_if(clips_.begin(), clips_.end(),
				     [clipId](const ReplayClip &clip) { return clip.id == clipId; });
	if (it == clips_.end()) {
		return false;
	}
	activeClipId_ = clipId;
	transportState_ = ReplayTransportState::Playing;
	return true;
}

bool ReplayController::Pause() noexcept
{
	if (transportState_ != ReplayTransportState::Playing) {
		return false;
	}
	transportState_ = ReplayTransportState::Paused;
	return true;
}

void ReplayController::ReturnToLive() noexcept
{
	activeClipId_.reset();
	transportState_ = ReplayTransportState::Live;
}

bool ReplayController::SetActiveAngle(uint8_t angle) noexcept
{
	if (!IsValidAngle(angle) || !angles_[angle - 1].configured) {
		return false;
	}
	activeAngle_ = angle;
	return true;
}

bool ReplayController::SetPlaybackSpeed(double speed) noexcept
{
	if (!std::isfinite(speed) || speed < kMinReplaySpeed || speed > kMaxReplaySpeed) {
		return false;
	}
	playbackSpeed_ = speed;
	return true;
}

} // namespace obs::vmix
