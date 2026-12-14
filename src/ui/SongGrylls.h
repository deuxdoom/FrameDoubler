// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "TranslationAssets.h"
#include <QFileSystemWatcher>
#include <QSet>
#include <QTemporaryDir>
#include <QUrl>
#include <functional>

class QFileInfo;

namespace framedoubler::ui {

class SongGrylls final : public QObject {
    Q_OBJECT
public:
    // Manually copied ZIPs in dropDirectory are applied while canStart reports no other GameSub work.
    SongGrylls(QString root, QString state, QString dropDirectory, std::function<bool()> canStart);
    ~SongGrylls() override;
    void refresh(bool ready);
    bool installed() const { return !tag_.isEmpty(); }
    bool active() const { return active_; }
    bool busy() const { return busy_; }
    QString status() const { return status_; }
    QString version() const;
    QString subtitle(const QString& engineId) const;
    QUrl source() const;
    QUrl author() const;
    double progress() const;
    void checkAndApply();
    void openFolder();
    void rescan();
    void select(bool enable);
    void cancel();
    bool remove();

signals:
    void changed();
    void applied();

private:
    enum class Step { None, Probe, Validate };
    void readRelease();
    void download(const QJsonObject& release);
    void scan();
    void probe(const QFileInfo& file);
    void probed(const QByteArray& output);
    void run(Step step, const QStringList& arguments);
    void commit();
    void finish(QString message);
    bool writeChoice(const QString& tag);
    bool validPack(const QString& tag) const;
    bool localUnchanged() const;
    void removeRetired();

    const QString root_, choice_, drop_;
    const std::function<bool()> canStart_;
    QString tag_, nextTag_, status_, local_, localStamp_;
    bool ready_ = false, active_ = false, busy_ = false, cancelled_ = false;
    Step step_ = Step::None;
    QNetworkAccessManager network_;
    QNetworkReply* reply_ = nullptr;
    QByteArray response_, destination_, url_, sha_;
    ModelAsset archive_{};
    std::unique_ptr<QTemporaryDir> stage_;
    ModelAssets downloader_;
    QProcess validator_;
    QFileSystemWatcher watcher_;
    QTimer scan_;
    QSet<QString> attempted_;
};

} // namespace framedoubler::ui
