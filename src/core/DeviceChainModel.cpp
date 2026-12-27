/*
 * DeviceChainModel.cpp - Bitwig / Ableton-style Right-Side Vertical Device Rack Panel model
 */

#include "DeviceChainModel.h"

#include <algorithm>
#include <cctype>

namespace lmms::studio
{

namespace
{

std::string toLowerAscii(std::string s)
{
	std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
		return static_cast<char>(std::tolower(c));
	});
	return s;
}

float clamp01(float v)
{
	return std::clamp(v, 0.0f, 1.0f);
}

float clampWet(float w)
{
	return std::clamp(w, 0.0f, 100.0f);
}

} // namespace

DeviceChainModel::DeviceChainModel(ReaperFxChain* fxChain, WindowWorkspace* workspace)
	: m_fxChain(fxChain)
	, m_workspace(workspace)
{
}

void DeviceChainModel::bindFxChain(ReaperFxChain* fxChain)
{
	m_fxChain = fxChain;
}

void DeviceChainModel::bindWorkspace(WindowWorkspace* workspace)
{
	m_workspace = workspace;
	syncWorkspaceDetachState();
}

void DeviceChainModel::syncWorkspaceDetachState()
{
	if (m_workspace == nullptr)
	{
		return;
	}
	m_workspace->setWindowDetached("FxChain", m_detached);
	m_workspace->setWindowVisible("FxChain", m_visible);
}

void DeviceChainModel::setDockArea(DeviceChainDock area)
{
	m_dockArea = area;
	m_detached = (area == DeviceChainDock::Floating);
	syncWorkspaceDetachState();
}

void DeviceChainModel::setDetached(bool detached)
{
	m_detached = detached;
	m_dockArea = detached ? DeviceChainDock::Floating : DeviceChainDock::Right;
	syncWorkspaceDetachState();
}

void DeviceChainModel::toggleDetached()
{
	setDetached(!m_detached);
}

void DeviceChainModel::setVisible(bool visible)
{
	m_visible = visible;
	if (m_workspace != nullptr)
	{
		m_workspace->setWindowVisible("FxChain", m_visible);
	}
}

void DeviceChainModel::toggleVisible()
{
	setVisible(!m_visible);
}

void DeviceChainModel::openEffectsRackForChannel(std::uint32_t channelId)
{
	m_selectedChannelId = channelId;
	m_hasSelection = false;
	m_selectedInstanceId = 0;
	m_visible = true;
	if (m_workspace != nullptr)
	{
		m_workspace->setWindowVisible("FxChain", true);
		m_workspace->bringToFront("FxChain");
	}
}

void DeviceChainModel::selectChannel(std::uint32_t channelId)
{
	m_selectedChannelId = channelId;
	m_hasSelection = false;
	m_selectedInstanceId = 0;
}

void DeviceChainModel::selectDevice(DeviceSlotKind kind, std::uint32_t instanceId)
{
	m_hasSelection = true;
	m_selectedKind = kind;
	m_selectedInstanceId = instanceId;
}

void DeviceChainModel::clearSelection()
{
	m_hasSelection = false;
	m_selectedInstanceId = 0;
}

std::uint64_t DeviceChainModel::deviceKey(DeviceSlotKind kind, std::uint32_t instanceId)
{
	return (static_cast<std::uint64_t>(static_cast<int>(kind)) << 32) |
	       static_cast<std::uint64_t>(instanceId);
}

MiniPreviewType DeviceChainModel::autoDetectMiniPreview(const std::string& pluginId,
	const std::string& displayName)
{
	const std::string a = toLowerAscii(pluginId);
	const std::string b = toLowerAscii(displayName);
	if (a.find("spectralq4") != std::string::npos || b.find("spectralq4") != std::string::npos ||
	    a.find("eq") != std::string::npos)
	{
		return MiniPreviewType::SpectrumEQ;
	}
	if (a.find("studiosampler") != std::string::npos || b.find("studiosampler") != std::string::npos ||
	    a.find("sampler") != std::string::npos || a.find("granul") != std::string::npos)
	{
		return MiniPreviewType::WaveformFilter;
	}
	if (a.find("pitchcraft") != std::string::npos || b.find("pitchcraft") != std::string::npos ||
	    a.find("pitch") != std::string::npos)
	{
		return MiniPreviewType::PitchBlobs;
	}
	return MiniPreviewType::KnobMatrix;
}

