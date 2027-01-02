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

#include "MonitorRenderer.hpp"

#include "SwitcherTheme.hpp"

#include <QFont>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>

#include <algorithm>
#include <cmath>

namespace obs::vmix::ui {
namespace {

QString FormatTimecode(uint64_t tick)
{
	const uint64_t frames = tick % 30;
	const uint64_t totalSec = tick / 30;
	const uint64_t sec = totalSec % 60;
	const uint64_t min = (totalSec / 60) % 60;
	const uint64_t hr = (totalSec / 3600) % 24;
	return QString("%1:%2:%3:%4")
		.arg(hr, 2, 10, QChar('0'))
		.arg(min, 2, 10, QChar('0'))
		.arg(sec, 2, 10, QChar('0'))
		.arg(frames, 2, 10, QChar('0'));
}

void DrawCameraScene(QPainter &p, const QRectF &r, const VmixInputItem &item, uint64_t tick, bool compact)
{
	QLinearGradient bg(r.topLeft(), r.bottomRight());
	bg.setColorAt(0.0, item.accent.darker(260));
	bg.setColorAt(0.55, QColor("#18202c"));
	bg.setColorAt(1.0, QColor("#0d1117"));
	p.fillRect(r, bg);

	// Subtle studio cyclorama light glow.
	const qreal sway = std::sin(static_cast<double>(tick) * 0.04 + item.number) * r.width() * 0.04;
	QRadialGradient glow(QPointF(r.center().x() + sway, r.top() + r.height() * 0.42), r.width() * 0.52);
	glow.setColorAt(0.0, QColor(item.accent.red(), item.accent.green(), item.accent.blue(), 110));
	glow.setColorAt(1.0, Qt::transparent);
	p.fillRect(r, glow);

	// Subtle floor grid perspective lines.
	p.setPen(QPen(QColor(255, 255, 255, 18), 1));
	const qreal horizon = r.top() + r.height() * 0.72;
	p.drawLine(QPointF(r.left(), horizon), QPointF(r.right(), horizon));
	for (int i = -3; i <= 3; ++i) {
		const qreal bx = r.center().x() + i * r.width() * 0.22;
		const qreal tx = r.center().x() + i * r.width() * 0.07;
		p.drawLine(QPointF(tx, horizon), QPointF(bx, r.bottom()));
	}

	// Studio backdrop LED panels.
	for (int i = 0; i < 3; ++i) {
		const qreal pw = r.width() * 0.19;
		const qreal ph = r.height() * 0.34;
		const qreal px = r.left() + r.width() * (0.14 + i * 0.265);
		const qreal py = r.top() + r.height() * 0.18;
		p.fillRect(QRectF(px, py, pw, ph), QColor(20, 30, 48, 170));
		p.setPen(QPen(item.accent.lighter(130), compact ? 0.7 : 1.2));
		p.drawRect(QRectF(px, py, pw, ph));
	}

	// Presenter silhouette centered with gentle breathing motion.
	const qreal bob = std::sin(static_cast<double>(tick) * 0.07 + item.number) * r.height() * 0.008;
	const qreal cx = r.center().x() + (item.number % 2 == 0 ? -r.width() * 0.03 : r.width() * 0.02);
	const qreal headR = r.height() * 0.11;
	const qreal headY = r.top() + r.height() * 0.43 + bob;
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(22, 26, 33));
	p.drawEllipse(QPointF(cx, headY), headR * 0.85, headR);

	QPainterPath torso;
	torso.moveTo(cx - r.width() * 0.17, r.bottom());
	torso.quadTo(cx - r.width() * 0.15, headY + headR * 1.15, cx - headR * 0.55, headY + headR * 1.1);
	torso.lineTo(cx + headR * 0.55, headY + headR * 1.1);
	torso.quadTo(cx + r.width() * 0.15, headY + headR * 1.15, cx + r.width() * 0.17, r.bottom());
	torso.closeSubpath();
	p.drawPath(torso);

