/*
 * instrument_picker_unit_test.cpp - Standalone C++17 unit tests for InstrumentPicker
 *
 * Tests:
 *   1. Built-in instruments loaded & FX-only entries strictly rejected/excluded
 *   2. Live search & category filtering (All, Built-in, VST3, VST2, LV2)
 *   3. Favorites & Recent ranking order
 *   4. Sample extension validation (.wav/.flac/.ogg/.mp3/.aiff/.aif) & stem extraction
 *   5. Direct OS sample loading -> StudioSampler channel + BPM/key parsing + MediaBrowser
 *   6. 1-to-1 ChannelRack + FlexibleRouting Track/MixerChannel sync on insert
 *
 * Pure ASCII; Windows 10 MSVC / MinGW-w64 safe.
 */

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include "ChannelRack.h"
#include "FlexibleRouting.h"
#include "InstrumentPicker.h"
#include "MediaBrowser.h"
#include "PatternManager.h"
#include "PluginAutoScanner.h"
#include "ThemeTweaker.h"

#include <cassert>
#include <iostream>
#include <string>

namespace
{

void testFxExclusionAndBuiltIns()
{
	using namespace lmms::studio;

	InstrumentPicker picker;
	assert(!picker.filter(InstrumentFilterCategory::BuiltIn).empty());
	assert(picker.findEntry("studiosampler") != nullptr);
	assert(picker.findEntry("tripleoscillator") != nullptr);

	// Explicitly reject Effect / Unknown entries
	InstrumentEntry fx;
	fx.pluginId = "spectralq4";
	fx.displayName = "SpectralQ4";
	fx.format = "Built-in";
	fx.category = PluginCategory::Effect;
	assert(!picker.addEntry(fx));
	assert(picker.findEntry("spectralq4") == nullptr);

	// Classifier excludes FX keywords and LADSPA
	ScannedPluginEntry spFx;
	spFx.name = "Pro_Reverb_FX";
	spFx.path = "C:/VST3/Pro_Reverb_FX.vst3";
	spFx.format = PluginFormat::Vst3;
	assert(InstrumentPicker::classifyScannedPlugin(spFx) == PluginCategory::Effect);

	ScannedPluginEntry spInst;
	spInst.name = "AnalogSynth";
	spInst.path = "C:/VST3/AnalogSynth.vst3";
	spInst.format = PluginFormat::Vst3;
	assert(InstrumentPicker::classifyScannedPlugin(spInst) == PluginCategory::Instrument);

	// Add external instruments directly across formats
	assert(picker.addEntry({"analogsynth", "AnalogSynth", "Studio", "VST3", PluginCategory::Instrument, false, 0}));
	assert(picker.addEntry({"vintagedrums", "VintageDrums", "Studio", "VST2", PluginCategory::Instrument, false, 0}));
	assert(picker.addEntry({"lv2keys", "LV2 Keys", "Open", "LV2", PluginCategory::Instrument, false, 0}));

	assert(picker.filter(InstrumentFilterCategory::VST3).size() == 1);
	assert(picker.filter(InstrumentFilterCategory::VST2).size() == 1);
	assert(picker.filter(InstrumentFilterCategory::LV2).size() == 1);
	assert(picker.filter(InstrumentFilterCategory::AllInstruments, "analog").size() == 1);
	assert(picker.filter(InstrumentFilterCategory::AllInstruments, "reverb").empty());

	std::cout << "[PASS] 1. Built-in instruments, FX exclusion, categories & live search\n";
}

void testFavoritesAndRecents()
{
	using namespace lmms::studio;

	InstrumentPicker picker;
	picker.setFavorite("kicker", true);
	assert(picker.isFavorite("kicker"));
	const auto favs = picker.filter(InstrumentFilterCategory::Favorites);
	assert(favs.size() >= 2); // StudioSampler (default fav) + Kicker

	picker.markUsed("tripleoscillator");
	picker.markUsed("kicker");
	const auto recent = picker.filter(InstrumentFilterCategory::Recent);
	assert(recent.size() == 2);
	assert(recent[0].pluginId == "kicker");
	assert(recent[1].pluginId == "tripleoscillator");

	std::cout << "[PASS] 2. Favorites toggle & Recent ordering\n";
}

void testSampleExtensionAndStemHelpers()
{
	using lmms::studio::InstrumentPicker;

	assert(InstrumentPicker::isSupportedSampleFile("C:\\Samples\\kick.wav"));
	assert(InstrumentPicker::isSupportedSampleFile("/audio/loop.FLAC"));
	assert(InstrumentPicker::isSupportedSampleFile("vocal.ogg"));
	assert(InstrumentPicker::isSupportedSampleFile("beat.mp3"));
	assert(InstrumentPicker::isSupportedSampleFile("snare.aiff"));
	assert(InstrumentPicker::isSupportedSampleFile("hat.aif"));
	assert(!InstrumentPicker::isSupportedSampleFile("preset.lmx"));
	assert(!InstrumentPicker::isSupportedSampleFile("notes.txt"));

	assert(InstrumentPicker::stripFileExtensionToName("C:\\Audio\\Lead_140bpm_Fm.wav") == "Lead_140bpm_Fm");
	assert(InstrumentPicker::stripFileExtensionToName("/home/user/808_Sub.flac") == "808_Sub");

	std::cout << "[PASS] 3. Sample extension validation & Windows/POSIX stem extraction\n";
}

void testCreateSamplerFromFilePath()
{
	using namespace lmms::studio;

	PatternManager pm;
	ChannelRack rack(&pm);
	FlexibleRouting routing;
	MediaBrowserCore browser;

	const auto bad = InstrumentPicker::createSamplerFromFilePath("C:\\Docs\\readme.pdf", rack, &routing, &browser);
	assert(!bad.ok && !bad.error.empty());

	const auto res = InstrumentPicker::createSamplerFromFilePath(
		"C:\\Samples\\Drill_Melody_142bpm_Cm.wav", rack, &routing, &browser);
	assert(res.ok);
	assert(res.pluginId == "studiosampler");
	assert(res.name == "Drill_Melody_142bpm_Cm");
	assert(res.sampleMeta.bpm == 142);
	assert(res.sampleMeta.keySig == "Cm");
	assert(res.rackChannelId != 0 && res.trackId != 0 && res.mixerChannelId == res.trackId);

	const auto* ch = rack.findChannel(res.rackChannelId);
	assert(ch != nullptr && ch->name == "Drill_Melody_142bpm_Cm" && ch->mixerTrack == static_cast<int>(res.mixerChannelId));
	assert(browser.allEntries().size() == 1);

	std::cout << "[PASS] 4. Direct OS sample -> StudioSampler + BPM/key + 1-to-1 Track/Mixer sync\n";
}

void testInsertInstrumentRoutingSync()
{
	using namespace lmms::studio;

	InstrumentPicker picker;
	PatternManager pm;
	ChannelRack rack(&pm);
	FlexibleRouting routing;

	const auto bad = picker.insertInstrument("spectralq4", rack, &routing);
	assert(!bad.ok);

	const auto ok = picker.insertInstrument("tripleoscillator", rack, &routing, "Lead Synth");
	assert(ok.ok);
	assert(ok.name == "Lead Synth");
	assert(ok.trackId != 0 && ok.mixerChannelId == ok.trackId);
	assert(routing.findTrack(ok.trackId) != nullptr);
	assert(routing.findMixerChannel(ok.mixerChannelId) != nullptr);
	assert(rack.findChannel(ok.rackChannelId)->mixerTrack == static_cast<int>(ok.mixerChannelId));

	std::cout << "[PASS] 5. Insert instrument spawns ChannelRack + 1-to-1 Track/MixerChannel\n";
}

void testThemeTweakerIntegration()
{
	using namespace lmms::studio;

	ThemeTweaker tw;
	assert(tw.colorTokens().count("instrumentpicker.bg") == 1);
	assert(tw.colorTokens().count("instrumentpicker.chip_active") == 1);
	assert(tw.colorTokens().count("instrumentpicker.favorite_star") == 1);
	const std::string qss = tw.moduleStyleSheet("InstrumentPickerDialog");
	assert(qss.find("QListWidget::item:selected") != std::string::npos);

	tw.setActiveMode(ActiveThemeMode::PerElement);
	assert(tw.setColorToken("instrumentpicker.chip_active", RgbaColor{0xAA, 0xBB, 0xCC, 0xFF}));
	assert(tw.moduleStyleSheet("InstrumentPickerDialog").find("#AABBCC") != std::string::npos);

	tw.setActiveMode(ActiveThemeMode::Global);
	assert(tw.moduleStyleSheet("InstrumentPickerDialog").find("#AABBCC") == std::string::npos);

	std::cout << "[PASS] 6. ThemeTweaker tokens & QSS for InstrumentPickerDialog (Global & PerElement)\n";
}

} // namespace

int main()
{
	testFxExclusionAndBuiltIns();
	testFavoritesAndRecents();
	testSampleExtensionAndStemHelpers();
	testCreateSamplerFromFilePath();
	testInsertInstrumentRoutingSync();
	testThemeTweakerIntegration();
	std::cout << "ALL 6/6 InstrumentPicker C++17 unit test groups PASSED!\n";
	return 0;
}
