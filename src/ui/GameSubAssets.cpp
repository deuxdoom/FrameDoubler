// SPDX-License-Identifier: GPL-3.0-only
#include "GameSubAssets.h"
#include "framedoubler/Brand.h"
#include "framedoubler/Log.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QThread>
#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

namespace framedoubler::ui {
namespace {
constexpr std::array packageIds{"worker", "radio", "music", "npc", "police"};
constexpr std::array workerEntries{"app", "libs", "runtime", "resources.json"};
constexpr qint64 catalogLimit = 8 * 1024 * 1024;
constexpr qint64 maxMemberBytes = qint64(1) << 40;

int packageIndex(const QString& id) {
    for (int index = 0; index < int(packageIds.size()); ++index)
        if (id == QLatin1String(packageIds[index])) return index;
    return -1;
}

QString cachePath(const QString& root) {
    return QDir(root).filePath(QStringLiteral("gamesub-manifest.json"));
}

QByteArray digest(const QJsonObject& object) {
    static const QRegularExpression pattern(QStringLiteral("^[a-f0-9]{64}\\z"));
    const auto text = object.value(QStringLiteral("sha256")).toString().toLower();
    return pattern.match(text).hasMatch() ? text.toLatin1() : QByteArray{};
}

bool safeMember(const QString& path) {
    static const QRegularExpression component(QStringLiteral("^[A-Za-z0-9_.+@() -]+\\z"));
    static const QRegularExpression reserved(QStringLiteral("^(?:con|prn|aux|nul|com[0-9]|lpt[0-9])\\z"),
                                             QRegularExpression::CaseInsensitiveOption);
    if (path.isEmpty() || path.size() > 512) return false;
    const auto parts = QStringView(path).split(u'/');
    return std::ranges::all_of(parts, [&](QStringView part) {
        const auto name = part.toString();
        return !name.isEmpty() && !name.startsWith(u' ') && !name.endsWith(u' ') && !name.endsWith(u'.') &&
            component.match(name).hasMatch() && !reserved.match(name.section(u'.', 0, 0).trimmed()).hasMatch();
    });
}

bool readMembers(const QJsonArray& files, std::vector<std::pair<QByteArray, QByteArray>>& strings,
                 std::vector<ModelFile>& members, QSet<QString>& names, QSet<QString>& directories,
                 qint64& diskBytes, bool worker = false) {
    if (files.isEmpty()) return false;
    strings.reserve(files.size());
    members.reserve(files.size());
    for (const auto& file : files) {
        const auto member = file.toObject();
        const auto path = member.value(QStringLiteral("path")).toString();
        const auto size = member.value(QStringLiteral("bytes")).toInteger(-1);
        auto hash = digest(member);
        if (!safeMember(path) || size < 0 || size > maxMemberBytes - diskBytes || hash.isEmpty()) return false;
        const auto key = path.toLower();
        if (worker && std::ranges::none_of(workerEntries, [&](const char* entry) {
                return key.section(u'/', 0, 0) == QLatin1String(entry);
            })) return false;
        if (names.contains(key) || directories.contains(key)) return false;
        names.insert(key);
        for (auto end = key.lastIndexOf(u'/'); end > 0; end = key.lastIndexOf(u'/', end - 1)) {
            const auto dir = key.left(end);
            if (names.contains(dir)) return false;
            directories.insert(dir);
        }
        const auto& storage = strings.emplace_back(path.toLatin1(), std::move(hash));
        members.push_back({storage.first.constData(), storage.second.constData(), size});
        diskBytes += size;
    }
    return true;
}
} // namespace

struct GameSubAssets::Package {
    struct Archive {
        QByteArray url, hash;
        std::vector<std::pair<QByteArray, QByteArray>> memberStrings, archiveMemberStrings, volumeStrings;
        std::vector<ModelFile> members, archiveMembers;
        std::vector<ModelSource> volumes;
    };
    std::vector<Archive> archives;
    std::vector<ModelAsset> assets;
    qint64 diskBytes = 0;
};

std::optional<GameSubAssets::Catalog> GameSubAssets::parseCatalog(const QByteArray& json, const QUrl& catalogUrl) {
    const auto document = QJsonDocument::fromJson(json);
    const auto root = document.object();
    if (root.value(QStringLiteral("schema")).toInt() != 1 || !root.value(QStringLiteral("packages")).isObject())
        return std::nullopt;

    static const QRegularExpression zipName(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9._-]{0,119}\\.zip\\z"));
    constexpr qint64 maxFileBytes = qint64(1) << 31;
    Catalog catalog;
    const auto packages = root.value(QStringLiteral("packages")).toObject();
    for (auto it = packages.begin(); it != packages.end(); ++it) {
        const int index = packageIndex(it.key());
        if (index < 0) continue;
        const auto entry = it.value().toObject();
        auto package = std::make_unique<Package>();
        const auto archiveList = entry.contains(QStringLiteral("archives"))
            ? entry.value(QStringLiteral("archives")).toArray() : QJsonArray{entry};
        if (archiveList.isEmpty() || archiveList.size() > 32) return std::nullopt;
        package->archives.reserve(archiveList.size());
        package->assets.reserve(archiveList.size());
        QSet<QString> names, directories, archiveNames;
        for (const auto& value : archiveList) {
            const auto item = value.toObject();
            const auto name = item.value(QStringLiteral("file")).toString();
            const auto bytes = item.value(QStringLiteral("bytes")).toInteger(-1);
            const auto files = item.value(QStringLiteral("files")).toArray();
            const auto volumes = item.value(QStringLiteral("volumes")).toArray();
            auto& archive = package->archives.emplace_back();
            archive.hash = digest(item);
            if (!zipName.match(name).hasMatch() || bytes <= 0 || (volumes.isEmpty() && bytes >= maxFileBytes) ||
                volumes.size() > 64 || archive.hash.isEmpty() || files.isEmpty() ||
                archiveNames.contains(name.toLower())) return std::nullopt;
            archiveNames.insert(name.toLower());
            archive.volumeStrings.reserve(volumes.size());
            archive.volumes.reserve(volumes.size());
            qint64 volumeBytes = 0;
            for (const auto& part : volumes) {
                const auto volume = part.toObject();
                const auto file = volume.value(QStringLiteral("file")).toString();
                const auto size = volume.value(QStringLiteral("bytes")).toInteger(-1);
                auto hash = digest(volume);
                const auto number = QString::number(archive.volumes.size() + 1).rightJustified(3, QLatin1Char('0'));
                const auto expectedName = name + u'.' + number;
                if (file != expectedName || size <= 0 || size >= maxFileBytes || hash.isEmpty() ||
                    archiveNames.contains(file.toLower())) return std::nullopt;
                archiveNames.insert(file.toLower());
                volumeBytes += size;
                const auto& storage = archive.volumeStrings.emplace_back(
                    catalogUrl.resolved(QUrl(file)).toEncoded(), std::move(hash));
                archive.volumes.push_back({storage.first.constData(), false, size, storage.second.constData()});
            }
            if (!volumes.isEmpty() && volumeBytes != bytes) return std::nullopt;
            archive.url = catalogUrl.resolved(QUrl(name)).toEncoded();
            if (!readMembers(files, archive.memberStrings, archive.members, names, directories,
                             package->diskBytes, index == 0)) return std::nullopt;
            if (item.contains(QStringLiteral("archive_files"))) {
                QSet<QString> packedNames, packedDirectories;
                qint64 packedBytes = 0;
                if (it.key() != QStringLiteral("police") || archiveList.size() != 1 ||
                    !readMembers(item.value(QStringLiteral("archive_files")).toArray(), archive.archiveMemberStrings,
                                 archive.archiveMembers, packedNames, packedDirectories, packedBytes) ||
                    !packedNames.contains(QStringLiteral("prepare.json"))) return std::nullopt;
            }
            package->assets.push_back({index == 0 ? "." : packageIds[index], archive.url.constData(), bytes,
                archive.hash.constData(), archive.members, "", 0, true, {}, true, true,
                archiveList.size() > 1, archive.volumes,
                index == 0 ? std::span<const char* const>(workerEntries) : std::span<const char* const>{},
                archive.archiveMembers, "app/framedoubler_prepare_police.py"});
        }
        catalog[index] = std::move(package);
    }
    return catalog;
}

bool GameSubAssets::completeCatalog(const Catalog& catalog) {
    return std::ranges::all_of(catalog, [](const auto& package) { return bool(package); });
}

GameSubAssets::GameSubAssets(const QString& libraryDirectory, const QString& importRoot, const QUrl& catalogUrl,
                             QObject* parent, const QString& dataDirectory)
    : QObject(parent), root_(QDir(libraryDirectory).filePath(QStringLiteral("gamesub"))),
      stateDirectory_(dataDirectory.isEmpty() ? root_ : QDir(dataDirectory).filePath(QStringLiteral("gamesub"))),
      importDirectory_(QDir(importRoot).filePath(QStringLiteral("gamesub"))), catalogUrl_(catalogUrl),
      installer_(root_, {}, importDirectory_, importRoot) {
    const QDir old(QDir(importRoot).filePath(QStringLiteral("user-data-2.0.0/gamesub")));
    const QDir installed(root_);
    const auto adoptWorker = [&](const QDir& from) {
        const auto worker = from.filePath(QStringLiteral("worker"));
        if (QFileInfo(worker).isDir() && ModelAssets::migrateEntries(worker, root_, workerEntries)) QDir().rmdir(worker);
    };
    adoptWorker(installed);
    if (old.exists() && !QFileInfo(old.absolutePath()).isJunction() && !QFileInfo(old.absolutePath()).isSymLink()) {
        adoptWorker(old);
        for (auto id : std::span(packageIds).subspan(1)) {
            if (old.exists(QLatin1String(id))) ModelAssets::migrateEntries(old.path(), root_, std::span(&id, 1));
        }
        const char* manifest = "gamesub-manifest.json";
        if (old.exists(QLatin1String(manifest))) ModelAssets::migrateEntries(old.path(), root_, std::span(&manifest, 1));
        for (const char* entry : {"originals", "cache"}) {
            if (old.exists(QLatin1String(entry))) ModelAssets::migrateEntries(old.path(), stateDirectory_, std::span(&entry, 1));
        }
        if (QDir().rmdir(old.absolutePath())) QDir().rmdir(QFileInfo(old.absolutePath()).absolutePath());
    }
    const auto bundled = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("lib/gamesub-manifest.json"));
    for (const auto& path : {cachePath(root_), bundled}) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly) || file.size() > catalogLimit) continue;
        if (auto catalog = parseCatalog(file.readAll(), catalogUrl_); catalog && completeCatalog(*catalog)) {
            catalog_ = std::move(*catalog);
            break;
        }
    }
    refresh();
    connect(&installer_, &ModelAssets::changed, this, [this] {
        if (!installing_) return;
        status_ = installer_.status();
        if (!installer_.downloading()) {
            installing_ = false;
            installer_.setAssets({});
            pendingAssets_.clear();
            refresh();
            if (ready()) {
                status_.clear();
                log::info("gamesub-assets", "installed all GTA 6 subtitle components");
                startArchiveCleanup();
            }
        }
        emit operationChanged();
    });
    localScan_.setSingleShot(true);
    localScan_.setInterval(500);
    connect(&localScan_, &QTimer::timeout, this, [this] { scanLocal(); });
    connect(&watcher_, &QFileSystemWatcher::directoryChanged, &localScan_, qOverload<>(&QTimer::start));
    connect(&watcher_, &QFileSystemWatcher::fileChanged, &localScan_, qOverload<>(&QTimer::start));
    if (QDir().mkpath(importDirectory_) && !QFileInfo(importDirectory_).isSymLink() && !QFileInfo(importDirectory_).isJunction())
        watcher_.addPath(importDirectory_);
    localScan_.start();
}

