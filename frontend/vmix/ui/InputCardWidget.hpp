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

#include "MonitorRenderer.hpp"
#include "SwitcherTypes.hpp"

#include <QFrame>
#include <QLabel>
#include <QPushButton>

#include <array>
#include <cstdint>

namespace obs::vmix::ui {

class ThumbnailWidget : public QWidget {
	Q_OBJECT
public:
	explicit ThumbnailWidget(QWidget *parent = nullptr);
	void SetData(const VmixInputItem *item, const RenderContextState *ctx);

protected:
	void paintEvent(QPaintEvent *event) override;
	void mousePressEvent(QMouseEvent *event) override;
	void mouseDoubleClickEvent(QMouseEvent *event) override;

signals:
	void clicked();
	void doubleClicked();

private:
	const VmixInputItem *item_ = nullptr;
	const RenderContextState *ctx_ = nullptr;
};

class InputCardWidget : public QFrame {
	Q_OBJECT
public:
	explicit InputCardWidget(const VmixInputItem &item, QWidget *parent = nullptr);

	void SyncFromItem(const VmixInputItem &item, bool isPreview, bool isProgram,
			  const std::array<bool, 8> &overlayActive, const RenderContextState &ctx);
	const QString &Uuid() const noexcept { return uuid_; }

signals:
	void previewRequested(const QString &uuid);
	void cutRequested(const QString &uuid);
	void overlayToggled(const QString &uuid, uint8_t slot);
	void goClicked(const QString &uuid);
	void muteToggled(const QString &uuid);
	void removeRequested(const QString &uuid);

private:
	QString uuid_;
	QWidget *header_ = nullptr;
	QLabel *titleLabel_ = nullptr;
	ThumbnailWidget *thumbnail_ = nullptr;
	QPushButton *muteBtn_ = nullptr;
	QPushButton *goBtn_ = nullptr;
	std::array<QPushButton *, 8> overlayBtns_{};
	bool hasSynced_ = false;
	bool lastPreview_ = false;
	bool lastProgram_ = false;
	bool lastMuted_ = false;
	QString lastTitle_;
	VmixInputItem cachedItem_{};
	RenderContextState cachedCtx_{};
};

} // namespace obs::vmix::ui
