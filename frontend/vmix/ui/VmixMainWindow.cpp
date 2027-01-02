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

#include "VmixMainWindow.hpp"

#include "SwitcherTheme.hpp"

#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QHostAddress>
#include <QLineEdit>
#include <QShortcut>
#include <QScrollArea>
#include <QSplitter>
#include <QTabWidget>
#include <QTcpSocket>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace obs::vmix::ui {
namespace {

QString BytesToHex(const std::vector<uint8_t> &bytes)
{
	QString out;
	for (size_t i = 0; i < bytes.size(); ++i) {
		if (i > 0) {
			out.push_back(' ');
		}
		out += QString("%1").arg(bytes[i], 2, 16, QChar('0')).toUpper();
	}
	return out;
}

QString FormatDuration(uint64_t seconds)
{
	const uint64_t h = seconds / 3600;
	const uint64_t m = (seconds / 60) % 60;
	const uint64_t s = seconds % 60;
	return QString("%1:%2:%3").arg(h, 2, 10, QChar('0')).arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
}

QString ExtractHttpQuery(const QByteArray &request)
{
	const int lineEnd = request.indexOf("\r\n");
	const QByteArray firstLine = (lineEnd >= 0) ? request.left(lineEnd) : request;
	const QList<QByteArray> parts = firstLine.split(' ');
	if (parts.size() < 2) {
		return {};
	}
	const QByteArray target = parts[1];
	const int qIdx = target.indexOf('?');
	if (qIdx < 0) {
		return {};
	}
	return QString::fromUtf8(target.mid(qIdx + 1));
}

} // namespace

VmixMainWindow::VmixMainWindow(uint16_t apiPort, uint16_t ptzPort, QWidget *parent)
	: QMainWindow(parent),
	  overlays_(OverlayChannelBackend{
		  [](uint32_t, std::string_view, const OverlayTransitionSpec &) { return true; },
		  [](uint32_t, const OverlayTransitionSpec &) {},
	  }),
	  triggers_([this](const TriggerAction &action) {
		  LogApiEvent(QString("[TRIGGER] %1 %2 %3")
				      .arg(QString::fromStdString(action.function),
					   QString::fromStdString(action.targetUuid),
					   QString::fromStdString(action.value)));
		  if (action.function == "OverlayOut") {
			  overlays_.Hide(static_cast<uint8_t>(std::max(1, QString::fromStdString(action.value).toInt())));
		  } else if (action.function == "AudioMute") {
			  if (VmixInputItem *item = FindInput(QString::fromStdString(action.targetUuid))) {
				  item->muted = true;
			  }
		  }
	  }),
	  dataBinder_([this](std::string_view uuid, std::string_view prop, std::string_view val) {
		  VmixInputItem *item = FindInput(QString::fromUtf8(uuid.data(), static_cast<int>(uuid.size())));
		  if (!item) {
			  return false;
		  }
		  const QString qVal = QString::fromUtf8(val.data(), static_cast<int>(val.size()));
		  if (prop == "primary") {
			  item->primaryText = qVal;
		  } else if (prop == "secondary") {
			  item->secondaryText = qVal;
		  } else if (prop == "extra") {
			  item->extraText = qVal;
		  } else {
			  return false;
		  }
		  return true;
	  }),
	  multiCorderCtrl_(IsoRecorderBackend{
		  [](const IsoChannelConfig &) { return true; },
		  [](std::string_view) {},
	  }),
	  ptzPort_(ptzPort)
{
	setWindowTitle("OBS Studio — vMix Live Production Switcher");

	SeedDemoProduction();

	overlays_.SetEventHandler([this](const OverlayEvent &event) {
		triggers_.HandleOverlayEvent(event, frameTick_ * 33);
		RefreshAllUi();
	});

	VmixSwitcherBackend switcher;
	switcher.cut = [this](std::string_view input) {
		DoCut(QString::fromUtf8(input.data(), static_cast<int>(input.size())));
		return true;
	};
	switcher.fade = [this](std::string_view input, uint32_t durationMs) {
		DoFade(QString::fromUtf8(input.data(), static_cast<int>(input.size())), durationMs);
		return true;
	};
	switcher.stinger = [this](uint8_t index, std::string_view input) {
		DoStinger(index, QString::fromUtf8(input.data(), static_cast<int>(input.size())));
		return true;
	};
	switcher.setActive = [this](std::string_view input) {
		const QString uuid = QString::fromUtf8(input.data(), static_cast<int>(input.size()));
		if (!FindInput(uuid)) {
			return false;
		}
		programUuid_ = uuid;
		RefreshAllUi();
		return true;
	};
	switcher.setPreview = [this](std::string_view input) {
		const QString uuid = QString::fromUtf8(input.data(), static_cast<int>(input.size()));
		if (!FindInput(uuid)) {
			return false;
		}
		previewUuid_ = uuid;
		RefreshAllUi();
		return true;
	};
	switcher.setVolume = [this](std::string_view input, uint8_t volume) {
		VmixInputItem *item = FindInput(QString::fromUtf8(input.data(), static_cast<int>(input.size())));
		if (!item) {
			return false;
		}
		item->volume = volume;
		RefreshAllUi();
		return true;
	};
	switcher.getActiveUuid = [this]() { return programUuid_.toStdString(); };
	switcher.getPreviewUuid = [this]() { return previewUuid_.toStdString(); };
	switcher.listInputs = [this]() {
		std::vector<VmixInputSnapshot> out;
		out.reserve(inputs_.size());
		for (const VmixInputItem &item : inputs_) {
			out.push_back(VmixInputSnapshot{
				item.number,
				item.uuid.toStdString(),
				item.title.toStdString(),
				InputKindLabel(item.kind).toStdString(),
				item.muted,
				item.volume,
			});
		}
		return out;
	};

	apiRouter_ = std::make_unique<VmixApiRouter>(overlays_, audio_, std::move(switcher));

	BuildUi();
	RegisterShortcuts();
	setFocusPolicy(Qt::StrongFocus);
	setFocus();

	// Start live HTTP API server.
	httpServer_ = new QTcpServer(this);
	connect(httpServer_, &QTcpServer::newConnection, this, &VmixMainWindow::OnHttpConnection);
	if (httpServer_->listen(QHostAddress::LocalHost, apiPort)) {
		apiStatusLabel_->setText(QString("API :%1").arg(httpServer_->serverPort()));
		LogApiEvent(QString("HTTP API listening on http://127.0.0.1:%1/api/").arg(httpServer_->serverPort()));
	} else {
		apiStatusLabel_->setText("API OFF");
		LogApiEvent(QString("HTTP API failed to bind port %1").arg(apiPort));
	}

	ptzSocket_ = new QUdpSocket(this);

	// Default live overlay 2 (channel bug) so the switcher looks unmistakably live on launch.
	overlays_.Show(2, "bug-obs", {OverlayTransitionType::Fade, 300, 1});

	RebuildInputCards();
	RefreshAllUi();
	RefreshCsvTable();
	RefreshReplayList();
	RefreshMixIsoTab();
	RefreshTriggersList();

	animTimer_ = new QTimer(this);
	connect(animTimer_, &QTimer::timeout, this, &VmixMainWindow::OnAnimationTick);
	animTimer_->start(33); // ~30 FPS
}

uint16_t VmixMainWindow::ApiPort() const noexcept
{
	return httpServer_ ? httpServer_->serverPort() : 0;
}

