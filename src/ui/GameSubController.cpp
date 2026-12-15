// SPDX-License-Identifier: GPL-3.0-only
#include "GameSubController.h"
#include "GameSubAssets.h"
#include "LocalWorkerJob.h"
#include "framedoubler/Log.h"
#include "framedoubler/sink/RecordingAudioTap.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <utility>

namespace framedoubler::ui {
namespace {
using subtitleWorker::FrameType;
constexpr int sampleRate = 48000;
constexpr size_t chunkFrames = 480;
constexpr int audioPollMs = 1000 * chunkFrames / sampleRate;
constexpr auto startupUs = 90000000;
constexpr auto creditTimeoutUs = 5000000;
constexpr auto idleUs = 750000;
constexpr auto quitUs = 1000000;
constexpr auto maxReplyBytes = 512 * 1024;

QString packageId(const QString& engineId) {
    return engineId == QStringLiteral("police_unified") ? QStringLiteral("police") : engineId;
}

bool hasKorean(const QString& value) {
    static const QRegularExpression hangul(QStringLiteral("[가-힣]"));
    return hangul.match(value).hasMatch();
}

bool traceRecognition() {
    static const bool trace = qEnvironmentVariableIntValue("FRAMEDOUBLER_TEST_GAMESUB_TRACE") != 0;
    return trace;
}

// The first reviewed music pack changed display titles but shipped the vendor DB binding.
bool prepareLegacyMusic(const QDir& root, QJsonObject& row, std::unique_ptr<QTemporaryDir>& view) {
    if (row.value("database").toString() != u"music/tracks.sqlite" || row.value("index").toString() != u"music/postings.index.json")
        return true;
    QFile index(root.filePath(QStringLiteral("music/postings.index.json")));
    if (!index.open(QIODevice::ReadOnly) || index.size() != 920) return true;
    const auto data = index.readAll();
    if (QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex() !=
        "d2204fc5104e6dfdf814c9d0830273b67158819ee6f52fefa143092f17d91aec") return true;
    QFile tracks(root.filePath(QStringLiteral("music/tracks.sqlite")));
    if (tracks.size() != 3018752 || !tracks.open(QIODevice::ReadOnly)) return true;
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&tracks)) return false;
    const auto digest = hash.result().toHex();
    if (digest != "00bf18c6bb5f4dca42b775e8ec58e87fc616a4fe64e11763345896655ca1bbaf") return true;

    view = std::make_unique<QTemporaryDir>(root.filePath(QStringLiteral("music-index-XXXXXX")));
    if (!view->isValid()) return false;
    auto bound = QJsonDocument::fromJson(data).object();
    bound.insert("metadata_bytes", tracks.size());
    bound.insert("metadata_sha256", QString::fromLatin1(digest));
    QFile corrected(view->filePath(QStringLiteral("index.json")));
    const auto encoded = QJsonDocument(bound).toJson();
    if (!corrected.open(QIODevice::WriteOnly) || corrected.write(encoded) != encoded.size() || !corrected.flush()) return false;
    for (const auto* name : {"counts.npy", "offsets.npy", "packed.npy"}) {
        const QFileInfo source(root.filePath(QStringLiteral("music/postings.") + QLatin1String(name)));
        const auto target = view->filePath(QLatin1String(name));
        std::error_code error;
        std::filesystem::create_hard_link(source.filesystemFilePath(), QFileInfo(target).filesystemFilePath(), error);
        if (error && !QFile::copy(source.filePath(), target)) return false;
    }
    row.insert("index", view->path());
    return true;
}
}

