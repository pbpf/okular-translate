// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "translation.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>

// https://ai.youdao.com/DOCSIRMA/html/trans/api/wbfy/index.html
namespace Youdao {
inline QByteArray signatureInput(const QString &text) {
    // Count Unicode characters, never split a multibyte UTF-8 sequence.
    const auto chars = text.toStdU32String();
    if (chars.size() <= 20) return text.toUtf8();
    return QString::fromUcs4(chars.data(), 10).toUtf8()
        + QByteArray::number(qsizetype(chars.size()))
        + QString::fromUcs4(chars.data() + chars.size() - 10, 10).toUtf8();
}

inline Translation::Request makeRequest(const Translation::Credentials &auth,
                                        const QString &text, const QString &target) {
    const auto salt = QUuid::createUuid().toByteArray(QUuid::WithoutBraces);
    const auto time = QByteArray::number(QDateTime::currentSecsSinceEpoch());
    const auto sign = QCryptographicHash::hash(
        auth.id + signatureInput(text) + salt + time + auth.key, QCryptographicHash::Sha256).toHex();
    const QString to = target == "zh" ? "zh-CHS" : target == "zh-TW" ? "zh-CHT" : target;
    // Percent-encode each value separately, including literal '+' and '&'.
    const QByteArray body = "q=" + QUrl::toPercentEncoding(text)
        + "&from=auto&to=" + QUrl::toPercentEncoding(to) + "&strict=true"
        + "&appKey=" + auth.id.toPercentEncoding() + "&salt=" + salt
        + "&signType=v3&curtime=" + time + "&sign=" + sign;
    auto req = Translation::secureRequest(QUrl("https://openapi.youdao.com/api"));
    req.setRawHeader("Content-Type", "application/x-www-form-urlencoded");
    return {req, body};
}

inline Translation::Result parse(const QByteArray &body) {
    const auto object = QJsonDocument::fromJson(body).object();
    const auto code = object.value("errorCode").toVariant().toString();
    if (code.isEmpty()) return {{}, "有道未返回有效数据，请检查网络连接。"};
    if (code != "0") {
        QString reason;
        if (code == "108") reason = "应用 ID 无效，请检查 YOUDAO_APP_KEY。";
        else if (code == "110") reason = "请在有道智云控制台为应用绑定文本翻译服务。";
        else if (code == "202") reason = "签名校验失败，请检查应用 ID 和应用密钥是否匹配。";
        else if (code == "206") reason = "时间戳无效，请检查系统时间。";
        else if (code == "203") reason = "当前 IP 地址未获授权。";
        else if (code == "205") reason = "请检查应用平台类型是否支持 HTTP API。";
        else if (code == "102") reason = "暂不支持该语言组合，请更换目标语言。";
        else if (code == "103") reason = "选文过长，请缩短后再试。";
        else if (code == "401") reason = "有道账户余额不足，请查看控制台。";
        else if (code == "411" || code == "412" || code == "1411") reason = "请求过于频繁，请稍后重试。";
        else reason = "请查看有道智云文本翻译接口的错误码说明。";
        return {{}, reason + "\n有道错误码 " + code.left(32)};
    }
    QStringList lines;
    for (const auto &item : object.value("translation").toArray())
        if (!item.toString().trimmed().isEmpty()) lines.append(item.toString());
    if (lines.isEmpty()) return {{}, "有道未返回译文，请重新选择一段文字。"};
    return {lines.join('\n'), {}};
}
}