void VmixMainWindow::SeedDemoProduction()
{
	audio_.ApplyBusPreset("ABCD");

	auto add = [&](const QString &uuid, const QString &title, InputKind kind, InputCategory cat,
		       const QColor &accent, uint8_t vol = 85) {
		VmixInputItem item;
		item.number = nextInputNumber_++;
		item.uuid = uuid;
		item.title = title;
		item.kind = kind;
		item.category = cat;
		item.accent = accent;
		item.volume = vol;
		item.loop = (kind == InputKind::Media);
		inputs_.push_back(item);
		audio_.RegisterSource(uuid.toStdString());
	};

	add("cam-1", "Camera 1 — Wide", InputKind::Camera, InputCategory::Cameras, QColor("#2563eb"), 92);
	add("cam-2", "Camera 2 — Host", InputKind::Camera, InputCategory::Cameras, QColor("#0284c7"), 88);
	add("vset-1", "Virtual Set — Desk", InputKind::VirtualSet, InputCategory::Cameras, QColor("#0ea5e9"), 80);
	add("call-1", "Guest Call — Alex", InputKind::CallIn, InputCategory::Cameras, QColor("#7e22ce"), 84);
	add("replay-1", "Instant Replay A-D", InputKind::Replay, InputCategory::Replay, QColor("#dc2626"), 75);
	add("media-1", "Intro Bumper.mp4", InputKind::Media, InputCategory::Media, QColor("#16a34a"), 70);
	add("lt-1", "Lower Third — Guest", InputKind::LowerThird, InputCategory::Titles, QColor("#d97706"), 0);
	add("score-1", "Live Scoreboard", InputKind::Scoreboard, InputCategory::Titles, QColor("#1d4ed8"), 0);
	add("bug-obs", "Channel Bug LIVE", InputKind::LogoBug, InputCategory::Titles, QColor("#c92a2a"), 0);
	add("ticker-1", "News Ticker Crawl", InputKind::Ticker, InputCategory::Titles, QColor("#b91c1c"), 0);
	add("bars-1", "Color Bars / Tone", InputKind::ColorBars, InputCategory::Media, QColor("#64748b"), 40);

	// Default audio bus assignments including a real mix-minus on Bus A for the remote caller.
	audio_.SetSourceBus("cam-1", AudioBus::Master, true);
	audio_.SetSourceBus("cam-2", AudioBus::Master, true);
	audio_.SetSourceBus("media-1", AudioBus::B, true);
	audio_.ApplyMixMinus(AudioBus::A, "call-1");

	// Stinger bank 1..4 configured.
	stingers_.Configure(1, "stinger-logo", 800, 400, false, StingerAudioFadeStyle::Crossfade);
	stingers_.Configure(2, "stinger-wipe", 600, 300, true, StingerAudioFadeStyle::FadeOutFadeIn);
	stingers_.Configure(3, "stinger-zoom", 700, 350, false, StingerAudioFadeStyle::Crossfade);
	stingers_.Configure(4, "stinger-flash", 500, 250, false, StingerAudioFadeStyle::FadeOutFadeIn);

	// Replay angles with distinct multi-drive paths + initial clip.
	replay_.ConfigureAngle(1, "cam-1", "/nvme0/replay-a1");
	replay_.ConfigureAngle(2, "cam-2", "/nvme1/replay-a2");
	replay_.ConfigureAngle(3, "vset-1", "/nvme2/replay-a3");
	replay_.ConfigureAngle(4, "call-1", "/nvme3/replay-a4");
	replay_.SetQuadView(true);
	replay_.StartRecording();
	replay_.CreateClipFromLast(8000, 12000, 0x0F, "Opening Tip-Off");

	// CSV Data Source bound directly to Lower Third and Scoreboard inputs.
	dataBinder_.LoadCsv("Name,Role,Home,Away,Clock\n"
			    "Jordan Reid,Lead Analyst,MOR 24,HOW 21,Q4 02:14\n"
			    "Devon Carter,Play-by-Play,MOR 27,HOW 21,Q4 01:48\n"
			    "Maya Brooks,Sideline Reporter,MOR 27,HOW 24,Q4 00:52\n");
	dataBinder_.BindField("Name", "lt-1", "primary");
	dataBinder_.BindField("Role", "lt-1", "secondary");
	dataBinder_.BindField("Home", "score-1", "primary");
	dataBinder_.BindField("Away", "score-1", "secondary");
	dataBinder_.BindField("Clock", "score-1", "extra");
	dataBinder_.ForceSync();

	// Per-input triggers.
	triggers_.AddRule("lt-1", TriggerEventType::OnOverlayIn, {"OverlayOut", "lt-1", "1"}, 6000);
	triggers_.AddRule("media-1", TriggerEventType::OnTransitionIn, {"AudioMute", "cam-1", ""}, 0);

	// Saved PTZ presets for Camera 1.
	ptz_.SetPresetLabel("cam-1", 0, "Wide Stage");
	ptz_.SetPresetLabel("cam-1", 1, "Anchor Tight");
	ptz_.SetPresetLabel("cam-1", 2, "Podium");
	ptz_.SetPresetLabel("cam-1", 3, "Two-Shot");

	// MultiCorder ISO channels with discrete audio bus routing (vMix 29).
	multiCorderCtrl_.ConfigureChannel("cam-1", "/nvme0/iso", AudioBus::A, IsoContainer::Mkv, true);
	multiCorderCtrl_.ConfigureChannel("cam-2", "/nvme1/iso", AudioBus::B, IsoContainer::Mp4, true);
	multiCorderCtrl_.ConfigureChannel("vset-1", "/nvme2/iso", AudioBus::Master, IsoContainer::Mp4, true);
	multiCorderCtrl_.ConfigureChannel("call-1", "/nvme3/iso", AudioBus::C, IsoContainer::Mov, true);

	// Secondary Mix 2 switcher.
	mixManager_.CreateMix(2, "Stage Feed", "cam-1", "cam-2");

	// Default vMix-style broadcast shortcuts (dispatched directly through VmixApiRouter).
	shortcuts_.AddBinding("Space", "Function=Cut", ShortcutScope::Global);
	shortcuts_.AddBinding("F", "Function=Fade&Duration=500", ShortcutScope::Global);
	shortcuts_.AddBinding("F1", "Function=Stinger1", ShortcutScope::Global);
	shortcuts_.AddBinding("F2", "Function=Stinger2", ShortcutScope::Global);
	shortcuts_.AddBinding("F3", "Function=Stinger3", ShortcutScope::Global);
	shortcuts_.AddBinding("F4", "Function=Stinger4", ShortcutScope::Global);
	shortcuts_.AddBinding("1", "Function=OverlayInput1&Input=lt-1", ShortcutScope::Global);
	shortcuts_.AddBinding("2", "Function=OverlayInput2&Input=bug-obs", ShortcutScope::Global);
	shortcuts_.AddBinding("3", "Function=OverlayInput3&Input=score-1", ShortcutScope::Global);
	shortcuts_.AddBinding("4", "Function=OverlayInput4&Input=ticker-1", ShortcutScope::Global);
	shortcuts_.AddBinding("C", "Function=ClearOverlays", ShortcutScope::Global);

	programUuid_ = "cam-1";
	previewUuid_ = "cam-2";
}

void VmixMainWindow::BuildUi()
{
	auto *central = new QWidget(this);
	setCentralWidget(central);
	auto *root = new QVBoxLayout(central);
	root->setContentsMargins(0, 0, 0, 0);
	root->setSpacing(0);

	root->addWidget(BuildTopBar());

	auto *vSplitter = new QSplitter(Qt::Vertical, central);
	vSplitter->setHandleWidth(3);
	vSplitter->addWidget(BuildStage());
	vSplitter->addWidget(BuildLowerWorkspace());
	vSplitter->setStretchFactor(0, 48);
	vSplitter->setStretchFactor(1, 52);
	root->addWidget(vSplitter, 1);

	root->addWidget(BuildFooterBar());
}

QWidget *VmixMainWindow::BuildTopBar()
{
	auto *bar = new QFrame(this);
	bar->setObjectName("TopBar");
	bar->setFixedHeight(26);
	auto *l = new QHBoxLayout(bar);
	l->setContentsMargins(10, 0, 10, 0);
	l->setSpacing(12);

	auto *brand = new QLabel("OBS STUDIO  •  vMix 29 Switcher", bar);
	brand->setStyleSheet("color: #f3f4f6; font-weight: 700; font-size: 11px;");
	l->addWidget(brand);

	auto *preset = new QLabel("Preset: live-show.vmix", bar);
	preset->setStyleSheet("color: #9ca3af; font-size: 10px;");
	l->addWidget(preset);

	l->addStretch(1);

	prodStatsLabel_ = new QLabel("1080p60  •  CPU 6%  •  0 dropped", bar);
	prodStatsLabel_->setStyleSheet("color: #9ca3af; font-size: 10px;");
	l->addWidget(prodStatsLabel_);

	apiStatusLabel_ = new QLabel("API :8088", bar);
	apiStatusLabel_->setStyleSheet("background: #14532d; color: #86efac; border: 1px solid #22c55e; "
				       "padding: 1px 6px; font-weight: 700; font-size: 10px;");
	l->addWidget(apiStatusLabel_);

	clockLabel_ = new QLabel(QDateTime::currentDateTime().toString("hh:mm:ss"), bar);
	clockLabel_->setStyleSheet("color: #e5e7eb; font-family: monospace; font-weight: 700; font-size: 11px;");
	l->addWidget(clockLabel_);

	return bar;
}

QWidget *VmixMainWindow::BuildStage()
{
	auto *stage = new QWidget(this);
	stage->setStyleSheet("background-color: #161616;");
	auto *l = new QHBoxLayout(stage);
	l->setContentsMargins(6, 6, 6, 4);
	l->setSpacing(6);

	previewMonitor_ = new MonitorWidget(MonitorWidget::Role::Preview, stage);
	previewMonitor_->SetSafeAreasVisible(safeAreas_);
	l->addWidget(previewMonitor_, 5);

	l->addWidget(BuildTransitionColumn(), 0);

	programMonitor_ = new MonitorWidget(MonitorWidget::Role::Program, stage);
	programMonitor_->SetSafeAreasVisible(safeAreas_);
	l->addWidget(programMonitor_, 5);

	return stage;
}