GameSubController::GameSubController(GameSubAssets& assets, QObject* parent)
    : QObject(parent), assets_(assets) {
    timer_.setInterval(audioPollMs);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &GameSubController::tick);
    captionExpiry_.setTimerType(Qt::PreciseTimer);
    captionExpiry_.setSingleShot(true);
    connect(&captionExpiry_, &QTimer::timeout, this, &GameSubController::onCaptionExpiry);
    worker_.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* args) {
        args->flags |= CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS;
    });
    connect(&worker_, &QProcess::started, this, [this] {
        if (!enabled_ || stopping_) { worker_.kill(); return; }
        job_ = attachLocalWorkerJob(DWORD(worker_.processId()));
        if (!job_) fail(tr("게임 자막 프로세스를 시작하지 못했습니다."));
    });
    connect(&worker_, &QProcess::readyReadStandardOutput, this, &GameSubController::readOutput);
    connect(&worker_, &QProcess::readyReadStandardError, this, [this] {
        const auto error = worker_.readAllStandardError().left(1024).trimmed();
        if (!error.isEmpty()) log::warn("gamesub", "subtitle worker stderr: " + error.toStdString());
    });
    connect(&worker_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart && !std::exchange(stopping_, false) && enabled_)
            fail(tr("게임 자막 프로세스를 시작하지 못했습니다."));
    });
    connect(&worker_, &QProcess::finished, this, [this] {
        if (job_) CloseHandle(std::exchange(job_, nullptr));
        manifest_.reset();
        legacyMusicIndex_.reset();
        const bool expected = std::exchange(stopping_, false);
        if (!expected && enabled_) fail(tr("게임 자막 프로세스가 종료되었습니다."));
    });
    connect(&assets_, &GameSubAssets::translationUpdateStarted, this, [this] {
        if (enabled_) stop();
    });
    connect(&assets_, &GameSubAssets::packagesChanged, this, [this] {
        if (enabled_) {
            if (!available()) setEnabled(false);
            else if (worker_.state() != QProcess::NotRunning) stop();
            else if (capturing_) timer_.start();
        }
        emit stateChanged();
    });
}

GameSubController::~GameSubController() {
    worker_.disconnect(this);
    stop();
    if (worker_.state() != QProcess::NotRunning && !worker_.waitForFinished(300)) {
        worker_.kill();
        worker_.waitForFinished(1000);
    }
    if (job_) CloseHandle(job_);
}

bool GameSubController::available() const {
    return assets_.ready();
}

void GameSubController::setEnabled(bool value) {
    if (enabled_ == value || (value && !available())) return;
    enabled_ = value;
    status_.clear();
    if (!value) stop();
    else if (capturing_) timer_.start();
    emit stateChanged();
}

void GameSubController::setCapture(bool running, uint64_t session) {
    if (capturing_ == running && captureSession_ == session) return;
    capturing_ = running;
    captureSession_ = session;
    tap_.reset();
    cursor_ = block_.samples.size();
    resetAudio();
    if (running && enabled_) timer_.start();
}

void GameSubController::setOffsetMs(int offset) {
    offset = std::clamp(offset, -5000, 5000);
    if (offsetMs_ == offset) return;
    offsetMs_ = offset;
    pendingConfig_ = true;
    clearPresentation();
    emit stateChanged();
}

void GameSubController::setNpcCompletion(bool completion) {
    if (npcCompletion_ == completion) return;
    npcCompletion_ = completion;
    resetAudio();
    emit stateChanged();
}

bool GameSubController::prepareManifest() {
    const QDir root(assets_.directory());
    QFile source(root.filePath(QStringLiteral("resources.json")));
    if (!source.open(QIODevice::ReadOnly) || source.size() > 1024 * 1024) return false;
    auto document = QJsonDocument::fromJson(source.readAll()).object();
    QJsonArray installed;
    for (const auto& value : document.value("resources").toArray()) {
        auto row = value.toObject();
        const auto engineId = row.value("id").toString();
        const auto id = packageId(engineId);
        if (!assets_.installed(id)) continue;
        const auto alternate = assets_.subtitleOverride(engineId);
        if (!alternate.isEmpty()) {
            auto subtitles = row.value("subtitles").toObject();
            subtitles.insert(QStringLiteral("ko"), alternate);
            row.insert(QStringLiteral("subtitles"), subtitles);
        }
        if (id == u"music" && !prepareLegacyMusic(root, row, legacyMusicIndex_)) return false;
        installed.append(row);
    }
    if (installed.isEmpty() || document.value("version").toInt() != 1) return false;
    document.insert(QStringLiteral("resources"), installed);
    const auto json = QJsonDocument(document).toJson(QJsonDocument::Compact);
    manifest_ = std::make_unique<QTemporaryFile>(root.filePath(QStringLiteral("game-resources-XXXXXX.json")));
    if (!manifest_->open() || manifest_->write(json) != json.size() || !manifest_->flush()) return false;
    manifest_->close();
    return true;
}