GameSubAssets::~GameSubAssets() {
    closeCatalog();
    if (archiveCleanup_) {
        archiveCleanup_->requestInterruption();
        archiveCleanup_->wait();
    }
}

void GameSubAssets::refresh() {
    for (size_t i = 0; i < catalog_.size(); ++i) {
        const auto* package = catalog_[i].get();
        const QDir root(root_);
        present_[i] = i == 0 ? std::ranges::any_of(workerEntries, [&](const char* entry) { return root.exists(QLatin1String(entry)); })
                             : QFileInfo(root.filePath(QLatin1String(packageIds[i]))).isDir();
        installed_[i] = package && present_[i] && std::ranges::all_of(package->assets,
            [this](const ModelAsset& part) { return ModelAssets::verify(root_, part, false); });
    }
    emit packagesChanged();
}

bool GameSubAssets::ready() const {
    return std::ranges::all_of(installed_, [](bool installed) { return installed; });
}

bool GameSubAssets::hasFiles() const {
    return std::ranges::any_of(present_, [](bool present) { return present; });
}

bool GameSubAssets::installed(const QString& id) const {
    const int index = packageIndex(id);
    return index >= 0 && installed_[index];
}

QUrl GameSubAssets::mirrorUrl() const {
    return QUrl(QString::fromLatin1(brand::kGameSubDriveFolderUrl));
}