const char* DeviceChainModel::miniPreviewName(MiniPreviewType type)
{
	switch (type)
	{
		case MiniPreviewType::SpectrumEQ: return "SpectrumEQ";
		case MiniPreviewType::WaveformFilter: return "WaveformFilter";
		case MiniPreviewType::PitchBlobs: return "PitchBlobs";
		default: return "KnobMatrix";
	}
}

std::array<RemoteControlSlot, 8> DeviceChainModel::makeDefaultRemotes(const std::string& pluginId)
{
	const MiniPreviewType preview = autoDetectMiniPreview(pluginId);
	if (preview == MiniPreviewType::SpectrumEQ)
	{
		return {{
			{"Freq", 0.50f, "band0.freq", 0.0f, "", 0},
			{"Gain", 0.50f, "band0.gain", 0.0f, "", 0},
			{"Q", 0.35f, "band0.q", 0.0f, "", 0},
			{"Dyn Range", 0.50f, "band0.dynRange", 0.0f, "", 0},
			{"Tilt", 0.50f, "eq.tilt", 0.0f, "", 0},
			{"Density", 0.0f, "eq.spectralDensity", 0.0f, "", 0},
			{"Output", 0.75f, "eq.outputGain", 0.0f, "", 0},
			{"Mix", 1.0f, "fx.wet", 0.0f, "", 0}
		}};
	}
	if (preview == MiniPreviewType::WaveformFilter)
	{
		return {{
			{"Cutoff", 0.85f, "filter.cutoff", 0.0f, "", 0},
			{"Res", 0.25f, "filter.res", 0.0f, "", 0},
			{"Attack", 0.05f, "volEnv.attackMs", 0.0f, "", 0},
			{"Release", 0.25f, "volEnv.releaseMs", 0.0f, "", 0},
			{"CRF", 0.0f, "smp.crf", 0.0f, "", 0},
			{"Pogo", 0.50f, "smp.pogo", 0.0f, "", 0},
			{"Ring Mix", 0.0f, "smp.ringModMix", 0.0f, "", 0},
			{"Grain Spc", 0.50f, "gran.grainSpacing", 0.0f, "", 0}
		}};
	}
	if (preview == MiniPreviewType::PitchBlobs)
	{
		return {{
			{"Correction", 0.80f, "pitch.correction", 0.0f, "", 0},
			{"Drift", 0.40f, "pitch.drift", 0.0f, "", 0},
			{"Formant", 0.50f, "pitch.formant", 0.0f, "", 0},
			{"Sibilance", 0.35f, "pitch.sibilance", 0.0f, "", 0},
			{"Transition", 0.50f, "pitch.transition", 0.0f, "", 0},
			{"Attack Spd", 0.50f, "pitch.attackSpeed", 0.0f, "", 0},
			{"Level", 0.75f, "pitch.level", 0.0f, "", 0},
			{"Mix", 1.0f, "fx.wet", 0.0f, "", 0}
		}};
	}
	return {{
		{"Macro 1", 0.50f, "macro.1", 0.0f, "", 0},
		{"Macro 2", 0.50f, "macro.2", 0.0f, "", 0},
		{"Macro 3", 0.50f, "macro.3", 0.0f, "", 0},
		{"Macro 4", 0.50f, "macro.4", 0.0f, "", 0},
		{"Macro 5", 0.50f, "macro.5", 0.0f, "", 0},
		{"Macro 6", 0.50f, "macro.6", 0.0f, "", 0},
		{"Macro 7", 0.50f, "macro.7", 0.0f, "", 0},
		{"Mix", 1.0f, "fx.wet", 0.0f, "", 0}
	}};
}

std::array<RemoteControlSlot, 8>& DeviceChainModel::ensureRemotes(DeviceSlotKind kind,
	std::uint32_t instanceId, const std::string& pluginId)
{
	const std::uint64_t k = deviceKey(kind, instanceId);
	auto it = m_remotes.find(k);
	if (it == m_remotes.end())
	{
		it = m_remotes.emplace(k, makeDefaultRemotes(pluginId)).first;
	}
	return it->second;
}

std::array<RemoteControlSlot, 8> DeviceChainModel::remoteControlsForDevice(
	DeviceSlotKind kind, std::uint32_t instanceId, const std::string& pluginId) const
{
	const std::uint64_t k = deviceKey(kind, instanceId);
	auto it = m_remotes.find(k);
	if (it != m_remotes.end())
	{
		return it->second;
	}
	return makeDefaultRemotes(pluginId);
}

