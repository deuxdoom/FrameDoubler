// SPDX-License-Identifier: GPL-3.0-only
#include "LiveGameCaptions.h"
#include "LocalWorkerJob.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QTcpServer>
#include <QThread>
#include <QUuid>
#include <algorithm>
#include <utility>

namespace framedoubler::ui {
namespace {
bool koreanOutput(const QString& text) {
    static const QRegularExpression hangul(QStringLiteral("[가-힣]"));
    static const QRegularExpression otherEastAsian(QStringLiteral("[\\x{3040}-\\x{30FF}\\x{3400}-\\x{9FFF}]"));
    return hangul.match(text).hasMatch() && !otherEastAsian.match(text).hasMatch();
}
}

LiveGameCaptions::LiveGameCaptions(const QString& dataDirectory, QObject* parent)
    : QObject(parent), asr_(dataDirectory), assets_(dataDirectory) {
    clock_.start();
    timer_.setInterval(150);
    network_.setProxy(QNetworkProxy::NoProxy);
    server_.setStandardOutputFile(QProcess::nullDevice());
    server_.setStandardErrorFile(QProcess::nullDevice());
    server_.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* args) {
        args->flags |= CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS;
    });
    connect(&server_, &QProcess::started, this, [this] {
        job_ = attachLocalWorkerJob(DWORD(server_.processId()));
        if (job_) return;
        failServer(tr("로컬 번역을 시작하지 못했습니다."));
    });
    const auto startFailed = [this] {
        if (enabled_) failServer(tr("로컬 번역을 시작하지 못했습니다."));
    };
    connect(&server_, &QProcess::errorOccurred, this, [startFailed](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) startFailed();
    });
    connect(&server_, &QProcess::finished, this, [this, startFailed] {
        if (std::exchange(serverStopping_, false)) {
            if (enabled_ && capturing_) startServer();
        } else startFailed();
    });
    connect(&timer_, &QTimer::timeout, this, &LiveGameCaptions::tick);
    connect(&asr_, &LiveAsr::changed, this, [this] {
        if (downloadTranslation_ && !asr_.downloading()) {
            downloadTranslation_ = false;
            if (asr_.installed() && !assets_.installed()) assets_.downloads.download();
        }
        emit changed();
    });
    connect(&assets_.downloads, &ModelAssets::changed, this, &LiveGameCaptions::changed);
    connect(&asr_, &LiveAsr::audioDiscontinuity, this, [this] { clear(); });
    connect(&asr_, &LiveAsr::finalText, this, [this](const QString& text, const QString& language, qint64,
                                                 const std::vector<SpeechMark>&, bool) {
        if (!enabled_ || !capturing_ || text.trimmed().isEmpty()) return;
        if (!language.isEmpty() && QLocale(language).language() == QLocale(target_).language()) {
            pending_.clear();
            setCue(text, text);
            return;
        }
        setCue(text, {});
        pending_ = text;
        pendingAtMs_ = clock_.elapsed();
        translate();
    });
}

LiveGameCaptions::~LiveGameCaptions() {
    server_.disconnect(this);
    stopServer();
    if (server_.state() != QProcess::NotRunning) server_.waitForFinished(1000);
}

QString LiveGameCaptions::size() const {
    return QLocale().formattedDataSize((asr_.installed() ? 0 : asr_.downloadBytes()) +
                                     (assets_.installed() ? 0 : assets_.downloads.totalBytes()));
}

QString LiveGameCaptions::status() const {
    if (assets_.downloads.downloading() || (!assets_.installed() && !assets_.downloads.status().isEmpty()))
        return assets_.downloads.status();
    return status_.isEmpty() ? asr_.status() : status_;
}

void LiveGameCaptions::configure(int model, const QString& target) {
    if (target_ == target && model_ == model) return;
    if (model_ != model && enabled_) setEnabled(false);
    model_ = model;
    target_ = target;
    clear();
    asr_.configure(model_, {}, std::clamp(QThread::idealThreadCount() / 4, 1, 4));
    emit changed();
}

void LiveGameCaptions::setEnabled(bool value) {
    if (enabled_ == value || (value && !installed())) return;
    enabled_ = value;
    status_.clear();
    clear();
    updateWorkers();
    emit changed();
}

void LiveGameCaptions::setCapture(bool active, bool discontinuity) {
    const bool captureChanged = capturing_ != active;
    capturing_ = active;
    asr_.setPlayback(active, discontinuity);
    if (!active || discontinuity) clear();
    if (captureChanged) updateWorkers();
}

void LiveGameCaptions::updateWorkers() {
    const bool run = capturing_ && enabled_;
    asr_.setEnabled(run);
    if (run && !timer_.isActive()) {
        timer_.start();
        startServer();
    } else if (!run && timer_.isActive()) {
        timer_.stop();
        stopServer();
    }
}

void LiveGameCaptions::failServer(const QString& message) {
    enabled_ = false;
    clear();
    updateWorkers();
    status_ = message;
    emit changed();
}

void LiveGameCaptions::download() {
    if (downloading() || enabled_) return;
    if (!asr_.installed()) {
        downloadTranslation_ = !assets_.installed();
        asr_.download();
    } else if (!assets_.installed()) assets_.downloads.download();
}

void LiveGameCaptions::cancel() {
    downloadTranslation_ = false;
    asr_.cancel();
    assets_.downloads.cancel();
}

