// SPDX-License-Identifier: GPL-3.0-or-later
#include "tmt.h"
#include "youdao.h"
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDialog>
#include <QGenericPlugin>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

namespace {
struct Provider {
    QString name;
    const char *idVar;
    const char *keyVar;
    int maxChars;
    bool youdao;
    Translation::Credentials auth;

    void readEnvironment() {
        auth.id = qgetenv(idVar).trimmed();
        auth.key = qgetenv(keyVar).trimmed();
        // Keep the two provider credentials out of future child processes.
        qunsetenv(idVar);
        qunsetenv(keyVar);
    }
    Translation::Request request(const QString &text, const QString &target) const {
        return youdao ? Youdao::makeRequest(auth, text, target) : Tmt::makeRequest(auth, text, target);
    }
    Translation::Result parse(const QByteArray &body) const {
        return youdao ? Youdao::parse(body) : Tmt::parse(body);
    }
};

class TranslationDialog final : public QDialog {
    QPlainTextEdit *output;
    QComboBox *target;
    QPushButton *copy, *send;
    QLabel *status;
    const QString source;
    const Provider service;
    QNetworkAccessManager network;
public:
    TranslationDialog(QWidget *parent, const QString &text, const Provider &provider)
        : QDialog(parent), source(text), service(provider) {
        setAttribute(Qt::WA_DeleteOnClose);
        setWindowTitle("选文翻译 · " + service.name);
        setWindowIcon(QIcon::fromTheme("translate"));
        resize(500, 345);
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(18, 16, 18, 16);
        layout->setSpacing(10);
        auto *top = new QHBoxLayout;
        auto *title = new QLabel("原文  ·  " + service.name);
        auto bold = title->font();
        bold.setBold(true);
        title->setFont(bold);
        top->addWidget(title);
        top->addStretch();
        top->addWidget(new QLabel("自动识别  → "));
        target = new QComboBox;
        target->setAccessibleName("目标语言");
        target->addItem("简体中文", "zh");
        target->addItem("英语", "en");
        target->addItem("繁體中文", "zh-TW");
        target->addItem("日语", "ja");
        target->addItem("韩语", "ko");
        top->addWidget(target);
        layout->addLayout(top);
        auto *original = new QPlainTextEdit;
        original->setAccessibleName("原文");
        original->setReadOnly(true);
        original->setPlainText(source);
        layout->addWidget(original, 2);
        status = new QLabel("译文");
        status->setFont(bold);
        status->setTextFormat(Qt::PlainText);
        layout->addWidget(status);
        output = new QPlainTextEdit;
        output->setAccessibleName("译文或提示");
        output->setReadOnly(true);
        layout->addWidget(output, 3);
        auto *buttons = new QHBoxLayout;
        copy = new QPushButton(QIcon::fromTheme("edit-copy"), "复制译文");
        copy->setEnabled(false);
        buttons->addWidget(copy);
        buttons->addStretch();
        send = new QPushButton("翻译");
        buttons->addWidget(send);
        auto *close = new QPushButton("关闭");
        buttons->addWidget(close);
        layout->addLayout(buttons);
        connect(close, &QPushButton::clicked, this, &QDialog::reject);
        connect(copy, &QPushButton::clicked, this, [this]{
            QApplication::clipboard()->setText(output->toPlainText());
            copy->setText("已复制");
        });
        connect(send, &QPushButton::clicked, this, &TranslationDialog::translate);
        connect(target, &QComboBox::activated, this, [this]{
            status->setText("译文");
            output->setPlainText("点击“翻译”将原文发送给" + service.name + "。");
            copy->setEnabled(false);
            copy->setText("复制译文");
            send->setText("翻译");
        });
        if (source.isEmpty()) {
            blocked("无法读取选文", "请启用 KDE 网页快捷方式，并至少勾选一个首选搜索服务后重启。");
        } else if (source.toUcs4().size() > service.maxChars) {
            blocked("选文过长，未发送", service.name + "每次最多可翻译 " + QString::number(service.maxChars) + " 个字符。");
        } else if (!service.auth.ready()) {
            QStringList missing;
            if (service.auth.id.isEmpty()) missing << service.idVar;
            if (service.auth.key.isEmpty()) missing << service.keyVar;
            blocked("缺少环境变量，未发送", missing.join("\n") +
                    "\n\n请在终端导出以上变量，再从同一终端重新启动翻译版 Okular。");
        } else {
            translate();
        }
    }
private:
    void blocked(const QString &title, const QString &detail) {
        status->setText(title);
        output->setPlainText(detail);
        target->setEnabled(false);
        send->setEnabled(false);
    }
    void translate() {
        send->setEnabled(false);
        copy->setEnabled(false);
        copy->setText("复制译文");
        target->setEnabled(false);
        status->setText("正在请求" + service.name + "翻译…");
        output->clear();
        const auto request = service.request(source, target->currentData().toString());
        auto *reply = network.post(request.headers, request.body);
        connect(reply, &QNetworkReply::finished, this, [this,reply]{
            const QByteArray body = reply->readAll();
            auto result = service.parse(body);
            const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (reply->error() != QNetworkReply::NoError &&
                (body.isEmpty() || !QJsonDocument::fromJson(body).object().contains(service.youdao ? "errorCode" : "Response"))) {
                result = {{}, "网络请求失败，请检查网络连接。\n" + reply->errorString()};
            } else if (http != 200 && result.error.isEmpty()) {
                result = {{}, service.name + "返回异常状态 " + QString::number(http)};
            }
            reply->deleteLater();
            target->setEnabled(true);
            send->setEnabled(true);
            const bool ok = result.error.isEmpty();
            status->setText(ok ? "译文" : "翻译失败");
            output->setPlainText(ok ? result.text : result.error);
            copy->setEnabled(ok);
            send->setText(ok ? "重新翻译" : "重试");
        });
    }
};

// Okular 25.04.2 builds a fresh QMenu for each selection. The visible
// search label is abbreviated. Its provider actions contain the full
// whitespace-normalized query after KDE's ':' or space delimiter.
QString selectionText(const QMenu *providers) {
    for (const auto *item : providers->actions()) {
        const auto value = item->data();
        if (value.metaType().id() != QMetaType::QString) continue;
        const QString query = value.toString();
        const auto colon = query.indexOf(':');
        const auto space = query.indexOf(' ');
        const auto sep = (colon < 0 || (space >= 0 && space < colon)) ? space : colon;
        if (sep > 0 && sep + 1 < query.size()) return query.mid(sep + 1).trimmed();
    }
    return {};
}

class SelectionFilter final : public QObject {
    Provider youdao{"有道", "YOUDAO_APP_KEY", "YOUDAO_APP_SECRET", 5000, true, {}};
    Provider tencent{"腾讯云", "TENCENTCLOUD_SECRET_ID", "TENCENTCLOUD_SECRET_KEY", 5999, false, {}};
    const Provider *preferred = nullptr;
public:
    SelectionFilter() {
        const auto choice = qgetenv("OKULAR_TRANSLATE_PROVIDER").trimmed().toLower();
        if (choice.isEmpty() || choice == "youdao") preferred = &youdao;
        else if (choice == "tencent") preferred = &tencent;
        youdao.readEnvironment();
        tencent.readEnvironment();
        qApp->installEventFilter(this);
    }
    bool eventFilter(QObject *obj, QEvent *event) override {
        if (event->type() != QEvent::ActionAdded) return false;
        auto *menu = qobject_cast<QMenu *>(obj);
        if (!menu || !menu->parent() || !menu->parent()->inherits("PageView") ||
            menu->property("_okularTmtConnected").toBool()) return false;
        menu->setProperty("_okularTmtConnected",true);
        connect(menu, &QMenu::aboutToShow, this, [this,menu]{
            if (menu->objectName() != "PopupMenu" || menu->property("_translationItemsPresent").toBool()) return;
            const auto actions = menu->actions();
            int index = -1;
            bool searchable = false;
            QString text;
            for (int i = 0; i < actions.size(); ++i) {
                const auto *a = actions.at(i);
                if (a->isEnabled() && a->icon().name() == "edit-copy") index = i;
                if (a->icon().name() == "document-preview") searchable = true;
                if (a->menu() && a->icon().name() == "preferences-web-browser-shortcuts")
                    text = selectionText(a->menu());
            }
            if (index < 0 || (!searchable && text.isEmpty())) return;
            menu->setProperty("_translationItemsPresent", true);
            auto *view = menu->parentWidget();
            if (!preferred) {
                auto *error = new QAction(QIcon::fromTheme("dialog-warning"), "翻译选中文字 · 请检查提供商设置", menu);
                error->setObjectName("TranslateSelection");
                connect(error, &QAction::triggered, view, [view]{
                    QTimer::singleShot(0, view, [view]{
                        auto *box = new QMessageBox(QMessageBox::Warning, "翻译提供商设置有误",
                            "未发送选文。请将 OKULAR_TRANSLATE_PROVIDER 设为 youdao 或 tencent，再重新启动。"
                            "\n删除该变量可恢复默认的有道翻译。", QMessageBox::Ok, view->window());
                        box->setAttribute(Qt::WA_DeleteOnClose);
                        box->open();
                    });
                });
                menu->insertAction(actions.value(index + 1), error);
                return;
            }
            const auto addTranslation = [&](const Provider &provider, bool primary) {
                auto *action = new QAction(QIcon::fromTheme("translate"),
                                           "翻译选中文字 · " + provider.name + (primary ? "（默认）" : ""), menu);
                action->setObjectName(primary ? "TranslateSelection" : "TranslateSelectionAlternative");
                action->setToolTip("仅将选中的文字发送到" + provider.name);
                connect(action, &QAction::triggered, view, [provider,view,text]{
                    QTimer::singleShot(0, view, [provider,view,text]{
                        auto *dialog = new TranslationDialog(view->window(), text, provider);
                        dialog->show();
                    });
                });
                menu->insertAction(actions.value(index + 1), action);
            };
            // A missing default credential must never redirect text to another service.
            addTranslation(*preferred, true);
            const auto &other = preferred == &youdao ? tencent : youdao;
            if (other.auth.ready()) addTranslation(other, false);
        });
        return false;
    }
};
}

class OkularTmtPlugin final : public QGenericPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QGenericPluginFactoryInterface_iid FILE "selection.json")
public:
    QObject *create(const QString &name, const QString &) override {
        if (name != "okular-tmt" || !QCoreApplication::applicationFilePath().endsWith("/okular"))
            return nullptr;
        return new SelectionFilter;
    }
};
#include "selection.moc"
