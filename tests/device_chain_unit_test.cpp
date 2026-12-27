#include "DeviceChainModel.h"
#include "HybridAutomation.h"
#include "InstrumentPicker.h"
#include "PatternManager.h"
#include "ReaperFxChain.h"
#include "ThemeTweaker.h"
#include "WindowWorkspace.h"

#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

using namespace lmms::studio;

static void testRightDockDetachAndOpenRack()
{
	ReaperFxChain fx;
	WindowWorkspace ws;
	DeviceChainModel model(&fx, &ws);

	// Default dock is Right side (NOT Bottom)
	assert(model.dockArea() == DeviceChainDock::Right);
	assert(!model.isDetached());
	assert(model.isVisible());

	// Toggle panel off, then FL Mobile-style openEffectsRackForChannel brings it back on ch 4
	model.toggleVisible();
	assert(!model.isVisible());
	model.openEffectsRackForChannel(4);
	assert(model.isVisible());
	assert(model.selectedChannel() == 4);
	assert(ws.findWindow("FxChain") && ws.findWindow("FxChain")->visible);

	// Detach whole rack into floating window synced with WindowWorkspace
	model.setDetached(true);
	assert(model.isDetached());
	assert(model.dockArea() == DeviceChainDock::Floating);
	assert(ws.findWindow("FxChain") && ws.findWindow("FxChain")->detached);

	// Re-dock back to Right
	model.toggleDetached();
	assert(!model.isDetached());
	assert(model.dockArea() == DeviceChainDock::Right);
	assert(ws.findWindow("FxChain") && !ws.findWindow("FxChain")->detached);

	// Switch between channels with separate FX chains
	const auto fxCh1 = fx.addFx(1, "SpectralQ4", "SpectralQ4", "Built-in");
	const auto fxCh2 = fx.addFx(2, "PitchCraft", "PitchCraft", "Built-in");
	assert(fxCh1 != 0 && fxCh2 != 0);
	model.openEffectsRackForChannel(1);
	assert(model.chainForChannel(1).size() == 1);
	assert(model.chainForChannel(1)[0].instanceId == fxCh1);
	model.openEffectsRackForChannel(2);
	assert(model.chainForChannel(2).size() == 1);
	assert(model.chainForChannel(2)[0].instanceId == fxCh2);
}

static void testChainSyncMiniPreviewAndCardDetach()
{
	ReaperFxChain fx;
	DeviceChainModel model(&fx);
	model.selectChannel(3);

	const auto n1 = model.addNoteFx(3, "notefx.arpeggiator", "Arpeggiator", "Built-in");
	assert(n1 != 0);

	// SpectralQ4 is FX-only and must be rejected from the Instrument slot
	assert(!model.setInstrument(3, "SpectralQ4", "SpectralQ4", "Built-in"));
	assert(!model.hasInstrument(3));

	InstrumentPicker picker;
	assert(model.setInstrument(3, "StudioSampler", "StudioSampler", "Built-in", &picker));
	assert(model.hasInstrument(3));

	const auto fx1 = fx.addFx(3, "SpectralQ4", "SpectralQ4", "Built-in", "LMMS");
	const auto fx2 = fx.addFx(3, "PitchCraft", "PitchCraft", "Built-in", "LMMS");
	const auto fx3 = fx.addFx(3, "custom.vst", "Tape Color", "VST3", "Vendor");

	const auto chain = model.chainForChannel(3);
	assert(chain.size() == 5);
	assert(chain[0].kind == DeviceSlotKind::NoteFx && chain[0].miniPreview == MiniPreviewType::KnobMatrix);
	assert(chain[1].kind == DeviceSlotKind::Instrument && chain[1].miniPreview == MiniPreviewType::WaveformFilter);
	assert(chain[2].instanceId == fx1 && chain[2].miniPreview == MiniPreviewType::SpectrumEQ);
	assert(chain[3].instanceId == fx2 && chain[3].miniPreview == MiniPreviewType::PitchBlobs);
	assert(chain[4].instanceId == fx3 && chain[4].miniPreview == MiniPreviewType::KnobMatrix);

	// Per-card pop-out to separate floating window
	assert(model.setCardDetached(3, DeviceSlotKind::AudioFx, fx1, true));
	assert(model.isCardDetached(DeviceSlotKind::AudioFx, fx1));
	assert(model.chainForChannel(3)[2].detachedWindow);
}

