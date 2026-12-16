// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "TranslationAssets.h"
#include "SongGrylls.h"

#include <QFileSystemWatcher>
#include <QUrl>
#include <array>
#include <optional>
#include <vector>

namespace framedoubler::ui {

class GameSubAssets final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready NOTIFY packagesChanged)
    Q_PROPERTY(bool hasFiles READ hasFiles NOTIFY packagesChanged)
    Q_PROPERTY(bool checking READ checking NOTIFY operationChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY operationChanged)
    Q_PROPERTY(bool localInstallPending READ localInstallPending NOTIFY localInstallPendingChanged)
    Q_PROPERTY(double progress READ progress NOTIFY operationChanged)
    Q_PROPERTY(QString status READ status NOTIFY operationChanged)
    Q_PROPERTY(bool translationBusy READ translationBusy NOTIFY operationChanged)
    Q_PROPERTY(bool hasOriginals READ hasOriginals NOTIFY packagesChanged)
    Q_PROPERTY(bool hasTranslations READ hasTranslations NOTIFY packagesChanged)
    Q_PROPERTY(QString translationVersion READ translationVersion NOTIFY packagesChanged)
    Q_PROPERTY(QString availableVersion READ availableVersion NOTIFY operationChanged)
    Q_PROPERTY(qint64 updateBytes READ updateBytes NOTIFY operationChanged)
    Q_PROPERTY(QUrl mirrorUrl READ mirrorUrl CONSTANT)
    Q_PROPERTY(QUrl songGryllsSource READ songGryllsSource CONSTANT)
    Q_PROPERTY(QString songGryllsVersion READ songGryllsVersion NOTIFY packagesChanged)
    Q_PROPERTY(QUrl songGryllsAuthor READ songGryllsAuthor CONSTANT)
    Q_PROPERTY(bool songGryllsInstalled READ songGryllsInstalled NOTIFY packagesChanged)
    Q_PROPERTY(bool songGryllsActive READ songGryllsActive NOTIFY packagesChanged)
    Q_PROPERTY(bool migrationBusy READ migrationBusy NOTIFY operationChanged)
    Q_PROPERTY(QString migrationStatus READ migrationStatus NOTIFY operationChanged)

public:
    GameSubAssets(const QString& libraryDirectory, const QString& importRoot, const QUrl& catalogUrl,
                  QObject* parent = nullptr, const QString& dataDirectory = {});
    ~GameSubAssets() override;

    QString directory() const { return root_; }
    QString stateDirectory() const { return stateDirectory_; }
    bool installed(const QString& id) const;
    bool ready() const;
    bool hasFiles() const;
    bool checking() const { return reply_ != nullptr; }
    bool busy() const { return checking() || installing_ || song_.busy() || bool(archiveCleanup_); }
    bool localInstallPending() const { return localInstallPending_; }
    double progress() const;
    QString status() const { return status_; }
    QUrl mirrorUrl() const;

    bool hasOriginals() const;
    bool hasTranslations() const { return hasTranslations_; }
    QString translationVersion() const { return ready() ? version_ : QString{}; }
    QString availableVersion() const;
    qint64 updateBytes() const;
    bool updating() const { return updating_; }
    bool translationBusy() const { return updating_ || (checking() && checkingTranslations_); }

    QUrl songGryllsSource() const { return song_.source(); }
    QUrl songGryllsAuthor() const { return song_.author(); }
    QString songGryllsVersion() const { return song_.version(); }
    bool songGryllsInstalled() const { return song_.installed(); }
    bool songGryllsActive() const { return song_.active(); }
    bool migrationBusy() const { return song_.busy(); }
    QString migrationStatus() const { return song_.status(); }
    QString subtitleOverride(const QString& engineId) const { return song_.subtitle(engineId); }

    Q_INVOKABLE void useSongGrylls();
    Q_INVOKABLE void checkSongGrylls();
    Q_INVOKABLE void openSongGryllsFolder();
    Q_INVOKABLE void restoreTranslations();
    Q_INVOKABLE void checkTranslations();
    Q_INVOKABLE void updateTranslations();
    Q_INVOKABLE void download();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void remove();
    Q_INVOKABLE void openDirectory();
    Q_INVOKABLE void importLocal();
    Q_INVOKABLE void respondToLocalInstall(bool install);

signals:
    void packagesChanged();
    void translationUpdateStarted();
    void operationChanged();
    void localInstallPendingChanged();

private:
    struct Package;
    struct Update;
    using Catalog = std::array<std::unique_ptr<Package>, 5>;
    static std::optional<Catalog> parseCatalog(const QByteArray& json, const QUrl& catalogUrl);
    static bool completeCatalog(const Catalog& catalog);
    void saveInstalledCatalog();
    void refresh(bool verifyTranslations = false);
    void requestCatalog(bool translations, bool legacy = false);
    bool loadLocalCatalog(bool bundled);
    void offerTranslations(const QByteArray& json, Catalog catalog);
    void readCatalog();
    void finishCatalog();
    void closeCatalog();
    bool scanLocal();
    bool localArchivesReady() const;
    void setLocalInstallPending(bool pending);
    bool startInstall(bool localOnly);
    void startArchiveCleanup();

    const QString root_;
    const QString stateDirectory_;
    const QString importDirectory_;
    const QUrl catalogUrl_;
    Catalog catalog_;
    std::unique_ptr<Update> update_;
    QString version_;
    QByteArray pendingCatalog_;
    bool hasTranslations_ = false;
    bool checkingTranslations_ = false;
    bool separateCatalog_ = false;
    bool updating_ = false;
    bool cancelledUpdate_ = false;
    std::array<bool, 5> present_{}, installed_{};
    std::vector<ModelAsset> pendingAssets_;
    QNetworkAccessManager network_;
    QNetworkReply* reply_ = nullptr;
    QByteArray response_;
    ModelAssets installer_;
    SongGrylls song_;
    std::unique_ptr<QThread> archiveCleanup_;
    QFileSystemWatcher watcher_;
    QTimer localScan_;
    bool installing_ = false;
    bool localAttempted_ = false;
    bool localInstallPending_ = false;
    QString status_;
};

} // namespace framedoubler::ui