void GameSubAssets::openDirectory() {
    if (QDir().mkpath(importDirectory_)) QDesktopServices::openUrl(QUrl::fromLocalFile(importDirectory_));
}

double GameSubAssets::progress() const {
    return installing_ ? double(installer_.received()) / double(installer_.totalBytes()) : 0.0;
}

void GameSubAssets::download() {
    if (busy() || ready()) return;
    setLocalInstallPending(false);
    QNetworkRequest request(catalogUrl_);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setMaximumRedirectsAllowed(8);
    request.setTransferTimeout(20000);
    request.setRawHeader("Accept-Encoding", "identity");
    reply_ = network_.get(request);
    reply_->setReadBufferSize(256 * 1024);
    connect(reply_, &QNetworkReply::readyRead, this, &GameSubAssets::readCatalog);
    connect(reply_, &QNetworkReply::finished, this, &GameSubAssets::finishCatalog);
    status_.clear();
    emit operationChanged();
}

void GameSubAssets::readCatalog() {
    if (!reply_) return;
    response_ += reply_->readAll();
    if (response_.size() <= catalogLimit) return;
    closeCatalog();
    status_ = tr("게임 자막 자료 목록을 검증하지 못했습니다.");
    emit operationChanged();
}

void GameSubAssets::finishCatalog() {
    readCatalog();
    if (!reply_) return;
    const auto code = reply_->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const auto error = reply_->error();
    auto json = std::exchange(response_, {});
    closeCatalog();
    if (code == 404) status_ = tr("아직 공개된 게임 자막 자료가 없습니다.");
    else if (code != 200 || error != QNetworkReply::NoError) status_ = tr("게임 자막 자료 목록을 받지 못했습니다.");
    else if (auto catalog = parseCatalog(json, catalogUrl_); catalog && completeCatalog(*catalog)) {
        const QFileInfo root(root_);
        QSaveFile cache(cachePath(root_));
        if (root.isSymLink() || root.isJunction() || !QDir().mkpath(root_) || !cache.open(QIODevice::WriteOnly) ||
            cache.write(json) != json.size() || !cache.commit()) {
            status_ = tr("게임 자막 자료 목록을 저장하지 못했습니다.");
        } else {
            installer_.setAssets({});
            catalog_ = std::move(*catalog);
            refresh();
            if (startInstall(false)) return;
            status_.clear();
        }
    } else status_ = tr("게임 자막 자료 목록을 검증하지 못했습니다.");
    emit operationChanged();
}

