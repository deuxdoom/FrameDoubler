// SPDX-License-Identifier: GPL-3.0-only
#include "SongGrylls.h"
#include "framedoubler/Brand.h"
#include "framedoubler/Log.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>
#include <QVersionNumber>
#include <qt_windows.h>
#include <array>
#include <utility>

namespace framedoubler::ui {
namespace {
struct Channel {
    const char* id;
    const char* file;
    const char* legacyRevision;
    qint64 legacySize;
};
constexpr std::array channels{
    Channel{"npc", "npc/subtitles.zh-Hans.sqlite", "2026-12-05-street-dogwalker-v5-packed-v1", 41959424},
    Channel{"police_unified", "police/unified.subtitles.zh-Hans.sqlite",
            "ee1740748603203501742270f54bf848a3fbe18891996f82ebd0c83d55356d97", 382636032},
    Channel{"radio", "radio/subtitles.zh-Hans.sqlite", "2026-12-07-snapmatic-mix-v1", 7131136}
};
const auto prefix = QStringLiteral("songgrylls-");

QVersionNumber number(const QString& tag) {
    static const QRegularExpression pattern(QStringLiteral("^[vV]?([0-9]{1,6}(?:\\.[0-9]{1,6}){1,3})\\z"));
    return QVersionNumber::fromString(pattern.match(tag).captured(1));
}

bool regular(const QFileInfo& info, bool directory = false) {
    return !info.isSymLink() && !info.isJunction() && (directory ? info.isDir() : info.isFile());
}

QString stamp(const QFileInfo& file) {
    return file.absoluteFilePath() + u'|' + QString::number(file.size()) + u'|'
        + QString::number(file.lastModified().toMSecsSinceEpoch());
}

// A copy in progress keeps the file open for writing.
bool writing(const QString& path) {
    const auto native = QDir::toNativeSeparators(path).toStdWString();
    const HANDLE handle = CreateFileW(native.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                      FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_SHARING_VIOLATION;
    CloseHandle(handle);
    return false;
}

QJsonObject object(const QString& path) {
    QFile file(path);
    if (!regular(QFileInfo(file)) || !file.open(QIODevice::ReadOnly) || file.size() > 1024 * 1024) return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

QStringList installedTags(const QString& root) {
    QStringList result;
    for (const auto& name : QDir(root).entryList({prefix + u'*'}, QDir::Dirs | QDir::NoSymLinks)) {
        const auto tag = name.mid(prefix.size());
        if (!number(tag).isNull()) result.append(tag);
    }
    return result;
}

bool discard(const QString& root, const QString& tag) {
    const QDir dir(QDir(root).filePath(prefix + tag));
    if (!regular(QFileInfo(dir.path()), true)) return false;
    const auto receipt = dir.filePath(QStringLiteral("installation.json"));
    if (tag != u"1.2" && object(receipt).value("tag").toString() != tag) return false;
    for (const auto& channel : channels) {
        const QFileInfo file(dir.filePath(QLatin1String(channel.file)));
        if (regular(QFileInfo(file.absolutePath()), true) && regular(file)) {
            QFile::remove(file.filePath());
            QDir().rmdir(file.absolutePath());
        }
    }
    if (regular(QFileInfo(receipt))) QFile::remove(receipt);
    return QDir().rmdir(dir.path());
}
} // namespace

SongGrylls::SongGrylls(QString root, QString state, QString dropDirectory, std::function<bool()> canStart)
    : root_(std::move(root)), choice_(QDir(state).filePath(QStringLiteral("translation-source"))),
      drop_(std::move(dropDirectory)), canStart_(std::move(canStart)), downloader_(root_, {}) {
    connect(&downloader_, &ModelAssets::changed, this, [this] {
        if (downloader_.downloading()) {
            emit changed();
        } else if (downloader_.succeeded()) {
            status_ = tr("번역 파일을 확인하고 있습니다…");
            run(Step::Validate, {QStringLiteral("install"), root_, stage_->path(), nextTag_});
        } else {
            finish(downloader_.status());
        }
    });
    validator_.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* args) {
        args->flags |= CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS;
    });
    connect(&validator_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) finish(tr("게임 자막 자료를 열지 못했습니다. 설치를 복구하세요."));
    });
    connect(&validator_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus exit) {
        const auto step = std::exchange(step_, Step::None);
        if (!cancelled_ && exit == QProcess::NormalExit && code == 0) {
            if (step == Step::Probe) probed(validator_.readAllStandardOutput());
            else commit();
            return;
        }
        if (!cancelled_)
            log::warn("gamesub-assets", "SongGrylls package rejected: "
                + validator_.readAllStandardError().right(400).trimmed().toStdString());
        finish(tr("송그릴 번역 파일을 확인할 수 없습니다. 기존 번역을 유지합니다."));
    });
    scan_.setSingleShot(true);
    connect(&scan_, &QTimer::timeout, this, &SongGrylls::scan);
    connect(&watcher_, &QFileSystemWatcher::directoryChanged, this, [this] { scan_.start(1500); });
    if (QDir().mkpath(drop_) && regular(QFileInfo(drop_), true)) watcher_.addPath(drop_);
}

