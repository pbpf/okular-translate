// SPDX-License-Identifier: GPL-3.0-or-later
#include "tmt.h"
#include "youdao.h"
#include <QUrlQuery>
#include <cassert>
#include <iostream>

int main() {
    const Translation::Credentials fake{"test-app", "unit-test"};
    const QString shortText = "C++ & 开源";
    const QString longText = "中文测试123456789abcdefghij";
    assert(Youdao::signatureInput(shortText) == shortText.toUtf8());
    assert(Youdao::signatureInput(QString(20,'x')) == QByteArray(20,'x'));
    assert(Youdao::signatureInput(longText) == QString("中文测试12345623abcdefghij").toUtf8());
    assert(Youdao::signatureInput(QString(5000,'a')) == "aaaaaaaaaa5000aaaaaaaaaa");

    const auto yd = Youdao::makeRequest(fake, shortText, "zh");
    assert(yd.headers.url() == QUrl("https://openapi.youdao.com/api"));
    assert(!yd.body.contains(fake.key) && yd.body.contains("C%2B%2B%20%26"));
    const QUrlQuery form(QString::fromUtf8(yd.body));
    assert(form.queryItemValue("q", QUrl::FullyDecoded) == shortText);
    assert(form.queryItemValue("to") == "zh-CHS");
    assert(form.queryItemValue("signType") == "v3");
    const auto payload = fake.id + shortText.toUtf8() + form.queryItemValue("salt").toUtf8()
        + form.queryItemValue("curtime").toUtf8() + fake.key;
    assert(form.queryItemValue("sign").toLatin1() == QCryptographicHash::hash(payload, QCryptographicHash::Sha256).toHex());
    assert(Youdao::makeRequest(fake, shortText, "zh-TW").body.contains("to=zh-CHT"));
    assert(Youdao::parse(R"({"errorCode":"0","translation":["一","二"]})").text == "一\n二");
    assert(!Youdao::parse(R"({"errorCode":202})").error.isEmpty());
    assert(!Youdao::parse("{}").error.isEmpty());

    const auto tc = Tmt::makeRequest(fake, shortText, "zh", 1700000000);
    assert(tc.headers.url() == QUrl("https://tmt.tencentcloudapi.com/"));
    assert(tc.headers.rawHeader("X-TC-Action") == "TextTranslate");
    assert(!tc.body.contains(fake.key));
    assert(tc.headers.rawHeader("Authorization").endsWith(
        "Signature=22514cf36a3695e20af56c508174b38fabba15f24cd9e414950c79963cec1cbe"));
    assert(Tmt::parse(R"({"Response":{"TargetText":"示例"}})").text == "示例");
    assert(!Tmt::parse(R"({"Response":{"Error":{"Code":"AuthFailure"}}})").error.isEmpty());
    assert(!Tmt::parse("not JSON").error.isEmpty());
    for (const auto &req : {tc, yd}) {
        assert(req.headers.attribute(QNetworkRequest::RedirectPolicyAttribute).toInt()
               == QNetworkRequest::ManualRedirectPolicy);
    }
    std::cout << "Offline request and response tests passed.\n";
}
