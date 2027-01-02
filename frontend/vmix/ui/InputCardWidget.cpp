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

#include "InputCardWidget.hpp"

#include "SwitcherTheme.hpp"

#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QVBoxLayout>

namespace obs::vmix::ui {

ThumbnailWidget::ThumbnailWidget(QWidget *parent) : QWidget(parent)
{
	setFixedHeight(72);
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	setCursor(Qt::PointingHandCursor);
}

void ThumbnailWidget::SetData(const VmixInputItem *item, const RenderContextState *ctx)
{
	item_ = item;
	ctx_ = ctx;
	update();
}

void ThumbnailWidget::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.fillRect(rect(), QColor("#101010"));
	if (item_ && ctx_) {
		PaintInputFrame(p, rect(), *item_, *ctx_, false, true);
	}
}

void ThumbnailWidget::mousePressEvent(QMouseEvent *event)
{
	if (event->button() == Qt::LeftButton) {
		emit clicked();
	}
	QWidget::mousePressEvent(event);
}

void ThumbnailWidget::mouseDoubleClickEvent(QMouseEvent *event)
{
	if (event->button() == Qt::LeftButton) {
		emit doubleClicked();
	}
	QWidget::mouseDoubleClickEvent(event);
}

InputCardWidget::InputCardWidget(const VmixInputItem &item, QWidget *parent)
	: QFrame(parent),
	  uuid_(item.uuid),
	  cachedItem_(item)
{
	setFixedWidth(226);
	setFrameShape(QFrame::NoFrame);
	setObjectName("InputCard");

	auto *root = new QVBoxLayout(this);
	root->setContentsMargins(2, 2, 2, 2);
	root->setSpacing(1);

	// Header bar (colors dynamically by tally: green=program, orange=preview, dark=idle).
	header_ = new QWidget(this);
	header_->setFixedHeight(20);
	auto *headerLayout = new QHBoxLayout(header_);
	headerLayout->setContentsMargins(5, 0, 2, 0);
	headerLayout->setSpacing(2);

	titleLabel_ = new QLabel(this);
	titleLabel_->setStyleSheet("color: #f4f4f4; font-weight: 700; font-size: 10px;");
	headerLayout->addWidget(titleLabel_, 1);

	auto *closeBtn = new QPushButton("×", header_);
	closeBtn->setFixedSize(16, 16);
	closeBtn->setToolTip("Close input");
	closeBtn->setStyleSheet("QPushButton { background: transparent; border: none; color: #ddd; font-weight: 700; "
				"padding: 0px; } QPushButton:hover { background: #b91c1c; color: #fff; }");
	connect(closeBtn, &QPushButton::clicked, this, [this]() { emit removeRequested(uuid_); });
	headerLayout->addWidget(closeBtn);
	root->addWidget(header_);

	// Live 16:9 thumbnail.
	thumbnail_ = new ThumbnailWidget(this);
	connect(thumbnail_, &ThumbnailWidget::clicked, this, [this]() { emit previewRequested(uuid_); });
	connect(thumbnail_, &ThumbnailWidget::doubleClicked, this, [this]() { emit cutRequested(uuid_); });
	root->addWidget(thumbnail_);

	// Action row 1: GO button + Audio toggle + Kind tag.
	auto *row1 = new QHBoxLayout();
	row1->setContentsMargins(1, 2, 1, 1);
	row1->setSpacing(2);

	goBtn_ = new QPushButton("GO", this);
	goBtn_->setFixedHeight(20);
	goBtn_->setToolTip(QString("GO button (%1)").arg(item.goAction));
	goBtn_->setStyleSheet("QPushButton { background: #333333; border: 1px solid #525252; font-weight: 700; "
			      "font-size: 10px; padding: 1px 6px; } QPushButton:hover { background: #e07b18; "
			      "border-color: #fbbf24; color: #111; }");
	connect(goBtn_, &QPushButton::clicked, this, [this]() { emit goClicked(uuid_); });
	row1->addWidget(goBtn_);

	muteBtn_ = new QPushButton("Audio", this);
	muteBtn_->setObjectName("MuteBtn");
	muteBtn_->setCheckable(true);
	muteBtn_->setFixedHeight(20);
	connect(muteBtn_, &QPushButton::clicked, this, [this]() { emit muteToggled(uuid_); });
	row1->addWidget(muteBtn_);

	auto *kindLabel = new QLabel(InputKindLabel(item.kind), this);
	kindLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
	kindLabel->setStyleSheet("color: #9e9e9e; font-size: 9px; font-weight: 600; padding-right: 2px;");
	row1->addWidget(kindLabel, 1);
	root->addLayout(row1);

	// Action row 2: Overlay buttons 1..8 (vMix 29 global overlay channels).
	auto *ovRow = new QHBoxLayout();
	ovRow->setContentsMargins(1, 1, 1, 2);
	ovRow->setSpacing(2);
	for (uint8_t i = 0; i < 8; ++i) {
		auto *btn = new QPushButton(QString::number(i + 1), this);
		btn->setObjectName("OverlayChip");
		btn->setCheckable(true);
		btn->setToolTip(QString("Toggle Overlay %1").arg(i + 1));
		btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
		connect(btn, &QPushButton::clicked, this, [this, slot = static_cast<uint8_t>(i + 1)]() {
			emit overlayToggled(uuid_, slot);
		});
		overlayBtns_[i] = btn;
		ovRow->addWidget(btn);
	}
	root->addLayout(ovRow);
}

void InputCardWidget::SyncFromItem(const VmixInputItem &item, bool isPreview, bool isProgram,
				   const std::array<bool, 8> &overlayActive, const RenderContextState &ctx)
{
	cachedItem_ = item;
	cachedCtx_ = ctx;

	const QString titleText = QString("%1  %2").arg(item.number).arg(item.title);
	if (!hasSynced_ || titleText != lastTitle_) {
		titleLabel_->setText(titleText);
		lastTitle_ = titleText;
	}

	if (!hasSynced_ || isPreview != lastPreview_ || isProgram != lastProgram_) {
		const char *headerHex = isProgram ? theme::kProgramGreen
						  : (isPreview ? theme::kPreviewOrange : "#303030");
		const char *borderHex = isProgram ? theme::kProgramGreen
						  : (isPreview ? theme::kPreviewOrange : "#3d3d3d");

		header_->setStyleSheet(QString("background-color: %1;").arg(headerHex));
		setStyleSheet(QString("QFrame#InputCard { background-color: #252525; border: 2px solid %1; }").arg(borderHex));
		lastPreview_ = isPreview;
		lastProgram_ = isProgram;
	}

	if (!hasSynced_ || item.muted != lastMuted_) {
		muteBtn_->setChecked(item.muted);
		muteBtn_->setText(item.muted ? "Muted" : "Audio");
		lastMuted_ = item.muted;
	}

	for (size_t i = 0; i < 8; ++i) {
		if (overlayBtns_[i]->isChecked() != overlayActive[i]) {
			overlayBtns_[i]->setChecked(overlayActive[i]);
		}
	}

	hasSynced_ = true;
	thumbnail_->SetData(&cachedItem_, &cachedCtx_);
}

} // namespace obs::vmix::ui