bool DeviceChainModel::setRemoteControlValue(DeviceSlotKind kind, std::uint32_t instanceId,
	std::size_t knobIndex, float normalizedValue)
{
	if (knobIndex >= kRemoteControlCount)
	{
		return false;
	}
	auto& remotes = ensureRemotes(kind, instanceId);
	remotes[knobIndex].normalizedValue = clamp01(normalizedValue);
	return true;
}

bool DeviceChainModel::setRemoteControlModulation(DeviceSlotKind kind, std::uint32_t instanceId,
	std::size_t knobIndex, float depth, const std::string& badge)
{
	if (knobIndex >= kRemoteControlCount)
	{
		return false;
	}
	auto& remotes = ensureRemotes(kind, instanceId);
	remotes[knobIndex].modulationDepth = std::clamp(depth, -1.0f, 1.0f);
	remotes[knobIndex].modulatorBadge = badge;
	return true;
}

std::uint32_t DeviceChainModel::bindRemoteToAutomationLane(std::uint32_t channelId,
	DeviceSlotKind kind, std::uint32_t instanceId, std::size_t knobIndex,
	HybridAutomationEngine& automation, const std::string& pluginId)
{
	if (knobIndex >= kRemoteControlCount)
	{
		return 0;
	}
	auto& remotes = ensureRemotes(kind, instanceId, pluginId);
	auto& slot = remotes[knobIndex];
	AutomationTarget target;
	target.scope = (kind == DeviceSlotKind::Instrument) ? AutomationTargetScope::Instrument : AutomationTargetScope::PluginFX;
	target.targetName = pluginId.empty() ? ("Ch" + std::to_string(channelId)) : pluginId;
	target.paramName = slot.paramId.empty() ? ("macro." + std::to_string(knobIndex + 1)) : slot.paramId;
	const std::uint32_t laneId = automation.createInlineLane(channelId, target);
	slot.automationId = laneId;
	slot.modulatorBadge = "Alt+A Lane";
	if (slot.modulationDepth == 0.0f)
	{
		slot.modulationDepth = 1.0f;
	}
	return laneId;
}

std::uint32_t DeviceChainModel::bindRemoteToAutomationClip(std::uint32_t channelId,
	DeviceSlotKind kind, std::uint32_t instanceId, std::size_t knobIndex,
	HybridAutomationEngine& automation, PatternManager* patterns,
	const std::string& pluginId, double lengthBars)
{
	if (knobIndex >= kRemoteControlCount)
	{
		return 0;
	}
	auto& remotes = ensureRemotes(kind, instanceId, pluginId);
	auto& slot = remotes[knobIndex];
	AutomationTarget target;
	target.scope = (kind == DeviceSlotKind::Instrument) ? AutomationTargetScope::Instrument : AutomationTargetScope::PluginFX;
	target.targetName = pluginId.empty() ? ("Ch" + std::to_string(channelId)) : pluginId;
	target.paramName = slot.paramId.empty() ? ("macro." + std::to_string(knobIndex + 1)) : slot.paramId;
	const std::uint32_t clipId = automation.createAutomationClip(
		patterns, slot.label + " Auto", target, lengthBars);
	slot.automationId = clipId;
	slot.modulatorBadge = "FL Clip";
	if (slot.modulationDepth == 0.0f)
	{
		slot.modulationDepth = 1.0f;
	}
	return clipId;
}

DeviceChainModel::LocalDeviceState* DeviceChainModel::findLocalDevice(
	std::uint32_t channelId, DeviceSlotKind kind, std::uint32_t instanceId)
{
	auto it = m_localChains.find(channelId);
	if (it == m_localChains.end())
	{
		return nullptr;
	}
	if (kind == DeviceSlotKind::Instrument)
	{
		if (it->second.hasInstrument && it->second.instrument.instanceId == instanceId)
		{
			return &it->second.instrument;
		}
		return nullptr;
	}
	if (kind == DeviceSlotKind::NoteFx)
	{
		for (auto& slot : it->second.noteFx)
		{
			if (slot.instanceId == instanceId)
			{
				return &slot;
			}
		}
	}
	return nullptr;
}