void GameSubAssets::closeCatalog() {
    if (auto* reply = std::exchange(reply_, nullptr)) {
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
    response_.clear();
}

bool GameSubAssets::startInstall(bool localOnly) {
    if (!completeCatalog(catalog_) || ready()) return false;
    if (localOnly && !localArchivesReady()) return false;
    pendingAssets_.clear();
    for (size_t i = 0; i < catalog_.size(); ++i) {
        if (installed_[i]) continue;
        const auto& assets = catalog_[i]->assets;
        pendingAssets_.insert(pendingAssets_.end(), assets.begin(), assets.end());
    }
    if (!installer_.setAssets(pendingAssets_)) return false;
    installing_ = true;
    if (localOnly) {
        localAttempted_ = true;
        log::info("gamesub-assets", "installing GTA 6 subtitle components from local ZIPs");
    }
    installer_.download(true, localOnly);
    return true;
}

void GameSubAssets::setLocalInstallPending(bool pending) {
    if (localInstallPending_ == pending) return;
    localInstallPending_ = pending;
    emit localInstallPendingChanged();
}

bool GameSubAssets::localArchivesReady() const {
    if (!completeCatalog(catalog_) || ready()) return false;
    for (size_t i = 0; i < catalog_.size(); ++i) {
        if (installed_[i]) continue;
        for (const auto& asset : catalog_[i]->assets)
            if (!ModelAssets::localArchiveAvailable(importDirectory_, asset)) return false;
    }
    return true;
}

bool GameSubAssets::scanLocal() {
    if (busy() || localAttempted_) return false;
    if (ready()) {
        startArchiveCleanup();
        return false;
    }
    const QDir drop(importDirectory_);
    const auto watched = watcher_.files();
    for (const auto& file : drop.entryInfoList({QStringLiteral("gamesub-*.zip"), QStringLiteral("gamesub-*.zip.*")},
                                                QDir::Files | QDir::NoSymLinks)) {
        const auto path = file.absoluteFilePath();
        if (!watched.contains(path)) watcher_.addPath(path);
    }
    setLocalInstallPending(localArchivesReady());
    return localInstallPending_;
}

void GameSubAssets::startArchiveCleanup() {
    if (busy() || !ready() || QDir(importDirectory_).entryList({QStringLiteral("gamesub-*.zip"),
            QStringLiteral("gamesub-*.zip.*")}, QDir::Files | QDir::NoSymLinks).isEmpty()) return;
    std::vector<ModelAsset> assets;
    for (const auto& package : catalog_)
        assets.insert(assets.end(), package->assets.begin(), package->assets.end());
    archiveCleanup_.reset(QThread::create([this, assets = std::move(assets)] {
        ModelAssets::cleanInstalledArchives(root_, importDirectory_, assets);
    }));
    connect(archiveCleanup_.get(), &QThread::finished, this, [this] {
        archiveCleanup_->wait();
        archiveCleanup_.reset();
        emit operationChanged();
    });
    archiveCleanup_->start(QThread::LowPriority);
    emit operationChanged();
}

void GameSubAssets::importLocal() {
    if (busy() || ready()) return;
    localAttempted_ = false;
    if (scanLocal()) return;
    status_ = completeCatalog(catalog_)
        ? tr("자막 ZIP과 분할 파일이 모두 복사되면 설치할지 묻습니다.")
        : tr("게임 자막 자료 목록을 검증하지 못했습니다.");
    emit operationChanged();
}

void GameSubAssets::respondToLocalInstall(bool install) {
    if (!localInstallPending_) return;
    setLocalInstallPending(false);
    localAttempted_ = true;
    if (!install || busy() || ready()) return;
    if (!startInstall(true)) {
        localAttempted_ = false;
        status_ = tr("자막 ZIP과 분할 파일이 모두 복사되면 설치할지 묻습니다.");
        emit operationChanged();
    }
}

void GameSubAssets::cancel() {
    setLocalInstallPending(false);
    localAttempted_ = true;
    if (checking()) {
        closeCatalog();
        emit operationChanged();
    } else installer_.cancel();
}

void GameSubAssets::remove() {
    if (busy() || !hasFiles()) return;
    setLocalInstallPending(false);
    localAttempted_ = true;
    bool removed = true;
    for (size_t i = 0; i < present_.size(); ++i) {
        if (!present_[i]) continue;
        ModelAsset asset{};
        asset.destination = i == 0 ? "." : packageIds[i];
        asset.ownedDirectory = true;
        if (i == 0) asset.ownedEntries = workerEntries;
        if (!installer_.remove(asset)) removed = false;
    }
    status_ = removed ? QString{} : tr("게임 자막 자료를 완전히 삭제하지 못했습니다.");
    refresh();
    emit operationChanged();
}

} // namespace framedoubler::ui
