// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QNetworkRequest>

namespace Translation {
struct Credentials {
    QByteArray id;
    QByteArray key;
    bool ready() const { return !id.isEmpty() && !key.isEmpty(); }
};
struct Request { QNetworkRequest headers; QByteArray body; };
struct Result { QString text; QString error; };

inline QNetworkRequest secureRequest(const QUrl &url) {
    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    req.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
    req.setTransferTimeout(15000);
    return req;
}
}