QWidget *VmixMainWindow::BuildTransitionColumn()
{
	auto *col = new QFrame(this);
	col->setObjectName("TransitionColumn");
	col->setFixedWidth(122);
	auto *v = new QVBoxLayout(col);
	v->setContentsMargins(6, 6, 6, 6);
	v->setSpacing(4);

	auto *cutBtn = new QPushButton("Cut", col);
	cutBtn->setObjectName("CutBtn");
	connect(cutBtn, &QPushButton::clicked, this, [this]() { DoCut(); });
	v->addWidget(cutBtn);

	// Transition effect buttons + duration.
	auto *fadeBtn = new QPushButton("Fade", col);
	fadeBtn->setObjectName("TransitionBtn");
	connect(fadeBtn, &QPushButton::clicked, this, [this]() {
		DoFade({}, static_cast<uint32_t>(durationSpin_->value()));
	});
	v->addWidget(fadeBtn);

	auto *durRow = new QHBoxLayout();
	durRow->setSpacing(2);
	auto *durLbl = new QLabel("ms", col);
	durLbl->setStyleSheet("color: #9e9e9e; font-size: 10px;");
	durationSpin_ = new QSpinBox(col);
	durationSpin_->setRange(100, 5000);
	durationSpin_->setSingleStep(100);
	durationSpin_->setValue(500);
	durationSpin_->setFixedHeight(20);
	durationSpin_->setFocusPolicy(Qt::ClickFocus);
	durRow->addWidget(durationSpin_, 1);
	durRow->addWidget(durLbl);
	v->addLayout(durRow);

	// Quick transition style row.
	auto *styleRow = new QHBoxLayout();
	styleRow->setSpacing(3);
	for (const char *label : {"Zoom", "Merge"}) {
		auto *btn = new QPushButton(label, col);
		btn->setObjectName("TransitionBtn");
		btn->setFixedHeight(22);
		connect(btn, &QPushButton::clicked, this, [this]() {
			DoFade({}, static_cast<uint32_t>(durationSpin_->value()));
		});
		styleRow->addWidget(btn);
	}
	v->addLayout(styleRow);

	// Manual vertical T-Bar slider.
	auto *tbarWrap = new QHBoxLayout();
	tbarWrap->addStretch(1);
	tbarSlider_ = new QSlider(Qt::Vertical, col);
	tbarSlider_->setObjectName("TBar");
	tbarSlider_->setRange(0, 100);
	tbarSlider_->setValue(0);
	tbarSlider_->setInvertedAppearance(true);
	tbarSlider_->setFixedWidth(54);
	tbarSlider_->setMinimumHeight(96);
	connect(tbarSlider_, &QSlider::valueChanged, this, &VmixMainWindow::OnTBarChanged);
	tbarWrap->addWidget(tbarSlider_);
	tbarWrap->addStretch(1);
	v->addLayout(tbarWrap, 1);

	// Stinger bank 1..4 buttons.
	auto *stLbl = new QLabel("STINGERS", col);
	stLbl->setObjectName("SectionLabel");
	stLbl->setAlignment(Qt::AlignCenter);
	v->addWidget(stLbl);

	auto *stGrid = new QGridLayout();
	stGrid->setSpacing(2);
	for (uint8_t i = 0; i < 4; ++i) {
		auto *sb = new QPushButton(QString("S%1").arg(i + 1), col);
		sb->setObjectName("StingerBtn");
		connect(sb, &QPushButton::clicked, this, [this, idx = static_cast<uint8_t>(i + 1)]() {
			DoStinger(idx);
		});
		stGrid->addWidget(sb, i / 2, i % 2);
	}
	v->addLayout(stGrid);

	// Global overlay master strip (1..8).
	auto *ovLbl = new QLabel("OVERLAYS 1–8", col);
	ovLbl->setObjectName("SectionLabel");
	ovLbl->setAlignment(Qt::AlignCenter);
	v->addWidget(ovLbl);

	auto *ovGrid = new QGridLayout();
	ovGrid->setSpacing(2);
	for (uint8_t i = 0; i < 8; ++i) {
		auto *ob = new QPushButton(QString::number(i + 1), col);
		ob->setObjectName("OverlayChip");
		ob->setCheckable(true);
		connect(ob, &QPushButton::clicked, this, [this, slot = static_cast<uint8_t>(i + 1)]() {
			if (overlays_.IsActive(slot)) {
				overlays_.Hide(slot);
			} else if (!previewUuid_.isEmpty()) {
				overlays_.Show(slot, previewUuid_.toStdString(), {OverlayTransitionType::Fade, 300, 1});
			}
			RefreshAllUi();
		});
		globalOverlayBtns_[i] = ob;
		ovGrid->addWidget(ob, i / 4, i % 4);
	}
	v->addLayout(ovGrid);

	ftbBtn_ = new QPushButton("FTB", col);
	ftbBtn_->setObjectName("FtbBtn");
	ftbBtn_->setCheckable(true);
	ftbBtn_->setFixedHeight(26);
	connect(ftbBtn_, &QPushButton::toggled, this, [this](bool checked) {
		ftbActive_ = checked;
		RefreshAllUi();
	});
	v->addWidget(ftbBtn_);

	return col;
}

QWidget *VmixMainWindow::BuildLowerWorkspace()
{
	auto *lower = new QWidget(this);
	auto *h = new QHBoxLayout(lower);
	h->setContentsMargins(0, 0, 0, 0);
	h->setSpacing(0);

	// Left category color strip (classic vMix input grouping).
	auto *catBar = new QFrame(lower);
	catBar->setFixedWidth(62);
	catBar->setStyleSheet("background-color: #161616; border-right: 1px solid #303030;");
	auto *catV = new QVBoxLayout(catBar);
	catV->setContentsMargins(3, 4, 3, 4);
	catV->setSpacing(3);

	const struct CatDef {
		InputCategory cat;
		const char *label;
		const char *color;
	} cats[] = {
		{InputCategory::All, "ALL", "#4b5563"},
		{InputCategory::Cameras, "CAM", "#2563eb"},
		{InputCategory::Titles, "TITLE", "#d97706"},
		{InputCategory::Media, "MEDIA", "#16a34a"},
		{InputCategory::Replay, "RPLY", "#dc2626"},
	};
	for (const CatDef &def : cats) {
		auto *btn = new QPushButton(def.label, catBar);
		btn->setFixedHeight(28);
		btn->setProperty("catColor", def.color);
		connect(btn, &QPushButton::clicked, this, [this, c = def.cat]() { OnCategorySelected(c); });
		categoryBtns_.push_back({def.cat, btn});
		catV->addWidget(btn);
	}
	catV->addStretch(1);
	auto *safeBtn = new QPushButton("SAFE", catBar);
	safeBtn->setCheckable(true);
	safeBtn->setChecked(safeAreas_);
	safeBtn->setFixedHeight(24);
	connect(safeBtn, &QPushButton::toggled, this, [this](bool on) {
		safeAreas_ = on;
		previewMonitor_->SetSafeAreasVisible(on);
		programMonitor_->SetSafeAreasVisible(on);
	});
	catV->addWidget(safeBtn);
	h->addWidget(catBar);

	// Scrollable Input Cards grid.
	auto *scroll = new QScrollArea(lower);
	scroll->setWidgetResizable(true);
	cardsContainer_ = new QWidget(scroll);
	cardsGrid_ = new QGridLayout(cardsContainer_);
	cardsGrid_->setContentsMargins(5, 5, 5, 5);
	cardsGrid_->setSpacing(5);
	cardsGrid_->setAlignment(Qt::AlignTop | Qt::AlignLeft);
	scroll->setWidget(cardsContainer_);
	h->addWidget(scroll, 7);

	// Right-side docked tabs (Audio Mixer / Replay / Titles / PTZ / Triggers+API).
	auto *sidePanel = new QFrame(lower);
	sidePanel->setObjectName("SidePanel");
	sidePanel->setMinimumWidth(420);
	auto *sideV = new QVBoxLayout(sidePanel);
	sideV->setContentsMargins(4, 4, 4, 4);
	sideV->setSpacing(0);

	sideTabs_ = new QTabWidget(sidePanel);
	sideTabs_->addTab(BuildAudioTab(), "Audio");
	sideTabs_->addTab(BuildReplayTab(), "Replay");
	sideTabs_->addTab(BuildTitlesTab(), "Titles");
	sideTabs_->addTab(BuildPtzTab(), "PTZ");
	sideTabs_->addTab(BuildMixIsoTab(), "Mix/ISO");
	sideTabs_->addTab(BuildTriggersApiTab(), "API");
	sideV->addWidget(sideTabs_, 1);

	h->addWidget(sidePanel, 4);
	OnCategorySelected(InputCategory::All);
	return lower;
}