	// Rim light highlight.
	p.setPen(QPen(item.accent.lighter(165), compact ? 0.8 : 1.5));
	p.setBrush(Qt::NoBrush);
	p.drawArc(QRectF(cx - headR * 0.85, headY - headR, headR * 1.7, headR * 2.0), 30 * 16, 120 * 16);

	// Subtle camera badge in bottom-left only (never collides with top-left scoreboard or top-right bug).
	if (!compact) {
		p.setPen(QColor(235, 240, 248, 170));
		QFont f = p.font();
		f.setPixelSize(std::max(9, static_cast<int>(r.height() * 0.042)));
		f.setBold(true);
		p.setFont(f);
		p.drawText(r.adjusted(10, 8, -10, -8), Qt::AlignBottom | Qt::AlignLeft,
			   QString("CAM %1").arg(item.number));
	}
}

void DrawVirtualSet(QPainter &p, const QRectF &r, const VmixInputItem &item, uint64_t tick, bool compact)
{
	(void)tick;
	(void)item;
	(void)compact;
	QLinearGradient bg(r.topLeft(), QPointF(r.center().x(), r.bottom()));
	bg.setColorAt(0.0, QColor("#12233d"));
	bg.setColorAt(1.0, QColor("#0c111a"));
	p.fillRect(r, bg);

	// Two embedded virtual monitors on the set wall.
	const QRectF leftScr(r.left() + r.width() * 0.08, r.top() + r.height() * 0.14, r.width() * 0.28,
			     r.height() * 0.34);
	const QRectF rightScr(r.right() - r.width() * 0.36, r.top() + r.height() * 0.14, r.width() * 0.28,
			      r.height() * 0.34);
	for (const QRectF &scr : {leftScr, rightScr}) {
		p.fillRect(scr, QColor("#0c3b66"));
		p.setPen(QPen(QColor("#38bdf8"), compact ? 0.8 : 1.5));
		p.drawRect(scr);
		p.fillRect(scr.adjusted(3, scr.height() * 0.72, -3, -3), QColor(56, 189, 248, 80));
	}

	// Curved anchor desk.
	const QRectF desk(r.left() + r.width() * 0.12, r.top() + r.height() * 0.62, r.width() * 0.76,
			  r.height() * 0.26);
	QLinearGradient deskGrad(desk.topLeft(), desk.bottomLeft());
	deskGrad.setColorAt(0.0, QColor("#e2e8f0"));
	deskGrad.setColorAt(0.18, QColor("#1e293b"));
	deskGrad.setColorAt(1.0, QColor("#0f172a"));
	p.fillRect(desk, deskGrad);
	p.setPen(QPen(QColor("#e07b18"), compact ? 1.0 : 2.2));
	p.drawLine(QPointF(desk.left(), desk.top() + desk.height() * 0.22),
		   QPointF(desk.right(), desk.top() + desk.height() * 0.22));

	// Desk/monitor geometry identifies the virtual set; omit corner text so overlays never collide.
}

void DrawLowerThird(QPainter &p, const QRectF &r, const VmixInputItem &item, bool asOverlay, bool compact)
{
	if (!asOverlay) {
		// Checkerboard transparency backdrop for standalone preview card.
		p.fillRect(r, QColor("#1d1d1d"));
		const int step = compact ? 8 : 16;
		p.setPen(Qt::NoPen);
		for (int y = static_cast<int>(r.top()); y < static_cast<int>(r.bottom()); y += step) {
			for (int x = static_cast<int>(r.left()); x < static_cast<int>(r.right()); x += step) {
				if (((x / step) + (y / step)) % 2 == 0) {
					p.fillRect(QRectF(x, y, step, step), QColor("#2a2a2a"));
				}
			}
		}
	}

	const qreal barX = r.left() + r.width() * 0.05;
	const qreal barW = r.width() * 0.62;
	const qreal barH = r.height() * 0.16;
	const qreal barY = r.bottom() - r.height() * 0.27;

	QLinearGradient plate(barX, barY, barX + barW, barY);
	plate.setColorAt(0.0, QColor(18, 24, 34, 235));
	plate.setColorAt(1.0, QColor(18, 24, 34, 195));
	p.fillRect(QRectF(barX, barY, barW, barH), plate);
	p.fillRect(QRectF(barX, barY, std::max(3.0, r.width() * 0.01), barH), QColor("#e07b18"));
	p.fillRect(QRectF(barX, barY + barH * 0.60, barW, barH * 0.40), QColor(224, 123, 24, 225));

	const QString name = item.primaryText.isEmpty() ? QStringLiteral("Host Name") : item.primaryText;
	const QString role = item.secondaryText.isEmpty() ? QStringLiteral("Live Broadcast") : item.secondaryText;

	QFont f = p.font();
	f.setBold(true);
	f.setPixelSize(std::max(7, static_cast<int>(barH * 0.40)));
	p.setFont(f);
	p.setPen(Qt::white);
	p.drawText(QRectF(barX + r.width() * 0.025, barY, barW - r.width() * 0.03, barH * 0.60),
		   Qt::AlignVCenter | Qt::AlignLeft, name);

	f.setBold(true);
	f.setPixelSize(std::max(6, static_cast<int>(barH * 0.26)));
	p.setFont(f);
	p.setPen(QColor("#111111"));
	p.drawText(QRectF(barX + r.width() * 0.025, barY + barH * 0.60, barW - r.width() * 0.03, barH * 0.40),
		   Qt::AlignVCenter | Qt::AlignLeft, role.toUpper());
}

void DrawScoreboard(QPainter &p, const QRectF &r, const VmixInputItem &item, bool asOverlay, bool compact)
{
	if (!asOverlay) {
		p.fillRect(r, QColor("#181f26"));
	}

	const qreal sx = r.left() + r.width() * 0.04;
	const qreal sy = r.top() + r.height() * 0.06;
	const qreal sw = r.width() * (compact ? 0.80 : 0.56);
	const qreal sh = r.height() * (compact ? 0.17 : 0.10);

	p.fillRect(QRectF(sx, sy, sw, sh), QColor(14, 18, 24, 238));
	p.fillRect(QRectF(sx, sy, sw * 0.37, sh), QColor("#1d4ed8"));
	p.fillRect(QRectF(sx + sw * 0.37, sy, sw * 0.37, sh), QColor("#b91c1c"));
	p.fillRect(QRectF(sx + sw * 0.74, sy, sw * 0.26, sh), QColor("#0f172a"));
	p.setPen(QPen(QColor("#475569"), 1));
	p.drawRect(QRectF(sx, sy, sw, sh));

	QFont f = p.font();
	f.setBold(true);
	f.setPixelSize(std::max(6, static_cast<int>(sh * 0.44)));
	p.setFont(f);
	p.setPen(Qt::white);

	const QString home = item.primaryText.isEmpty() ? QStringLiteral("MOR 24") : item.primaryText;
	const QString away = item.secondaryText.isEmpty() ? QStringLiteral("HOW 21") : item.secondaryText;
	const QString clock = item.extraText.isEmpty() ? QStringLiteral("Q4") : item.extraText;

	p.drawText(QRectF(sx, sy, sw * 0.37, sh), Qt::AlignCenter, home);
	p.drawText(QRectF(sx + sw * 0.37, sy, sw * 0.37, sh), Qt::AlignCenter, away);
	p.setPen(QColor("#fbbf24"));
	p.drawText(QRectF(sx + sw * 0.74, sy, sw * 0.26, sh), Qt::AlignCenter, clock);
}

void DrawLogoBug(QPainter &p, const QRectF &r, const VmixInputItem &item, bool asOverlay, bool compact)
{
	if (!asOverlay) {
		p.fillRect(r, QColor("#1b1b1b"));
	}

	const qreal bw = r.width() * (compact ? 0.24 : 0.14);
	const qreal bh = r.height() * (compact ? 0.15 : 0.085);
	const qreal bx = r.right() - bw - r.width() * 0.04;
	const qreal by = r.top() + r.height() * 0.06;

	p.fillRect(QRectF(bx, by, bw, bh), QColor(201, 42, 42, 230));
	p.fillRect(QRectF(bx + bw * 0.42, by, bw * 0.58, bh), QColor(15, 23, 42, 230));
	QFont f = p.font();
	f.setBold(true);
	f.setPixelSize(std::max(6, static_cast<int>(bh * 0.52)));
	p.setFont(f);
	p.setPen(Qt::white);
	p.drawText(QRectF(bx, by, bw * 0.42, bh), Qt::AlignCenter, "LIVE");
	p.drawText(QRectF(bx + bw * 0.42, by, bw * 0.58, bh), Qt::AlignCenter,
		   item.primaryText.isEmpty() ? QStringLiteral("OBS") : item.primaryText);
}

void DrawTicker(QPainter &p, const QRectF &r, const VmixInputItem &item, uint64_t tick, bool asOverlay, bool compact)
{
	if (!asOverlay) {
		p.fillRect(r, QColor("#181818"));
	}

	const qreal th = r.height() * (compact ? 0.15 : 0.08);
	const qreal ty = r.bottom() - th;
	p.fillRect(QRectF(r.left(), ty, r.width(), th), QColor(12, 16, 23, 235));
	p.fillRect(QRectF(r.left(), ty, r.width() * 0.14, th), QColor("#c92a2a"));

	QFont f = p.font();
	f.setBold(true);
	f.setPixelSize(std::max(6, static_cast<int>(th * 0.52)));
	p.setFont(f);
	p.setPen(Qt::white);
	p.drawText(QRectF(r.left(), ty, r.width() * 0.14, th), Qt::AlignCenter, "NEWS");

	const QString msg = item.primaryText.isEmpty()
				    ? QStringLiteral("OBS Studio vMix Switcher Live  •  8 Overlays  •  8 Audio Buses  •  HTTP API :8088")
				    : item.primaryText;
	p.save();
	p.setClipRect(QRectF(r.left() + r.width() * 0.15, ty, r.width() * 0.85, th));
	const qreal offset = std::fmod(static_cast<double>(tick) * (compact ? 1.2 : 2.2), r.width() + 260.0);
	p.drawText(QPointF(r.right() - offset, ty + th * 0.68), msg);
	p.restore();
}

void DrawReplayScene(QPainter &p, const QRectF &r, const RenderContextState &ctx, bool compact)
{
	p.fillRect(r, QColor("#0d0f12"));
	const qreal gap = 2.0;

	if (ctx.replayQuadView) {
		const qreal hw = (r.width() - gap) * 0.5;
		const qreal hh = (r.height() - gap) * 0.5;
		const QColor tints[4] = {QColor("#1d4ed8"), QColor("#047857"), QColor("#7c2d12"), QColor("#4338ca")};
		for (int i = 0; i < 4; ++i) {
			const int col = i % 2;
			const int row = i / 2;
			const QRectF cell(r.left() + col * (hw + gap), r.top() + row * (hh + gap), hw, hh);
			VmixInputItem fake;
			fake.number = static_cast<uint32_t>(i + 1);
			fake.accent = tints[i];
			DrawCameraScene(p, cell, fake, ctx.frameTick + static_cast<uint64_t>(i * 11), true);
			p.setPen(QPen(ctx.replayAngle == i + 1 ? QColor("#fbbf24") : QColor("#3f3f46"),
				      ctx.replayAngle == i + 1 ? 2.0 : 1.0));
			p.drawRect(cell.adjusted(1, 1, -1, -1));
			QFont f = p.font();
			f.setBold(true);
			f.setPixelSize(std::max(7, static_cast<int>(cell.height() * 0.14)));
			p.setFont(f);
			p.setPen(Qt::white);
			p.drawText(cell.adjusted(4, 3, -4, -3), Qt::AlignTop | Qt::AlignLeft, QString("A%1").arg(i + 1));
		}
	} else {
		VmixInputItem fake;
		fake.number = ctx.replayAngle;
		fake.accent = QColor("#dc2626");
		DrawCameraScene(p, r, fake, ctx.frameTick, compact);
	}

	// Replay status pill.
	QFont f = p.font();
	f.setBold(true);
	f.setPixelSize(std::max(7, static_cast<int>(r.height() * (compact ? 0.11 : 0.055))));
	p.setFont(f);
	const QString badge = QString("REPLAY %1%2")
				      .arg(ctx.replaySpeed, 0, 'f', 2)
				      .arg(ctx.replayRecording ? "  •  REC" : "");
	const qreal bw = r.width() * (compact ? 0.62 : 0.34);
	const qreal bh = r.height() * (compact ? 0.18 : 0.085);
	p.fillRect(QRectF(r.left() + 6, r.bottom() - bh - 6, bw, bh),
		   ctx.replayRecording ? QColor(185, 28, 28, 225) : QColor(30, 41, 59, 220));
	p.setPen(Qt::white);
	p.drawText(QRectF(r.left() + 10, r.bottom() - bh - 6, bw - 8, bh), Qt::AlignVCenter | Qt::AlignLeft, badge);
}

void DrawColorBars(QPainter &p, const QRectF &r)
{
	const QColor bars[7] = {
		QColor("#c0c0c0"), QColor("#c0c000"), QColor("#00c0c0"), QColor("#00c000"),
		QColor("#c000c0"), QColor("#c00000"), QColor("#0000c0"),
	};
	const qreal bw = r.width() / 7.0;
	for (int i = 0; i < 7; ++i) {
		p.fillRect(QRectF(r.left() + i * bw, r.top(), bw + 0.5, r.height() * 0.72), bars[i]);
	}
	p.fillRect(QRectF(r.left(), r.top() + r.height() * 0.72, r.width(), r.height() * 0.28), QColor("#111111"));
	p.fillRect(QRectF(r.left() + r.width() * 0.15, r.top() + r.height() * 0.72, r.width() * 0.25, r.height() * 0.28),
		   QColor("#ffffff"));
}

void DrawMediaScene(QPainter &p, const QRectF &r, const VmixInputItem &item, uint64_t tick, bool compact)
{
	QLinearGradient grad(r.topLeft(), r.bottomRight());
	grad.setColorAt(0.0, QColor("#14532d"));
	grad.setColorAt(0.5, QColor("#0f291e"));
	grad.setColorAt(1.0, QColor("#090d12"));
	p.fillRect(r, grad);

	// Diagonal broadcast motion stripe.
	const qreal xShift = std::fmod(static_cast<double>(tick) * 2.0, r.width() + 80.0) - 40.0;
	p.save();
	p.setClipRect(r);
	p.fillRect(QRectF(r.left() + xShift, r.top(), r.width() * 0.08, r.height()), QColor(52, 211, 153, 35));
	p.restore();

	// Playback progress bar along bottom edge.
	const double progress = std::fmod(static_cast<double>(tick) * 0.004, 1.0);
	p.fillRect(QRectF(r.left(), r.bottom() - 4, r.width(), 4), QColor(0, 0, 0, 180));
	p.fillRect(QRectF(r.left(), r.bottom() - 4, r.width() * progress, 4), QColor("#22c55e"));

	if (!compact) {
		QFont f = p.font();
		f.setBold(true);
		f.setPixelSize(std::max(10, static_cast<int>(r.height() * 0.06)));
		p.setFont(f);
		p.setPen(QColor("#dcfce7"));
		p.drawText(r, Qt::AlignCenter, item.title.toUpper());
	}
}

void DrawCallInScene(QPainter &p, const QRectF &r, const VmixInputItem &item, uint64_t tick, bool compact)
{
	VmixInputItem copy = item;
	copy.accent = QColor("#7e22ce");
	DrawCameraScene(p, r, copy, tick, compact);
	if (!compact) {
		p.fillRect(QRectF(r.left() + 8, r.bottom() - 28, r.width() * 0.34, 20), QColor(126, 34, 206, 210));
		p.setPen(Qt::white);
		QFont f = p.font();
		f.setBold(true);
		f.setPixelSize(10);
		p.setFont(f);
		p.drawText(QRectF(r.left() + 14, r.bottom() - 28, r.width() * 0.34, 20),
			   Qt::AlignVCenter | Qt::AlignLeft, "REMOTE CALL • MIX-MINUS A");
	}
}

} // namespace

