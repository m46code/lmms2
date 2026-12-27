/*
 * DeviceChainStrip.h - Bitwig / Ableton-style Right-Side Vertical Device Rack Panel
 *
 * Default dock: Right side of the main workspace (scrollable vertically, collapsible
 * via F10 / Shift+D, detachable into a separate floating window synced with WindowWorkspace).
 *
 * Each card displays:
 *   - Header: power LED, title, format/sidechain pill, Open Window pop-out button,
 *     Wet/Dry, Delta, collapse chevron, remove
 *   - Inline mini visual preview slot (SpectrumEQ / WaveformFilter / PitchBlobs / KnobMatrix)
 *   - Bitwig-style 2x4 (8-knob) Remote Controls grid with modulator badges & right-click
 *     automation binding (Alt+A Channel Automation Lane or FL-style Automation Clip)
 *   - Inline "+" insertion buttons between cards and at the end of each section
 *
 * Clean-room original C++17 / Qt implementation for LMMS 1.3.0-alpha.2.
 * Windows 10 MSVC / MinGW-w64 safe (pure ASCII).
 */

#ifndef LMMS_DEVICE_CHAIN_STRIP_H
#define LMMS_DEVICE_CHAIN_STRIP_H

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include "DeviceChainModel.h"
#include "ThemeTweaker.h"

#include <QWidget>

#include <cstddef>
#include <cstdint>

class QLabel;
class QPushButton;
class QScrollArea;
class QVBoxLayout;

namespace lmms::studio
{

class DeviceChainStrip : public QWidget
{
	Q_OBJECT
public:
	explicit DeviceChainStrip(DeviceChainModel* model = nullptr,
		ThemeTweaker* theme = nullptr,
		QWidget* parent = nullptr);

	void setModel(DeviceChainModel* model);
	void setThemeTweaker(ThemeTweaker* theme);
	void setChannelId(std::uint32_t channelId, const QString& channelName = QString());

	// FL Studio Mobile-style per-channel Effects Rack launcher
	void openEffectsRackForChannel(std::uint32_t channelId, const QString& channelName = QString());

	// Whole-panel detach/pop-out into a separate floating window
	void setDetached(bool detached);
	bool isDetached() const;

	void refreshChain();
	void applyTheme();

signals:
	void plusInsertRequested(int slotKind, std::size_t insertIndex);
	void openDeviceGuiRequested(int slotKind, std::uint32_t instanceId);
	void popOutCardRequested(int slotKind, std::uint32_t instanceId);
	void panelDetachToggled(bool detached);
	void deviceSelectionChanged(int slotKind, std::uint32_t instanceId);
	void remoteAutomationRequested(int slotKind, std::uint32_t instanceId,
		std::size_t knobIndex, bool createClip);
	void chainModified();

private:
	QWidget* createDeviceCardWidget(const DeviceCard& card);
	QWidget* createMiniPreviewWidget(const DeviceCard& card);
	QWidget* createRemoteControlsGrid(const DeviceCard& card);
	QWidget* createPlusButtonWidget(const PlusInsertTarget& target);

	DeviceChainModel* m_model = nullptr;
	ThemeTweaker* m_theme = nullptr;
	std::uint32_t m_channelId = 1;
	QLabel* m_channelLabel = nullptr;
	QPushButton* m_detachBtn = nullptr;
	QScrollArea* m_scrollArea = nullptr;
	QWidget* m_rackContainer = nullptr;
	QVBoxLayout* m_rackLayout = nullptr;
};

} // namespace lmms::studio

#endif // LMMS_DEVICE_CHAIN_STRIP_H