QWidget *VmixMainWindow::BuildAudioTab()
{
	auto *w = new QWidget();
	auto *v = new QVBoxLayout(w);
	v->setContentsMargins(6, 6, 6, 6);
	v->setSpacing(6);

	auto *presetRow = new QHBoxLayout();
	presetRow->addWidget(new QLabel("Bus Layout:", w));
	for (const char *p : {"ABCD", "AB", "CD", "DEFG", "ALL"}) {
		auto *pb = new QPushButton(p, w);
		pb->setFixedHeight(22);
		connect(pb, &QPushButton::clicked, this, [this, preset = QString(p)]() {
			audio_.ApplyBusPreset(preset.toStdString());
			LogApiEvent(QString("[AUDIO] Bus preset -> %1").arg(preset));
			RefreshAudioTab();
		});
		presetRow->addWidget(pb);
	}
	auto *mmBtn = new QPushButton("Mix-Minus A", w);
	mmBtn->setFixedHeight(22);
	mmBtn->setToolTip("Exclude Guest Call from Bus A");
	connect(mmBtn, &QPushButton::clicked, this, [this]() {
		if (audio_.ApplyMixMinus(AudioBus::A, "call-1")) {
			LogApiEvent("[AUDIO] Applied Mix-Minus on Bus A (excluded call-1)");
		}
		RefreshAudioTab();
	});
	presetRow->addWidget(mmBtn);
	v->addLayout(presetRow);

	auto *strips = new QHBoxLayout();
	strips->setSpacing(6);
	audioMeters_.clear();

	const struct StripDef {
		const char *uuid;
		const char *label;
		bool isMaster;
	} stripDefs[] = {
		{"__master__", "MASTER", true},
		{"cam-1", "CAM 1", false},
		{"cam-2", "CAM 2", false},
		{"vset-1", "VSET", false},
		{"call-1", "CALL", false},
		{"media-1", "MEDIA", false},
	};
	for (const StripDef &sd : stripDefs) {
		const QString uuid = QString::fromUtf8(sd.uuid);
		VmixInputItem *item = sd.isMaster ? nullptr : FindInput(uuid);
		if (!sd.isMaster && !item) {
			continue;
		}
		auto *strip = new QFrame(w);
		strip->setStyleSheet(sd.isMaster
					     ? "QFrame { background: #1e2a22; border: 1px solid #27963c; }"
					     : "QFrame { background: #262626; border: 1px solid #3c3c3c; }");
		auto *sv = new QVBoxLayout(strip);
		sv->setContentsMargins(3, 4, 3, 4);
		sv->setSpacing(3);

		auto *title = new QLabel(sd.label, strip);
		title->setAlignment(Qt::AlignCenter);
		title->setStyleSheet(sd.isMaster
					     ? "font-size: 9px; font-weight: 800; color: #86efac; border: none;"
					     : "font-size: 9px; font-weight: 700; color: #e5e7eb; border: none;");
		sv->addWidget(title);

		auto *faderRow = new QHBoxLayout();
		faderRow->setSpacing(2);
		auto *barL = new QProgressBar(strip);
		auto *barR = new QProgressBar(strip);
		for (QProgressBar *b : {barL, barR}) {
			b->setOrientation(Qt::Vertical);
			b->setRange(0, 100);
			b->setTextVisible(false);
			b->setFixedWidth(6);
			b->setStyleSheet("QProgressBar { background: #101010; border: 1px solid #333; } "
					 "QProgressBar::chunk { background: qlineargradient(x1:0,y1:1,x2:0,y2:0,"
					 "stop:0 #22c55e, stop:0.75 #eab308, stop:1 #ef4444); }");
		}
		auto *slider = new QSlider(Qt::Vertical, strip);
		slider->setObjectName("Fader");
		slider->setRange(0, 100);
		slider->setValue(sd.isMaster ? 90 : item->volume);
		if (!sd.isMaster) {
			connect(slider, &QSlider::valueChanged, this, [this, uuid](int val) {
				if (VmixInputItem *it = FindInput(uuid)) {
					it->volume = static_cast<uint8_t>(val);
				}
			});
		}
		faderRow->addWidget(barL);
		faderRow->addWidget(barR);
		faderRow->addWidget(slider);
		sv->addLayout(faderRow, 1);

		if (sd.isMaster) {
			auto *lbl = new QLabel("BUS M", strip);
			lbl->setAlignment(Qt::AlignCenter);
			lbl->setStyleSheet("background: #14532d; color: #86efac; font-size: 9px; "
					   "font-weight: 700; padding: 2px; border: 1px solid #22c55e;");
			sv->addWidget(lbl);
			auto *hp = new QLabel("0 dB", strip);
			hp->setAlignment(Qt::AlignCenter);
			hp->setStyleSheet("color: #9ca3af; font-size: 9px; border: none;");
			sv->addWidget(hp);
			auto *muteBtn = new QPushButton("Mute", strip);
			muteBtn->setObjectName("MuteBtn");
			muteBtn->setCheckable(true);
			sv->addWidget(muteBtn);
			audioMeters_.push_back(AudioMeterEntry{barL, barR, muteBtn, uuid, true});
		} else {
			// Full-width M button on top + balanced 2x2 aux buses (A/B, C/D).
			auto *mBtn = new QPushButton("M", strip);
			mBtn->setObjectName("BusBtnMaster");
			mBtn->setCheckable(true);
			mBtn->setChecked(audio_.IsSourceOnBus(uuid.toStdString(), AudioBus::Master));
			connect(mBtn, &QPushButton::clicked, this, [this, uuid](bool on) {
				audio_.SetSourceBus(uuid.toStdString(), AudioBus::Master, on);
			});
			sv->addWidget(mBtn);

			auto *busRow = new QGridLayout();
			busRow->setSpacing(2);
			const std::pair<AudioBus, const char *> buses[] = {
				{AudioBus::A, "A"},
				{AudioBus::B, "B"},
				{AudioBus::C, "C"},
				{AudioBus::D, "D"},
			};
			for (int i = 0; i < 4; ++i) {
				auto *bb = new QPushButton(buses[i].second, strip);
				bb->setObjectName("BusBtn");
				bb->setCheckable(true);
				bb->setChecked(audio_.IsSourceOnBus(uuid.toStdString(), buses[i].first));
				connect(bb, &QPushButton::clicked, this, [this, uuid, bus = buses[i].first](bool on) {
					audio_.SetSourceBus(uuid.toStdString(), bus, on);
				});
				busRow->addWidget(bb, i / 2, i % 2);
			}
			sv->addLayout(busRow);

			auto *muteBtn = new QPushButton(item->muted ? "Muted" : "Mute", strip);
			muteBtn->setObjectName("MuteBtn");
			muteBtn->setCheckable(true);
			muteBtn->setChecked(item->muted);
			connect(muteBtn, &QPushButton::clicked, this, [this, uuid]() { ToggleMute(uuid); });
			sv->addWidget(muteBtn);
			audioMeters_.push_back(AudioMeterEntry{barL, barR, muteBtn, uuid, false});
		}
		strips->addWidget(strip, 1);
	}
	v->addLayout(strips, 1);
	return w;
}

QWidget *VmixMainWindow::BuildReplayTab()
{
	auto *w = new QWidget();
	auto *v = new QVBoxLayout(w);
	v->setContentsMargins(6, 6, 6, 6);
	v->setSpacing(6);

	auto *ctrl = new QHBoxLayout();
	replayRecBtn_ = new QPushButton("REC", w);
	replayRecBtn_->setObjectName("FooterLiveBtn");
	replayRecBtn_->setCheckable(true);
	replayRecBtn_->setChecked(replay_.IsRecording());
	connect(replayRecBtn_, &QPushButton::toggled, this, &VmixMainWindow::OnReplayRecToggle);
	ctrl->addWidget(replayRecBtn_);

	replayQuadBtn_ = new QPushButton("Quad View", w);
	replayQuadBtn_->setCheckable(true);
	replayQuadBtn_->setChecked(replay_.IsQuadView());
	connect(replayQuadBtn_, &QPushButton::toggled, this, [this](bool on) {
		replay_.SetQuadView(on);
		RefreshAllUi();
	});
	ctrl->addWidget(replayQuadBtn_);

	for (uint8_t a = 1; a <= 4; ++a) {
		auto *ab = new QPushButton(QString("A%1").arg(a), w);
		ab->setFixedWidth(34);
		connect(ab, &QPushButton::clicked, this, [this, a]() {
			replay_.SetActiveAngle(a);
			RefreshAllUi();
		});
		ctrl->addWidget(ab);
	}
	v->addLayout(ctrl);

	auto *speedRow = new QHBoxLayout();
	speedRow->addWidget(new QLabel("Speed:", w));
	auto *speedSlider = new QSlider(Qt::Horizontal, w);
	speedSlider->setObjectName("SpeedSlider");
	speedSlider->setRange(10, 100);
	speedSlider->setValue(100);
	replaySpeedLabel_ = new QLabel("100%", w);
	replaySpeedLabel_->setFixedWidth(40);
	connect(speedSlider, &QSlider::valueChanged, this, [this](int val) {
		replay_.SetPlaybackSpeed(static_cast<double>(val) / 100.0);
		replaySpeedLabel_->setText(QString("%1%").arg(val));
		RefreshAllUi();
	});
	speedRow->addWidget(speedSlider, 1);
	speedRow->addWidget(replaySpeedLabel_);
	v->addLayout(speedRow);

	auto *markRow = new QHBoxLayout();
	auto *last5 = new QPushButton("Last 5s", w);
	auto *last10 = new QPushButton("Last 10s", w);
	auto *playBtn = new QPushButton("Play Clip", w);
	auto *liveBtn = new QPushButton("Live", w);
	connect(last5, &QPushButton::clicked, this, [this]() { OnReplayMarkLast(5000); });
	connect(last10, &QPushButton::clicked, this, [this]() { OnReplayMarkLast(10000); });
	connect(playBtn, &QPushButton::clicked, this, &VmixMainWindow::OnReplayPlaySelected);
	connect(liveBtn, &QPushButton::clicked, this, [this]() {
		replay_.ReturnToLive();
		RefreshReplayList();
	});
	markRow->addWidget(last5);
	markRow->addWidget(last10);
	markRow->addWidget(playBtn);
	markRow->addWidget(liveBtn);
	v->addLayout(markRow);

	replayClipsList_ = new QListWidget(w);
	v->addWidget(replayClipsList_, 1);
	return w;
}