void PaintInputFrame(QPainter &p, const QRectF &rect, const VmixInputItem &item, const RenderContextState &ctx,
		     bool asOverlay, bool compact)
{
	p.save();
	p.setRenderHint(QPainter::Antialiasing, true);
	p.setClipRect(rect);

	switch (item.kind) {
	case InputKind::Camera:
		DrawCameraScene(p, rect, item, ctx.frameTick, compact);
		break;
	case InputKind::VirtualSet:
		DrawVirtualSet(p, rect, item, ctx.frameTick, compact);
		break;
	case InputKind::LowerThird:
		DrawLowerThird(p, rect, item, asOverlay, compact);
		break;
	case InputKind::Scoreboard:
		DrawScoreboard(p, rect, item, asOverlay, compact);
		break;
	case InputKind::LogoBug:
		DrawLogoBug(p, rect, item, asOverlay, compact);
		break;
	case InputKind::Ticker:
		DrawTicker(p, rect, item, ctx.frameTick, asOverlay, compact);
		break;
	case InputKind::Replay:
		DrawReplayScene(p, rect, ctx, compact);
		break;
	case InputKind::ColorBars:
		DrawColorBars(p, rect);
		break;
	case InputKind::Media:
		DrawMediaScene(p, rect, item, ctx.frameTick, compact);
		break;
	case InputKind::CallIn:
		DrawCallInScene(p, rect, item, ctx.frameTick, compact);
		break;
	}

	p.restore();
}