void GameSubController::start() {
    const QDir root(assets_.directory());
    const auto python = root.filePath(QStringLiteral("runtime/python.exe"));
    if (!QFileInfo(python).isFile() || !prepareManifest()) {
        fail(tr("게임 자막 자료를 열지 못했습니다. 설치를 복구하세요."));
        return;
    }
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("GAMESUB_OBS_PORT"), QStringLiteral("0"));
    environment.insert(QStringLiteral("OPENBLAS_NUM_THREADS"), QStringLiteral("1"));
    environment.insert(QStringLiteral("OMP_NUM_THREADS"), QStringLiteral("1"));
    const QDir state(assets_.stateDirectory());
    environment.insert(QStringLiteral("FRAMEDOUBLER_GAMESUB_DATA"), state.absolutePath());
    environment.insert(QStringLiteral("NUMBA_CACHE_DIR"), state.filePath(QStringLiteral("cache")));
    worker_.setProcessEnvironment(environment);
    worker_.setWorkingDirectory(root.absolutePath());
    output_.clear();
    inFlight_ = 0;
    startedUs_ = sink::recordingClockUs();
    nextAudioTraceUs_ = startedUs_ + 5000000;
    audioResets_ = lateBlocks_ = 0;
    ready_ = false;
    resetAudio();
    status_ = tr("게임 자막 자료를 불러오는 중…");
    const bool korean = QFileInfo::exists(root.filePath(QStringLiteral("app/framedoubler_gamesub.py")));
    QStringList arguments{QStringLiteral("-B"), QStringLiteral("-m"),
        korean ? QStringLiteral("framedoubler_gamesub") : QStringLiteral("gamesub"),
        QStringLiteral("--resources"), manifest_->fileName()};
    if (!korean) arguments << QStringLiteral("--language") << QStringLiteral("zh-Hans") << QStringLiteral("veyra-worker");
    worker_.start(python, arguments);
    emit stateChanged();
}

void GameSubController::stop() {
    tap_.reset();
    cursor_ = block_.samples.size();
    resetAudio();
    ready_ = false;
    if (worker_.state() == QProcess::NotRunning) {
        timer_.stop();
        manifest_.reset();
        legacyMusicIndex_.reset();
        return;
    }
    if (stopping_) return;
    stopping_ = true;
    timer_.start();
    stopUs_ = sink::recordingClockUs();
    if (worker_.state() == QProcess::Running) {
        worker_.write(subtitleWorker::frame(FrameType::Quit, epoch_, 0));
        worker_.closeWriteChannel();
    }
}

void GameSubController::fail(const QString& reason) {
    log::warn("gamesub", reason.toStdString());
    enabled_ = false;
    stop();
    status_ = reason;
    emit stateChanged();
}

void GameSubController::clearPresentation() {
    nextCaptionExpiryUs_ = lyricExpiryUs_ = npcReadUntilUs_ = 0;
    keepCaptionsAcrossGap_ = keepMusicAcrossGap_ = false;
    captionExpiry_.stop();
    if (cue_.isEmpty() && music_.isEmpty() && police_.isEmpty()) return;
    cue_.clear();
    music_.clear();
    police_.clear();
    emit presentationChanged();
}

void GameSubController::updateCaptions(const QJsonObject& event, qint64 now) {
    auto channels = event.value("channels").toArray();
    if (channels.isEmpty() && event.value("valid_until_us").isDouble()) channels.append(event);
    QVariantMap previousNpc;
    for (const auto& entry : cue_.value(QStringLiteral("channels")).toList()) {
        const auto line = entry.toMap();
        if (line.value(QStringLiteral("source_kind")).toString() == u"npc") previousNpc = line;
    }
    QVariantList visible;
    qint64 firstEnd = 0;
    bool hasNpc = false;
    for (const auto& entry : channels) {
        const auto channel = entry.toObject();
        auto end = channel.value("valid_until_us").toInteger();
        if (end <= now) continue;
        auto line = channel.toVariantMap();
        if (channel.value("source_kind").toString() == u"npc") {
            hasNpc = true;
            const auto text = channel.value("translated_text").toString();
            if (previousNpc.isEmpty() || line.value("audio_id") != previousNpc.value("audio_id")
                || line.value("cue_start_seconds") != previousNpc.value("cue_start_seconds")
                || line.value("translated_text") != previousNpc.value("translated_text")) {
                // A late match may arrive just before the spoken cue ends.
                const auto length = text.isEmpty() ? channel.value("source_text").toString().size() : text.size();
                npcReadUntilUs_ = now + std::clamp<qint64>(length * 70000, 1200000, 2800000);
            }
            end = std::max(end, npcReadUntilUs_);
            line.insert(QStringLiteral("valid_until_us"), end);
        }
        visible.append(line);
        if (!firstEnd || end < firstEnd) firstEnd = end;
    }
    if (visible.isEmpty() && keepCaptionsAcrossGap_ && nextCaptionExpiryUs_ > now) return;
    if (!hasNpc && npcReadUntilUs_ > now && !previousNpc.isEmpty()) {
        previousNpc.insert(QStringLiteral("valid_until_us"), npcReadUntilUs_);
        visible.append(previousNpc);
        if (!firstEnd || npcReadUntilUs_ < firstEnd) firstEnd = npcReadUntilUs_;
    }
    keepCaptionsAcrossGap_ = false;
    nextCaptionExpiryUs_ = firstEnd;
    cue_ = visible.isEmpty() ? QVariantMap{} : QVariantMap{{QStringLiteral("channels"), visible}};
}

