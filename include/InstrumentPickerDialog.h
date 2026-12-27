/*
 * InstrumentPickerDialog.h - Sleek dark "+" Add Instrument popup/dialog
 *
 * Shows ONLY instrument plugins (FX excluded), with auto-focused search input,
 * category chips (All Instruments, Built-in, VST3, VST2, LV2, Favorites, Recent),
 * favorite star toggle, keyboard navigation (Up/Down/Enter/Esc), and a quick
 * "Load Sample from Explorer..." action.
 *
 * Clean-room original C++17 / Qt; pure ASCII for Windows 10 MSVC without /utf-8.
 */

#ifndef LMMS_GUI_INSTRUMENT_PICKER_DIALOG_H
#define LMMS_GUI_INSTRUMENT_PICKER_DIALOG_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "InstrumentPicker.h"

#include <QDialog>
#include <QString>

class QLineEdit;
class QListWidget;
class QPushButton;

namespace lmms::studio { class ThemeTweaker; }

namespace lmms::gui
{

class InstrumentPickerDialog : public QDialog
{
	Q_OBJECT
public:
	explicit InstrumentPickerDialog(studio::InstrumentPicker* picker,
		studio::ThemeTweaker* theme = nullptr,
		QWidget* parent = nullptr);

	QString selectedPluginId() const { return m_selectedPluginId; }
	QString selectedSamplePath() const { return m_selectedSamplePath; }

signals:
	void instrumentChosen(const QString& pluginId);
	void sampleChosen(const QString& filePath);

protected:
	void keyPressEvent(QKeyEvent* event) override;
	void showEvent(QShowEvent* event) override;

private slots:
	void refreshList();
	void onCategoryClicked(int catIndex);
	void onToggleFavorite();
	void onAcceptSelected();
	void onLoadSampleFromExplorer();

private:
	void applyTheme();

	studio::InstrumentPicker* m_picker = nullptr;
	studio::ThemeTweaker* m_theme = nullptr;
	studio::InstrumentFilterCategory m_category = studio::InstrumentFilterCategory::AllInstruments;
	QLineEdit* m_searchEdit = nullptr;
	QListWidget* m_list = nullptr;
	QPushButton* m_favBtn = nullptr;
	QPushButton* m_loadSampleBtn = nullptr;
	QString m_selectedPluginId;
	QString m_selectedSamplePath;
};

} // namespace lmms::gui

#endif // LMMS_GUI_INSTRUMENT_PICKER_DIALOG_H