std::uint32_t DeviceChainModel::addNoteFx(std::uint32_t channelId,
	const std::string& pluginId,
	const std::string& displayName,
	const std::string& format,
	std::size_t insertIndex,
	const std::string& vendor)
{
	if (pluginId.empty())
	{
		return 0;
	}
	LocalDeviceState s;
	s.instanceId = m_nextLocalId++;
	s.pluginId = pluginId;
	s.displayName = displayName.empty() ? pluginId : displayName;
	s.vendor = vendor;
	s.format = format.empty() ? "Built-in" : format;
	s.wetPercent = 100.0f;
	const std::uint32_t id = s.instanceId;
	ensureRemotes(DeviceSlotKind::NoteFx, id, pluginId);

	auto& list = m_localChains[channelId].noteFx;
	if (insertIndex >= list.size())
	{
		list.push_back(std::move(s));
		return id;
	}
	list.insert(list.begin() + static_cast<std::ptrdiff_t>(insertIndex), std::move(s));
	return id;
}

bool DeviceChainModel::removeNoteFx(std::uint32_t channelId, std::uint32_t instanceId)
{
	auto it = m_localChains.find(channelId);
	if (it == m_localChains.end())
	{
		return false;
	}
	auto& list = it->second.noteFx;
	const auto oldSize = list.size();
	list.erase(std::remove_if(list.begin(), list.end(), [&](const LocalDeviceState& d) {
		return d.instanceId == instanceId;
	}), list.end());
	const std::uint64_t k = deviceKey(DeviceSlotKind::NoteFx, instanceId);
	m_collapsed.erase(k);
	m_cardDetached.erase(k);
	m_remotes.erase(k);
	if (m_hasSelection && m_selectedKind == DeviceSlotKind::NoteFx && m_selectedInstanceId == instanceId)
	{
		clearSelection();
	}
	return list.size() != oldSize;
}

bool DeviceChainModel::moveNoteFx(std::uint32_t channelId, std::size_t fromIndex, std::size_t toIndex)
{
	auto it = m_localChains.find(channelId);
	if (it == m_localChains.end())
	{
		return false;
	}
	auto& list = it->second.noteFx;
	if (fromIndex >= list.size() || toIndex >= list.size())
	{
		return false;
	}
	if (fromIndex == toIndex)
	{
		return true;
	}
	LocalDeviceState item = std::move(list[fromIndex]);
	list.erase(list.begin() + static_cast<std::ptrdiff_t>(fromIndex));
	list.insert(list.begin() + static_cast<std::ptrdiff_t>(toIndex), std::move(item));
	return true;
}

bool DeviceChainModel::isKnownEffectOnlyPlugin(const std::string& pluginId)
{
	const std::string low = toLowerAscii(pluginId);
	static const char* const kFxOnly[] = {
		"spectralq4",
		"pitchcraft",
		"eq",
		"reverb",
		"delay",
		"compressor",
		"limiter",
		"flanger",
		"chorus",
		"phaser",
		"waveshaper",
		"amplifier",
		"bitcrush",
		"dualfilter"
	};
	for (const char* name : kFxOnly)
	{
		if (low == name)
		{
			return true;
		}
	}
	return false;
}

bool DeviceChainModel::setInstrument(std::uint32_t channelId,
	const std::string& pluginId,
	const std::string& displayName,
	const std::string& format,
	const InstrumentPicker* picker,
	const std::string& vendor)
{
	if (pluginId.empty() || isKnownEffectOnlyPlugin(pluginId))
	{
		return false;
	}
	if (picker != nullptr)
	{
		const InstrumentEntry* e = picker->findEntry(pluginId);
		if (e == nullptr || e->category != PluginCategory::Instrument)
		{
			return false;
		}
	}

	auto& ch = m_localChains[channelId];
	ch.hasInstrument = true;
	ch.instrument.instanceId = m_nextLocalId++;
	ch.instrument.pluginId = pluginId;
	ch.instrument.displayName = displayName.empty() ? pluginId : displayName;
	ch.instrument.vendor = vendor;
	ch.instrument.format = format.empty() ? "Built-in" : format;
	ch.instrument.bypassed = false;
	ch.instrument.deltaSolo = false;
	ch.instrument.wetPercent = 100.0f;
	ensureRemotes(DeviceSlotKind::Instrument, ch.instrument.instanceId, pluginId);
	return true;
}

