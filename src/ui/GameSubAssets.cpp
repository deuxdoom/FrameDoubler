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
#include <QLocale>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

namespace framedoubler::ui {
namespace {
constexpr std::array packageIds{"worker", "radio", "music", "npc", "police"};
constexpr qint64 catalogLimit = 8 * 1024 * 1024;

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
} // namespace

struct GameSubAssets::Package {
    struct Archive {
        QByteArray url, hash;
        std::vector<std::pair<QByteArray, QByteArray>> memberStrings, volumeStrings;
        std::vector<ModelFile> members;
        std::vector<ModelSource> volumes;
    };
    std::vector<Archive> archives;
    std::vector<ModelAsset> assets;
    qint64 diskBytes = 0;
    qint64 downloadBytes = 0;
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
        constexpr qint64 maxTotalBytes = qint64(1) << 40;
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
            package->downloadBytes += bytes;
            archive.url = catalogUrl.resolved(QUrl(name)).toEncoded();
            archive.memberStrings.reserve(files.size());
            archive.members.reserve(files.size());
            for (const auto& file : files) {
                const auto member = file.toObject();
                const auto path = member.value(QStringLiteral("path")).toString();
                const auto size = member.value(QStringLiteral("bytes")).toInteger(-1);
                auto hash = digest(member);
                if (!safeMember(path) || size < 0 || size > maxTotalBytes - package->diskBytes || hash.isEmpty())
                    return std::nullopt;
                const auto key = path.toLower();
                if (names.contains(key) || directories.contains(key)) return std::nullopt;
                names.insert(key);
                for (auto end = key.lastIndexOf(u'/'); end > 0; end = key.lastIndexOf(u'/', end - 1)) {
                    const auto dir = key.left(end);
                    if (names.contains(dir)) return std::nullopt;
                    directories.insert(dir);
                }
                const auto& storage = archive.memberStrings.emplace_back(path.toLatin1(), std::move(hash));
                archive.members.push_back({storage.first.constData(), storage.second.constData(), size});
                package->diskBytes += size;
            }
            package->assets.push_back({packageIds[index], archive.url.constData(), bytes, archive.hash.constData(),
                archive.members, "", 0, true, {}, true, true, archiveList.size() > 1, archive.volumes});
        }
        catalog[index] = std::move(package);
    }
    return catalog;
}

