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

#include "SwitcherTheme.hpp"
#include "VmixMainWindow.hpp"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>

int main(int argc, char *argv[])
{
	QApplication app(argc, argv);
	app.setApplicationName("OBS Studio — vMix Switcher");
	app.setStyleSheet(obs::vmix::ui::theme::BuildStylesheet());

	QCommandLineParser parser;
	parser.setApplicationDescription("OBS Studio vMix-style Live Production Switcher");
	parser.addHelpOption();
	QCommandLineOption portOpt(QStringList() << "p" << "port", "HTTP API port (0 for random).", "port", "8088");
	QCommandLineOption ptzPortOpt(QStringList() << "ptz-port", "VISCA-over-IP UDP target port.", "ptz-port", "52381");
	parser.addOption(portOpt);
	parser.addOption(ptzPortOpt);
	parser.process(app);

	const uint16_t port = static_cast<uint16_t>(parser.value(portOpt).toUInt());
	const uint16_t ptzPort = static_cast<uint16_t>(parser.value(ptzPortOpt).toUInt());
	obs::vmix::ui::VmixMainWindow window(port, ptzPort);
	window.resize(1440, 900);
	window.show();

	return app.exec();
}