void GameSubController::updateMusic(const QJsonObject& song, qint64 now) {
    const auto end = song.value("valid_until_us").toInteger();
    const auto track = song.value("audio_id").toString();
    if (end <= now || track.isEmpty()) {
        if (!keepMusicAcrossGap_ || music_.value(QStringLiteral("valid_until_us")).toLongLong() <= now) {
            keepMusicAcrossGap_ = false;
            music_.clear();
            lyricExpiryUs_ = 0;
        }
        return;
    }
    keepMusicAcrossGap_ = false;
    if (lyricTrack_ != track) {
        lyricTrack_ = track;
        QFile file(QStringLiteral(":/gamesub/lyrics/") + track);
        originalLyrics_ = file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).array() : QJsonArray{};
    }
    auto snapshot = song;
    auto cues = song.value("cues").toArray();
    if (!originalLyrics_.isEmpty()) {
        for (auto cue : cues) {
            auto row = cue.toObject();
            if (!row.value("original").toString().trimmed().isEmpty()) continue;
            const auto line = originalLyrics_.at(row.value("index").toInt(-1)).toArray();
            // Never mix lines from a different timeline.
            if (line.size() != 3 || line.at(0) != row.value("start_seconds") || line.at(1) != row.value("end_seconds"))
                continue;
            row.insert(QStringLiteral("original"), line.at(2));
            cue = row;
        }
        snapshot.insert(QStringLiteral("cues"), cues);
    }
    music_ = snapshot.toVariantMap();
    lyricExpiryUs_ = 0;
    const int current = song.value("current_index").toInt(-1);
    const double position = song.value("position_seconds").toDouble(-1);
    if (current < 0 || position < 0) return;
    for (const auto& value : std::as_const(cues)) {
        const auto row = value.toObject();
        if (row.value("index").toInt(-1) != current) continue;
        const double remaining = row.value("end_seconds").toDouble() - position;
        if (remaining > 0 && remaining <= 120)
            lyricExpiryUs_ = std::min(end, now + qint64(std::llround(remaining * 1e6)));
        break;
    }
    if (!lyricExpiryUs_) music_.insert(QStringLiteral("current_index"), -1);
}

bool GameSubController::expireCaptions(qint64 now) {
    if (!nextCaptionExpiryUs_ || nextCaptionExpiryUs_ > now) return false;
    auto visible = cue_.value(QStringLiteral("channels")).toList();
    nextCaptionExpiryUs_ = 0;
    for (auto it = visible.begin(); it != visible.end();) {
        const auto end = it->toMap().value(QStringLiteral("valid_until_us")).toLongLong();
        if (end <= now) {
            it = visible.erase(it);
        } else {
            if (!nextCaptionExpiryUs_ || end < nextCaptionExpiryUs_) nextCaptionExpiryUs_ = end;
            ++it;
        }
    }
    cue_ = visible.isEmpty() ? QVariantMap{} : QVariantMap{{QStringLiteral("channels"), visible}};
    if (visible.isEmpty()) keepCaptionsAcrossGap_ = false;
    return true;
}

void GameSubController::scheduleCaptionExpiry() {
    const auto musicEnd = music_.value(QStringLiteral("valid_until_us")).toLongLong();
    auto next = nextCaptionExpiryUs_;
    if (musicEnd > 0 && (!next || musicEnd < next)) next = musicEnd;
    if (lyricExpiryUs_ > 0 && (!next || lyricExpiryUs_ < next)) next = lyricExpiryUs_;
    if (!next) {
        captionExpiry_.stop();
        return;
    }
    const auto remainingMs = (next - sink::recordingClockUs() + 999) / 1000;
    captionExpiry_.start(int(std::clamp<qint64>(remainingMs, 0, 120000)));
}