bool DeviceChainModel::clearInstrument(std::uint32_t channelId)
{
	auto it = m_localChains.find(channelId);
	if (it == m_localChains.end() || !it->second.hasInstrument)
	{
		return false;
	}
	const std::uint32_t oldId = it->second.instrument.instanceId;
	const std::uint64_t k = deviceKey(DeviceSlotKind::Instrument, oldId);
	it->second.hasInstrument = false;
	it->second.instrument = LocalDeviceState{};
	m_collapsed.erase(k);
	m_cardDetached.erase(k);
	m_remotes.erase(k);
	if (m_hasSelection && m_selectedKind == DeviceSlotKind::Instrument && m_selectedInstanceId == oldId)
	{
		clearSelection();
	}
	return true;
}

bool DeviceChainModel::hasInstrument(std::uint32_t channelId) const
{
	auto it = m_localChains.find(channelId);
	return (it != m_localChains.end()) && it->second.hasInstrument;
}

std::uint32_t DeviceChainModel::addAudioFxAt(std::uint32_t channelId,
	const std::string& pluginId,
	const std::string& displayName,
	const std::string& format,
	const std::string& vendor,
	std::size_t insertIndex)
{
	if (m_fxChain == nullptr || pluginId.empty())
	{
		return 0;
	}
	const std::uint32_t id = m_fxChain->addFx(
		channelId, pluginId, displayName, format.empty() ? "Built-in" : format, vendor);
	if (id == 0)
	{
		return 0;
	}
	ensureRemotes(DeviceSlotKind::AudioFx, id, pluginId);
	const auto& slots = m_fxChain->slotsForChannel(channelId);
	if (!slots.empty() && insertIndex < slots.size() - 1)
	{
		m_fxChain->moveFx(channelId, slots.size() - 1, insertIndex);
	}
	return id;
}

bool DeviceChainModel::removeAudioFx(std::uint32_t channelId, std::uint32_t instanceId)
{
	if (m_fxChain == nullptr)
	{
		return false;
	}
	const bool ok = m_fxChain->removeFx(channelId, instanceId);
	if (ok)
	{
		const std::uint64_t k = deviceKey(DeviceSlotKind::AudioFx, instanceId);
		m_collapsed.erase(k);
		m_cardDetached.erase(k);
		m_remotes.erase(k);
		if (m_hasSelection && m_selectedKind == DeviceSlotKind::AudioFx && m_selectedInstanceId == instanceId)
		{
			clearSelection();
		}
	}
	return ok;
}

bool DeviceChainModel::moveAudioFx(std::uint32_t channelId, std::size_t fromIndex, std::size_t toIndex)
{
	if (m_fxChain == nullptr)
	{
		return false;
	}
	return m_fxChain->moveFx(channelId, fromIndex, toIndex);
}

bool DeviceChainModel::setDeviceBypassed(std::uint32_t channelId, DeviceSlotKind kind,
	std::uint32_t instanceId, bool bypassed)
{
	if (kind == DeviceSlotKind::AudioFx)
	{
		return (m_fxChain != nullptr) && m_fxChain->setFxBypassed(channelId, instanceId, bypassed);
	}
	LocalDeviceState* dev = findLocalDevice(channelId, kind, instanceId);
	if (dev == nullptr)
	{
		return false;
	}
	dev->bypassed = bypassed;
	return true;
}

bool DeviceChainModel::setDeviceWetPercent(std::uint32_t channelId, DeviceSlotKind kind,
	std::uint32_t instanceId, float wetPercent)
{
	if (kind == DeviceSlotKind::AudioFx)
	{
		return (m_fxChain != nullptr) && m_fxChain->setFxWetPercent(channelId, instanceId, wetPercent);
	}
	LocalDeviceState* dev = findLocalDevice(channelId, kind, instanceId);
	if (dev == nullptr)
	{
		return false;
	}
	dev->wetPercent = clampWet(wetPercent);
	return true;
}

bool DeviceChainModel::setDeviceDeltaSolo(std::uint32_t channelId, DeviceSlotKind kind,
	std::uint32_t instanceId, bool deltaSolo)
{
	if (kind == DeviceSlotKind::AudioFx)
	{
		return (m_fxChain != nullptr) && m_fxChain->setFxDeltaSolo(channelId, instanceId, deltaSolo);
	}
	LocalDeviceState* dev = findLocalDevice(channelId, kind, instanceId);
	if (dev == nullptr)
	{
		return false;
	}
	dev->deltaSolo = deltaSolo;
	return true;
}