QWidget *VmixMainWindow::BuildTitlesTab()
{
	auto *w = new QWidget();
	auto *v = new QVBoxLayout(w);
	v->setContentsMargins(6, 6, 6, 6);
	v->setSpacing(5);

	auto *nav = new QHBoxLayout();
	auto *loadBtn = new QPushButton("Load CSV", w);
	auto *prevBtn = new QPushButton("Prev Row", w);
	auto *nextBtn = new QPushButton("Next Row", w);
	csvRowLabel_ = new QLabel("Row 1/3", w);
	connect(loadBtn, &QPushButton::clicked, this, &VmixMainWindow::OnCsvLoad);
	connect(prevBtn, &QPushButton::clicked, this, &VmixMainWindow::OnCsvPrev);
	connect(nextBtn, &QPushButton::clicked, this, &VmixMainWindow::OnCsvNext);
	nav->addWidget(loadBtn);
	nav->addWidget(prevBtn);
	nav->addWidget(nextBtn);
	nav->addStretch(1);
	nav->addWidget(csvRowLabel_);
	v->addLayout(nav);

	csvTable_ = new QTableWidget(w);
	csvTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
	csvTable_->verticalHeader()->setVisible(false);
	csvTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
	connect(csvTable_, &QTableWidget::cellClicked, this, [this](int row, int) {
		if (dataBinder_.SelectRow(static_cast<size_t>(row))) {
			dataBinder_.SyncChanged();
			RefreshCsvTable();
			RefreshAllUi();
		}
	});
	v->addWidget(csvTable_, 2);

	csvEdit_ = new QPlainTextEdit(w);
	csvEdit_->setFocusPolicy(Qt::ClickFocus);
	csvEdit_->setPlainText("Name,Role,Home,Away,Clock\n"
			       "Jordan Reid,Lead Analyst,MOR 24,HOW 21,Q4 02:14\n"
			       "Devon Carter,Play-by-Play,MOR 27,HOW 21,Q4 01:48\n"
			       "Maya Brooks,Sideline Reporter,MOR 27,HOW 24,Q4 00:52\n");
	csvEdit_->setMaximumHeight(95);
	v->addWidget(csvEdit_, 1);
	return w;
}

QWidget *VmixMainWindow::BuildPtzTab()
{
	auto *w = new QWidget();
	auto *v = new QVBoxLayout(w);
	v->setContentsMargins(6, 6, 6, 6);
	v->setSpacing(6);

	auto *padRow = new QHBoxLayout();
	auto *pad = new QGridLayout();
	pad->setSpacing(3);
	auto mkDir = [&](const QString &txt, PtzPanDirection pd, PtzTiltDirection td, int row, int col) {
		auto *btn = new QPushButton(txt, w);
		btn->setFixedSize(46, 30);
		connect(btn, &QPushButton::clicked, this, [this, txt, pd, td]() {
			const uint8_t spd = static_cast<uint8_t>(ptzSpeedSpin_->value());
			if (const auto pkt = ptz_.EncodePanTilt(pd, spd, td, std::min<uint8_t>(spd, kViscaMaxTiltSpeed))) {
				OnPtzCommand(txt, *pkt);
			}
		});
		pad->addWidget(btn, row, col);
	};
	mkDir("↑", PtzPanDirection::Stop, PtzTiltDirection::Up, 0, 1);
	mkDir("←", PtzPanDirection::Left, PtzTiltDirection::Stop, 1, 0);
	auto *homeBtn = new QPushButton("HOME", w);
	homeBtn->setFixedSize(46, 30);
	connect(homeBtn, &QPushButton::clicked, this, [this]() {
		if (const auto pkt = ptz_.EncodeHome()) {
			OnPtzCommand("HOME", *pkt);
		}
	});
	pad->addWidget(homeBtn, 1, 1);
	mkDir("→", PtzPanDirection::Right, PtzTiltDirection::Stop, 1, 2);
	mkDir("↓", PtzPanDirection::Stop, PtzTiltDirection::Down, 2, 1);
	padRow->addLayout(pad);

	auto *zoomV = new QVBoxLayout();
	zoomV->addWidget(new QLabel("Speed (1-20):", w));
	ptzSpeedSpin_ = new QSpinBox(w);
	ptzSpeedSpin_->setRange(1, 20);
	ptzSpeedSpin_->setValue(8);
	ptzSpeedSpin_->setFocusPolicy(Qt::ClickFocus);
	zoomV->addWidget(ptzSpeedSpin_);
	auto *zIn = new QPushButton("Zoom + (Tele)", w);
	auto *zOut = new QPushButton("Zoom - (Wide)", w);
	connect(zIn, &QPushButton::clicked, this, [this]() {
		if (const auto pkt = ptz_.EncodeZoom(PtzZoomDirection::Tele, 5)) {
			OnPtzCommand("ZOOM+", *pkt);
		}
	});
	connect(zOut, &QPushButton::clicked, this, [this]() {
		if (const auto pkt = ptz_.EncodeZoom(PtzZoomDirection::Wide, 5)) {
			OnPtzCommand("ZOOM-", *pkt);
		}
	});
	zoomV->addWidget(zIn);
	zoomV->addWidget(zOut);
	padRow->addLayout(zoomV, 1);
	v->addLayout(padRow);

	auto *presetLbl = new QLabel("CAM 1 PRESETS (VISCA-over-IP)", w);
	presetLbl->setObjectName("SectionLabel");
	v->addWidget(presetLbl);

	auto *presetGrid = new QGridLayout();
	presetGrid->setSpacing(4);
	for (uint8_t i = 0; i < 4; ++i) {
		const auto label = ptz_.GetPresetLabel("cam-1", i);
		const QString text = label ? QString("%1: %2").arg(i + 1).arg(QString::fromUtf8(label->data(), static_cast<int>(label->size())))
					   : QString("Preset %1").arg(i + 1);
		auto *btn = new QPushButton(text, w);
		connect(btn, &QPushButton::clicked, this, [this, i, text]() {
			if (const auto pkt = ptz_.EncodePresetRecall(i)) {
				OnPtzCommand("RECALL " + text, *pkt);
			}
		});
		presetGrid->addWidget(btn, i / 2, i % 2);
	}
	v->addLayout(presetGrid);

	ptzTargetLabel_ = new QLabel(QString("UDP Target: %1:%2").arg(ptzHost_).arg(ptzPort_), w);
	ptzTargetLabel_->setStyleSheet("color: #9ca3af; font-size: 10px;");
	v->addWidget(ptzTargetLabel_);

	ptzHexLabel_ = new QLabel("Last VISCA packet: (ready)", w);
	ptzHexLabel_->setWordWrap(true);
	ptzHexLabel_->setStyleSheet("background: #101010; border: 1px solid #3c3c3c; padding: 6px; "
				    "font-family: monospace; color: #38bdf8; font-size: 10px;");
	v->addWidget(ptzHexLabel_);
	v->addStretch(1);
	return w;
}

QWidget *VmixMainWindow::BuildMixIsoTab()
{
	auto *w = new QWidget();
	auto *v = new QVBoxLayout(w);
	v->setContentsMargins(6, 6, 6, 6);
	v->setSpacing(6);

	auto *mixLbl = new QLabel("MIX 2 — STAGE FEED (SECONDARY SWITCHER)", w);
	mixLbl->setObjectName("SectionLabel");
	v->addWidget(mixLbl);

	auto *mixRow = new QHBoxLayout();
	mix2StatusLabel_ = new QLabel("PGM: cam-1  |  PRV: cam-2", w);
	mix2StatusLabel_->setStyleSheet("background: #111111; border: 1px solid #3c3c3c; padding: 4px 6px; "
					"font-family: monospace; font-size: 10px;");
	auto *mixCutBtn = new QPushButton("Mix 2 Cut", w);
	connect(mixCutBtn, &QPushButton::clicked, this, [this]() {
		if (mixManager_.Cut(2)) {
			const auto st = mixManager_.GetMix(2);
			LogApiEvent(QString("[MIX 2] Cut -> PGM %1 / PRV %2")
					    .arg(QString::fromStdString(st->programUuid),
						 QString::fromStdString(st->previewUuid)));
			RefreshMixIsoTab();
		}
	});
	mixRow->addWidget(mix2StatusLabel_, 1);
	mixRow->addWidget(mixCutBtn);
	v->addLayout(mixRow);

	auto *isoLbl = new QLabel("MULTICORDER ISO CHANNELS (PER-CHANNEL BUS)", w);
	isoLbl->setObjectName("SectionLabel");
	v->addWidget(isoLbl);

	isoTable_ = new QTableWidget(w);
	isoTable_->setColumnCount(4);
	isoTable_->setHorizontalHeaderLabels({"Source", "Bus", "Fmt", "Status"});
	isoTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
	isoTable_->verticalHeader()->setVisible(false);
	v->addWidget(isoTable_, 1);

	return w;
}

