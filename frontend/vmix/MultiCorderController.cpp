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

#include "MultiCorderController.hpp"

#include <algorithm>
#include <utility>

namespace obs::vmix {
namespace {

bool IsValidContainer(IsoContainer c) noexcept
{
	return c == IsoContainer::Mp4 || c == IsoContainer::Mkv || c == IsoContainer::Mov;
}

} // namespace

MultiCorderController::MultiCorderController(IsoRecorderBackend backend) : backend_(std::move(backend)) {}

IsoChannelConfig *MultiCorderController::FindMutable(std::string_view sourceUuid)
{
	for (IsoChannelConfig &ch : channels_) {
		if (ch.sourceUuid == sourceUuid) {
			return &ch;
		}
	}
	return nullptr;
}

bool MultiCorderController::ConfigureChannel(std::string_view sourceUuid, std::string_view outputDir,
					     AudioBus audioBus, IsoContainer container, bool enabled)
{
	if (sourceUuid.empty() || outputDir.empty() || !AudioBusMatrix::IsValidBus(audioBus) ||
	    !IsValidContainer(container)) {
		return false;
	}

	if (IsoChannelConfig *existing = FindMutable(sourceUuid)) {
		if (existing->recording) {
			return false;
		}
		existing->outputDir.assign(outputDir);
		existing->audioBus = audioBus;
		existing->container = container;
		existing->enabled = enabled;
		return true;
	}

	channels_.push_back(IsoChannelConfig{
		std::string(sourceUuid),
		std::string(outputDir),
		audioBus,
		container,
		enabled,
		false,
	});
	return true;
}

bool MultiCorderController::RemoveChannel(std::string_view sourceUuid)
{
	const auto it = std::find_if(channels_.begin(), channels_.end(),
				     [sourceUuid](const IsoChannelConfig &ch) { return ch.sourceUuid == sourceUuid; });
	if (it == channels_.end()) {
		return false;
	}
	if (it->recording && backend_.stop) {
		backend_.stop(it->sourceUuid);
	}
	channels_.erase(it);
	return true;
}

bool MultiCorderController::SetChannelEnabled(std::string_view sourceUuid, bool enabled)
{
	IsoChannelConfig *ch = FindMutable(sourceUuid);
	if (!ch || ch->recording) {
		return false;
	}
	ch->enabled = enabled;
	return true;
}

bool MultiCorderController::SetChannelAudioBus(std::string_view sourceUuid, AudioBus audioBus)
{
	if (!AudioBusMatrix::IsValidBus(audioBus)) {
		return false;
	}
	IsoChannelConfig *ch = FindMutable(sourceUuid);
	if (!ch || ch->recording) {
		return false;
	}
	ch->audioBus = audioBus;
	return true;
}

size_t MultiCorderController::StartAll()
{
	if (!backend_.start) {
		return 0;
	}
	size_t started = 0;
	for (IsoChannelConfig &ch : channels_) {
		if (!ch.enabled || ch.recording) {
			continue;
		}
		if (backend_.start(ch)) {
			ch.recording = true;
			++started;
		}
	}
	return started;
}

size_t MultiCorderController::StopAll()
{
	size_t stopped = 0;
	for (IsoChannelConfig &ch : channels_) {
		if (!ch.recording) {
			continue;
		}
		if (backend_.stop) {
			backend_.stop(ch.sourceUuid);
		}
		ch.recording = false;
		++stopped;
	}
	return stopped;
}

std::optional<IsoChannelConfig> MultiCorderController::GetChannel(std::string_view sourceUuid) const
{
	for (const IsoChannelConfig &ch : channels_) {
		if (ch.sourceUuid == sourceUuid) {
			return ch;
		}
	}
	return std::nullopt;
}

size_t MultiCorderController::ActiveCount() const noexcept
{
	size_t count = 0;
	for (const IsoChannelConfig &ch : channels_) {
		if (ch.recording) {
			++count;
		}
	}
	return count;
}

} // namespace obs::vmix
