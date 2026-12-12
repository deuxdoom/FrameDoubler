// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "TranslationAssets.h"
#include <QTemporaryDir>
#include <QUrl>

namespace framedoubler::ui {

class SongGrylls final : public QObject {
    Q_OBJECT
public:
    SongGrylls(QString root, QString state);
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
    void select(bool enable);
    void cancel();
    bool remove();

signals:
    void changed();
    void applied();

private:
    void readRelease();
    void download(const QJsonObject& release);
    void validate();
    void commit();
    void finish(QString message);
    bool writeChoice(const QString& tag);
    bool validPack(const QString& tag) const;
    void removeRetired();

    const QString root_, choice_;
    QString tag_, nextTag_, status_;
    bool active_ = false, busy_ = false, cancelled_ = false;
    QNetworkAccessManager network_;
    QNetworkReply* reply_ = nullptr;
    QByteArray response_, destination_, url_, sha_;
    ModelAsset archive_{};
    std::unique_ptr<QTemporaryDir> stage_;
    ModelAssets downloader_;
    QProcess validator_;
};

} // namespace framedoubler::ui
