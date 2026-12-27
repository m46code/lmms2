/*
 * DeviceChainModel.h - Bitwig / Ableton-style Right-Side Vertical Device Rack Panel model
 *
 * Default dock: DeviceChainDock::Right (scrollable vertically, collapsible via F10 / Shift+D,
 * detachable/pop-out into a separate floating window synced with WindowWorkspace).
 *
 * Features per device card:
 *   - Complete signal chain per track/channel:
 *     [Note FX...] -> [Instrument] -> [Audio FX... backed live by ReaperFxChain]
 *   - Inline mini visual preview type (SpectrumEQ / WaveformFilter / PitchBlobs / KnobMatrix)
 *   - Bitwig-style 2x4 (8-knob) Remote Controls grid with modulation depth & modulator badges
 *   - One-click binding of any remote knob to HybridAutomation (Alt+A Lane or FL Clip)
 *   - FL Studio Mobile-style openEffectsRackForChannel(channelId) toggle helper
 *   - Per-card pop-out to separate floating window
 *
 * Pure C++17, zero Qt dependency; Windows 10 MSVC / MinGW-w64 safe (pure ASCII).
 */

#ifndef LMMS_DEVICE_CHAIN_MODEL_H
#define LMMS_DEVICE_CHAIN_MODEL_H

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include "HybridAutomation.h"
#include "InstrumentPicker.h"
#include "PatternManager.h"
#include "ReaperFxChain.h"
#include "WindowWorkspace.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace lmms::studio
{

enum class DeviceChainDock : int
{
	Right = 0,
	Left,
	Bottom,
	Floating
};

enum class DeviceSlotKind : int
{
	NoteFx = 0,
	Instrument,
	AudioFx
};

enum class MiniPreviewType : int
{
	KnobMatrix = 0,
	SpectrumEQ,
	WaveformFilter,
	PitchBlobs
};

struct RemoteControlSlot
{
	std::string label;
	float normalizedValue = 0.5f;   // 0..1
	std::string paramId;
	float modulationDepth = 0.0f;   // -1..+1
	std::string modulatorBadge;     // e.g. "", "LFO", "Env", "Macro", "Alt+A Lane", "FL Clip"
	std::uint32_t automationId = 0; // linked laneId or clipId in HybridAutomation
};

struct NoteFxCatalogEntry
{
	std::string pluginId;
	std::string displayName;
	std::string format;
	std::string vendor;
};

struct DeviceCard
{
	std::uint32_t instanceId = 0;
	DeviceSlotKind kind = DeviceSlotKind::AudioFx;
	std::string pluginId;
	std::string displayName;
	std::string vendor;
	std::string format;       // "Built-in", "VST3", "VST2", "LV2"
	std::string badgeText;    // format or sidechain badge (e.g. "3/4 SC")
	bool bypassed = false;    // false = power LED ON, true = bypassed/OFF
	bool deltaSolo = false;   // true = delta preview
	bool collapsed = false;   // compact header-only strip state
	bool detachedWindow = false; // true when card is popped out into its own window
	float wetPercent = 100.0f;
	bool selected = false;
	std::size_t sectionIndex = 0;
	MiniPreviewType miniPreview = MiniPreviewType::KnobMatrix;
	std::array<RemoteControlSlot, 8> remoteControls{}; // Bitwig-style 2x4 grid
};

struct PlusInsertTarget
{
	DeviceSlotKind kind = DeviceSlotKind::AudioFx;
	std::size_t insertIndex = 0;
	std::string label;        // "+ Note FX", "+ Instrument", "+ FX"
};

class DeviceChainModel
{
public:
	static constexpr std::size_t kAppend = static_cast<std::size_t>(-1);
	static constexpr std::size_t kRemoteControlCount = 8; // 2x4 grid

	explicit DeviceChainModel(ReaperFxChain* fxChain = nullptr,
		WindowWorkspace* workspace = nullptr);

	void bindFxChain(ReaperFxChain* fxChain);
	ReaperFxChain* fxChain() const { return m_fxChain; }
	void bindWorkspace(WindowWorkspace* workspace);
	WindowWorkspace* workspace() const { return m_workspace; }

	// Dock area & detach/pop-out state (default: Right side vertical dock)
	DeviceChainDock dockArea() const { return m_dockArea; }
	void setDockArea(DeviceChainDock area);
	bool isDetached() const { return m_detached; }
	void setDetached(bool detached);
	void toggleDetached();

	// Panel visibility & FL Mobile-style per-channel Effects Rack launcher
	void setVisible(bool visible);
	bool isVisible() const { return m_visible; }
	void toggleVisible();
	void openEffectsRackForChannel(std::uint32_t channelId);

	void selectChannel(std::uint32_t channelId);
	std::uint32_t selectedChannel() const { return m_selectedChannelId; }

	// Selection inside the right-side rack
	void selectDevice(DeviceSlotKind kind, std::uint32_t instanceId);
	void clearSelection();
	bool hasSelection() const { return m_hasSelection; }
	DeviceSlotKind selectedKind() const { return m_selectedKind; }
	std::uint32_t selectedInstanceId() const { return m_selectedInstanceId; }

	// Mini visual preview auto-detection
	static MiniPreviewType autoDetectMiniPreview(const std::string& pluginId,
		const std::string& displayName = "");
	static const char* miniPreviewName(MiniPreviewType type);

	// Note FX section (top of vertical rack)
	std::uint32_t addNoteFx(std::uint32_t channelId, const std::string& pluginId,
		const std::string& displayName, const std::string& format = "Built-in",
		std::size_t insertIndex = kAppend, const std::string& vendor = "LMMS");
	bool removeNoteFx(std::uint32_t channelId, std::uint32_t instanceId);
	bool moveNoteFx(std::uint32_t channelId, std::size_t fromIndex, std::size_t toIndex);

	// Instrument slot (rejects known FX-only plugins such as SpectralQ4)
	static bool isKnownEffectOnlyPlugin(const std::string& pluginId);
	bool setInstrument(std::uint32_t channelId, const std::string& pluginId,
		const std::string& displayName, const std::string& format = "Built-in",
		const InstrumentPicker* picker = nullptr, const std::string& vendor = "LMMS");
	bool clearInstrument(std::uint32_t channelId);
	bool hasInstrument(std::uint32_t channelId) const;

	// Audio FX section (delegates live to ReaperFxChain)
	std::uint32_t addAudioFxAt(std::uint32_t channelId, const std::string& pluginId,
		const std::string& displayName, const std::string& format = "Built-in",
		const std::string& vendor = "", std::size_t insertIndex = kAppend);
	bool removeAudioFx(std::uint32_t channelId, std::uint32_t instanceId);
	bool moveAudioFx(std::uint32_t channelId, std::size_t fromIndex, std::size_t toIndex);

	// Uniform per-device controls (synced live with ReaperFxChain for AudioFx)
	bool setDeviceBypassed(std::uint32_t channelId, DeviceSlotKind kind,
		std::uint32_t instanceId, bool bypassed);
	bool setDeviceWetPercent(std::uint32_t channelId, DeviceSlotKind kind,
		std::uint32_t instanceId, float wetPercent);
	bool setDeviceDeltaSolo(std::uint32_t channelId, DeviceSlotKind kind,
		std::uint32_t instanceId, bool deltaSolo);
	bool setDeviceCollapsed(std::uint32_t channelId, DeviceSlotKind kind,
		std::uint32_t instanceId, bool collapsed);
	bool isDeviceCollapsed(DeviceSlotKind kind, std::uint32_t instanceId) const;

	// Per-card pop-out to separate floating window
	bool setCardDetached(std::uint32_t channelId, DeviceSlotKind kind,
		std::uint32_t instanceId, bool detached);
	bool isCardDetached(DeviceSlotKind kind, std::uint32_t instanceId) const;

	// Bitwig-style 2x4 Remote Control knobs & modulators
	std::array<RemoteControlSlot, 8> remoteControlsForDevice(DeviceSlotKind kind,
		std::uint32_t instanceId, const std::string& pluginId = "") const;
	bool setRemoteControlValue(DeviceSlotKind kind, std::uint32_t instanceId,
		std::size_t knobIndex, float normalizedValue);
	bool setRemoteControlModulation(DeviceSlotKind kind, std::uint32_t instanceId,
		std::size_t knobIndex, float depth, const std::string& badge);
	std::uint32_t bindRemoteToAutomationLane(std::uint32_t channelId, DeviceSlotKind kind,
		std::uint32_t instanceId, std::size_t knobIndex,
		HybridAutomationEngine& automation, const std::string& pluginId = "");
	std::uint32_t bindRemoteToAutomationClip(std::uint32_t channelId, DeviceSlotKind kind,
		std::uint32_t instanceId, std::size_t knobIndex,
		HybridAutomationEngine& automation, PatternManager* patterns = nullptr,
		const std::string& pluginId = "", double lengthBars = 4.0);

	// Complete ordered rack chain & "+" insert targets
	std::vector<DeviceCard> chainForChannel(std::uint32_t channelId) const;
	std::vector<PlusInsertTarget> plusTargetsForChannel(std::uint32_t channelId) const;

	// Layout & drag-and-drop reorder helpers (vertical right-side default + horizontal fallback)
	static std::size_t computeReorderTargetIndex(const std::vector<int>& cardSizes, int dropPos, int gap = 6);
	int totalRackHeight(std::uint32_t channelId, int expandedHeight = 196,
		int collapsedHeight = 36, int plusHeight = 22, int gap = 6) const;
	int totalStripWidth(std::uint32_t channelId, int expandedWidth = 176,
		int collapsedWidth = 52, int plusWidth = 22, int gap = 6) const;

	static std::vector<NoteFxCatalogEntry> defaultNoteFxCatalog();
	static std::string toggleShortcutHint() { return "Shift+D / F10"; }

private:
	struct LocalDeviceState
	{
		std::uint32_t instanceId = 0;
		std::string pluginId;
		std::string displayName;
		std::string vendor;
		std::string format;
		bool bypassed = false;
		bool deltaSolo = false;
		float wetPercent = 100.0f;
	};

	struct ChannelLocalChain
	{
		std::vector<LocalDeviceState> noteFx;
		bool hasInstrument = false;
		LocalDeviceState instrument{};
	};

	static std::uint64_t deviceKey(DeviceSlotKind kind, std::uint32_t instanceId);
	static std::array<RemoteControlSlot, 8> makeDefaultRemotes(const std::string& pluginId);
	std::array<RemoteControlSlot, 8>& ensureRemotes(DeviceSlotKind kind,
		std::uint32_t instanceId, const std::string& pluginId = "");
	LocalDeviceState* findLocalDevice(std::uint32_t channelId, DeviceSlotKind kind, std::uint32_t instanceId);
	void syncWorkspaceDetachState();

	ReaperFxChain* m_fxChain = nullptr;
	WindowWorkspace* m_workspace = nullptr;
	DeviceChainDock m_dockArea = DeviceChainDock::Right;
	bool m_detached = false;
	bool m_visible = true;
	std::uint32_t m_selectedChannelId = 1;
	bool m_hasSelection = false;
	DeviceSlotKind m_selectedKind = DeviceSlotKind::AudioFx;
	std::uint32_t m_selectedInstanceId = 0;
	std::uint32_t m_nextLocalId = 100000;
	std::unordered_map<std::uint32_t, ChannelLocalChain> m_localChains;
	std::unordered_map<std::uint64_t, bool> m_collapsed;
	std::unordered_map<std::uint64_t, bool> m_cardDetached;
	std::unordered_map<std::uint64_t, std::array<RemoteControlSlot, 8>> m_remotes;
};

} // namespace lmms::studio

#endif // LMMS_DEVICE_CHAIN_MODEL_H
