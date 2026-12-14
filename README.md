# Okular 选文翻译

在 Linux 版 Okular 里按 **Ctrl+4**，拖选一段文字，右键选择 **翻译选中文字 · 有道（默认）**。译文会显示在独立小窗里，可以复制，也可以换一种目标语言重新翻译。

支持有道智云和腾讯云机器翻译。插件默认使用有道，安装在当前用户目录，保留系统的 Okular 和文件关联。

![在 Okular 中选中一段英文，右键菜单中的有道和腾讯云翻译入口](menu.png)

[安装](#安装) · [配置翻译服务](#配置翻译服务) · [使用方法](#使用方法) · [更新和卸载](#更新和卸载) · [故障排查](#故障排查)

## 安装

### 1. 检查环境

已在 Debian 13、KDE Plasma 6、Okular 25.04.2、Qt 6.8.2 上测试。需要原生 Qt 6 版 Okular，主程序位于 `/usr/bin/okular`，桌面入口位于 `/usr/share/applications/org.kde.okular.desktop`。本安装脚本不适用于 Flatpak、Snap、Windows 和 Qt 5 版 Okular。

以下为 Debian 13 的依赖安装命令。其他发行版请使用对应的软件包。构建插件不需要重新编译 Okular。

```bash
sudo apt update
sudo apt install okular kio6 git g++ pkg-config qt6-base-dev qt6-base-dev-tools \
    python3 desktop-file-utils libkf6service-bin
okular --version
pkg-config --modversion Qt6Widgets Qt6Network
```

### 2. 获取源码并安装到当前用户

```bash
git clone https://github.com/pbpf/okular-translate.git
cd okular-translate
python3 install.py
hash -r
command -v okular
```

安装脚本会编译插件、添加启动器、生成用户级桌面入口并刷新应用缓存。请以日常桌面用户运行 `install.py`，不要加 `sudo`。最后一条命令应该显示自己主目录下的 `.local/bin/okular`。

如果仍显示 `/usr/bin/okular`，在当前终端执行以下命令。需要长期生效时，将第一行加入所用 shell 的登录配置。

```bash
export PATH="$HOME/.local/bin:$PATH"
hash -r
```

**只想试用**时，可以跳过安装，在仓库目录执行 `./build.sh`，再执行 `./okular-translate`。这种方式只影响手动启动的窗口。

### 3. 验证菜单

先保存需要保留的批注并退出已有 Okular 窗口，再从应用菜单或终端打开一份可选中文字的 PDF。用 **Ctrl+4** 选中文字后右键，即使尚未配置密钥，也应显示有道翻译。此时点击菜单会提示缺少的变量，选文不会发送。

## 配置翻译服务

| 环境变量 | 用途 |
| --- | --- |
| `OKULAR_TRANSLATE_PROVIDER` | 默认服务商。未设置、留空或 `youdao` 表示有道，`tencent` 表示腾讯云 |
| `YOUDAO_APP_KEY` | 有道智云应用 ID，对应 API 的 `appKey` |
| `YOUDAO_APP_SECRET` | 有道智云应用密钥 |
| `TENCENTCLOUD_SECRET_ID` | 腾讯云 SecretId |
| `TENCENTCLOUD_SECRET_KEY` | 腾讯云 SecretKey |

只需配置要使用的服务商。两家都配置时，默认项排在前面，另一项可单独点击。默认项缺少密钥、请求失败或变量取值无效时，插件不会把选文转交给另一家。

- **有道智云**　创建应用并绑定[文本翻译 API](https://ai.youdao.com/DOCSIRMA/html/trans/api/wbfy/index.html)。选择支持 HTTP API 的应用类型。插件采用 v3 签名，单次最多 5000 个字符。
- **腾讯云**　需要账号能调用 [TextTranslate](https://github.com/TencentCloud/tencentcloud-sdk-python/blob/3.0.1300/tencentcloud/tmt/v20180321/models.py#L1499-L1556)。插件采用 [TC3 签名](https://cloud.tencent.com/document/product/551/30636)，地域为广州，项目 ID 为 0，单次最多 5999 个字符。腾讯云已发布[文本翻译接口退市公告](https://cloud.tencent.com/announce/detail/2482)，请先确认服务可用。

### 方式一　从终端临时使用

下面的 Bash 命令会隐藏输入。凭据只在这次启动使用的子 shell 内导出，无需把密钥写在命令行或文件中。

```bash
(
  read -rsp '有道应用 ID > ' YOUDAO_APP_KEY
  printf '\n'
  read -rsp '有道应用密钥 > ' YOUDAO_APP_SECRET
  printf '\n'
  export YOUDAO_APP_KEY YOUDAO_APP_SECRET
  export OKULAR_TRANSLATE_PROVIDER=youdao
  "$HOME/.local/bin/okular"
)
```

腾讯云用户可以将上述两项变量名替换为表格中的腾讯云变量名，并把 `youdao` 改为 `tencent`。凭据已导出时，也可以临时指定服务商打开文件。

```bash
OKULAR_TRANSLATE_PROVIDER=tencent okular "/路径/示例文档.pdf"
```

### 方式二　从应用菜单、任务栏和文件管理器使用

已运行的桌面通常不会继承后来在终端中导出的变量。如果桌面会话已经提供所需变量，可以跳过这一步。也可以在仓库目录中创建只供 Okular 启动器读取的环境文件。

```bash
mkdir -p "$HOME/.local/etc"
cfg="$HOME/.local/etc/okular-translate.env"
if [ ! -e "$cfg" ]; then
  install -m 600 env.example "$cfg"
fi
chmod 600 "$cfg"
nano "$cfg"
```

取消所需行前的 `# `，填入自己的值。例如仅使用有道时，配置内容如下。不要把示例文字原样保留。

```ini
OKULAR_TRANSLATE_PROVIDER=youdao
YOUDAO_APP_KEY=你的应用ID
YOUDAO_APP_SECRET=你的应用密钥
```

需要腾讯云时再填写 `TENCENTCLOUD_SECRET_ID` 和 `TENCENTCLOUD_SECRET_KEY`。将默认值改成 `tencent` 即可让腾讯云排在前面。

每行只写一个 `变量名=值`，不要写引号、`export`、行内注释或命令。启动器仅读取表格中的五个变量，不执行文件内容。**进程已有的环境变量优先**。保存后退出所有 Okular 窗口并重新打开即可。

这个可选文件会以明文保存你填入的凭据，请保持权限为 `600`，不要上传到仓库或粘贴进问题报告。如果不希望在磁盘上保存密钥，使用方式一。

## 使用方法

1. 打开有文本层且允许复制的文档。按 **Ctrl+4** 进入文本选择模式。
2. 拖选文字，然后在选区内右键，点击希望使用的翻译服务。
3. 插件自动识别原文语言，默认翻译成简体中文。弹窗支持复制译文，也可以切换为英语、繁体中文、日语或韩语，再点 **翻译**。实际语言组合由服务商决定。
4. 关闭弹窗或按 **Esc** 返回阅读。

![有道翻译弹窗示例，译文来自本地模拟响应](mock-translation.png)

**隐私与计费**　选中文字和打开右键菜单不会触发翻译。点击翻译命令或重新翻译时，插件通过 HTTPS 向所选服务商发送选文和必要的接口参数。不会上传 PDF 文件、文件路径或未选中的段落。超长选文会提示缩短，不会自动拆成多次请求。请不要翻译不宜外发的内容，服务商可能按调用量计费。

## 安装位置和启动方式

| 路径 | 用途 |
| --- | --- |
| `~/.local/bin/okular` | 终端和桌面入口共用的启动器，原样传递参数 |
| `~/.local/lib/okular-translate/` | 启动脚本、Qt 插件及安装文件校验清单 |
| `~/.local/share/applications/` | 用户级 Okular 桌面入口。配置了 `XDG_DATA_HOME` 时落在其 `applications` 子目录 |
| `~/.local/etc/okular-translate.env` | 可选的用户环境文件，安装脚本不会覆盖它 |

安装脚本从系统的桌面文件生成同 ID 的用户入口，保留本地化名称、图标、文件类型和 URL 参数。它覆盖应用菜单的 `org.kde.okular.desktop`、PDF 等格式的 `okularApplication_*.desktop`，也兼容旧的 `okular.desktop`。用户入口的[查找顺序](https://specifications.freedesktop.org/desktop-entry/latest/file-naming.html)使其优先于同名系统入口。

安装器不改写系统二进制和 `mimeapps.list`。如果 PDF 的默认应用原本是其他阅读器，请在文件管理器里选择 **打开方式 → Okular**，或按需将 Okular 设为默认阅读器。硬编码 `/usr/bin/okular` 的编辑器、脚本和快捷方式会绕过用户启动器，请改为 `okular` 或用户启动器的绝对路径。直接运行 `/usr/bin/okular` 可以启动原版。

## 更新和卸载

保留源码目录。更新插件或升级系统 Okular、Qt 后，可在仓库目录重新构建并安装。

```bash
git pull --ff-only
python3 install.py
```

卸载时，在仓库目录执行以下命令。安装器只删除清单中内容未变的受管文件。如果检测到同名文件冲突或用户修改，会在写入前停下并报告路径。先将需要保留的文件移至安全位置，再重试。

```bash
python3 install.py --uninstall
hash -r
```

卸载会刷新桌面缓存。用户环境文件会保留，如不再需要请自行删除。重启 Okular 后生效。

## 故障排查

| 现象 | 检查方法 |
| --- | --- |
| 终端里没有翻译项 | 用 `type -a okular` 检查路径。新开终端或执行 `hash -r`。检查是否有旧窗口接收了新文件 |
| 终端有菜单，桌面没有 | 运行 `kbuildsycoca6 --noincremental`，检查旧快捷方式是否直接指向系统二进制 |
| 双击 PDF 打开了别的阅读器 | 用 `xdg-mime query default application/pdf` 查看默认关联。安装器保留原选择 |
| 选文为空或没有翻译项 | 检查文档的文字层和复制权限。扫描件需要先做 OCR。启用 KDE 网页快捷方式并至少勾选一个首选搜索服务 |
| 桌面启动时提示缺少变量 | 检查环境文件路径、变量名和权限。改动后退出旧进程再启动 |
| 有道报错 108、110 或 202 | 依次检查应用 ID、服务绑定、应用 ID 与密钥是否成对，参阅[官方错误码表](https://ai.youdao.com/DOCSIRMA/html/trans/api/wbfy/index.html) |
| 腾讯云返回 AuthFailure | 检查时间同步、凭据和接口权限，确认旧版文本翻译仍可用 |

可用下列命令确认当前进程是否已加载插件。输出中出现 `libokulartmt.so` 即表示已加载。

```bash
for pid in $(pgrep -u "$(id -u)" -x okular); do
  grep -m1 libokulartmt.so "/proc/$pid/maps"
done
```

## 实现和测试

启动器仅为当前进程指定 [Qt 通用插件](https://doc.qt.io/qt-6/qguiapplication.html#QGuiApplication)。插件在 Okular 构建选文菜单时追加动作，从网页搜索子菜单读取已合并空白和换行的完整查询文本，不会执行搜索。实现依赖 [Okular 25.04.2 的菜单结构](https://github.com/KDE/okular/blob/v25.04.2/part/pageview.cpp#L2996-L3064)，升级后若菜单结构变化可能需要更新插件。

- `src/selection.cpp` 实现菜单、环境变量读取和异步翻译窗口。
- `src/youdao.h` 和 `src/tmt.h` 实现请求签名、响应解析和错误提示。
- `./tests/run.sh` 使用虚构凭据，在本机离线检查请求、响应、安装冲突和临时目录中的安装与卸载。无需真实密钥。
- 界面截图来自独立虚拟桌面，译文为模拟响应。测试不涵盖真实账号的权限、额度和线上服务可用性。

## 许可证

按 [GPL-3.0-or-later](LICENSE) 发布。本项目是独立的社区插件。