void GameSubController::onCaptionExpiry() {
    const auto now = sink::recordingClockUs();
    bool expired = expireCaptions(now);
    if (!music_.isEmpty() && music_.value(QStringLiteral("valid_until_us")).toLongLong() <= now) {
        music_.clear();
        lyricExpiryUs_ = 0;
        keepMusicAcrossGap_ = false;
        expired = true;
    } else if (lyricExpiryUs_ && lyricExpiryUs_ <= now) {
        lyricExpiryUs_ = 0;
        music_.insert(QStringLiteral("current_index"), -1);
        expired = true;
    }
    scheduleCaptionExpiry();
    if (expired) emit presentationChanged();
}

void GameSubController::resetAudio(bool keepConfirmed) {
    ++epoch_;
    pendingConfig_ = pendingReset_ = true;
    lastPcmUs_ = 0;
    ++audioResets_;
    if (keepConfirmed) {
        keepCaptionsAcrossGap_ = !cue_.isEmpty();
        keepMusicAcrossGap_ = !music_.isEmpty();
    } else clearPresentation();
}

bool GameSubController::send(FrameType type, int64_t playoutUs, QByteArrayView data) {
    const auto message = subtitleWorker::frame(type, epoch_, playoutUs, data, subtitleWorker::nativePcmMaxPayload);
    if (!message.isEmpty() && worker_.write(message) == message.size()) return true;
    fail(tr("게임 자막 프로세스에 오디오를 보내지 못했습니다."));
    return false;
}

bool GameSubController::sendConfig() {
    if (pendingReset_) {
        if (!send(FrameType::Reset)) return false;
        pendingReset_ = false;
    }
    if (pendingConfig_) {
        const QJsonObject config{{"protocol", subtitleWorker::nativePcmProtocolVersion}, {"sample_rate", sampleRate},
            {"channels", int(format_.channels)}, {"channel_mask", qint64(format_.mask)}, {"sample_format", "f32le"},
            {"offset_ms", offsetMs_}, {"npc_mode", npcCompletion_ ? "completion" : "precision"},
            {"npc_mode_revision", qint64(epoch_)}};
        const auto json = QJsonDocument(config).toJson(QJsonDocument::Compact);
        if (!send(FrameType::Config, 0, json)) return false;
        pendingConfig_ = false;
    }
    return true;
}

void GameSubController::tick() {
    const auto now = sink::recordingClockUs();
    if (stopping_) {
        if (now - stopUs_ >= quitUs) worker_.kill();
        return;
    }
    if (!enabled_ || assets_.updating()) { timer_.stop(); return; }
    if (worker_.state() == QProcess::NotRunning) {
        if (capturing_) start();
        else timer_.stop();
        return;
    }
    if (!ready_) {
        if (now - startedUs_ >= startupUs) fail(tr("게임 자막 자료를 불러오는 시간이 너무 오래 걸립니다."));
        return;
    }
    if (inFlight_ && now - lastCreditUs_ >= creditTimeoutUs) {
        fail(tr("게임 자막 프로세스가 오디오에 응답하지 않습니다."));
        return;
    }

    if (!capturing_) {
        if (pendingReset_ && send(FrameType::Reset)) pendingReset_ = false;
        if (!stopping_ && !inFlight_ && !pendingReset_) timer_.stop();
        return;
    }
    if (traceRecognition() && now >= nextAudioTraceUs_) {
        log::info("gamesub-test", std::format("audio resets={} lateBlocks={} inFlight={}",
            std::exchange(audioResets_, 0), std::exchange(lateBlocks_, 0), inFlight_));
        nextAudioTraceUs_ = now + 5000000;
    }
    if (!tap_) tap_ = std::make_unique<sink::CaptureAudioTap>();
    if (lastPcmUs_ && now - lastPcmUs_ >= idleUs) resetAudio(true);
    for (int i = 0; i < 16 && worker_.bytesToWrite() < 65536; ++i) {
        if (cursor_ >= block_.samples.size()) {
            if (!tap_->next(block_)) break;
            cursor_ = 0;
            const bool formatChanged = block_.format != format_;
            if (block_.discontinuity || formatChanged) {
                format_ = block_.format;
                resetAudio(!formatChanged);
            }
        }
        const auto channels = format_.channels;
        const auto at = block_.firstSampleUs + int64_t(cursor_ / channels) * 1000000 / sampleRate;
        if (now - at > subtitleWorker::maxAudioAgeUs) {
            cursor_ = block_.samples.size();
            ++lateBlocks_;
            resetAudio(true);
            continue;
        }
        const auto count = std::min(chunkFrames * channels, block_.samples.size() - cursor_);
        const auto size = int(count * sizeof(float));
        const int credit = sampleRate * int(channels) * int(sizeof(float)) * 128 / 1000;
        if (inFlight_ + size > credit || !sendConfig()) break;
        const QByteArrayView bytes(reinterpret_cast<const char*>(block_.samples.data() + cursor_), size);
        if (!send(FrameType::Audio, at, bytes)) break;
        if (!inFlight_) lastCreditUs_ = now;
        inFlight_ += size;
        cursor_ += count;
        lastPcmUs_ = now;
    }
}