void LiveGameCaptions::startServer() {
    if (server_.state() != QProcess::NotRunning) return;
    QTcpServer listener;
    if (!assets_.verifyRuntime() || !listener.listen(QHostAddress::LocalHost, 0)) {
        failServer(tr("로컬 번역을 시작하지 못했습니다."));
        return;
    }
    port_ = listener.serverPort();
    listener.close();
    key_ = QUuid::createUuid().toByteArray(QUuid::Id128);
    startupMs_ = clock_.elapsed();
    const auto program = QDir(assets_.runtimePath()).filePath(QStringLiteral("llama-server.exe"));
    server_.setWorkingDirectory(assets_.runtimePath());
    server_.start(program, {QStringLiteral("--model"), assets_.modelPath(), QStringLiteral("--host"), QStringLiteral("127.0.0.1"),
        QStringLiteral("--port"), QString::number(port_), QStringLiteral("--api-key"), QString::fromLatin1(key_),
        QStringLiteral("--parallel"), QStringLiteral("1"), QStringLiteral("--threads"), QStringLiteral("2"),
        QStringLiteral("--alias"), QStringLiteral("framedoubler-local"), QStringLiteral("--ctx-size"), QStringLiteral("1024"),
        QStringLiteral("--n-gpu-layers"), assets_.vulkanInstalled() ? QStringLiteral("99") : QStringLiteral("0"),
        QStringLiteral("--offline"), QStringLiteral("--no-webui"), QStringLiteral("--log-disable")});
}

void LiveGameCaptions::stopServer() {
    ready_ = false;
    port_ = 0;
    key_.clear();
    cancelReply();
    if (job_) CloseHandle(std::exchange(job_, nullptr));
    if (server_.state() != QProcess::NotRunning) {
        serverStopping_ = true;
        server_.kill();
    }
}

void LiveGameCaptions::cancelReply() {
    if (auto* reply = std::exchange(reply_, nullptr)) {
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
}

void LiveGameCaptions::clear() {
    pending_.clear();
    cancelReply();
    if (!cue_.isEmpty()) {
        cue_.clear();
        emit presentationChanged();
    }
}

void LiveGameCaptions::tick() {
    if (!enabled_) { timer_.stop(); return; }
    const auto now = clock_.elapsed();
    if (!cue_.isEmpty() && now >= expiresMs_) {
        cue_.clear();
        emit presentationChanged();
    }
    if (reply_) return;
    if (ready_) { translate(); return; }
    if (!port_) return;
    if (now - startupMs_ > 45000) {
        failServer(tr("로컬 번역 모델을 불러오는 시간이 너무 오래 걸립니다."));
        return;
    }
    QNetworkRequest request(QUrl(QStringLiteral("http://127.0.0.1:%1/health").arg(port_)));
    request.setRawHeader("Authorization", "Bearer " + key_);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(2000);
    reply_ = network_.get(request);
    connect(reply_, &QNetworkReply::finished, this, [this] {
        auto* reply = std::exchange(reply_, nullptr);
        ready_ = reply->error() == QNetworkReply::NoError &&
            QJsonDocument::fromJson(reply->readAll()).object().value("status").toString() == QStringLiteral("ok");
        reply->deleteLater();
    });
}

QString LiveGameCaptions::targetName() const {
    if (target_ == QStringLiteral("zh-TW")) return QStringLiteral("Traditional Chinese");
    if (target_ == QStringLiteral("zh-CN")) return QStringLiteral("Simplified Chinese");
    return QLocale::languageToString(QLocale(target_).language());
}

void LiveGameCaptions::translate() {
    if (!enabled_ || !ready_ || reply_ || pending_.isEmpty()) return;
    if (clock_.elapsed() - pendingAtMs_ >= 3500) { pending_.clear(); return; }
    const auto text = std::exchange(pending_, {});
    QNetworkRequest request(QUrl(QStringLiteral("http://127.0.0.1:%1/v1/chat/completions").arg(port_)));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setRawHeader("Authorization", "Bearer " + key_);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(4500);
    const auto locale = QLocale(target_);
    const bool korean = locale.language() == QLocale::Korean;
    const auto target = targetName() + QStringLiteral(" (%1)").arg(locale.nativeLanguageName());
    auto instruction = QStringLiteral("Translate spoken dialogue into %1. Preserve names, numbers, and tone. Output only the translation.").arg(target);
    if (korean) instruction += QStringLiteral(" 한국어 번역문만 출력하세요.");
    const QJsonArray messages{QJsonObject{{"role", "system"}, {"content", instruction}},
        QJsonObject{{"role", "user"}, {"content", QStringLiteral("Translate into %1:\n%2").arg(target, text)}}};
    const QJsonObject body{{"model", "framedoubler-local"}, {"messages", messages}, {"temperature", 0.0}, {"max_tokens", 160}};
    reply_ = network_.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply_, &QNetworkReply::finished, this, [this, text, korean] {
        auto* reply = std::exchange(reply_, nullptr);
        const auto result = QJsonDocument::fromJson(reply->readAll()).object().value("choices").toArray();
        if (reply->error() == QNetworkReply::NoError && !result.isEmpty() && cue_.value("original") == text) {
            const auto translated = result.first().toObject().value("message").toObject().value("content").toString().trimmed();
            if (!translated.isEmpty() && (!korean || koreanOutput(translated))) setCue(text, translated);
        }
        reply->deleteLater();
    });
}

void LiveGameCaptions::setCue(const QString& original, const QString& translation) {
    cue_ = {{"original", original}, {"source_text", original}, {"translated_text", translation}};
    expiresMs_ = clock_.elapsed() + 4000;
    emit presentationChanged();
}

} // namespace framedoubler::ui
