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

#include <QColor>
#include <QString>

#include <cstdint>

namespace obs::vmix::ui {

enum class InputKind : uint8_t {
	Camera = 1,
	LowerThird = 2,
	Scoreboard = 3,
	Replay = 4,
	Media = 5,
	VirtualSet = 6,
	LogoBug = 7,
	ColorBars = 8,
	Ticker = 9,
	CallIn = 10,
};

enum class InputCategory : uint8_t {
	All = 1,
	Cameras = 2,
	Titles = 3,
	Media = 4,
	Replay = 5,
	Audio = 6,
};

struct VmixInputItem {
	uint32_t number = 0;
	QString uuid;
	QString title;
	InputKind kind = InputKind::Camera;
	InputCategory category = InputCategory::Cameras;
	QColor accent = QColor("#2b6cb0");
	bool muted = false;
	bool solo = false;
	bool loop = false;
	bool isoRecord = false;
	uint8_t volume = 85;
	// Dynamic text properties updated live by DataSourceBinder.
	QString primaryText;
	QString secondaryText;
	QString extraText;
	QString goAction = "Cut";
};

inline QString InputKindLabel(InputKind kind)
{
	switch (kind) {
	case InputKind::Camera:
		return "Camera";
	case InputKind::LowerThird:
		return "Title";
	case InputKind::Scoreboard:
		return "Score";
	case InputKind::Replay:
		return "Replay";
	case InputKind::Media:
		return "Video";
	case InputKind::VirtualSet:
		return "VSet";
	case InputKind::LogoBug:
		return "Image";
	case InputKind::ColorBars:
		return "Bars";
	case InputKind::Ticker:
		return "Ticker";
	case InputKind::CallIn:
		return "Call";
	}
	return "Input";
}

} // namespace obs::vmix::ui
