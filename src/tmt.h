// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QCryptographicHash>
#include <QDateTime>
#include <QTimeZone>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageAuthenticationCode>
#include "translation.h"

// https://cloud.tencent.com/document/product/551/30636
namespace Tmt {
using Translation::Credentials;
using Translation::Request;
using Translation::Result;

inline QByteArray hash(const QByteArray &data) {
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
}
inline QByteArray mac(const QByteArray &key, const QByteArray &data) {
    return QMessageAuthenticationCode::hash(data, key, QCryptographicHash::Sha256);
}
inline Request makeRequest(const Credentials &auth, const QString &text, const QString &target,
                           qint64 timestamp = QDateTime::currentSecsSinceEpoch()) {
    const QByteArray host = "tmt.tencentcloudapi.com";
    const QByteArray type = "application/json; charset=utf-8";
    const QByteArray action = "TextTranslate";
    const QByteArray fields = "content-type;host;x-tc-action";
    const QByteArray body = QJsonDocument(QJsonObject{
        {"SourceText",text}, {"Source","auto"}, {"Target",target}, {"ProjectId",0}
    }).toJson(QJsonDocument::Compact);
    const QByteArray day = QDateTime::fromSecsSinceEpoch(timestamp, QTimeZone::UTC)
        .date().toString(Qt::ISODate).toLatin1();
    const QByteArray scope = day + "/tmt/tc3_request";
    const QByteArray epoch = QByteArray::number(timestamp);
    const QByteArray canonical = "POST\n/\n\ncontent-type:" + type + "\nhost:" + host
        + "\nx-tc-action:" + action.toLower() + "\n\n" + fields + "\n" + hash(body);
    const QByteArray toSign = "TC3-HMAC-SHA256\n" + epoch + "\n" + scope + "\n" + hash(canonical);
    const QByteArray signingKey = mac(mac(mac("TC3" + auth.key, day), "tmt"), "tc3_request");
    const QByteArray signature = mac(signingKey, toSign).toHex();
    auto req = Translation::secureRequest(QUrl("https://" + host + "/"));
    req.setRawHeader("Content-Type", type);
    req.setRawHeader("X-TC-Action", action);
    req.setRawHeader("X-TC-Version", "2018-03-21");
    req.setRawHeader("X-TC-Region", "ap-guangzhou");
    req.setRawHeader("X-TC-Timestamp", epoch);
    req.setRawHeader("Authorization", "TC3-HMAC-SHA256 Credential=" + auth.id + "/" + scope
        + ", SignedHeaders=" + fields + ", Signature=" + signature);
    return {req,body};
}

inline Result parse(const QByteArray &body) {
    const auto response = QJsonDocument::fromJson(body).object()["Response"].toObject();
    const auto error = response["Error"].toObject();
    if (!error.isEmpty()) {
        const QString code = error["Code"].toString();
        if (code.startsWith("AuthFailure"))
            return {{}, "腾讯云认证失败，请检查密钥、账号权限和系统时间。\n" + code};
        if (code.contains("NoFreeAmount") || code.contains("NoAmount"))
            return {{}, "翻译额度不足，请查看腾讯云控制台。\n" + code};
        if (code.contains("UserNotRegistered") || code.contains("ServiceNotOpen"))
            return {{}, "该账号尚未开通腾讯云文本翻译，请确认已有服务仍可用。\n" + code};
        return {{}, code + "\n" + error["Message"].toString().left(300)};
    }
    const QString text = response["TargetText"].toString();
    if (text.trimmed().isEmpty()) return {{}, "腾讯云没有返回译文，请检查接口是否可用。"};
    return {text,{}};
}
}