GameSubAssets::GameSubAssets(const QString& dataDirectory, const QString& importRoot, const QUrl& catalogUrl, QObject* parent)
    : QObject(parent), root_(QDir(dataDirectory).filePath(QStringLiteral("gamesub"))),
      importDirectory_(QDir(importRoot).filePath(QStringLiteral("gamesub"))), catalogUrl_(catalogUrl),
      installer_(root_, {}, importDirectory_) {
    const auto bundled = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("lib/gamesub-manifest.json"));
    for (const auto& path : {cachePath(root_), bundled}) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly) || file.size() > catalogLimit) continue;
        if (auto catalog = parseCatalog(file.readAll(), catalogUrl_)) {
            catalog_ = std::move(*catalog);
            break;
        }
    }
    refresh();
    connect(&installer_, &ModelAssets::changed, this, [this] {
        if (active_ < 0) return;
        status_ = installer_.status();
        if (!installer_.downloading()) {
            const int index = active_;
            active_ = -1;
            refresh();
            if (installed_[index])
                log::info("gamesub-assets", std::string("installed package ") + packageIds[index]);
            localScan_.start();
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

GameSubAssets::~GameSubAssets() { closeCatalog(); }

void GameSubAssets::refresh() {
    for (size_t i = 0; i < catalog_.size(); ++i) {
        const auto* package = catalog_[i].get();
        present_[i] = QFileInfo(QDir(root_).filePath(QLatin1String(packageIds[i]))).isDir();
        installed_[i] = package && present_[i] && std::ranges::all_of(package->assets,
            [this](const ModelAsset& part) { return ModelAssets::verify(root_, part, false); });
    }
    emit packagesChanged();
}

QVariantList GameSubAssets::packages() const {
    QVariantList list;
    const QLocale locale;
    for (size_t i = 0; i < catalog_.size(); ++i) {
        const auto* package = catalog_[i].get();
        list.push_back(QVariantMap{
            {QStringLiteral("id"), QString::fromLatin1(packageIds[i])},
            {QStringLiteral("available"), package != nullptr},
            {QStringLiteral("present"), present_[i]},
            {QStringLiteral("installed"), installed_[i]},
            {QStringLiteral("downloadSize"), package ? locale.formattedDataSize(package->downloadBytes) : QString{}},
            {QStringLiteral("installedSize"), package ? locale.formattedDataSize(package->diskBytes) : QString{}}
        });
    }
    return list;
}

QString GameSubAssets::activePackage() const {
    return active_ < 0 ? QString{} : QString::fromLatin1(packageIds[active_]);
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
    return active_ < 0 ? 0.0 : double(installer_.received()) / double(installer_.totalBytes());
}

void GameSubAssets::check() {
    if (checking() || active_ >= 0) return;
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
    else if (auto catalog = parseCatalog(json, catalogUrl_)) {
        const QFileInfo root(root_);
        QSaveFile cache(cachePath(root_));
        if (root.isSymLink() || root.isJunction() || !QDir().mkpath(root_) || !cache.open(QIODevice::WriteOnly) ||
            cache.write(json) != json.size() || !cache.commit()) {
            status_ = tr("게임 자막 자료 목록을 저장하지 못했습니다.");
        } else {
            installer_.setAssets({});
            catalog_ = std::move(*catalog);
            refresh();
            localScan_.start();
            status_ = std::ranges::none_of(catalog_, [](const auto& pack) { return bool(pack); })
                ? tr("아직 공개된 게임 자막 자료가 없습니다.") : QString{};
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

void GameSubAssets::download(const QString& id) {
    const int index = packageIndex(id);
    if (checking() || active_ >= 0 || index < 0 || !catalog_[index]) return;
    startInstall(index, false);
}

void GameSubAssets::startInstall(int index, bool localOnly) {
    if (!installer_.setAssets(catalog_[index]->assets)) return;
    triedLocal_[index] = true;
    active_ = index;
    if (localOnly) log::info("gamesub-assets", std::string("installing local ZIPs for ") + packageIds[index]);
    installer_.download(true, localOnly);
}

bool GameSubAssets::scanLocal() {
    if (checking() || active_ >= 0) return false;
    const QDir drop(importDirectory_);
    const auto watched = watcher_.files();
    for (const auto& file : drop.entryInfoList({QStringLiteral("gamesub-*.zip"), QStringLiteral("gamesub-*.zip.*")},
                                                QDir::Files | QDir::NoSymLinks)) {
        const auto path = file.absoluteFilePath();
        if (!watched.contains(path)) watcher_.addPath(path);
    }
    for (int index = 0; index < int(catalog_.size()); ++index) {
        if (!catalog_[index] || installed_[index] || triedLocal_[index]) continue;
        if (!std::ranges::all_of(catalog_[index]->assets,
                [this](const auto& asset) { return ModelAssets::localArchiveAvailable(importDirectory_, asset); })) continue;
        startInstall(index, true);
        return true;
    }
    return false;
}

void GameSubAssets::importLocal() {
    if (checking() || active_ >= 0) return;
    triedLocal_.fill(false);
    if (scanLocal()) return;
    status_ = tr("설치할 로컬 자막 ZIP이 없습니다. 분할 파일이 모두 있는지 확인하세요.");
    emit operationChanged();
}

void GameSubAssets::cancel() {
    if (checking()) {
        closeCatalog();
        emit operationChanged();
    } else installer_.cancel();
}

void GameSubAssets::remove(const QString& id) {
    const int index = packageIndex(id);
    if (checking() || active_ >= 0 || index < 0 || !present_[index]) return;
    ModelAsset asset{};
    asset.destination = packageIds[index];
    asset.ownedDirectory = true;
    const bool removed = installer_.remove(asset);
    triedLocal_[index] = true;
    status_ = removed ? QString{} : tr("게임 자막 자료를 완전히 삭제하지 못했습니다.");
    refresh();
    emit operationChanged();
}

} // namespace framedoubler::ui
