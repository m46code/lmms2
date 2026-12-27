/*
 * InstrumentPicker.h - Searchable "+" Add Instrument catalog & direct sample loader
 *
 * Strictly contains ONLY instrument plugins (built-in LMMS instruments, StudioSampler,
 * and PluginAutoScanner entries classified as PluginCategory::Instrument).
 * FX-only plugins are explicitly excluded.
 *
 * Also provides pure C++17 helpers for validating and loading audio samples dropped
 * directly from Windows Explorer / OS file browser or MediaBrowserWidget.
 *
 * Clean-room original C++17 implementation for LMMS 1.3.0-alpha.2.
 * Zero Qt dependency; Windows 10 MSVC / MinGW-w64 safe (pure ASCII).
 */

#ifndef LMMS_INSTRUMENT_PICKER_H
#define LMMS_INSTRUMENT_PICKER_H

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include "ChannelRack.h"
#include "FlexibleRouting.h"
#include "MediaBrowser.h"
#include "PluginAutoScanner.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace lmms::studio
{

enum class PluginCategory : int
{
	Instrument = 0,
	Effect,
	Unknown
};

enum class InstrumentFilterCategory : int
{
	AllInstruments = 0,
	BuiltIn,
	VST3,
	VST2,
	LV2,
	Favorites,
	Recent
};

struct InstrumentEntry
{
	std::string pluginId;
	std::string displayName;
	std::string vendor;
	std::string format;               // "Built-in", "VST3", "VST2", "LV2"
	PluginCategory category = PluginCategory::Instrument;
	bool isFavorite = false;
	int recentRank = 0;               // higher = more recent (0 = never used)
};

struct InstrumentInsertResult
{
	bool ok = false;
	std::string error;
	std::uint32_t rackChannelId = 0;
	std::uint32_t trackId = 0;
	std::uint32_t mixerChannelId = 0;
	std::string pluginId;
	std::string name;
	std::string samplePath;
	MediaMetadata sampleMeta{};
};

class InstrumentPicker
{
public:
	InstrumentPicker();

	void loadBuiltInInstruments();

	// Imports only Instrument entries from PluginAutoScanner (explicitly excludes FX-only)
	static PluginCategory classifyScannedPlugin(const ScannedPluginEntry& entry);
	std::size_t importFromScanner(const PluginAutoScanner& scanner,
		const std::function<PluginCategory(const ScannedPluginEntry&)>& classifier = nullptr);

	// Returns false and ignores entry if entry.category != PluginCategory::Instrument
	bool addEntry(const InstrumentEntry& entry);

	void setFavorite(const std::string& pluginId, bool favorite);
	bool isFavorite(const std::string& pluginId) const;
	void markUsed(const std::string& pluginId);

	std::vector<InstrumentEntry> filter(InstrumentFilterCategory category,
		const std::string& query = "") const;
	const std::vector<InstrumentEntry>& entries() const { return m_entries; }
	const InstrumentEntry* findEntry(const std::string& pluginId) const;

	// Spawns instrument in ChannelRack + paired 1-to-1 Track & MixerChannel in FlexibleRouting
	InstrumentInsertResult insertInstrument(const std::string& pluginId,
		ChannelRack& rack,
		FlexibleRouting* routing = nullptr,
		const std::string& customName = "");

	// Direct sample loading from OS Explorer / MediaBrowser
	static bool isSupportedSampleFile(const std::string& path);
	static std::string stripFileExtensionToName(const std::string& path);
	static InstrumentInsertResult createSamplerFromFilePath(const std::string& filePath,
		ChannelRack& rack,
		FlexibleRouting* routing = nullptr,
		MediaBrowserCore* browser = nullptr);

private:
	int m_recentCounter = 0;
	std::vector<InstrumentEntry> m_entries;
};

} // namespace lmms::studio

#endif // LMMS_INSTRUMENT_PICKER_H
