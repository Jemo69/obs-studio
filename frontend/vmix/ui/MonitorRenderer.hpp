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

#include "SwitcherTypes.hpp"

#include <QRectF>
#include <QWidget>

#include <array>
#include <cstdint>
#include <vector>

namespace obs::vmix::ui {

struct RenderContextState {
	uint64_t frameTick = 0;
	double replaySpeed = 1.0;
	bool replayRecording = false;
	bool replayQuadView = false;
	uint8_t replayAngle = 1;
	bool ftbActive = false;
	float transitionAlpha = 0.0f; // 0 = program only, 1 = preview fully blended
	std::vector<const VmixInputItem *> activeOverlays{};
};

void PaintInputFrame(QPainter &painter, const QRectF &rect, const VmixInputItem &item, const RenderContextState &ctx,
		     bool asOverlay, bool compact);

class MonitorWidget : public QWidget {
	Q_OBJECT
public:
	enum class Role : uint8_t {
		Preview = 1,
		Program = 2,
	};

	explicit MonitorWidget(Role role, QWidget *parent = nullptr);

	void SetPrimaryInput(const VmixInputItem *item);
	void SetBlendInput(const VmixInputItem *item);
	void SetRenderState(const RenderContextState &state);
	void SetAudioLevel(float level);
	void SetSafeAreasVisible(bool visible);
	void SetOverlayBadges(const std::array<bool, 8> &badges);

protected:
	void paintEvent(QPaintEvent *event) override;
	QSize minimumSizeHint() const override { return QSize(320, 200); }

private:
	Role role_;
	const VmixInputItem *primary_ = nullptr;
	const VmixInputItem *blend_ = nullptr;
	RenderContextState state_{};
	float audioLevel_ = 0.0f;
	bool safeAreas_ = false;
	std::array<bool, 8> overlayBadges_{};
};

} // namespace obs::vmix::ui