SongGrylls::~SongGrylls() {
    if (reply_) reply_->disconnect(this);
    validator_.disconnect(this);
    if (validator_.state() != QProcess::NotRunning) {
        validator_.kill();
        validator_.waitForFinished(2000);
    }
}

QString SongGrylls::version() const { return number(tag_).toString(); }

QUrl SongGrylls::source() const { return QUrl(QString::fromLatin1(brand::kSongGryllsRepositoryUrl)); }

QUrl SongGrylls::author() const { return QUrl(QString::fromLatin1(brand::kSongGryllsAuthorUrl)); }

QString SongGrylls::subtitle(const QString& engineId) const {
    if (active_) {
        for (const auto& channel : channels)
            if (engineId == QLatin1String(channel.id)) return prefix + tag_ + u'/' + QLatin1String(channel.file);
    }
    return {};
}

bool SongGrylls::validPack(const QString& tag) const {
    const QDir dir(QDir(root_).filePath(prefix + tag));
    if (!regular(QFileInfo(dir.path()), true)) return false;
    const auto path = dir.filePath(QStringLiteral("installation.json"));
    const bool legacy = tag == u"1.2" && !QFileInfo::exists(path);
    const auto receipt = object(path);
    if (!legacy && receipt.value("tag").toString() != tag) return false;
    const auto sizes = receipt.value("sizes").toObject();
    const auto revisions = receipt.value("revisions").toObject();
    const auto resources = object(QDir(root_).filePath(QStringLiteral("resources.json"))).value("resources").toArray();
    for (const auto& channel : channels) {
        const auto name = QLatin1String(channel.file);
        const auto id = QLatin1String(channel.id);
        const auto size = legacy ? channel.legacySize : sizes.value(name).toInteger();
        const auto expected = legacy ? QString::fromLatin1(channel.legacyRevision) : revisions.value(id).toString();
        const QFileInfo file(dir.filePath(name));
        if (size <= 0 || !regular(QFileInfo(file.absolutePath()), true) || !regular(file) || file.size() != size) return false;
        bool found = false;
        for (const auto& item : resources) {
            const auto row = item.toObject();
            if (row.value("id").toString() == id && row.value("revision").toString() == expected) found = true;
        }
        if (!found || expected.isEmpty()) return false;
    }
    return true;
}

void SongGrylls::refresh(bool ready) {
    tag_.clear();
    if (ready) {
        const auto tags = installedTags(root_);
        for (const auto& tag : tags)
            if (number(tag) > number(tag_) && validPack(tag)) tag_ = tag;
        if (tags.size() > 1) QTimer::singleShot(8000, this, &SongGrylls::removeRetired);
    }
    QFile choice(choice_);
    active_ = installed() && regular(QFileInfo(choice)) && choice.open(QIODevice::ReadOnly)
        && choice.read(64) == (prefix + tag_).toLatin1();
    ready_ = ready;
    if (ready) scan_.start(1500);
}