bool DeviceChainModel::setDeviceCollapsed(std::uint32_t channelId, DeviceSlotKind kind,
	std::uint32_t instanceId, bool collapsed)
{
	if (kind == DeviceSlotKind::AudioFx)
	{
		if (m_fxChain == nullptr || m_fxChain->findFx(channelId, instanceId) == nullptr)
		{
			return false;
		}
	}
	else if (findLocalDevice(channelId, kind, instanceId) == nullptr)
	{
		return false;
	}
	m_collapsed[deviceKey(kind, instanceId)] = collapsed;
	return true;
}

bool DeviceChainModel::isDeviceCollapsed(DeviceSlotKind kind, std::uint32_t instanceId) const
{
	auto it = m_collapsed.find(deviceKey(kind, instanceId));
	return (it != m_collapsed.end()) && it->second;
}

bool DeviceChainModel::setCardDetached(std::uint32_t channelId, DeviceSlotKind kind,
	std::uint32_t instanceId, bool detached)
{
	if (kind == DeviceSlotKind::AudioFx)
	{
		if (m_fxChain == nullptr || m_fxChain->findFx(channelId, instanceId) == nullptr)
		{
			return false;
		}
	}
	else if (findLocalDevice(channelId, kind, instanceId) == nullptr)
	{
		return false;
	}
	m_cardDetached[deviceKey(kind, instanceId)] = detached;
	return true;
}

bool DeviceChainModel::isCardDetached(DeviceSlotKind kind, std::uint32_t instanceId) const
{
	auto it = m_cardDetached.find(deviceKey(kind, instanceId));
	return (it != m_cardDetached.end()) && it->second;
}

std::vector<DeviceCard> DeviceChainModel::chainForChannel(std::uint32_t channelId) const
{
	std::vector<DeviceCard> out;
	auto it = m_localChains.find(channelId);
	if (it != m_localChains.end())
	{
		// 1. Note FX
		for (std::size_t i = 0; i < it->second.noteFx.size(); ++i)
		{
			const auto& d = it->second.noteFx[i];
			DeviceCard c;
			c.instanceId = d.instanceId;
			c.kind = DeviceSlotKind::NoteFx;
			c.pluginId = d.pluginId;
			c.displayName = d.displayName;
			c.vendor = d.vendor;
			c.format = d.format;
			c.badgeText = d.format;
			c.bypassed = d.bypassed;
			c.deltaSolo = d.deltaSolo;
			c.collapsed = isDeviceCollapsed(DeviceSlotKind::NoteFx, d.instanceId);
			c.detachedWindow = isCardDetached(DeviceSlotKind::NoteFx, d.instanceId);
			c.wetPercent = d.wetPercent;
			c.selected = m_hasSelection && m_selectedKind == DeviceSlotKind::NoteFx &&
			             m_selectedInstanceId == d.instanceId;
			c.sectionIndex = i;
			c.miniPreview = autoDetectMiniPreview(d.pluginId, d.displayName);
			c.remoteControls = remoteControlsForDevice(DeviceSlotKind::NoteFx, d.instanceId, d.pluginId);
			out.push_back(std::move(c));
		}

		// 2. Instrument
		if (it->second.hasInstrument)
		{
			const auto& d = it->second.instrument;
			DeviceCard c;
			c.instanceId = d.instanceId;
			c.kind = DeviceSlotKind::Instrument;
			c.pluginId = d.pluginId;
			c.displayName = d.displayName;
			c.vendor = d.vendor;
			c.format = d.format;
			c.badgeText = d.format;
			c.bypassed = d.bypassed;
			c.deltaSolo = d.deltaSolo;
			c.collapsed = isDeviceCollapsed(DeviceSlotKind::Instrument, d.instanceId);
			c.detachedWindow = isCardDetached(DeviceSlotKind::Instrument, d.instanceId);
			c.wetPercent = d.wetPercent;
			c.selected = m_hasSelection && m_selectedKind == DeviceSlotKind::Instrument &&
			             m_selectedInstanceId == d.instanceId;
			c.sectionIndex = 0;
			c.miniPreview = autoDetectMiniPreview(d.pluginId, d.displayName);
			c.remoteControls = remoteControlsForDevice(DeviceSlotKind::Instrument, d.instanceId, d.pluginId);
			out.push_back(std::move(c));
		}
	}

	// 3. Audio FX (live from ReaperFxChain)
	if (m_fxChain != nullptr)
	{
		const auto& slots = m_fxChain->slotsForChannel(channelId);
		for (std::size_t i = 0; i < slots.size(); ++i)
		{
			const auto& s = slots[i];
			DeviceCard c;
			c.instanceId = s.instanceId;
			c.kind = DeviceSlotKind::AudioFx;
			c.pluginId = s.pluginId;
			c.displayName = s.displayName;
			c.vendor = s.vendor;
			c.format = s.format;
			c.badgeText = s.pinRouting.usesSidechain34() ? (s.format + " 3/4 SC") : s.format;
			c.bypassed = s.bypassed;
			c.deltaSolo = s.deltaSolo;
			c.collapsed = isDeviceCollapsed(DeviceSlotKind::AudioFx, s.instanceId);
			c.detachedWindow = isCardDetached(DeviceSlotKind::AudioFx, s.instanceId);
			c.wetPercent = s.wetPercent;
			c.selected = m_hasSelection && m_selectedKind == DeviceSlotKind::AudioFx &&
			             m_selectedInstanceId == s.instanceId;
			c.sectionIndex = i;
			c.miniPreview = autoDetectMiniPreview(s.pluginId, s.displayName);
			c.remoteControls = remoteControlsForDevice(DeviceSlotKind::AudioFx, s.instanceId, s.pluginId);
			out.push_back(std::move(c));
		}
	}

	return out;
}

