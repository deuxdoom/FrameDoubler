// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "TranslationAssets.h"

#include <QUrl>
#include <QVariantList>
#include <array>
#include <optional>

namespace framedoubler::ui {

class GameSubAssets final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList packages READ packages NOTIFY packagesChanged)
    Q_PROPERTY(bool checking READ checking NOTIFY operationChanged)
    Q_PROPERTY(QString activePackage READ activePackage NOTIFY operationChanged)
    Q_PROPERTY(double progress READ progress NOTIFY operationChanged)
    Q_PROPERTY(QString status READ status NOTIFY operationChanged)

public:
    GameSubAssets(const QString& dataDirectory, const QUrl& catalogUrl, QObject* parent = nullptr);
    ~GameSubAssets() override;

    QVariantList packages() const;
    QString directory() const { return root_; }
    bool installed(const QString& id) const;
    bool checking() const { return reply_ != nullptr; }
    QString activePackage() const;
    double progress() const;
    QString status() const { return status_; }

    Q_INVOKABLE void check();
    Q_INVOKABLE void download(const QString& id);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void remove(const QString& id);

signals:
    void packagesChanged();
    void operationChanged();

private:
    struct Package;
    using Catalog = std::array<std::unique_ptr<Package>, 5>;
    static std::optional<Catalog> parseCatalog(const QByteArray& json, const QUrl& catalogUrl);
    void refresh();
    void readCatalog();
    void finishCatalog();
    void closeCatalog();

    const QString root_;
    const QUrl catalogUrl_;
    Catalog catalog_;
    std::array<bool, 5> present_{}, installed_{};
    QNetworkAccessManager network_;
    QNetworkReply* reply_ = nullptr;
    QByteArray response_;
    ModelAssets installer_;
    int active_ = -1;
    QString status_;
};

} // namespace framedoubler::ui