bool SongGrylls::writeChoice(const QString& tag) {
    QSaveFile file(choice_);
    const QByteArray value = tag.isEmpty() ? QByteArray("framedoubler") : (prefix + tag).toLatin1();
    const auto folder = QFileInfo(choice_).absolutePath();
    return QDir().mkpath(folder) && regular(QFileInfo(folder), true) && !QFileInfo(choice_).isSymLink() &&
        file.open(QIODevice::WriteOnly) && file.write(value) == value.size() && file.commit();
}

void SongGrylls::select(bool enable) {
    if (busy_ || active_ == enable) return;
    if (enable && (!installed() || !validPack(tag_))) {
        finish(tr("송그릴 번역 파일을 확인할 수 없습니다. 기존 번역을 유지합니다."));
        return;
    }
    if (!writeChoice(enable ? tag_ : QString{})) {
        finish(tr("자막 번역 선택을 저장하지 못했습니다."));
        return;
    }
    active_ = enable;
    emit applied();
    finish({});
}

double SongGrylls::progress() const {
    if (!downloader_.downloading() || archive_.bytes <= 0) return -1;
    return double(downloader_.received()) / double(archive_.bytes);
}

void SongGrylls::checkAndApply() {
    if (busy_) return;
    busy_ = true;
    cancelled_ = false;
    response_.clear();
    status_ = tr("송그릴 최신 버전을 확인하고 있습니다…");
    QNetworkRequest request(QUrl(QString::fromLatin1(brand::kSongGryllsLatestApi)));
    request.setTransferTimeout(20000);
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setRawHeader("User-Agent", brand::kProductName);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    reply_ = network_.get(request);
    reply_->setReadBufferSize(1024 * 1024);
    connect(reply_, &QNetworkReply::readyRead, this, &SongGrylls::readRelease);
    connect(reply_, &QNetworkReply::finished, this, [this] {
        readRelease();
        if (!reply_) return;
        auto* reply = std::exchange(reply_, nullptr);
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError || reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200) {
            finish(tr("송그릴 업데이트를 확인하지 못했습니다. 잠시 후 다시 시도하세요."));
            return;
        }
        download(QJsonDocument::fromJson(response_).object());
    });
    emit changed();
}

void SongGrylls::readRelease() {
    if (!reply_ || !reply_->isOpen()) return;
    response_ += reply_->readAll();
    if (response_.size() > 1024 * 1024) {
        auto* reply = std::exchange(reply_, nullptr);
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
        finish(tr("송그릴 업데이트를 확인하지 못했습니다. 잠시 후 다시 시도하세요."));
    }
}

void SongGrylls::download(const QJsonObject& release) {
    const auto invalid = tr("송그릴 업데이트를 확인하지 못했습니다. 잠시 후 다시 시도하세요.");
    nextTag_ = release.value("tag_name").toString();
    const auto next = number(nextTag_);
    if (release.value("draft").toBool(true) || release.value("prerelease").toBool(true) ||
        next.isNull() || next < QVersionNumber(1, 2)) {
        finish(invalid);
        return;
    }
    if (installed() && next.normalized() <= number(tag_).normalized()) {
        finish(tr("송그릴 최신 버전(%1)이 설치되어 있습니다.").arg(version()));
        return;
    }

    QJsonObject zip;
    for (const auto& value : release.value("assets").toArray()) {
        const auto item = value.toObject();
        const auto name = item.value("name").toString();
        if (item.value("state").toString() != u"uploaded" || !name.endsWith(".zip", Qt::CaseInsensitive)) continue;
        if (!zip.isEmpty() || name.contains(u'/') || name.contains(u'\\')) {
            finish(invalid);
            return;
        }
        zip = item;
    }
    const auto url = QUrl(zip.value("browser_download_url").toString(), QUrl::StrictMode);
    const auto expected = QUrl(QString::fromLatin1(brand::kSongGryllsReleasesUrl) + "download/" + nextTag_ + u'/');
    static const QRegularExpression digest(QStringLiteral("^sha256:([a-f0-9]{64})\\z"));
    sha_ = digest.match(zip.value("digest").toString().toLower()).captured(1).toLatin1();
    const auto bytes = zip.value("size").toInteger();
    if (!url.isValid() || url.adjusted(QUrl::RemoveFilename) != expected ||
        url.fileName() != zip.value("name").toString() || sha_.isEmpty() || bytes <= 0 || bytes > 1024 * 1024 * 1024) {
        finish(invalid);
        return;
    }
    stage_ = std::make_unique<QTemporaryDir>(QDir(root_).filePath(QStringLiteral(".song-XXXXXX")));
    if (!stage_->isValid()) {
        finish(tr("자막 번역 선택을 저장하지 못했습니다."));
        return;
    }
    url_ = url.toEncoded();
    destination_ = QFileInfo(stage_->path()).fileName().toLatin1() + "/patch.zip";
    archive_ = {destination_.constData(), url_.constData(), bytes, sha_.constData()};
    downloader_.setAssets(std::span(&archive_, 1));
    status_ = tr("송그릴 %1 다운로드 및 적용 중…").arg(next.toString()) + QStringLiteral(" · %1 MB").arg(bytes / 1000000.0, 0, 'f', 1);
    downloader_.download(true);
}