QWidget *VmixMainWindow::BuildTriggersApiTab()
{
	auto *w = new QWidget();
	auto *v = new QVBoxLayout(w);
	v->setContentsMargins(6, 6, 6, 6);
	v->setSpacing(5);

	auto *lbl = new QLabel("ACTIVE TRIGGERS", w);
	lbl->setObjectName("SectionLabel");
	v->addWidget(lbl);

	triggersList_ = new QListWidget(w);
	triggersList_->setMaximumHeight(90);
	v->addWidget(triggersList_);

	auto *logLbl = new QLabel("HTTP API & ENGINE LOG", w);
	logLbl->setObjectName("SectionLabel");
	v->addWidget(logLbl);

	apiLog_ = new QPlainTextEdit(w);
	apiLog_->setReadOnly(true);
	apiLog_->setStyleSheet("font-family: monospace; font-size: 10px;");
	v->addWidget(apiLog_, 1);
	return w;
}

QWidget *VmixMainWindow::BuildFooterBar()
{
	auto *bar = new QFrame(this);
	bar->setObjectName("BottomBar");
	bar->setFixedHeight(38);
	auto *l = new QHBoxLayout(bar);
	l->setContentsMargins(8, 4, 8, 4);
	l->setSpacing(6);

	auto *addBtn = new QPushButton("+ Add Input", bar);
	addBtn->setObjectName("FooterBtn");
	connect(addBtn, &QPushButton::clicked, this, &VmixMainWindow::OpenAddInputDialog);
	l->addWidget(addBtn);

	l->addSpacing(12);

	recordBtn_ = new QPushButton("Record", bar);
	recordBtn_->setObjectName("FooterLiveBtn");
	recordBtn_->setCheckable(true);
	connect(recordBtn_, &QPushButton::toggled, this, [this](bool on) {
		recording_ = on;
		recordStartSec_ = frameTick_ / 30;
		LogApiEvent(on ? "[RECORD] Started main recording" : "[RECORD] Stopped");
	});
	l->addWidget(recordBtn_);

	auto *extBtn = new QPushButton("External", bar);
	extBtn->setObjectName("FooterIsoBtn");
	extBtn->setCheckable(true);
	connect(extBtn, &QPushButton::toggled, this, [this](bool on) { external_ = on; });
	l->addWidget(extBtn);

	streamBtn_ = new QPushButton("Stream", bar);
	streamBtn_->setObjectName("FooterStreamBtn");
	streamBtn_->setCheckable(true);
	connect(streamBtn_, &QPushButton::toggled, this, [this](bool on) {
		streaming_ = on;
		streamStartSec_ = frameTick_ / 30;
		LogApiEvent(on ? "[STREAM] Live stream started" : "[STREAM] Live stream stopped");
	});
	l->addWidget(streamBtn_);

	multiCorderBtn_ = new QPushButton("MultiCorder", bar);
	multiCorderBtn_->setObjectName("FooterIsoBtn");
	multiCorderBtn_->setCheckable(true);
	connect(multiCorderBtn_, &QPushButton::toggled, this, [this](bool on) {
		multiCorder_ = on;
		if (on) {
			const size_t n = multiCorderCtrl_.StartAll();
			LogApiEvent(QString("[MULTICORDER] Started %1 ISO channels").arg(n));
		} else {
			const size_t n = multiCorderCtrl_.StopAll();
			LogApiEvent(QString("[MULTICORDER] Stopped %1 ISO channels").arg(n));
		}
		multiCorderBtn_->setText(multiCorder_
						 ? QString("ISO REC (%1)").arg(multiCorderCtrl_.ActiveCount())
						 : "MultiCorder");
		RefreshMixIsoTab();
	});
	l->addWidget(multiCorderBtn_);

	l->addStretch(1);

	auto *clearOvBtn = new QPushButton("Clear Overlays", bar);
	clearOvBtn->setObjectName("FooterBtn");
	connect(clearOvBtn, &QPushButton::clicked, this, [this]() {
		overlays_.ClearAll();
		RefreshAllUi();
	});
	l->addWidget(clearOvBtn);

	return bar;
}

void VmixMainWindow::RebuildInputCards()
{
	while (QLayoutItem *item = cardsGrid_->takeAt(0)) {
		if (QWidget *w = item->widget()) {
			delete w;
		}
		delete item;
	}
	cardWidgets_.clear();

	const int columns = 3;
	int visibleIdx = 0;
	for (const VmixInputItem &input : inputs_) {
		if (activeCategory_ != InputCategory::All && input.category != activeCategory_) {
			continue;
		}
		auto *card = new InputCardWidget(input, cardsContainer_);
		connect(card, &InputCardWidget::previewRequested, this, &VmixMainWindow::SetPreviewInput);
		connect(card, &InputCardWidget::cutRequested, this, [this](const QString &uuid) { DoCut(uuid); });
		connect(card, &InputCardWidget::goClicked, this, [this](const QString &uuid) { DoCut(uuid); });
		connect(card, &InputCardWidget::overlayToggled, this, &VmixMainWindow::ToggleOverlay);
		connect(card, &InputCardWidget::muteToggled, this, &VmixMainWindow::ToggleMute);
		connect(card, &InputCardWidget::removeRequested, this, &VmixMainWindow::RemoveInput);
		cardsGrid_->addWidget(card, visibleIdx / columns, visibleIdx % columns);
		cardWidgets_.push_back(card);
		++visibleIdx;
	}
	RefreshAllUi();
}

void VmixMainWindow::RefreshAllUi()
{
	const RenderContextState ctx = BuildRenderContext();

	previewMonitor_->SetPrimaryInput(FindInput(previewUuid_));
	previewMonitor_->SetRenderState(ctx);

	programMonitor_->SetPrimaryInput(FindInput(programUuid_));
	programMonitor_->SetBlendInput(FindInput(autoFadeRunning_ ? autoFadeTargetUuid_ : previewUuid_));
	programMonitor_->SetRenderState(ctx);

	std::array<bool, 8> globalActive{};
	for (uint8_t slot = 1; slot <= kOverlaySlotCount; ++slot) {
		const bool active = overlays_.IsActive(slot);
		globalActive[slot - 1] = active;
		if (globalOverlayBtns_[slot - 1]) {
			globalOverlayBtns_[slot - 1]->setChecked(active);
		}
	}
	programMonitor_->SetOverlayBadges(globalActive);

	for (InputCardWidget *card : cardWidgets_) {
		const VmixInputItem *item = FindInput(card->Uuid());
		if (!item) {
			continue;
		}
		std::array<bool, 8> cardOverlays{};
		for (uint8_t slot = 1; slot <= kOverlaySlotCount; ++slot) {
			const auto state = overlays_.GetSlot(slot);
			cardOverlays[slot - 1] = state && state->active && state->sourceUuid == item->uuid.toStdString();
		}
		card->SyncFromItem(*item, item->uuid == previewUuid_, item->uuid == programUuid_, cardOverlays, ctx);
	}
}

void VmixMainWindow::RefreshAudioTab()
{
	for (const AudioMeterEntry &entry : audioMeters_) {
		if (const VmixInputItem *item = FindInput(entry.uuid)) {
			entry.muteBtn->setChecked(item->muted);
			entry.muteBtn->setText(item->muted ? "Muted" : "Mute");
		}
	}
}

void VmixMainWindow::RefreshReplayList()
{
	replayClipsList_->clear();
	for (uint64_t id = 1; id <= 100; ++id) {
		const auto clip = replay_.GetClip(id);
		if (!clip) {
			continue;
		}
		const bool isPlaying = (replay_.ActiveClipId() == clip->id);
		const QString line = QString("#%1  %2  (%3s–%4s)%5")
					     .arg(clip->id)
					     .arg(clip->label.empty() ? "Clip" : QString::fromStdString(clip->label))
					     .arg(clip->inMs / 1000.0, 0, 'f', 1)
					     .arg(clip->outMs / 1000.0, 0, 'f', 1)
					     .arg(isPlaying ? "  [PLAYING]" : "");
		auto *item = new QListWidgetItem(line, replayClipsList_);
		item->setData(Qt::UserRole, QVariant::fromValue<qulonglong>(clip->id));
	}
}

void VmixMainWindow::RefreshTriggersList()
{
	triggersList_->clear();
	triggersList_->addItem("lt-1  OnOverlayIn  →  OverlayOut (6000 ms)");
	triggersList_->addItem("media-1  OnTransitionIn  →  AudioMute cam-1 (0 ms)");
}

void VmixMainWindow::RefreshCsvTable()
{
	csvTable_->setRowCount(static_cast<int>(dataBinder_.RowCount()));
	csvTable_->setColumnCount(5);
	csvTable_->setHorizontalHeaderLabels({"Name", "Role", "Home", "Away", "Clock"});

	const char *cols[5] = {"Name", "Role", "Home", "Away", "Clock"};
	for (int r = 0; r < static_cast<int>(dataBinder_.RowCount()); ++r) {
		for (int c = 0; c < 5; ++c) {
			const auto val = dataBinder_.GetValue(static_cast<size_t>(r), cols[c]);
			const QString txt = val ? QString::fromUtf8(val->data(), static_cast<int>(val->size())) : "";
			csvTable_->setItem(r, c, new QTableWidgetItem(txt));
		}
	}
	if (dataBinder_.RowCount() > 0) {
		csvTable_->selectRow(static_cast<int>(dataBinder_.SelectedRow()));
	}
	csvRowLabel_->setText(QString("Row %1/%2").arg(dataBinder_.SelectedRow() + 1).arg(dataBinder_.RowCount()));
}

