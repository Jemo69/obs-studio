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
#include "DataSourceBinder.hpp"
#include "MixInputManager.hpp"
#include "MultiCorderController.hpp"
#include "OverlayEngine.hpp"
#include "PtzController.hpp"
#include "ReplayController.hpp"
#include "ShortcutManager.hpp"
#include "StingerBank.hpp"
#include "TriggerEngine.hpp"
#include "VmixApiRouter.hpp"

#include "InputCardWidget.hpp"
#include "MonitorRenderer.hpp"
#include "SwitcherTypes.hpp"

#include <QGridLayout>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QTableWidget>
#include <QTcpServer>
#include <QTimer>
#include <QUdpSocket>

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace obs::vmix::ui {

class VmixMainWindow : public QMainWindow {
	Q_OBJECT
public:
	explicit VmixMainWindow(uint16_t apiPort = 8088, uint16_t ptzPort = 52381, QWidget *parent = nullptr);
	~VmixMainWindow() override = default;

	uint16_t ApiPort() const noexcept;

private:
	void RegisterShortcuts();

private slots:
	void OnAnimationTick();
	void OnHttpConnection();
	void DoCut(const QString &overrideUuid = {});
	void DoFade(const QString &overrideUuid = {}, uint32_t durationMs = 500);
	void DoStinger(uint8_t stingerIndex, const QString &overrideUuid = {});
	void SetPreviewInput(const QString &uuid);
	void ToggleOverlay(const QString &uuid, uint8_t slot);
	void ToggleMute(const QString &uuid);
	void RemoveInput(const QString &uuid);
	void OpenAddInputDialog();
	void OnTBarChanged(int value);
	void OnCategorySelected(InputCategory category);
	void OnCsvLoad();
	void OnCsvPrev();
	void OnCsvNext();
	void OnReplayRecToggle(bool checked);
	void OnReplayMarkLast(uint32_t durationMs);
	void OnReplayPlaySelected();
	void OnPtzCommand(const QString &label, const std::vector<uint8_t> &packet);

private:
	void SeedDemoProduction();
	void BuildUi();
	QWidget *BuildTopBar();
	QWidget *BuildStage();
	QWidget *BuildTransitionColumn();
	QWidget *BuildLowerWorkspace();
	QWidget *BuildAudioTab();
	QWidget *BuildReplayTab();
	QWidget *BuildTitlesTab();
	QWidget *BuildPtzTab();
	QWidget *BuildMixIsoTab();
	QWidget *BuildTriggersApiTab();
	QWidget *BuildFooterBar();

	void RebuildInputCards();
	void RefreshAllUi();
	void RefreshAudioTab();
	void RefreshReplayList();
	void RefreshTriggersList();
	void RefreshCsvTable();
	void RefreshMixIsoTab();
	VmixInputItem *FindInput(const QString &uuid);
	const VmixInputItem *FindInput(const QString &uuid) const;
	RenderContextState BuildRenderContext() const;
	void LogApiEvent(const QString &line);

	// Real C++17 vMix core engines.
	OverlayEngine overlays_;
	StingerBank stingers_;
	AudioBusMatrix audio_;
	TriggerEngine triggers_;
	DataSourceBinder dataBinder_;
	ReplayController replay_;
	PtzController ptz_;
	MultiCorderController multiCorderCtrl_;
	MixInputManager mixManager_;
	ShortcutManager shortcuts_;
	std::unique_ptr<VmixApiRouter> apiRouter_;

	// Production state.
	std::vector<VmixInputItem> inputs_{};
	QString previewUuid_;
	QString programUuid_;
	InputCategory activeCategory_ = InputCategory::All;
	uint64_t frameTick_ = 0;
	uint32_t nextInputNumber_ = 1;
	bool ftbActive_ = false;
	bool recording_ = false;
	bool streaming_ = false;
	bool external_ = false;
	bool multiCorder_ = false;
	bool safeAreas_ = false;
	uint64_t streamStartSec_ = 0;
	uint64_t recordStartSec_ = 0;
	float tbarProgress_ = 0.0f;
	float activeFadeStep_ = 0.0f;
	bool autoFadeRunning_ = false;
	QString autoFadeTargetUuid_;

	// Networking & timers.
	QTcpServer *httpServer_ = nullptr;
	QUdpSocket *ptzSocket_ = nullptr;
	QString ptzHost_ = "127.0.0.1";
	uint16_t ptzPort_ = 52381;
	QTimer *animTimer_ = nullptr;

	// Key widgets.
	MonitorWidget *previewMonitor_ = nullptr;
	MonitorWidget *programMonitor_ = nullptr;
	QSlider *tbarSlider_ = nullptr;
	QSpinBox *durationSpin_ = nullptr;
	QPushButton *ftbBtn_ = nullptr;
	std::array<QPushButton *, 8> globalOverlayBtns_{};
	QLabel *clockLabel_ = nullptr;
	QLabel *apiStatusLabel_ = nullptr;
	QLabel *prodStatsLabel_ = nullptr;

	QWidget *cardsContainer_ = nullptr;
	QGridLayout *cardsGrid_ = nullptr;
	std::vector<InputCardWidget *> cardWidgets_{};
	std::vector<std::pair<InputCategory, QPushButton *>> categoryBtns_{};

	// Right-side tabs.
	QTabWidget *sideTabs_ = nullptr;
	struct AudioMeterEntry {
		QProgressBar *barL = nullptr;
		QProgressBar *barR = nullptr;
		QPushButton *muteBtn = nullptr;
		QString uuid;
		bool isMaster = false;
	};
	std::vector<AudioMeterEntry> audioMeters_{};

	QListWidget *replayClipsList_ = nullptr;
	QLabel *replaySpeedLabel_ = nullptr;
	QPushButton *replayRecBtn_ = nullptr;
	QPushButton *replayQuadBtn_ = nullptr;

	QPlainTextEdit *csvEdit_ = nullptr;
	QTableWidget *csvTable_ = nullptr;
	QLabel *csvRowLabel_ = nullptr;

	QLabel *ptzHexLabel_ = nullptr;
	QSpinBox *ptzSpeedSpin_ = nullptr;
	QLabel *ptzTargetLabel_ = nullptr;

	QLabel *mix2StatusLabel_ = nullptr;
	QTableWidget *isoTable_ = nullptr;

	QListWidget *triggersList_ = nullptr;
	QPlainTextEdit *apiLog_ = nullptr;

	QPushButton *recordBtn_ = nullptr;
	QPushButton *streamBtn_ = nullptr;
	QPushButton *multiCorderBtn_ = nullptr;
};

} // namespace obs::vmix::ui