void SongGrylls::run(Step step, const QStringList& arguments) {
    const auto python = QDir(root_).filePath(QStringLiteral("runtime/python.exe"));
    QFile script(QStringLiteral(":/gamesub/validate_songgrylls.py"));
    if (!regular(QFileInfo(python)) || !script.open(QIODevice::ReadOnly)) {
        finish(tr("게임 자막 자료를 열지 못했습니다. 설치를 복구하세요."));
        return;
    }
    step_ = step;
    validator_.setWorkingDirectory(root_);
    validator_.start(python, QStringList{"-I", "-B", "-X", "utf8", "-"} + arguments);
    validator_.write(script.readAll());
    validator_.closeWriteChannel();
    emit changed();
}

void SongGrylls::openFolder() {
    if (!QDir().mkpath(drop_) || !regular(QFileInfo(drop_), true)) return;
    if (!watcher_.directories().contains(drop_)) watcher_.addPath(drop_);
    QDesktopServices::openUrl(QUrl::fromLocalFile(drop_));
    rescan();
}

void SongGrylls::rescan() {
    if (busy_ || !ready_) return;
    attempted_.clear();
    status_ = tr("%1 폴더에 송그릴 ZIP을 넣으면 자동으로 확인하고 적용합니다.")
        .arg(QStringLiteral("runtime_local\\songgrylls"));
    emit changed();
    scan();
}

void SongGrylls::scan() {
    if (busy_ || !ready_ || !regular(QFileInfo(drop_), true)) return;
    bool waiting = false;
    const auto files = QDir(drop_).entryInfoList({QStringLiteral("*.zip")}, QDir::Files | QDir::NoSymLinks, QDir::Time);
    for (const auto& file : files) {
        if (!regular(file) || attempted_.contains(stamp(file))) continue;
        if (canStart_() && !writing(file.absoluteFilePath())) {
            probe(file);
            return;
        }
        waiting = true;
    }
    if (waiting) scan_.start(3000);
}

void SongGrylls::probe(const QFileInfo& file) {
    busy_ = true;
    cancelled_ = false;
    local_ = file.absoluteFilePath();
    localStamp_ = stamp(file);
    attempted_.insert(localStamp_);
    status_ = tr("송그릴 ZIP을 확인하고 있습니다…");
    run(Step::Probe, {QStringLiteral("probe"), local_});
}

bool SongGrylls::localUnchanged() const {
    return !local_.isEmpty() && stamp(QFileInfo(local_)) == localStamp_;
}

