// SPDX-License-Identifier: GPL-3.0-only
#include "SongGrylls.h"
#include "framedoubler/Brand.h"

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

SongGrylls::SongGrylls(QString root, QString state)
    : root_(std::move(root)), choice_(QDir(state).filePath(QStringLiteral("translation-source"))),
      downloader_(root_, {}) {
    connect(&downloader_, &ModelAssets::changed, this, [this] {
        if (downloader_.downloading()) emit changed();
        else if (downloader_.succeeded()) validate();
        else finish(downloader_.status());
    });
    validator_.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* args) {
        args->flags |= CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS;
    });
    connect(&validator_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) finish(tr("게임 자막 자료를 열지 못했습니다. 설치를 복구하세요."));
    });
    connect(&validator_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus exit) {
        if (!cancelled_ && exit == QProcess::NormalExit && code == 0) commit();
        else finish(tr("송그릴 번역 파일을 확인할 수 없습니다. 기존 번역을 유지합니다."));
    });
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

QUrl SongGrylls::source() const {
    return QUrl(QString::fromLatin1(brand::kSongGryllsReleasesUrl) +
                (installed() ? QStringLiteral("tag/") + tag_ : QStringLiteral("latest")));
}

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

void SongGrylls::validate() {
    const auto python = QDir(root_).filePath(QStringLiteral("runtime/python.exe"));
    QFile script(QStringLiteral(":/gamesub/validate_songgrylls.py"));
    if (!regular(QFileInfo(python)) || !script.open(QIODevice::ReadOnly)) {
        finish(tr("게임 자막 자료를 열지 못했습니다. 설치를 복구하세요."));
        return;
    }
    status_ = tr("번역 파일을 확인하고 있습니다…");
    validator_.setWorkingDirectory(root_);
    validator_.start(python, {"-I", "-B", "-X", "utf8", "-", root_, stage_->path(), nextTag_});
    validator_.write(script.readAll());
    validator_.closeWriteChannel();
    emit changed();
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
    status_ = cancelled_ ? QString{} : std::move(message);
    busy_ = cancelled_ = false;
    emit changed();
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