static void testRemoteControlsModulationAndAutomation()
{
	ReaperFxChain fx;
	DeviceChainModel model(&fx);
	HybridAutomationEngine automation;
	PatternManager patterns;

	const std::uint32_t ch = 2;
	assert(model.setInstrument(ch, "StudioSampler", "StudioSampler"));
	const auto afx = model.addAudioFxAt(ch, "SpectralQ4", "SpectralQ4", "Built-in");
	assert(afx != 0);

	// 2x4 (8-knob) remote controls grid populated automatically
	auto remotes = model.remoteControlsForDevice(DeviceSlotKind::AudioFx, afx, "SpectralQ4");
	assert(remotes.size() == 8);
	assert(remotes[0].label == "Freq");

	// Set value & modulation depth + badge
	assert(model.setRemoteControlValue(DeviceSlotKind::AudioFx, afx, 1, 0.72f));
	assert(model.setRemoteControlModulation(DeviceSlotKind::AudioFx, afx, 1, -0.45f, "LFO"));
	remotes = model.remoteControlsForDevice(DeviceSlotKind::AudioFx, afx, "SpectralQ4");
	assert(std::abs(remotes[1].normalizedValue - 0.72f) < 1e-4f);
	assert(std::abs(remotes[1].modulationDepth - (-0.45f)) < 1e-4f);
	assert(remotes[1].modulatorBadge == "LFO");

	// Quick one-click bind to Alt+A Channel Automation Lane
	const auto laneId = model.bindRemoteToAutomationLane(ch, DeviceSlotKind::AudioFx, afx, 0, automation, "SpectralQ4");
	assert(laneId != 0);
	remotes = model.remoteControlsForDevice(DeviceSlotKind::AudioFx, afx, "SpectralQ4");
	assert(remotes[0].modulatorBadge == "Alt+A Lane");
	assert(remotes[0].automationId == laneId);

	// Quick one-click bind to FL-style Automation Clip
	const auto clipId = model.bindRemoteToAutomationClip(ch, DeviceSlotKind::AudioFx, afx, 2, automation, &patterns, "SpectralQ4", 4.0);
	assert(clipId != 0);
	remotes = model.remoteControlsForDevice(DeviceSlotKind::AudioFx, afx, "SpectralQ4");
	assert(remotes[2].modulatorBadge == "FL Clip");
	assert(remotes[2].automationId == clipId);
}

static void testInsertReorderControlsAndHeight()
{
	ReaperFxChain fx;
	DeviceChainModel model(&fx);
	const std::uint32_t ch = 1;

	const auto a = model.addAudioFxAt(ch, "fx.a", "FX A", "Built-in", "LMMS", DeviceChainModel::kAppend);
	const auto c = model.addAudioFxAt(ch, "fx.c", "FX C", "VST3", "Vendor", DeviceChainModel::kAppend);
	const auto b = model.addAudioFxAt(ch, "fx.b", "FX B", "VST2", "Vendor", 1);
	auto slots = fx.slotsForChannel(ch);
	assert(slots[0].instanceId == a && slots[1].instanceId == b && slots[2].instanceId == c);

	assert(model.moveAudioFx(ch, 2, 0));
	slots = fx.slotsForChannel(ch);
	assert(slots[0].instanceId == c && slots[1].instanceId == a && slots[2].instanceId == b);

	assert(model.setDeviceBypassed(ch, DeviceSlotKind::AudioFx, a, true));
	assert(fx.findFx(ch, a)->bypassed);
	assert(model.setDeviceWetPercent(ch, DeviceSlotKind::AudioFx, a, 42.5f));
	assert(std::abs(fx.findFx(ch, a)->wetPercent - 42.5f) < 1e-4f);
	assert(model.setDeviceDeltaSolo(ch, DeviceSlotKind::AudioFx, a, true));
	assert(fx.findFx(ch, a)->deltaSolo);

	FxPinRouting sc;
	sc.configureSidechain34();
	assert(fx.setFxPinRouting(ch, a, sc));
	assert(model.chainForChannel(ch)[1].badgeText.find("3/4 SC") != std::string::npos);

	const int hExpanded = model.totalRackHeight(ch);
	assert(model.setDeviceCollapsed(ch, DeviceSlotKind::AudioFx, a, true));
	const int hCollapsed = model.totalRackHeight(ch);
	assert(hCollapsed < hExpanded);

	const std::vector<int> heights = {196, 36, 196};
	assert(DeviceChainModel::computeReorderTargetIndex(heights, 20, 6) == 0);
	assert(DeviceChainModel::computeReorderTargetIndex(heights, 215, 6) == 1);
	assert(DeviceChainModel::computeReorderTargetIndex(heights, 400, 6) == 2);

	assert(model.removeAudioFx(ch, a));
	assert(fx.slotsForChannel(ch).size() == 2);
}

static void testThemeTweakerDeviceChainIntegration()
{
	ThemeTweaker theme;
	theme.setActiveMode(ActiveThemeMode::Global);
	const std::string globalQss = theme.moduleStyleSheet("DeviceChainStrip");
	assert(globalQss.find("DeviceChainStrip") != std::string::npos);
	assert(globalQss.find("DeviceCard") != std::string::npos);
	assert(globalQss.find("DevicePlusBtn") != std::string::npos);

	theme.setActiveMode(ActiveThemeMode::PerElement);
	theme.setColorToken("devicechain.card_selected_border", {0xFF, 0x55, 0x33, 0xFF}, false);
	const std::string perElemQss = theme.moduleStyleSheet("DeviceChainStrip");
	assert(perElemQss.find("#FF5533") != std::string::npos ||
	       perElemQss.find("#ff5533") != std::string::npos);
}

int main()
{
	testRightDockDetachAndOpenRack();
	std::cout << "[PASS] 1. Default Right dock, detach sync & openEffectsRackForChannel\n";
	testChainSyncMiniPreviewAndCardDetach();
	std::cout << "[PASS] 2. Chain sync, miniPreviewType auto-detect & card pop-out\n";
	testRemoteControlsModulationAndAutomation();
	std::cout << "[PASS] 3. Bitwig 2x4 Remote Controls, modulators & Alt+A/FL Clip binding\n";
	testInsertReorderControlsAndHeight();
	std::cout << "[PASS] 4. Insert at '+' index, reorder, controls, 3/4 SC & rack height\n";
	testThemeTweakerDeviceChainIntegration();
	std::cout << "[PASS] 5. ThemeTweaker devicechain.* tokens & QSS (Global/PerElement)\n";
	std::cout << "ALL 5/5 DeviceChain C++17 unit test groups PASSED!\n";
	return 0;
}