std::vector<PlusInsertTarget> DeviceChainModel::plusTargetsForChannel(std::uint32_t channelId) const
{
	std::vector<PlusInsertTarget> targets;
	const auto it = m_localChains.find(channelId);
	const std::size_t noteCount = (it != m_localChains.end()) ? it->second.noteFx.size() : 0;
	const bool hasInst = (it != m_localChains.end()) && it->second.hasInstrument;
	const std::size_t fxCount = (m_fxChain != nullptr) ? m_fxChain->slotsForChannel(channelId).size() : 0;

	for (std::size_t i = 0; i <= noteCount; ++i)
	{
		targets.push_back({DeviceSlotKind::NoteFx, i, "+ Note FX"});
	}
	targets.push_back({DeviceSlotKind::Instrument, 0, hasInst ? "Replace Instrument" : "+ Instrument"});
	for (std::size_t i = 0; i <= fxCount; ++i)
	{
		targets.push_back({DeviceSlotKind::AudioFx, i, "+ FX"});
	}
	return targets;
}

std::size_t DeviceChainModel::computeReorderTargetIndex(
	const std::vector<int>& cardSizes, int dropPos, int gap)
{
	if (cardSizes.empty())
	{
		return 0;
	}
	int pos = 0;
	for (std::size_t i = 0; i < cardSizes.size(); ++i)
	{
		const int sz = std::max(1, cardSizes[i]);
		if (dropPos < pos + sz / 2)
		{
			return i;
		}
		pos += sz + gap;
	}
	return cardSizes.size() - 1;
}

int DeviceChainModel::totalRackHeight(std::uint32_t channelId,
	int expandedHeight, int collapsedHeight, int plusHeight, int gap) const
{
	const auto cards = chainForChannel(channelId);
	const auto plus = plusTargetsForChannel(channelId);
	int h = 0;
	for (const auto& c : cards)
	{
		h += (c.collapsed ? collapsedHeight : expandedHeight) + gap;
	}
	h += static_cast<int>(plus.size()) * (plusHeight + gap);
	return h;
}

int DeviceChainModel::totalStripWidth(std::uint32_t channelId,
	int expandedWidth, int collapsedWidth, int plusWidth, int gap) const
{
	const auto cards = chainForChannel(channelId);
	const auto plus = plusTargetsForChannel(channelId);
	int w = 0;
	for (const auto& c : cards)
	{
		w += (c.collapsed ? collapsedWidth : expandedWidth) + gap;
	}
	w += static_cast<int>(plus.size()) * (plusWidth + gap);
	return w;
}

std::vector<NoteFxCatalogEntry> DeviceChainModel::defaultNoteFxCatalog()
{
	return {
		{"notefx.arpeggiator", "Arpeggiator", "Built-in", "LMMS"},
		{"notefx.midisketch", "MIDISketch", "Built-in", "LMMS"},
		{"notefx.chord", "Chord Generator", "Built-in", "LMMS"},
		{"notefx.scale_snap", "Scale Snap", "Built-in", "LMMS"},
		{"notefx.note_echo", "Note Echo", "Built-in", "LMMS"}
	};
}

} // namespace lmms::studio
