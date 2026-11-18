#pragma once

#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace pane::daemon {

// Persistent display settings backed by a JSON file. Each output entry is
// partial: only stored keys are applied, everything else is left untouched.
// File layout: {"version": 1, "primary": "<name>",
//   "outputs": {"<name>": {"width": ..., "auto_rotate": ...}}}.
class SettingsStore : public QObject {
	Q_OBJECT

public:
	[[nodiscard]] static QString defaultFilePath();

	explicit SettingsStore(const QString& filePath, QObject* parent = nullptr);

	// Loads the file. A missing file is a fresh state, not an error.
	bool load();
	bool save() const;

	[[nodiscard]] QString primary() const { return primary_; }
	void setPrimary(const QString& primary);

	[[nodiscard]] QVariantMap outputConfig(const QString& name) const;
	void updateOutputConfig(const QString& name, const QVariantMap& patch);
	[[nodiscard]] QStringList configuredOutputs() const;
	[[nodiscard]] QStringList autoRotateOutputs() const;

private:
	QString filePath_;
	QString primary_;
	QMap<QString, QVariantMap> outputs_;
};

} // namespace pane::daemon