void SongGrylls::probed(const QByteArray& output) {
    const auto result = QJsonDocument::fromJson(output.trimmed()).object();
    const auto tag = result.value("tag").toString();
    const auto next = number(tag);
    if (next.isNull()) {
        finish(tr("ZIP에서 송그릴 버전을 찾지 못했습니다. 배포된 ZIP을 압축을 풀지 않고 넣으세요."));
        return;
    }
    if (installed() && next.normalized() <= number(tag_).normalized()) {
        const auto receipt = object(QDir(QDir(root_).filePath(prefix + tag_)).filePath(QStringLiteral("installation.json")));
        const auto installedCrc = receipt.value("crc32").toObject();
        // The same package as the installed one: tidy it away like installed GameSub ZIPs.
        if (next.normalized() == number(tag_).normalized() && !installedCrc.isEmpty() &&
            installedCrc == result.value("crc32").toObject() && localUnchanged() && QFile::remove(local_)) {
            log::info("gamesub-assets", "removed a SongGrylls ZIP identical to the installed version");
            if (!active_ && validPack(tag_) && writeChoice(tag_)) {
                active_ = true;
                emit applied();
            }
            finish({});
        } else {
            finish(tr("송그릴 %1 ZIP은 설치된 버전(%2)보다 새 버전이 아니어서 적용하지 않았습니다.")
                       .arg(next.toString(), version()));
        }
        return;
    }
    stage_ = std::make_unique<QTemporaryDir>(QDir(root_).filePath(QStringLiteral(".song-XXXXXX")));
    if (!stage_->isValid()) {
        finish(tr("자막 번역 선택을 저장하지 못했습니다."));
        return;
    }
    nextTag_ = tag;
    status_ = tr("송그릴 %1 ZIP 확인 및 적용 중…").arg(next.toString());
    run(Step::Validate, {QStringLiteral("install"), root_, stage_->path(), nextTag_, local_});
}

void SongGrylls::commit() {
    const auto incoming = stage_->filePath(QStringLiteral("pack"));
    const auto target = QDir(root_).filePath(prefix + nextTag_);
    if (QFileInfo::exists(target) && !discard(root_, nextTag_)) {
        finish(tr("자막 번역 선택을 저장하지 못했습니다."));
        return;
    }
    const bool moved = QDir().rename(incoming, target);
    if (!moved || !validPack(nextTag_) || !writeChoice(nextTag_)) {
        if (moved) QDir().rename(target, incoming);
        finish(tr("자막 번역 선택을 저장하지 못했습니다."));
        return;
    }
    tag_ = nextTag_;
    active_ = true;
    if (localUnchanged()) QFile::remove(local_);
    log::info("gamesub-assets", "applied SongGrylls " + tag_.toStdString() + (local_.isEmpty() ? " from GitHub" : " from a local ZIP"));
    emit applied();
    finish({});
    // The previous worker may still have its SQLite handles open.
    QTimer::singleShot(8000, this, &SongGrylls::removeRetired);
}

void SongGrylls::removeRetired() {
    if (busy_ || !installed()) return;
    for (const auto& tag : installedTags(root_)) {
        if (number(tag) < number(tag_) && validPack(tag)) discard(root_, tag);
    }
}

void SongGrylls::finish(QString message) {
    downloader_.setAssets({});
    stage_.reset();
    step_ = Step::None;
    local_.clear();
    status_ = cancelled_ ? QString{} : std::move(message);
    busy_ = cancelled_ = false;
    emit changed();
    // Other copied ZIPs wait for the current operation.
    if (ready_) scan_.start(1500);
}

void SongGrylls::cancel() {
    if (!busy_) return;
    cancelled_ = true;
    if (reply_) {
        auto* reply = std::exchange(reply_, nullptr);
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
        finish({});
    } else if (downloader_.downloading()) downloader_.cancel();
    else if (validator_.state() != QProcess::NotRunning) validator_.kill();
}

bool SongGrylls::remove() {
    if (busy_) return false;
    bool removed = true;
    for (const auto& tag : installedTags(root_)) {
        if (!discard(root_, tag)) removed = false;
    }
    if (QFileInfo::exists(choice_) && !QFile::remove(choice_)) removed = false;
    status_.clear();
    return removed;
}

} // namespace framedoubler::ui