void VmixMainWindow::RefreshMixIsoTab()
{
	if (mix2StatusLabel_) {
		if (const auto st = mixManager_.GetMix(2)) {
			mix2StatusLabel_->setText(QString("PGM: %1  |  PRV: %2")
							  .arg(QString::fromStdString(st->programUuid),
							       QString::fromStdString(st->previewUuid)));
		}
	}
	if (!isoTable_) {
		return;
	}
	const auto &channels = multiCorderCtrl_.Channels();
	isoTable_->setRowCount(static_cast<int>(channels.size()));
	for (int r = 0; r < static_cast<int>(channels.size()); ++r) {
		const IsoChannelConfig &ch = channels[static_cast<size_t>(r)];
		const QString fmt = (ch.container == IsoContainer::Mkv) ? "MKV"
				    : (ch.container == IsoContainer::Mov) ? "MOV"
									  : "MP4";
		const std::string_view busName = AudioBusMatrix::BusName(ch.audioBus);
		isoTable_->setItem(r, 0, new QTableWidgetItem(QString::fromStdString(ch.sourceUuid)));
		isoTable_->setItem(r, 1, new QTableWidgetItem(QString("BUS %1").arg(QString::fromUtf8(busName.data(), static_cast<int>(busName.size())))));
		isoTable_->setItem(r, 2, new QTableWidgetItem(fmt));
		auto *statusItem = new QTableWidgetItem(ch.recording ? "REC" : "IDLE");
		statusItem->setForeground(ch.recording ? QColor("#4ade80") : QColor("#9ca3af"));
		isoTable_->setItem(r, 3, statusItem);
	}
}

RenderContextState VmixMainWindow::BuildRenderContext() const
{
	RenderContextState ctx;
	ctx.frameTick = frameTick_;
	ctx.replaySpeed = replay_.PlaybackSpeed();
	ctx.replayRecording = replay_.IsRecording();
	ctx.replayQuadView = replay_.IsQuadView();
	ctx.replayAngle = replay_.ActiveAngle();
	ctx.ftbActive = ftbActive_;
	ctx.transitionAlpha = tbarProgress_;

	for (uint8_t slot = 1; slot <= kOverlaySlotCount; ++slot) {
		const auto state = overlays_.GetSlot(slot);
		if (!state || !state->active) {
			continue;
		}
		if (const VmixInputItem *ov = FindInput(QString::fromStdString(state->sourceUuid))) {
			ctx.activeOverlays.push_back(ov);
		}
	}
	return ctx;
}

VmixInputItem *VmixMainWindow::FindInput(const QString &uuid)
{
	for (VmixInputItem &item : inputs_) {
		if (item.uuid == uuid) {
			return &item;
		}
	}
	return nullptr;
}

const VmixInputItem *VmixMainWindow::FindInput(const QString &uuid) const
{
	for (const VmixInputItem &item : inputs_) {
		if (item.uuid == uuid) {
			return &item;
		}
	}
	return nullptr;
}

void VmixMainWindow::LogApiEvent(const QString &line)
{
	if (apiLog_) {
		apiLog_->appendPlainText(QString("[%1] %2").arg(QDateTime::currentDateTime().toString("hh:mm:ss"), line));
	}
}

void VmixMainWindow::OnAnimationTick()
{
	++frameTick_;

	// Deterministic TriggerEngine clock tick.
	triggers_.Tick(frameTick_ * 33);

	// Advance auto-fade if active.
	if (autoFadeRunning_) {
		tbarProgress_ = std::min(1.0f, tbarProgress_ + activeFadeStep_);
		if (tbarProgress_ >= 1.0f) {
			autoFadeRunning_ = false;
			tbarProgress_ = 0.0f;
			std::swap(programUuid_, autoFadeTargetUuid_);
			previewUuid_ = autoFadeTargetUuid_;
			tbarSlider_->blockSignals(true);
			tbarSlider_->setValue(0);
			tbarSlider_->blockSignals(false);
		}
	}

	// Animate realistic audio peak meters.
	float masterLevel = 0.0f;
	for (size_t i = 0; i < audioMeters_.size(); ++i) {
		const AudioMeterEntry &m = audioMeters_[i];
		if (m.isMaster) {
			continue;
		}
		const VmixInputItem *item = FindInput(m.uuid);
		if (!item || item->muted || item->volume == 0) {
			m.barL->setValue(0);
			m.barR->setValue(0);
			continue;
		}
		const double base = (item->uuid == programUuid_) ? 0.72 : 0.32;
		const double wave = 0.22 * std::sin(static_cast<double>(frameTick_) * 0.23 + static_cast<double>(i) * 1.9);
		const double waveR = 0.22 * std::cos(static_cast<double>(frameTick_) * 0.19 + static_cast<double>(i) * 1.3);
		const float gain = static_cast<float>(item->volume) / 100.0f;
		const int lvL = std::clamp(static_cast<int>((base + wave) * gain * 100.0), 0, 100);
		const int lvR = std::clamp(static_cast<int>((base + waveR) * gain * 100.0), 0, 100);
		m.barL->setValue(lvL);
		m.barR->setValue(lvR);
		if (item->uuid == programUuid_) {
			masterLevel = std::max(masterLevel, static_cast<float>(std::max(lvL, lvR)) / 100.0f);
		}
	}
	for (const AudioMeterEntry &m : audioMeters_) {
		if (!m.isMaster) {
			continue;
		}
		const bool masterMuted = m.muteBtn->isChecked();
		const int ml = masterMuted ? 0 : static_cast<int>(masterLevel * 100.0f);
		const int mr = masterMuted ? 0 : std::max(0, ml - 4);
		m.barL->setValue(ml);
		m.barR->setValue(mr);
		programMonitor_->SetAudioLevel(masterMuted ? 0.0f : masterLevel);
	}

	// Update clock and footer timers once per second.
	if (frameTick_ % 30 == 0) {
		clockLabel_->setText(QDateTime::currentDateTime().toString("hh:mm:ss"));
		const uint64_t nowSec = frameTick_ / 30;
		recordBtn_->setText(recording_ ? QString("REC %1").arg(FormatDuration(nowSec - recordStartSec_)) : "Record");
		streamBtn_->setText(streaming_ ? QString("LIVE %1").arg(FormatDuration(nowSec - streamStartSec_)) : "Stream");
		multiCorderBtn_->setText(multiCorder_
						 ? QString("ISO REC (%1)").arg(multiCorderCtrl_.ActiveCount())
						 : "MultiCorder");
	}

	RefreshAllUi();
}

void VmixMainWindow::DoCut(const QString &overrideUuid)
{
	const QString target = overrideUuid.isEmpty() ? previewUuid_ : overrideUuid;
	if (!FindInput(target)) {
		return;
	}
	const QString oldProgram = programUuid_;
	programUuid_ = target;
	if (!oldProgram.isEmpty() && oldProgram != target) {
		previewUuid_ = oldProgram;
	}
	autoFadeRunning_ = false;
	tbarProgress_ = 0.0f;
	tbarSlider_->blockSignals(true);
	tbarSlider_->setValue(0);
	tbarSlider_->blockSignals(false);
	triggers_.Fire(programUuid_.toStdString(), TriggerEventType::OnTransitionIn, frameTick_ * 33);
	LogApiEvent(QString("[CUT] Program -> %1").arg(programUuid_));
	RefreshAllUi();
}

void VmixMainWindow::DoFade(const QString &overrideUuid, uint32_t durationMs)
{
	const QString target = overrideUuid.isEmpty() ? previewUuid_ : overrideUuid;
	if (!FindInput(target) || target == programUuid_) {
		return;
	}
	autoFadeTargetUuid_ = target;
	autoFadeRunning_ = true;
	tbarProgress_ = 0.0f;
	const float frames = std::max(1.0f, static_cast<float>(durationMs) / 33.0f);
	activeFadeStep_ = 1.0f / frames;
	LogApiEvent(QString("[FADE %1ms] -> %2").arg(durationMs).arg(target));
}

void VmixMainWindow::DoStinger(uint8_t stingerIndex, const QString &overrideUuid)
{
	if (!stingers_.IsConfigured(stingerIndex)) {
		return;
	}
	const auto slot = stingers_.Get(stingerIndex);
	LogApiEvent(QString("[STINGER %1] %2ms").arg(stingerIndex).arg(slot->durationMs));
	DoFade(overrideUuid, slot->durationMs);
}

void VmixMainWindow::SetPreviewInput(const QString &uuid)
{
	if (!FindInput(uuid)) {
		return;
	}
	previewUuid_ = uuid;
	RefreshAllUi();
}

void VmixMainWindow::ToggleOverlay(const QString &uuid, uint8_t slot)
{
	overlays_.Toggle(slot, uuid.toStdString(), {OverlayTransitionType::Fade, 300, 1});
	LogApiEvent(QString("[OVERLAY %1] %2 -> %3")
			    .arg(slot)
			    .arg(uuid, overlays_.IsActive(slot) ? "IN" : "OUT"));
	RefreshAllUi();
}

void VmixMainWindow::ToggleMute(const QString &uuid)
{
	if (VmixInputItem *item = FindInput(uuid)) {
		item->muted = !item->muted;
		RefreshAudioTab();
		RefreshAllUi();
	}
}