MonitorWidget::MonitorWidget(Role role, QWidget *parent) : QWidget(parent), role_(role)
{
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	setAttribute(Qt::WA_OpaquePaintEvent, true);
}

void MonitorWidget::SetPrimaryInput(const VmixInputItem *item)
{
	primary_ = item;
	update();
}

void MonitorWidget::SetBlendInput(const VmixInputItem *item)
{
	blend_ = item;
	update();
}

void MonitorWidget::SetRenderState(const RenderContextState &state)
{
	state_ = state;
	update();
}

void MonitorWidget::SetAudioLevel(float level)
{
	audioLevel_ = std::clamp(level, 0.0f, 1.0f);
	update();
}

void MonitorWidget::SetSafeAreasVisible(bool visible)
{
	safeAreas_ = visible;
	update();
}

void MonitorWidget::SetOverlayBadges(const std::array<bool, 8> &badges)
{
	overlayBadges_ = badges;
	update();
}

void MonitorWidget::paintEvent(QPaintEvent *)
{
	QPainter p(this);
	p.fillRect(rect(), QColor(theme::kBgWindow));

	const bool isProgram = (role_ == Role::Program);
	const QColor headerColor =
		(isProgram && state_.ftbActive)
			? QColor(theme::kLiveRed)
			: (isProgram ? QColor(theme::kProgramGreen) : QColor(theme::kPreviewOrange));
	const int headerH = 22;

	// Outer tally border + header bar.
	const QRect outer = rect().adjusted(0, 0, -1, -1);
	p.fillRect(QRect(outer.left(), outer.top(), outer.width(), headerH), headerColor);

	QFont hf = p.font();
	hf.setBold(true);
	hf.setPixelSize(11);
	p.setFont(hf);
	p.setPen(Qt::white);

	const QString roleTag = (isProgram && state_.ftbActive) ? "PROGRAM — FTB" : (isProgram ? "PROGRAM" : "PREVIEW");
	const QString inputTag = primary_ ? QString("%1  •  %2 — %3").arg(roleTag).arg(primary_->number).arg(primary_->title)
					  : roleTag;
	p.drawText(QRect(outer.left() + 8, outer.top(), outer.width() - 120, headerH), Qt::AlignVCenter | Qt::AlignLeft,
		   inputTag);

	// Subtle timecode in header bar (never overlaps live video graphics).
	const QString tc = FormatTimecode(state_.frameTick);
	p.drawText(QRect(outer.left() + 8, outer.top(), outer.width() - (isProgram ? 140 : 12), headerH),
		   Qt::AlignVCenter | Qt::AlignRight, isProgram ? QString() : QString("1080p60  •  %1").arg(tc));

	// Small active overlay slot pills on the Program header.
	if (isProgram) {
		for (int i = 0; i < 8; ++i) {
			const int chipX = outer.right() - (8 - i) * 15 - 6;
			const QRect chip(chipX, outer.top() + 4, 13, 14);
			p.fillRect(chip, overlayBadges_[i] ? QColor("#ffffff") : QColor(0, 0, 0, 90));
			p.setPen(overlayBadges_[i] ? QColor("#166534") : QColor(255, 255, 255, 160));
			QFont cf = p.font();
			cf.setBold(true);
			cf.setPixelSize(9);
			p.setFont(cf);
			p.drawText(chip, Qt::AlignCenter, QString::number(i + 1));
		}
	}

	// Video canvas area (centered 16:9 inside available space).
	const QRect avail(outer.left() + 2, outer.top() + headerH + 2, outer.width() - 4, outer.height() - headerH - 4);
	p.fillRect(avail, QColor("#080808"));

	double w = avail.width();
	double h = w * 9.0 / 16.0;
	if (h > avail.height()) {
		h = avail.height();
		w = h * 16.0 / 9.0;
	}
	const QRectF videoRect(avail.left() + (avail.width() - w) * 0.5, avail.top() + (avail.height() - h) * 0.5, w, h);

	if (primary_) {
		PaintInputFrame(p, videoRect, *primary_, state_, false, false);
	}

	if (isProgram && blend_ && state_.transitionAlpha > 0.001f) {
		p.save();
		p.setOpacity(std::clamp(state_.transitionAlpha, 0.0f, 1.0f));
		PaintInputFrame(p, videoRect, *blend_, state_, false, false);
		p.restore();
	}

	if (isProgram) {
		// Composite active global overlays 1..8 in ascending layer order.
		for (const VmixInputItem *ov : state_.activeOverlays) {
			if (ov) {
				PaintInputFrame(p, videoRect, *ov, state_, true, false);
			}
		}

		if (state_.ftbActive) {
			p.fillRect(videoRect, QColor(0, 0, 0, 238));
			p.setPen(QColor(255, 90, 90, 220));
			QFont f = p.font();
			f.setBold(true);
			f.setPixelSize(18);
			p.setFont(f);
			p.drawText(videoRect, Qt::AlignCenter, "FADE TO BLACK");
		}
	}

	if (safeAreas_) {
		p.setPen(QPen(QColor(255, 255, 255, 90), 1, Qt::DashLine));
		p.drawRect(videoRect.adjusted(videoRect.width() * 0.05, videoRect.height() * 0.05,
					      -videoRect.width() * 0.05, -videoRect.height() * 0.05));
		p.drawRect(videoRect.adjusted(videoRect.width() * 0.10, videoRect.height() * 0.10,
					      -videoRect.width() * 0.10, -videoRect.height() * 0.10));
	}

	// Compact broadcast audio level bar on right edge of Program monitor.
	if (isProgram && videoRect.width() > 60) {
		const qreal meterW = 6.0;
		const QRectF meter(videoRect.right() - meterW - 4, videoRect.top() + 8, meterW, videoRect.height() - 16);
		p.fillRect(meter, QColor(0, 0, 0, 170));
		const qreal fillH = meter.height() * audioLevel_;
		QLinearGradient mg(meter.bottomLeft(), meter.topLeft());
		mg.setColorAt(0.0, QColor("#22c55e"));
		mg.setColorAt(0.7, QColor("#eab308"));
		mg.setColorAt(1.0, QColor("#ef4444"));
		p.fillRect(QRectF(meter.left(), meter.bottom() - fillH, meter.width(), fillH), mg);
	}

	p.setPen(QPen(headerColor, 2));
	p.drawRect(outer.adjusted(1, 1, -1, -1));
}

} // namespace obs::vmix::ui