void GameSubController::readOutput() {
    output_ += worker_.readAllStandardOutput();
    while (enabled_ && !stopping_) {
        const auto eol = output_.indexOf('\n');
        if (eol < 0) break;
        if (eol > maxReplyBytes) { fail(tr("게임 자막 응답의 형식이 올바르지 않습니다.")); break; }
        const auto line = output_.left(eol).trimmed();
        output_.remove(0, eol + 1);
        if (line.isEmpty()) continue;
        const auto event = QJsonDocument::fromJson(line);
        if (event.isObject()) processEvent(event.object());
    }
    if (!enabled_ || stopping_) output_.clear();
    else if (output_.size() > maxReplyBytes) fail(tr("게임 자막 응답의 형식이 올바르지 않습니다."));
}

void GameSubController::processEvent(const QJsonObject& event) {
    const auto type = event.value("event").toString();
    if (type == QStringLiteral("ready") && !ready_) {
        const auto protocols = event.value("audio_protocols").toArray();
        if (event.value("protocol").toInt() != subtitleWorker::protocolVersion ||
            !protocols.contains(QJsonValue(subtitleWorker::nativePcmProtocolVersion))) {
            fail(tr("게임 자막 프로세스의 오디오 형식이 호환되지 않습니다."));
            return;
        }
        ready_ = true;
        log::info("gamesub", "capture recognition worker ready");
        status_ = tr("게임 자막 인식 준비 완료");
        emit stateChanged();
    } else if (type == QStringLiteral("error")) {
        log::warn("gamesub", event.value("message").toString().left(256).toStdString());
        fail(tr("게임 자막 자료를 열지 못했습니다. 설치를 복구하세요."));
    } else if (type == QStringLiteral("credit")) {
        const auto consumed = event.value("bytes").toInt();
        if (consumed <= 0 || consumed > inFlight_) {
            fail(tr("게임 자막 응답의 형식이 올바르지 않습니다."));
            return;
        }
        inFlight_ -= consumed;
        lastCreditUs_ = sink::recordingClockUs();
    } else if (ready_ && capturing_ && !pendingConfig_ && event.value("epoch").toInteger(-1) == qint64(epoch_) &&
               event.value("offset_ms").toInt(5001) == offsetMs_) {
        const auto reason = event.value("reason").toString();
        if (reason == u"gap" || reason == u"stale_pcm") {
            keepCaptionsAcrossGap_ = !cue_.isEmpty();
            keepMusicAcrossGap_ = !music_.isEmpty();
        }
        if (type == QStringLiteral("caption")) {
            updateCaptions(event, sink::recordingClockUs());
            if (traceRecognition()) {
                const auto channels = event.value("channels").toArray();
                QStringList lines;
                for (const auto& channel : channels.isEmpty() ? QJsonArray{event} : channels) {
                    const auto row = channel.toObject();
                    const auto id = row.value("audio_id").toString();
                    if (id.isEmpty()) continue;
                    const auto translated = row.value("translated_text").toString(row.value("translation").toString());
                    lines.append(QStringLiteral("%1:%2:ko=%3").arg(row.value("source_kind").toString(), id)
                                 .arg(hasKorean(translated) ? 1 : 0));
                }
                const auto summary = lines.join(u' ');
                if (!summary.isEmpty() && summary != traceCaption_) log::info("gamesub-test", summary.toStdString());
                traceCaption_ = summary;
            }
        }
        else if (type == QStringLiteral("music")) updateMusic(event.value("music").toObject(), sink::recordingClockUs());
        else if (type == QStringLiteral("police")) police_ = event.value("status").toObject().toVariantMap();
        else return;
        if (type != QStringLiteral("police")) scheduleCaptionExpiry();
        emit presentationChanged();
    }
}

} // namespace framedoubler::ui
