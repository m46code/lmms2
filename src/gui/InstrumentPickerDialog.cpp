/*
 * InstrumentPickerDialog.cpp - Sleek dark "+" Add Instrument popup/dialog
 *
 * Pure ASCII string literals for Windows 10 MSVC compatibility without /utf-8.
 */

#include "InstrumentPickerDialog.h"
#include "ThemeBinder.h"
#include "ThemeTweaker.h"

#include <QFileDialog>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QShowEvent>
#include <QVBoxLayout>

namespace lmms::gui
{

InstrumentPickerDialog::InstrumentPickerDialog(studio::InstrumentPicker* picker,
	studio::ThemeTweaker* theme,
	QWidget* parent)
	: QDialog(parent)
	, m_picker(picker)
	, m_theme(theme)
{
	setWindowTitle(QStringLiteral("Add Instrument"));
	resize(460, 420);

	auto* root = new QVBoxLayout(this);
	root->setContentsMargins(10, 10, 10, 10);
	root->setSpacing(8);

	m_searchEdit = new QLineEdit(this);
	m_searchEdit->setPlaceholderText(QStringLiteral("Search instruments (no FX)..."));
	root->addWidget(m_searchEdit);

	auto* chipRow = new QHBoxLayout();
	chipRow->setSpacing(4);
	struct ChipDef { const char* label; studio::InstrumentFilterCategory cat; };
	const ChipDef chips[] = {
		{"All", studio::InstrumentFilterCategory::AllInstruments},
		{"Built-in", studio::InstrumentFilterCategory::BuiltIn},
		{"VST3", studio::InstrumentFilterCategory::VST3},
		{"VST2", studio::InstrumentFilterCategory::VST2},
		{"LV2", studio::InstrumentFilterCategory::LV2},
		{"Favorites", studio::InstrumentFilterCategory::Favorites},
		{"Recent", studio::InstrumentFilterCategory::Recent}
	};
	for (const auto& c : chips)
	{
		auto* btn = new QPushButton(QString::fromLatin1(c.label), this);
		const int catIdx = static_cast<int>(c.cat);
		connect(btn, &QPushButton::clicked, this, [this, catIdx]() { onCategoryClicked(catIdx); });
		chipRow->addWidget(btn);
	}
	root->addLayout(chipRow);

	m_list = new QListWidget(this);
	root->addWidget(m_list, 1);

	auto* bottomRow = new QHBoxLayout();
	m_loadSampleBtn = new QPushButton(QStringLiteral("Load Sample from Explorer..."), this);
	m_favBtn = new QPushButton(QStringLiteral("Star"), this);
	auto* insertBtn = new QPushButton(QStringLiteral("Insert"), this);
	auto* cancelBtn = new QPushButton(QStringLiteral("Cancel"), this);
	bottomRow->addWidget(m_loadSampleBtn);
	bottomRow->addStretch();
	bottomRow->addWidget(m_favBtn);
	bottomRow->addWidget(insertBtn);
	bottomRow->addWidget(cancelBtn);
	root->addLayout(bottomRow);

	connect(m_searchEdit, &QLineEdit::textChanged, this, &InstrumentPickerDialog::refreshList);
	connect(m_list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem*) { onAcceptSelected(); });
	connect(m_favBtn, &QPushButton::clicked, this, &InstrumentPickerDialog::onToggleFavorite);
	connect(insertBtn, &QPushButton::clicked, this, &InstrumentPickerDialog::onAcceptSelected);
	connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
	connect(m_loadSampleBtn, &QPushButton::clicked, this, &InstrumentPickerDialog::onLoadSampleFromExplorer);

	applyTheme();
	refreshList();
}

void InstrumentPickerDialog::applyTheme()
{
	if (m_theme)
	{
		bindThemeToWidget(*m_theme, this, "InstrumentPickerDialog");
		return;
	}
	setStyleSheet(QStringLiteral(
		"QDialog { background-color: #14161A; color: #E5E7EB; }"
		"QLineEdit, QListWidget { background-color: #1B1F26; color: #E5E7EB; border: 1px solid #333A46; }"
		"QListWidget::item:selected { background-color: #1E3A4A; color: #2AD1C9; }"
		"QPushButton { background-color: #252B36; color: #E5E7EB; border: 1px solid #333A46; padding: 4px 8px; }"
		"QPushButton:hover { border-color: #2AD1C9; }"
	));
}

void InstrumentPickerDialog::showEvent(QShowEvent* event)
{
	QDialog::showEvent(event);
	m_searchEdit->setFocus();
	m_searchEdit->selectAll();
}

void InstrumentPickerDialog::keyPressEvent(QKeyEvent* event)
{
	if (event->key() == Qt::Key_Down && m_list->count() > 0)
	{
		const int next = std::min(m_list->currentRow() + 1, m_list->count() - 1);
		m_list->setCurrentRow(next < 0 ? 0 : next);
		event->accept();
		return;
	}
	if (event->key() == Qt::Key_Up && m_list->count() > 0)
	{
		const int prev = std::max(m_list->currentRow() - 1, 0);
		m_list->setCurrentRow(prev);
		event->accept();
		return;
	}
	if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
	{
		onAcceptSelected();
		event->accept();
		return;
	}
	if (event->key() == Qt::Key_Escape)
	{
		reject();
		event->accept();
		return;
	}
	QDialog::keyPressEvent(event);
}

void InstrumentPickerDialog::refreshList()
{
	m_list->clear();
	if (!m_picker) { return; }
	const auto items = m_picker->filter(m_category, m_searchEdit->text().toStdString());
	for (const auto& e : items)
	{
		const QString star = e.isFavorite ? QStringLiteral("[*] ") : QStringLiteral("    ");
		const QString label = star + QString::fromStdString(e.displayName)
			+ QStringLiteral("  [") + QString::fromStdString(e.format) + QStringLiteral("]");
		auto* item = new QListWidgetItem(label, m_list);
		item->setData(Qt::UserRole, QString::fromStdString(e.pluginId));
	}
	if (m_list->count() > 0)
	{
		m_list->setCurrentRow(0);
	}
}

void InstrumentPickerDialog::onCategoryClicked(int catIndex)
{
	m_category = static_cast<studio::InstrumentFilterCategory>(catIndex);
	refreshList();
}

void InstrumentPickerDialog::onToggleFavorite()
{
	if (!m_picker || !m_list->currentItem()) { return; }
	const std::string id = m_list->currentItem()->data(Qt::UserRole).toString().toStdString();
	m_picker->setFavorite(id, !m_picker->isFavorite(id));
	refreshList();
}

void InstrumentPickerDialog::onAcceptSelected()
{
	if (!m_list->currentItem()) { return; }
	m_selectedPluginId = m_list->currentItem()->data(Qt::UserRole).toString();
	emit instrumentChosen(m_selectedPluginId);
	accept();
}

void InstrumentPickerDialog::onLoadSampleFromExplorer()
{
	const QString path = QFileDialog::getOpenFileName(
		this,
		QStringLiteral("Load Sample from Explorer"),
		QString(),
		QStringLiteral("Audio Samples (*.wav *.flac *.ogg *.mp3 *.aiff *.aif)"));
	if (path.isEmpty()) { return; }
	m_selectedSamplePath = path;
	emit sampleChosen(path);
	accept();
}

} // namespace lmms::gui
