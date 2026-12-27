/*
 * DeviceChainStrip.cpp - Bitwig / Ableton-style Right-Side Vertical Device Rack Panel
 */

#include "DeviceChainStrip.h"

#include <QDial>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace lmms::studio
{

DeviceChainStrip::DeviceChainStrip(DeviceChainModel* model,
	ThemeTweaker* theme,
	QWidget* parent)
	: QWidget(parent)
	, m_model(model)
	, m_theme(theme)
{
	setObjectName("DeviceChainStrip");
	setMinimumWidth(290);
	setMaximumWidth(420);

	auto* root = new QVBoxLayout(this);
	root->setContentsMargins(6, 6, 6, 6);
	root->setSpacing(6);

	// Header: title, channel indicator, Pop-Out/Detach toggle, Refresh
	auto* header = new QHBoxLayout();
	header->setContentsMargins(2, 0, 2, 0);
	header->setSpacing(6);

	m_channelLabel = new QLabel("Device Rack  |  Right  |  F10", this);
	m_channelLabel->setObjectName("DeviceChainHeaderLabel");
	header->addWidget(m_channelLabel, 1);

	m_detachBtn = new QPushButton("Pop Out", this);
	m_detachBtn->setCheckable(true);
	m_detachBtn->setFixedHeight(22);
	m_detachBtn->setToolTip("Detach/dock Right-Side Device Rack as a floating window");
	connect(m_detachBtn, &QPushButton::toggled, this, [this](bool detached) {
		setDetached(detached);
	});
	header->addWidget(m_detachBtn);

	auto* refreshBtn = new QPushButton("Ref", this);
	refreshBtn->setFixedSize(32, 22);
	refreshBtn->setToolTip("Refresh chain");
	connect(refreshBtn, &QPushButton::clicked, this, &DeviceChainStrip::refreshChain);
	header->addWidget(refreshBtn);

	root->addLayout(header);

	// Vertical scrollable rack area
	m_scrollArea = new QScrollArea(this);
	m_scrollArea->setWidgetResizable(true);
	m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	m_scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
	m_scrollArea->setFrameShape(QFrame::NoFrame);

	m_rackContainer = new QWidget(m_scrollArea);
	m_rackLayout = new QVBoxLayout(m_rackContainer);
	m_rackLayout->setContentsMargins(2, 2, 2, 2);
	m_rackLayout->setSpacing(6);
	m_rackLayout->setAlignment(Qt::AlignTop);
	m_scrollArea->setWidget(m_rackContainer);

	root->addWidget(m_scrollArea, 1);

	applyTheme();
	refreshChain();
}

void DeviceChainStrip::setModel(DeviceChainModel* model)
{
	m_model = model;
	if (m_detachBtn != nullptr && m_model != nullptr)
	{
		m_detachBtn->setChecked(m_model->isDetached());
	}
	refreshChain();
}

void DeviceChainStrip::setThemeTweaker(ThemeTweaker* theme)
{
	m_theme = theme;
	applyTheme();
}

void DeviceChainStrip::setChannelId(std::uint32_t channelId, const QString& channelName)
{
	m_channelId = channelId;
	if (m_model != nullptr)
	{
		m_model->selectChannel(channelId);
	}
	if (m_channelLabel != nullptr)
	{
		if (channelName.isEmpty())
		{
			m_channelLabel->setText(QString("Device Rack  |  Ch %1  |  F10").arg(channelId));
		}
		else
		{
			m_channelLabel->setText(QString("Device Rack  |  %1  |  F10").arg(channelName));
		}
	}
	refreshChain();
}

void DeviceChainStrip::openEffectsRackForChannel(std::uint32_t channelId, const QString& channelName)
{
	if (m_model != nullptr)
	{
		m_model->openEffectsRackForChannel(channelId);
	}
	setVisible(true);
	setChannelId(channelId, channelName);
	raise();
}

void DeviceChainStrip::setDetached(bool detached)
{
	if (m_model != nullptr)
	{
		m_model->setDetached(detached);
	}
	setWindowFlag(Qt::Window, detached);
	setWindowFlag(Qt::SubWindow, !detached);
	if (m_detachBtn != nullptr)
	{
		m_detachBtn->setText(detached ? "Dock" : "Pop Out");
	}
	show();
	emit panelDetachToggled(detached);
}

bool DeviceChainStrip::isDetached() const
{
	return (m_model != nullptr) ? m_model->isDetached() : isWindow();
}

void DeviceChainStrip::applyTheme()
{
	if (m_theme != nullptr)
	{
		setStyleSheet(QString::fromStdString(m_theme->moduleStyleSheet("DeviceChainStrip")));
		return;
	}
	setStyleSheet(
		"QWidget#DeviceChainStrip { background-color: #14171C; border-left: 1px solid #2A313C; }"
		"QLabel#DeviceChainHeaderLabel { color: #CBD5E1; font-weight: bold; font-size: 11px; }"
		"QFrame#DeviceCard { background-color: #1C2129; border: 1px solid #2F3744; border-radius: 6px; }"
		"QFrame#DeviceCard[selected=\"true\"] { border: 1px solid #2AD1C9; }"
		"QFrame#DeviceMiniPreview { background-color: #12151B; border: 1px solid #262E3B; border-radius: 4px; }"
		"QPushButton#DevicePlusBtn { background-color: #202630; color: #94A3B8; border: 1px solid #333C4A; border-radius: 4px; font-weight: bold; }"
		"QPushButton#DevicePlusBtn:hover { background-color: #273240; color: #2AD1C9; border-color: #2AD1C9; }"
		"QLabel#DeviceBadge { background-color: #262E3B; color: #9FB0C7; border-radius: 3px; padding: 1px 4px; font-size: 10px; }"
		"QLabel#DeviceModBadge { background-color: #1E3A4A; color: #2AD1C9; border-radius: 2px; padding: 0px 3px; font-size: 9px; }"
	);
}

QWidget* DeviceChainStrip::createPlusButtonWidget(const PlusInsertTarget& target)
{
	auto* btn = new QPushButton(QString::fromStdString("+ " + target.label.substr(target.label.find(' ') + 1)),
		m_rackContainer);
	btn->setObjectName("DevicePlusBtn");
	btn->setToolTip(QString::fromStdString(target.label));
	btn->setFixedHeight(22);
	connect(btn, &QPushButton::clicked, this, [this, target]() {
		emit plusInsertRequested(static_cast<int>(target.kind), target.insertIndex);
	});
	return btn;
}

QWidget* DeviceChainStrip::createMiniPreviewWidget(const DeviceCard& card)
{
	auto* box = new QFrame(m_rackContainer);
	box->setObjectName("DeviceMiniPreview");
	box->setFixedHeight(44);
	auto* lay = new QHBoxLayout(box);
	lay->setContentsMargins(6, 4, 6, 4);

	QString labelText = "Knob Matrix";
	if (card.miniPreview == MiniPreviewType::SpectrumEQ)
	{
		labelText = "Spectrum EQ Curve";
	}
	else if (card.miniPreview == MiniPreviewType::WaveformFilter)
	{
		labelText = "Waveform / Filter";
	}
	else if (card.miniPreview == MiniPreviewType::PitchBlobs)
	{
		labelText = "Pitch Blobs View";
	}
	auto* lbl = new QLabel(labelText, box);
	lbl->setStyleSheet("color: #2AD1C9; font-size: 10px; font-weight: bold;");
	lbl->setAlignment(Qt::AlignCenter);
	lay->addWidget(lbl);
	return box;
}

QWidget* DeviceChainStrip::createRemoteControlsGrid(const DeviceCard& card)
{
	auto* gridWrap = new QWidget(m_rackContainer);
	auto* grid = new QGridLayout(gridWrap);
	grid->setContentsMargins(0, 2, 0, 0);
	grid->setHorizontalSpacing(4);
	grid->setVerticalSpacing(4);

	for (std::size_t i = 0; i < card.remoteControls.size(); ++i)
	{
		const auto& slot = card.remoteControls[i];
		auto* cell = new QWidget(gridWrap);
		auto* v = new QVBoxLayout(cell);
		v->setContentsMargins(0, 0, 0, 0);
		v->setSpacing(1);

		auto* dial = new QDial(cell);
		dial->setRange(0, 100);
		dial->setNotchesVisible(true);
		dial->setFixedSize(32, 32);
		dial->setValue(static_cast<int>(std::lround(std::clamp(slot.normalizedValue, 0.0f, 1.0f) * 100.0f)));
		dial->setToolTip(QString::fromStdString(slot.label) + " (right-click to automate)");
		dial->setContextMenuPolicy(Qt::CustomContextMenu);
		connect(dial, &QDial::valueChanged, this, [this, card, i](int val) {
			if (m_model != nullptr)
			{
				m_model->setRemoteControlValue(card.kind, card.instanceId, i, static_cast<float>(val) / 100.0f);
				emit chainModified();
			}
		});
		connect(dial, &QDial::customContextMenuRequested, this, [this, dial, card, i](const QPoint& pos) {
			QMenu menu(dial);
			QAction* laneAct = menu.addAction("Create Alt+A Automation Lane");
			QAction* clipAct = menu.addAction("Create FL Automation Clip");
			QAction* chosen = menu.exec(dial->mapToGlobal(pos));
			if (chosen == laneAct)
			{
				emit remoteAutomationRequested(static_cast<int>(card.kind), card.instanceId, i, false);
			}
			else if (chosen == clipAct)
			{
				emit remoteAutomationRequested(static_cast<int>(card.kind), card.instanceId, i, true);
			}
		});
		v->addWidget(dial, 0, Qt::AlignHCenter);

		auto* nameLbl = new QLabel(QString::fromStdString(slot.label), cell);
		nameLbl->setAlignment(Qt::AlignCenter);
		nameLbl->setStyleSheet("color: #CBD5E1; font-size: 9px;");
		v->addWidget(nameLbl);

		if (!slot.modulatorBadge.empty())
		{
			auto* modLbl = new QLabel(QString::fromStdString(slot.modulatorBadge), cell);
			modLbl->setObjectName("DeviceModBadge");
			modLbl->setAlignment(Qt::AlignCenter);
			v->addWidget(modLbl, 0, Qt::AlignHCenter);
		}

		const int row = static_cast<int>(i / 4);
		const int col = static_cast<int>(i % 4);
		grid->addWidget(cell, row, col);
	}

	return gridWrap;
}

QWidget* DeviceChainStrip::createDeviceCardWidget(const DeviceCard& card)
{
	auto* frame = new QFrame(m_rackContainer);
	frame->setObjectName("DeviceCard");
	frame->setProperty("selected", card.selected ? "true" : "false");

	auto* layout = new QVBoxLayout(frame);
	layout->setContentsMargins(6, 5, 6, 5);
	layout->setSpacing(4);

	// Header row: Power LED, title, format pill, Open Window pop-out, collapse, remove
	auto* top = new QHBoxLayout();
	top->setContentsMargins(0, 0, 0, 0);
	top->setSpacing(4);

	auto* ledBtn = new QPushButton(card.bypassed ? "O" : "*", frame);
	ledBtn->setObjectName("DevicePowerLed");
	ledBtn->setCheckable(true);
	ledBtn->setChecked(!card.bypassed);
	ledBtn->setFixedSize(18, 18);
	ledBtn->setToolTip(card.bypassed ? "Bypassed (click to enable)" : "Active (click to bypass)");
	connect(ledBtn, &QPushButton::toggled, this, [this, card](bool active) {
		if (m_model != nullptr)
		{
			m_model->setDeviceBypassed(m_channelId, card.kind, card.instanceId, !active);
			emit chainModified();
			refreshChain();
		}
	});
	top->addWidget(ledBtn);

	auto* titleBtn = new QPushButton(QString::fromStdString(card.displayName), frame);
	titleBtn->setObjectName("DeviceTitleBtn");
	titleBtn->setFlat(true);
	titleBtn->setToolTip("Select device");
	connect(titleBtn, &QPushButton::clicked, this, [this, card]() {
		if (m_model != nullptr)
		{
			m_model->selectDevice(card.kind, card.instanceId);
		}
		emit deviceSelectionChanged(static_cast<int>(card.kind), card.instanceId);
		refreshChain();
	});
	top->addWidget(titleBtn, 1);

	auto* badge = new QLabel(QString::fromStdString(card.badgeText), frame);
	badge->setObjectName("DeviceBadge");
	top->addWidget(badge);

	auto* popBtn = new QPushButton("^", frame);
	popBtn->setFixedSize(18, 18);
	popBtn->setToolTip("Pop out to separate floating window");
	connect(popBtn, &QPushButton::clicked, this, [this, card]() {
		if (m_model != nullptr)
		{
			m_model->setCardDetached(m_channelId, card.kind, card.instanceId, !card.detachedWindow);
		}
		emit popOutCardRequested(static_cast<int>(card.kind), card.instanceId);
		emit openDeviceGuiRequested(static_cast<int>(card.kind), card.instanceId);
		refreshChain();
	});
	top->addWidget(popBtn);

	auto* collapseBtn = new QPushButton(card.collapsed ? ">" : "v", frame);
	collapseBtn->setFixedSize(18, 18);
	collapseBtn->setToolTip(card.collapsed ? "Expand device card" : "Collapse device card");
	connect(collapseBtn, &QPushButton::clicked, this, [this, card]() {
		if (m_model != nullptr)
		{
			m_model->setDeviceCollapsed(m_channelId, card.kind, card.instanceId, !card.collapsed);
			refreshChain();
		}
	});
	top->addWidget(collapseBtn);

	auto* removeBtn = new QPushButton("x", frame);
	removeBtn->setFixedSize(18, 18);
	removeBtn->setToolTip("Remove device");
	connect(removeBtn, &QPushButton::clicked, this, [this, card]() {
		if (m_model == nullptr)
		{
			return;
		}
		if (card.kind == DeviceSlotKind::NoteFx)
		{
			m_model->removeNoteFx(m_channelId, card.instanceId);
		}
		else if (card.kind == DeviceSlotKind::Instrument)
		{
			m_model->clearInstrument(m_channelId);
		}
		else
		{
			m_model->removeAudioFx(m_channelId, card.instanceId);
		}
		emit chainModified();
		refreshChain();
	});
	top->addWidget(removeBtn);
	layout->addLayout(top);

	if (!card.collapsed)
	{
		// Inline mini visual preview
		layout->addWidget(createMiniPreviewWidget(card));

		// Compact Wet/Dry + Delta row
		auto* mixRow = new QHBoxLayout();
		mixRow->setContentsMargins(0, 0, 0, 0);
		mixRow->setSpacing(4);

		auto* wetLbl = new QLabel("Wet", frame);
		wetLbl->setStyleSheet("font-size: 10px; color: #94A3B8;");
		mixRow->addWidget(wetLbl);

		auto* wetSlider = new QSlider(Qt::Horizontal, frame);
		wetSlider->setRange(0, 100);
		wetSlider->setValue(static_cast<int>(std::lround(std::clamp(card.wetPercent, 0.0f, 100.0f))));
		connect(wetSlider, &QSlider::valueChanged, this, [this, card](int value) {
			if (m_model != nullptr)
			{
				m_model->setDeviceWetPercent(m_channelId, card.kind, card.instanceId, static_cast<float>(value));
				emit chainModified();
			}
		});
		mixRow->addWidget(wetSlider, 1);

		auto* deltaBtn = new QPushButton("D", frame);
		deltaBtn->setObjectName("DeviceDeltaBtn");
		deltaBtn->setCheckable(true);
		deltaBtn->setChecked(card.deltaSolo);
		deltaBtn->setFixedSize(20, 18);
		deltaBtn->setToolTip("Delta solo (wet - dry)");
		connect(deltaBtn, &QPushButton::toggled, this, [this, card](bool on) {
			if (m_model != nullptr)
			{
				m_model->setDeviceDeltaSolo(m_channelId, card.kind, card.instanceId, on);
				emit chainModified();
			}
		});
		mixRow->addWidget(deltaBtn);
		layout->addLayout(mixRow);

		// Bitwig-style 2x4 Remote Controls knob grid
		layout->addWidget(createRemoteControlsGrid(card));
	}

	return frame;
}

void DeviceChainStrip::refreshChain()
{
	if (m_rackLayout == nullptr)
	{
		return;
	}
	while (QLayoutItem* item = m_rackLayout->takeAt(0))
	{
		if (QWidget* w = item->widget())
		{
			w->deleteLater();
		}
		delete item;
	}

	if (m_model == nullptr)
	{
		m_rackLayout->addWidget(new QLabel("No device rack bound", m_rackContainer));
		return;
	}

	const auto cards = m_model->chainForChannel(m_channelId);
	std::vector<DeviceCard> noteFx;
	std::vector<DeviceCard> inst;
	std::vector<DeviceCard> audioFx;
	for (const auto& c : cards)
	{
		if (c.kind == DeviceSlotKind::NoteFx) { noteFx.push_back(c); }
		else if (c.kind == DeviceSlotKind::Instrument) { inst.push_back(c); }
		else { audioFx.push_back(c); }
	}

	// Note FX section (top)
	for (std::size_t i = 0; i < noteFx.size(); ++i)
	{
		m_rackLayout->addWidget(createPlusButtonWidget({DeviceSlotKind::NoteFx, i, "+ Note FX"}));
		m_rackLayout->addWidget(createDeviceCardWidget(noteFx[i]));
	}
	m_rackLayout->addWidget(createPlusButtonWidget({DeviceSlotKind::NoteFx, noteFx.size(), "+ Note FX"}));

	// Instrument slot
	if (!inst.empty())
	{
		m_rackLayout->addWidget(createDeviceCardWidget(inst.front()));
	}
	else
	{
		m_rackLayout->addWidget(createPlusButtonWidget({DeviceSlotKind::Instrument, 0, "+ Instrument"}));
	}

	// Audio FX section
	for (std::size_t i = 0; i < audioFx.size(); ++i)
	{
		m_rackLayout->addWidget(createPlusButtonWidget({DeviceSlotKind::AudioFx, i, "+ FX"}));
		m_rackLayout->addWidget(createDeviceCardWidget(audioFx[i]));
	}
	m_rackLayout->addWidget(createPlusButtonWidget({DeviceSlotKind::AudioFx, audioFx.size(), "+ FX"}));
	m_rackLayout->addStretch(1);
}

} // namespace lmms::studio