void VmixMainWindow::RemoveInput(const QString &uuid)
{
	if (inputs_.size() <= 2) {
		return;
	}
	inputs_.erase(std::remove_if(inputs_.begin(), inputs_.end(),
				     [&](const VmixInputItem &item) { return item.uuid == uuid; }),
		      inputs_.end());
	audio_.RemoveSource(uuid.toStdString());
	if (programUuid_ == uuid) {
		programUuid_ = inputs_.front().uuid;
	}
	if (previewUuid_ == uuid) {
		previewUuid_ = inputs_.back().uuid;
	}
	RebuildInputCards();
}

void VmixMainWindow::OpenAddInputDialog()
{
	QDialog dlg(this);
	dlg.setWindowTitle("Input Select — Add Input");
	auto *form = new QFormLayout(&dlg);
	auto *titleEdit = new QLineEdit("Camera — Overhead", &dlg);
	auto *kindCombo = new QComboBox(&dlg);
	kindCombo->addItem("Camera", static_cast<int>(InputKind::Camera));
	kindCombo->addItem("Virtual Set", static_cast<int>(InputKind::VirtualSet));
	kindCombo->addItem("Title / Lower Third", static_cast<int>(InputKind::LowerThird));
	kindCombo->addItem("Scoreboard", static_cast<int>(InputKind::Scoreboard));
	kindCombo->addItem("Video Media", static_cast<int>(InputKind::Media));
	kindCombo->addItem("Color Bars", static_cast<int>(InputKind::ColorBars));
	form->addRow("Title:", titleEdit);
	form->addRow("Type:", kindCombo);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
	connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
	form->addRow(buttons);

	if (dlg.exec() != QDialog::Accepted) {
		return;
	}

	const auto kind = static_cast<InputKind>(kindCombo->currentData().toInt());
	VmixInputItem item;
	item.number = nextInputNumber_++;
	item.uuid = QString("input-%1").arg(item.number);
	item.title = titleEdit->text().trimmed().isEmpty() ? QString("Input %1").arg(item.number) : titleEdit->text().trimmed();
	item.kind = kind;
	item.category = (kind == InputKind::LowerThird || kind == InputKind::Scoreboard) ? InputCategory::Titles
			: (kind == InputKind::Media || kind == InputKind::ColorBars) ? InputCategory::Media
										     : InputCategory::Cameras;
	item.accent = QColor("#0284c7");
	inputs_.push_back(item);
	audio_.RegisterSource(item.uuid.toStdString());
	LogApiEvent(QString("[INPUT] Added %1 (%2)").arg(item.title, InputKindLabel(kind)));
	RebuildInputCards();
}

void VmixMainWindow::OnTBarChanged(int value)
{
	tbarProgress_ = static_cast<float>(value) / 100.0f;
	if (value >= 100 && !previewUuid_.isEmpty()) {
		std::swap(programUuid_, previewUuid_);
		tbarProgress_ = 0.0f;
		tbarSlider_->blockSignals(true);
		tbarSlider_->setValue(0);
		tbarSlider_->blockSignals(false);
		LogApiEvent(QString("[T-BAR] Completed swap -> Program %1").arg(programUuid_));
	}
	RefreshAllUi();
}

void VmixMainWindow::OnCategorySelected(InputCategory category)
{
	activeCategory_ = category;
	for (const auto &pair : categoryBtns_) {
		const bool active = (pair.first == category);
		const QString color = pair.second->property("catColor").toString();
		pair.second->setStyleSheet(
			QString("QPushButton { background-color: %1; border: 1px solid %2; font-weight: 700; "
				"font-size: 9px; color: #ffffff; }")
				.arg(active ? color : "#242424", active ? "#ffffff" : color));
	}
	RebuildInputCards();
}

void VmixMainWindow::OnCsvLoad()
{
	if (dataBinder_.LoadCsv(csvEdit_->toPlainText().toStdString())) {
		dataBinder_.ForceSync();
		RefreshCsvTable();
		RefreshAllUi();
		LogApiEvent("[DATA] Loaded CSV and synced titles");
	} else {
		LogApiEvent("[DATA] Invalid CSV rejected (prior table preserved)");
	}
}

void VmixMainWindow::OnCsvPrev()
{
	if (dataBinder_.PreviousRow(true)) {
		dataBinder_.SyncChanged();
		RefreshCsvTable();
		RefreshAllUi();
	}
}

void VmixMainWindow::OnCsvNext()
{
	if (dataBinder_.NextRow(true)) {
		dataBinder_.SyncChanged();
		RefreshCsvTable();
		RefreshAllUi();
	}
}

void VmixMainWindow::OnReplayRecToggle(bool checked)
{
	if (checked) {
		replay_.StartRecording();
	} else {
		replay_.StopRecording();
	}
	RefreshAllUi();
}

void VmixMainWindow::OnReplayMarkLast(uint32_t durationMs)
{
	const uint64_t nowMs = frameTick_ * 33;
	const auto id = replay_.CreateClipFromLast(durationMs, nowMs, 0x0F,
						   QString("Mark -%1s").arg(durationMs / 1000).toStdString());
	if (id) {
		LogApiEvent(QString("[REPLAY] Saved clip #%1").arg(*id));
		RefreshReplayList();
	}
}

void VmixMainWindow::OnReplayPlaySelected()
{
	QListWidgetItem *sel = replayClipsList_->currentItem();
	if (!sel && replayClipsList_->count() > 0) {
		sel = replayClipsList_->item(0);
	}
	if (!sel) {
		return;
	}
	const uint64_t clipId = sel->data(Qt::UserRole).toULongLong();
	if (replay_.PlayClip(clipId)) {
		DoCut("replay-1");
		RefreshReplayList();
	}
}

void VmixMainWindow::OnPtzCommand(const QString &label, const std::vector<uint8_t> &packet)
{
	qint64 sent = -1;
	if (ptzSocket_) {
		sent = ptzSocket_->writeDatagram(reinterpret_cast<const char *>(packet.data()),
						 static_cast<qint64>(packet.size()),
						 QHostAddress(ptzHost_), ptzPort_);
	}
	const QString hex = BytesToHex(packet);
	const QString status = (sent == static_cast<qint64>(packet.size()))
				       ? QString("UDP sent %1 B -> %2:%3").arg(sent).arg(ptzHost_).arg(ptzPort_)
				       : QString("UDP send failed (%1)").arg(sent);
	ptzHexLabel_->setText(QString("%1  •  %2\n%3").arg(label, status, hex));
	LogApiEvent(QString("[PTZ VISCA] %1 (%2): %3").arg(label, status, hex));
}

void VmixMainWindow::RegisterShortcuts()
{
	auto isTypingInEditor = [this]() {
		QWidget *focused = focusWidget();
		if (!focused || !focused->hasFocus()) {
			return false;
		}
		return qobject_cast<QLineEdit *>(focused) != nullptr ||
		       qobject_cast<QPlainTextEdit *>(focused) != nullptr ||
		       qobject_cast<QSpinBox *>(focused) != nullptr;
	};

	const char *keys[] = {"Space", "F", "F1", "F2", "F3", "F4", "1", "2", "3", "4", "C", "B"};
	for (const char *keyText : keys) {
		auto *sc = new QShortcut(QKeySequence(QLatin1String(keyText)), this);
		sc->setContext(Qt::ApplicationShortcut);
		connect(sc, &QShortcut::activated, this, [this, keyStr = QString::fromLatin1(keyText), isTypingInEditor]() {
			if (isTypingInEditor()) {
				return;
			}
			if (keyStr == "B") {
				ftbBtn_->toggle();
				LogApiEvent(QString("[KEY B] FTB -> %1").arg(ftbActive_ ? "ON" : "OFF"));
				return;
			}
			for (const std::string &query : shortcuts_.Resolve(keyStr.toStdString())) {
				const VmixApiResponse resp = apiRouter_->DispatchQuery(query);
				LogApiEvent(QString("[KEY %1 -> %2] ?%3")
						    .arg(keyStr)
						    .arg(resp.statusCode)
						    .arg(QString::fromStdString(query)));
			}
		});
	}
}

void VmixMainWindow::OnHttpConnection()
{
	while (QTcpSocket *sock = httpServer_->nextPendingConnection()) {
		connect(sock, &QTcpSocket::readyRead, this, [this, sock]() {
			const QByteArray raw = sock->readAll();
			const QString query = ExtractHttpQuery(raw);
			const VmixApiResponse resp = apiRouter_->DispatchQuery(query.toStdString());
			LogApiEvent(QString("[HTTP %1] ?%2").arg(resp.statusCode).arg(query));

			const QByteArray body = QByteArray::fromStdString(resp.body);
			const QByteArray reason = (resp.statusCode == 200) ? "OK"
						  : (resp.statusCode == 404) ? "Not Found"
									     : "Bad Request";
			const QByteArray http = "HTTP/1.1 " + QByteArray::number(resp.statusCode) + " " + reason +
						"\r\nContent-Type: " + QByteArray::fromStdString(resp.contentType) +
						"\r\nContent-Length: " + QByteArray::number(body.size()) +
						"\r\nConnection: close\r\n\r\n" + body;
			sock->write(http);
			sock->disconnectFromHost();
		});
		connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
	}
}

} // namespace obs::vmix::ui
