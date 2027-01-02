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

#include "AudioBusMatrix.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace obs::vmix {

enum class IsoContainer : uint8_t {
	Mp4 = 1,
	Mkv = 2,
	Mov = 3,
};

struct IsoChannelConfig {
	std::string sourceUuid;
	std::string outputDir;
	AudioBus audioBus = AudioBus::Master;
	IsoContainer container = IsoContainer::Mp4;
	bool enabled = true;
	bool recording = false;
};

struct IsoRecorderBackend {
	std::function<bool(const IsoChannelConfig &config)> start;
	std::function<void(std::string_view sourceUuid)> stop;
};

class MultiCorderController {
public:
	explicit MultiCorderController(IsoRecorderBackend backend);

	bool ConfigureChannel(std::string_view sourceUuid, std::string_view outputDir,
			      AudioBus audioBus = AudioBus::Master, IsoContainer container = IsoContainer::Mp4,
			      bool enabled = true);
	bool RemoveChannel(std::string_view sourceUuid);
	bool SetChannelEnabled(std::string_view sourceUuid, bool enabled);
	bool SetChannelAudioBus(std::string_view sourceUuid, AudioBus audioBus);

	size_t StartAll();
	size_t StopAll();

	std::optional<IsoChannelConfig> GetChannel(std::string_view sourceUuid) const;
	const std::vector<IsoChannelConfig> &Channels() const noexcept { return channels_; }
	size_t ActiveCount() const noexcept;

private:
	IsoChannelConfig *FindMutable(std::string_view sourceUuid);

	IsoRecorderBackend backend_;
	std::vector<IsoChannelConfig> channels_{};
};

} // namespace obs::vmix
