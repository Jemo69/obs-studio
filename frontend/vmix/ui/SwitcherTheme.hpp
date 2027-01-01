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

#include <QString>

namespace obs::vmix::ui::theme {

inline constexpr const char *kBgWindow = "#181818";
inline constexpr const char *kBgPanel = "#202020";
inline constexpr const char *kBgCard = "#292929";
inline constexpr const char *kBgControl = "#333333";
inline constexpr const char *kBgControlHover = "#424242";
inline constexpr const char *kBorder = "#3f3f3f";
inline constexpr const char *kText = "#e6e6e6";
inline constexpr const char *kTextMuted = "#9e9e9e";
inline constexpr const char *kPreviewOrange = "#e07b18";
inline constexpr const char *kPreviewOrangeDark = "#9f5208";
inline constexpr const char *kProgramGreen = "#27963c";
inline constexpr const char *kProgramGreenDark = "#196628";
inline constexpr const char *kLiveRed = "#c92a2a";
inline constexpr const char *kOverlayAmber = "#d99b1e";
inline constexpr const char *kStreamBlue = "#2470b8";

inline QString BuildStylesheet()
{
	return QStringLiteral(R"(
QMainWindow, QDialog {
	background-color: #181818;
	color: #e6e6e6;
	font-family: "Segoe UI", "Noto Sans", "DejaVu Sans", sans-serif;
	font-size: 11px;
}
QWidget {
	color: #e6e6e6;
	background-color: transparent;
}
QFrame#TopBar {
	background-color: #141414;
	border-bottom: 1px solid #303030;
}
QFrame#TransitionColumn {
	background-color: #202020;
	border: 1px solid #363636;
}
QFrame#BottomBar {
	background-color: #141414;
	border-top: 1px solid #383838;
}
QFrame#SidePanel {
	background-color: #1d1d1d;
	border-left: 1px solid #383838;
}
QScrollArea, QScrollArea > QWidget > QWidget {
	background-color: #1a1a1a;
	border: none;
}
QScrollBar:vertical {
	background: #1a1a1a;
	width: 10px;
	margin: 0px;
}
QScrollBar::handle:vertical {
	background: #444444;
	min-height: 24px;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
	height: 0px;
}
QPushButton {
	background-color: #303030;
	border: 1px solid #454545;
	color: #e8e8e8;
	padding: 3px 6px;
	font-size: 11px;
}
QPushButton:hover {
	background-color: #3e3e3e;
	border-color: #5a5a5a;
}
QPushButton:pressed {
	background-color: #242424;
}
QPushButton#TransitionBtn {
	background-color: #2f2f2f;
	border: 1px solid #4a4a4a;
	font-weight: 600;
	font-size: 11px;
	padding: 4px 2px;
}
QPushButton#CutBtn {
	background-color: #3a3a3a;
	border: 1px solid #666666;
	font-weight: 700;
	font-size: 12px;
	padding: 6px 2px;
}
QPushButton#FtbBtn {
	background-color: #2d2d2d;
	border: 1px solid #555555;
	font-weight: 700;
}
QPushButton#FtbBtn:checked {
	background-color: #c92a2a;
	border: 1px solid #ff6b6b;
	color: #ffffff;
}
QPushButton#FooterBtn {
	background-color: #2b2b2b;
	border: 1px solid #454545;
	padding: 5px 10px;
	font-weight: 600;
}
QPushButton#FooterLiveBtn:checked {
	background-color: #c92a2a;
	border-color: #ff6b6b;
	color: #ffffff;
}
QPushButton#FooterStreamBtn:checked {
	background-color: #d97706;
	border-color: #fbbf24;
	color: #111111;
}
QPushButton#FooterIsoBtn:checked {
	background-color: #27963c;
	border-color: #51cf66;
	color: #ffffff;
}
QPushButton#StingerBtn {
	background-color: #262e3d;
	border: 1px solid #3c4f6e;
	font-weight: 700;
	font-size: 10px;
	padding: 3px 0px;
}
QPushButton#StingerBtn:hover {
	background-color: #344460;
}
QSplitter::handle {
	background-color: #2b2b2b;
}
QSplitter::handle:vertical {
	height: 3px;
}
QPushButton#OverlayChip {
	background-color: #2a2a2a;
	border: 1px solid #444444;
	font-size: 10px;
	font-weight: 700;
	padding: 0px;
	min-width: 16px;
	min-height: 17px;
	max-height: 17px;
}
QPushButton#OverlayChip:checked {
	background-color: #27963c;
	border-color: #69db7c;
	color: #ffffff;
}
QPushButton#BusBtn {
	background-color: #282828;
	border: 1px solid #444444;
	font-size: 10px;
	font-weight: 700;
	padding: 1px 0px;
	min-height: 16px;
}
QPushButton#BusBtn:checked {
	background-color: #2563eb;
	border-color: #60a5fa;
	color: #ffffff;
}
QPushButton#BusBtnMaster:checked {
	background-color: #27963c;
	border-color: #51cf66;
	color: #ffffff;
}
QPushButton#MuteBtn {
	background-color: #2f2f2f;
	border: 1px solid #484848;
	font-size: 10px;
	font-weight: 600;
	padding: 1px 4px;
}
QPushButton#MuteBtn:checked {
	background-color: #b91c1c;
	border-color: #f87171;
	color: #ffffff;
}
QTabWidget::pane {
	border: 1px solid #383838;
	background-color: #1f1f1f;
	top: -1px;
}
QTabBar::tab {
	background-color: #262626;
	border: 1px solid #3a3a3a;
	padding: 5px 8px;
	font-size: 11px;
	font-weight: 600;
	color: #bcbcbc;
}
QTabBar::tab:selected {
	background-color: #363636;
	color: #ffffff;
	border-bottom-color: #e07b18;
}
QSlider#TBar::groove:vertical {
	background: #0f0f0f;
	border: 1px solid #4a4a4a;
	width: 12px;
	border-radius: 2px;
}
QSlider#TBar::handle:vertical {
	background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #a3a3a3, stop:0.45 #525252, stop:0.5 #e5e5e5, stop:0.55 #404040, stop:1 #262626);
	border: 1px solid #c4c4c4;
	height: 18px;
	margin: 0px -18px;
	border-radius: 2px;
}
QSlider#Fader::groove:vertical {
	background: #121212;
	border: 1px solid #3d3d3d;
	width: 6px;
}
QSlider#Fader::handle:vertical {
	background: #6c6c6c;
	border: 1px solid #b0b0b0;
	height: 12px;
	margin: 0px -8px;
}
QSlider#SpeedSlider::groove:horizontal {
	background: #121212;
	border: 1px solid #3d3d3d;
	height: 6px;
}
QSlider#SpeedSlider::handle:horizontal {
	background: #e07b18;
	border: 1px solid #fbbf24;
	width: 12px;
	margin: -4px 0px;
}
QLineEdit, QPlainTextEdit, QComboBox, QSpinBox, QTableWidget, QListWidget {
	background-color: #141414;
	border: 1px solid #3c3c3c;
	color: #e6e6e6;
	selection-background-color: #2563eb;
}
QHeaderView::section {
	background-color: #2b2b2b;
	border: 1px solid #3c3c3c;
	padding: 2px 4px;
	font-size: 10px;
	font-weight: 600;
}
QLabel#SectionLabel {
	color: #a8a8a8;
	font-size: 10px;
	font-weight: 700;
}
)");
}

} // namespace obs::vmix::ui::theme
