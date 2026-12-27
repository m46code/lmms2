/*
 * InstrumentPicker.cpp - Searchable "+" Add Instrument catalog & direct sample loader
 *
 * Clean-room original C++17 implementation; pure ASCII for Windows 10 MSVC without /utf-8.
 */

#include "InstrumentPicker.h"

#include <algorithm>
#include <cctype>

namespace lmms::studio
{

namespace
{

std::string toLowerAscii(std::string s)
{
	std::transform(s.begin(), s.end(), s.begin(),
		[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	return s;
}

bool containsAny(const std::string& haystack, const std::vector<const char*>& needles)
{
	for (const char* n : needles)
	{
		if (haystack.find(n) != std::string::npos) { return true; }
	}
	return false;
}

const char* formatToString(PluginFormat fmt)
{
	switch (fmt)
	{
	case PluginFormat::Vst3: return "VST3";
	case PluginFormat::Vst2: return "VST2";
	case PluginFormat::Lv2: return "LV2";
	case PluginFormat::Ladspa: return "LADSPA";
	default: return "Unknown";
	}
}

} // namespace

InstrumentPicker::InstrumentPicker()
{
	loadBuiltInInstruments();
}

void InstrumentPicker::loadBuiltInInstruments()
{
	m_entries.clear();
	const std::vector<InstrumentEntry> builtins = {
		{"studiosampler", "StudioSampler", "LMMS Studio", "Built-in", PluginCategory::Instrument, true, 0},
		{"tripleoscillator", "TripleOscillator", "LMMS", "Built-in", PluginCategory::Instrument, false, 0},
		{"audiofileprocessor", "AudioFileProcessor", "LMMS", "Built-in", PluginCategory::Instrument, false, 0},
		{"kicker", "Kicker", "LMMS", "Built-in", PluginCategory::Instrument, false, 0},
		{"bitinvader", "BitInvader", "LMMS", "Built-in", PluginCategory::Instrument, false, 0},
		{"freeboy", "FreeBoy", "LMMS", "Built-in", PluginCategory::Instrument, false, 0},
		{"lb302", "LB302", "LMMS", "Built-in", PluginCategory::Instrument, false, 0},
		{"monstro", "Monstro", "LMMS", "Built-in", PluginCategory::Instrument, false, 0},
		{"nes", "Nescaline", "LMMS", "Built-in", PluginCategory::Instrument, false, 0},
		{"opulenz", "OpulenZ", "LMMS", "Built-in", PluginCategory::Instrument, false, 0},
		{"organic", "Organic", "LMMS", "Built-in", PluginCategory::Instrument, false, 0},
		{"patman", "Patman", "LMMS", "Built-in", PluginCategory::Instrument, false, 0},
		{"sf2player", "Sf2Player", "LMMS", "Built-in", PluginCategory::Instrument, false, 0},
		{"sfxr", "Sfxr", "LMMS", "Built-in", PluginCategory::Instrument, false, 0},
		{"sid", "SID", "LMMS", "Built-in", PluginCategory::Instrument, false, 0},
		{"vibedstrings", "Vibed", "LMMS", "Built-in", PluginCategory::Instrument, false, 0},
		{"watsyn", "Watsyn", "LMMS", "Built-in", PluginCategory::Instrument, false, 0},
		{"xpressive", "Xpressive", "LMMS", "Built-in", PluginCategory::Instrument, false, 0},
		{"zynaddsubfx", "ZynAddSubFX", "LMMS", "Built-in", PluginCategory::Instrument, false, 0}
	};
	for (const auto& e : builtins)
	{
		m_entries.push_back(e);
	}
}

PluginCategory InstrumentPicker::classifyScannedPlugin(const ScannedPluginEntry& entry)
{
	if (entry.format == PluginFormat::Ladspa)
	{
		return PluginCategory::Effect;
	}
	const std::string hay = toLowerAscii(entry.name + " " + entry.path);
	static const std::vector<const char*> kEffectKeywords = {
		"reverb", "delay", "compressor", "comp_", "_comp", "limiter", "equalizer",
		"spectralq", "pitchcraft", "flanger", "phaser", "chorus", "distortion",
		"saturator", "saturation", "overdrive", "bitcrush", "deesser", "de-esser",
		"transient", "multiband", "maximizer", "exciter", "stereotool", "analyzer",
		"analyser", "meter", "gate", "filter_fx", "effect", "/fx/", "\\fx\\", "_fx"
	};
	if (containsAny(hay, kEffectKeywords))
	{
		return PluginCategory::Effect;
	}
	return PluginCategory::Instrument;
}

std::size_t InstrumentPicker::importFromScanner(const PluginAutoScanner& scanner,
	const std::function<PluginCategory(const ScannedPluginEntry&)>& classifier)
{
	std::size_t added = 0;
	for (const auto& sp : scanner.cachedPlugins())
	{
		if (sp.quarantined) { continue; }
		const PluginCategory cat = classifier ? classifier(sp) : classifyScannedPlugin(sp);
		if (cat != PluginCategory::Instrument)
		{
			continue;
		}
		InstrumentEntry e;
		e.pluginId = toLowerAscii(sp.name);
		e.displayName = sp.name;
		e.vendor = "External";
		e.format = formatToString(sp.format);
		e.category = PluginCategory::Instrument;
		if (addEntry(e))
		{
			++added;
		}
	}
	return added;
}

bool InstrumentPicker::addEntry(const InstrumentEntry& entry)
{
	if (entry.pluginId.empty() || entry.category != PluginCategory::Instrument)
	{
		return false;
	}
	for (const auto& existing : m_entries)
	{
		if (toLowerAscii(existing.pluginId) == toLowerAscii(entry.pluginId))
		{
			return false;
		}
	}
	m_entries.push_back(entry);
	return true;
}

void InstrumentPicker::setFavorite(const std::string& pluginId, bool favorite)
{
	const std::string target = toLowerAscii(pluginId);
	for (auto& e : m_entries)
	{
		if (toLowerAscii(e.pluginId) == target)
		{
			e.isFavorite = favorite;
			return;
		}
	}
}

bool InstrumentPicker::isFavorite(const std::string& pluginId) const
{
	const InstrumentEntry* e = findEntry(pluginId);
	return e ? e->isFavorite : false;
}

void InstrumentPicker::markUsed(const std::string& pluginId)
{
	const std::string target = toLowerAscii(pluginId);
	for (auto& e : m_entries)
	{
		if (toLowerAscii(e.pluginId) == target)
		{
			e.recentRank = ++m_recentCounter;
			return;
		}
	}
}

const InstrumentEntry* InstrumentPicker::findEntry(const std::string& pluginId) const
{
	const std::string target = toLowerAscii(pluginId);
	for (const auto& e : m_entries)
	{
		if (toLowerAscii(e.pluginId) == target)
		{
			return &e;
		}
	}
	return nullptr;
}

std::vector<InstrumentEntry> InstrumentPicker::filter(InstrumentFilterCategory category,
	const std::string& query) const
{
	const std::string q = toLowerAscii(query);
	std::vector<InstrumentEntry> out;
	for (const auto& e : m_entries)
	{
		if (e.category != PluginCategory::Instrument) { continue; }
		switch (category)
		{
		case InstrumentFilterCategory::AllInstruments:
			break;
		case InstrumentFilterCategory::BuiltIn:
			if (e.format != "Built-in") { continue; }
			break;
		case InstrumentFilterCategory::VST3:
			if (e.format != "VST3") { continue; }
			break;
		case InstrumentFilterCategory::VST2:
			if (e.format != "VST2") { continue; }
			break;
		case InstrumentFilterCategory::LV2:
			if (e.format != "LV2") { continue; }
			break;
		case InstrumentFilterCategory::Favorites:
			if (!e.isFavorite) { continue; }
			break;
		case InstrumentFilterCategory::Recent:
			if (e.recentRank <= 0) { continue; }
			break;
		}
		if (!q.empty())
		{
			const std::string nameLow = toLowerAscii(e.displayName);
			const std::string idLow = toLowerAscii(e.pluginId);
			const std::string vendorLow = toLowerAscii(e.vendor);
			if (nameLow.find(q) == std::string::npos
				&& idLow.find(q) == std::string::npos
				&& vendorLow.find(q) == std::string::npos)
			{
				continue;
			}
		}
		out.push_back(e);
	}
	if (category == InstrumentFilterCategory::Recent)
	{
		std::sort(out.begin(), out.end(), [](const InstrumentEntry& a, const InstrumentEntry& b) {
			return a.recentRank > b.recentRank;
		});
	}
	return out;
}

InstrumentInsertResult InstrumentPicker::insertInstrument(const std::string& pluginId,
	ChannelRack& rack,
	FlexibleRouting* routing,
	const std::string& customName)
{
	InstrumentInsertResult res;
	const InstrumentEntry* entry = findEntry(pluginId);
	if (!entry)
	{
		res.error = "Instrument not found or excluded (FX-only): " + pluginId;
		return res;
	}
	const std::string name = customName.empty() ? entry->displayName : customName;
	std::uint32_t trackId = 0;
	std::uint32_t mixerId = 0;
	if (routing)
	{
		trackId = routing->addTrack(name, false, 0x2AD1C9u);
		if (const auto* tr = routing->findTrack(trackId))
		{
			mixerId = tr->mixerChannelId;
		}
	}
	const std::uint32_t chId = rack.addChannel(name, static_cast<int>(mixerId), 0x2AD1C9u);
	markUsed(entry->pluginId);

	res.ok = true;
	res.rackChannelId = chId;
	res.trackId = trackId;
	res.mixerChannelId = mixerId;
	res.pluginId = entry->pluginId;
	res.name = name;
	return res;
}

bool InstrumentPicker::isSupportedSampleFile(const std::string& path)
{
	const std::string low = toLowerAscii(path);
	static const std::vector<const char*> kExts = {
		".wav", ".flac", ".ogg", ".mp3", ".aiff", ".aif"
	};
	for (const char* ext : kExts)
	{
		const std::string e(ext);
		if (low.size() >= e.size() && low.compare(low.size() - e.size(), e.size(), e) == 0)
		{
			return true;
		}
	}
	return false;
}

std::string InstrumentPicker::stripFileExtensionToName(const std::string& path)
{
	const std::size_t slash = path.find_last_of("/\\");
	std::string base = (slash == std::string::npos) ? path : path.substr(slash + 1);
	const std::size_t dot = base.find_last_of('.');
	if (dot != std::string::npos && dot > 0)
	{
		base = base.substr(0, dot);
	}
	return base.empty() ? std::string("Sample") : base;
}

InstrumentInsertResult InstrumentPicker::createSamplerFromFilePath(const std::string& filePath,
	ChannelRack& rack,
	FlexibleRouting* routing,
	MediaBrowserCore* browser)
{
	InstrumentInsertResult res;
	if (!isSupportedSampleFile(filePath))
	{
		res.error = "Unsupported audio sample extension: " + filePath;
		return res;
	}
	const std::string chName = stripFileExtensionToName(filePath);
	const std::size_t slash = filePath.find_last_of("/\\");
	const std::string fileName = (slash == std::string::npos) ? filePath : filePath.substr(slash + 1);
	const MediaMetadata meta = MediaBrowserCore::parseBpmAndKeyFromName(fileName);

	std::uint32_t trackId = 0;
	std::uint32_t mixerId = 0;
	if (routing)
	{
		trackId = routing->addTrack(chName, false, 0x38BDF8u);
		if (const auto* tr = routing->findTrack(trackId))
		{
			mixerId = tr->mixerChannelId;
		}
	}
	const std::uint32_t chId = rack.addChannel(chName, static_cast<int>(mixerId), 0x38BDF8u);

	if (browser)
	{
		browser->addFromPath(filePath, {"sample", "sampler"});
	}

	res.ok = true;
	res.rackChannelId = chId;
	res.trackId = trackId;
	res.mixerChannelId = mixerId;
	res.pluginId = "studiosampler";
	res.name = chName;
	res.samplePath = filePath;
	res.sampleMeta = meta;
	return res;
}

} // namespace lmms::studio
