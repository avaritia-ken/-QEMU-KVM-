#include "mainwindow.h"

#include <QAction>
#include <QActionGroup>
#include <QAbstractItemView>
#include <QApplication>
#include <QBrush>
#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QCursor>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QFormLayout>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHostAddress>
#include <QGroupBox>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMenu>
#include <QProcess>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSettings>
#include <QSet>
#include <QDesktopServices>
#include <QSignalBlocker>
#include <QSplitter>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStandardItemModel>
#include <QStyle>
#include <QSysInfo>
#include <QTabWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTextEdit>
#include <QThread>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <QWebEnginePage>
#include <QWebEngineView>
#include <QWebEngineSettings>
#include <QWidget>
#include <QWindow>
#include <QWizard>

#include <algorithm>
#include <functional>

namespace {
QString normalizeUiLanguageCode(const QString &languageCode)
{
    return languageCode.trimmed().startsWith(QStringLiteral("en"), Qt::CaseInsensitive) ? QStringLiteral("en_US")
                                                                                         : QStringLiteral("zh_CN");
}

QString &uiLanguageCodeRef()
{
    static QString code = QStringLiteral("zh_CN");
    return code;
}

bool uiUsesEnglish()
{
    return normalizeUiLanguageCode(uiLanguageCodeRef()).startsWith(QStringLiteral("en"), Qt::CaseInsensitive);
}

QString uiText(const QString &zh, const QString &en)
{
    return uiUsesEnglish() ? en : zh;
}

struct BackupInfo {
    QString name;
    QString createdAt;
    qint64 sizeBytes = 0;
    QString path;
};

struct CreateInstanceWizardDefaults {
    QString repoRoot;
    QSet<QString> existingNames;
    QStringList templateNames;
    QStringList cloneNames;
    QMap<QString, QString> isoProfile;
    QMap<QString, QMap<QString, QString>> guestProfiles;
    QMap<QString, QMap<QString, QString>> templateProfiles;
    QMap<QString, QMap<QString, QString>> cloneProfiles;
    int suggestedVncDisplay = 7;
    int suggestedAdbPort = 5555;
    QString resourcePolicyMode = QStringLiteral("auto");
    int reservedCpuCores = -1;
    int reservedMemoryMiB = -1;
    int hostCpuCores = 1;
    int hostMemoryMiB = 1024;
    int runningCpuCores = 0;
    int runningMemoryMiB = 0;
    int runningInstanceCount = 0;
};

struct StreamQualityProfile {
    const char *key;
    const char *label;
    int quality;
    int compression;
};

struct HostFeatureSnapshot {
    QString hostArch;
    bool hasQemuX86_64 = false;
    bool hasKvm = false;
    QString ovmfCodePath;
    QString ovmfVarsPath;
    int cpuCores = 1;
    int memoryMiB = 1024;
};

struct ResourceBudgetSnapshot {
    int hostCpuCores = 1;
    int hostMemoryMiB = 1024;
    int reservedCpuCores = 1;
    int reservedMemoryMiB = 1024;
    int safeCpuCores = 1;
    int safeMemoryMiB = 1024;
    int runningCpuCores = 0;
    int runningMemoryMiB = 0;
    int runningInstanceCount = 0;
    int availableCpuCores = 1;
    int availableMemoryMiB = 256;
};

struct ResourceAdvice {
    int requestedCpuCores = 1;
    int requestedMemoryMiB = 1024;
    int effectiveCpuCores = 1;
    int effectiveMemoryMiB = 1024;
    bool cpuOverBudget = false;
    bool memoryOverBudget = false;
    QString action = QStringLiteral("none");
};

struct VirtualHardwareDefinition {
    QString id;
    QString label;
    QString arch;
    QString machineType;
    QString firmware;
    bool implemented = true;
    QString note;
};

struct GuestVersionDefinition {
    QString family;
    QString variant;
    QString label;
    QString arch;
    QStringList isoHints;
    QStringList supportedHardwareProfiles;
    QString preferredHardwareProfile;
    int cpu = 2;
    int memory = 2048;
    int disk = 32;
    bool adbEnabled = false;
    QString diskInterface;
};

constexpr int ComboBaseLabelRole = Qt::UserRole + 41;

QString decodeUtf8Text(const QByteArray &raw);

QString firstExistingPath(const QStringList &candidates)
{
    for (const QString &candidate : candidates) {
        if (!candidate.trimmed().isEmpty() && QFileInfo::exists(candidate)) {
            return candidate;
        }
    }
    return {};
}

HostFeatureSnapshot detectHostFeatures()
{
    static const HostFeatureSnapshot snapshot = [] {
        HostFeatureSnapshot info;
        info.hostArch = QSysInfo::currentCpuArchitecture().trimmed().toLower();
        info.hasQemuX86_64 = !QStandardPaths::findExecutable(QStringLiteral("qemu-system-x86_64")).isEmpty();
        info.hasKvm = QFileInfo::exists(QStringLiteral("/dev/kvm"));
        info.cpuCores = qMax(1, QThread::idealThreadCount());
        QFile memInfo(QStringLiteral("/proc/meminfo"));
        if (memInfo.open(QIODevice::ReadOnly | QIODevice::Text)) {
            while (!memInfo.atEnd()) {
                const QString line = QString::fromUtf8(memInfo.readLine()).trimmed();
                if (line.startsWith(QStringLiteral("MemTotal:"), Qt::CaseInsensitive)) {
                    const QStringList parts = line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
                    if (parts.size() >= 2) {
                        bool ok = false;
                        const int kib = parts.at(1).toInt(&ok);
                        if (ok && kib > 0) {
                            info.memoryMiB = qMax(256, kib / 1024);
                        }
                    }
                    break;
                }
            }
        }
        info.ovmfCodePath = firstExistingPath({
            QStringLiteral("/usr/share/OVMF/OVMF_CODE.fd"),
            QStringLiteral("/usr/share/edk2/ovmf/OVMF_CODE.fd"),
            QStringLiteral("/usr/share/edk2/x64/OVMF_CODE.fd"),
            QStringLiteral("/usr/share/ovmf/x64/OVMF_CODE.fd")
        });
        info.ovmfVarsPath = firstExistingPath({
            QStringLiteral("/usr/share/OVMF/OVMF_VARS.fd"),
            QStringLiteral("/usr/share/edk2/ovmf/OVMF_VARS.fd"),
            QStringLiteral("/usr/share/edk2/x64/OVMF_VARS.fd"),
            QStringLiteral("/usr/share/ovmf/x64/OVMF_VARS.fd")
        });
        return info;
    }();
    return snapshot;
}

int defaultReservedCpuCores(int totalCpuCores)
{
    if (totalCpuCores <= 2) {
        return 1;
    }
    if (totalCpuCores <= 6) {
        return 1;
    }
    if (totalCpuCores <= 12) {
        return 2;
    }
    return qMax(1, (totalCpuCores + 5) / 6);
}

int defaultReservedMemoryMiB(int totalMemoryMiB)
{
    if (totalMemoryMiB <= 4096) {
        return 1024;
    }
    if (totalMemoryMiB <= 8192) {
        return 1536;
    }
    if (totalMemoryMiB <= 16384) {
        return 2048;
    }
    return qMax(1024, totalMemoryMiB / 5);
}

int guestHardMinMemoryMiB(const QString &guestFamily)
{
    if (guestFamily == QStringLiteral("windows")) {
        return 1024;
    }
    if (guestFamily == QStringLiteral("linux")) {
        return 768;
    }
    return 768;
}

ResourceBudgetSnapshot buildResourceBudgetSnapshot(const HostFeatureSnapshot &host,
                                                   int runningCpuCores,
                                                   int runningMemoryMiB,
                                                   int runningInstanceCount,
                                                   int reservedCpuOverride = -1,
                                                   int reservedMemoryOverride = -1)
{
    ResourceBudgetSnapshot budget;
    budget.hostCpuCores = qMax(1, host.cpuCores);
    budget.hostMemoryMiB = qMax(256, host.memoryMiB);
    budget.reservedCpuCores =
        qMax(1, reservedCpuOverride > 0 ? reservedCpuOverride : defaultReservedCpuCores(budget.hostCpuCores));
    budget.reservedMemoryMiB =
        qMax(256, reservedMemoryOverride > 0 ? reservedMemoryOverride : defaultReservedMemoryMiB(budget.hostMemoryMiB));
    budget.safeCpuCores = qMax(1, budget.hostCpuCores - budget.reservedCpuCores);
    budget.safeMemoryMiB = qMax(512, budget.hostMemoryMiB - budget.reservedMemoryMiB);
    budget.runningCpuCores = qMax(0, runningCpuCores);
    budget.runningMemoryMiB = qMax(0, runningMemoryMiB);
    budget.runningInstanceCount = qMax(0, runningInstanceCount);
    budget.availableCpuCores = qMax(1, budget.safeCpuCores - budget.runningCpuCores);
    budget.availableMemoryMiB = qMax(256, budget.safeMemoryMiB - budget.runningMemoryMiB);
    return budget;
}

ResourceAdvice evaluateResourceAdvice(const ResourceBudgetSnapshot &budget,
                                      const QString &guestFamily,
                                      int requestedCpuCores,
                                      int requestedMemoryMiB,
                                      const QString &policyMode)
{
    ResourceAdvice advice;
    advice.requestedCpuCores = qMax(1, requestedCpuCores);
    advice.requestedMemoryMiB = qMax(256, requestedMemoryMiB);
    advice.effectiveCpuCores = advice.requestedCpuCores;
    advice.effectiveMemoryMiB = advice.requestedMemoryMiB;
    advice.cpuOverBudget = advice.requestedCpuCores > budget.availableCpuCores;
    advice.memoryOverBudget = advice.requestedMemoryMiB > budget.availableMemoryMiB;

    const QString normalizedMode = policyMode.trimmed().isEmpty() ? QStringLiteral("auto") : policyMode.trimmed().toLower();
    if (normalizedMode == QStringLiteral("off")) {
        advice.action = QStringLiteral("none");
        return advice;
    }

    if (normalizedMode == QStringLiteral("warn")) {
        advice.action = (advice.cpuOverBudget || advice.memoryOverBudget) ? QStringLiteral("warn") : QStringLiteral("none");
        return advice;
    }

    if (normalizedMode == QStringLiteral("strict")) {
        advice.action =
            (advice.cpuOverBudget || advice.memoryOverBudget) ? QStringLiteral("strict-block") : QStringLiteral("none");
        return advice;
    }

    if (advice.cpuOverBudget) {
        advice.effectiveCpuCores = qMax(1, budget.availableCpuCores);
    }
    if (advice.memoryOverBudget) {
        advice.effectiveMemoryMiB = qMax(256, budget.availableMemoryMiB);
    }
    advice.effectiveMemoryMiB = qMax(guestHardMinMemoryMiB(guestFamily), advice.effectiveMemoryMiB);
    advice.action = (advice.effectiveCpuCores != advice.requestedCpuCores || advice.effectiveMemoryMiB != advice.requestedMemoryMiB)
                        ? QStringLiteral("auto-adjust")
                        : QStringLiteral("none");
    return advice;
}

QString resourceAdviceHtml(const ResourceBudgetSnapshot &budget,
                           const ResourceAdvice &advice,
                           const QString &guestFamily,
                           bool compact = false)
{
    const QString actionLabel =
        (advice.action == QStringLiteral("auto-adjust"))
            ? uiText(QStringLiteral("将自动下调"), QStringLiteral("Will auto-adjust"))
            : (advice.action == QStringLiteral("warn"))
                  ? uiText(QStringLiteral("仅警告"), QStringLiteral("Warning only"))
                  : (advice.action == QStringLiteral("strict-block"))
                        ? uiText(QStringLiteral("会被拒绝启动"), QStringLiteral("Will be blocked"))
                        : uiText(QStringLiteral("预算内"), QStringLiteral("Within budget"));

    const QString familyLabel = guestFamily.trimmed().isEmpty() ? QStringLiteral("android") : guestFamily;
    const QString detail =
        uiText(QStringLiteral("宿主机：%1 核 / %2 MiB，预留：%3 核 / %4 MiB，已运行：%5 个实例（%6 核 / %7 MiB），可用预算：%8 核 / %9 MiB。"),
               QStringLiteral("Host: %1 cores / %2 MiB, reserved: %3 cores / %4 MiB, running: %5 instance(s) (%6 cores / %7 MiB), available budget: %8 cores / %9 MiB."))
            .arg(budget.hostCpuCores)
            .arg(budget.hostMemoryMiB)
            .arg(budget.reservedCpuCores)
            .arg(budget.reservedMemoryMiB)
            .arg(budget.runningInstanceCount)
            .arg(budget.runningCpuCores)
            .arg(budget.runningMemoryMiB)
            .arg(budget.availableCpuCores)
            .arg(budget.availableMemoryMiB);

    const QString requestLine =
        uiText(QStringLiteral("当前配置：%1 核 / %2 MiB；预测启动：%3 核 / %4 MiB。"),
               QStringLiteral("Current config: %1 cores / %2 MiB; predicted launch: %3 cores / %4 MiB."))
            .arg(advice.requestedCpuCores)
            .arg(advice.requestedMemoryMiB)
            .arg(advice.effectiveCpuCores)
            .arg(advice.effectiveMemoryMiB);

    const QString title =
        uiText(QStringLiteral("资源建议（%1）"), QStringLiteral("Resource advice (%1)")).arg(familyLabel.toHtmlEscaped());

    const QString borderColor = (advice.action == QStringLiteral("none"))
                                    ? QStringLiteral("#1f7a4f")
                                    : (advice.action == QStringLiteral("warn") ? QStringLiteral("#b45309")
                                                                                : QStringLiteral("#b91c1c"));
    const QString bgColor = (advice.action == QStringLiteral("none"))
                                ? QStringLiteral("#0b1f17")
                                : (advice.action == QStringLiteral("warn") ? QStringLiteral("#271606")
                                                                            : QStringLiteral("#2a0f12"));

    if (compact) {
        return uiText(QStringLiteral("<b>%1</b>：%2。%3"),
                      QStringLiteral("<b>%1</b>: %2. %3"))
            .arg(title.toHtmlEscaped(), actionLabel.toHtmlEscaped(), requestLine.toHtmlEscaped());
    }

    return uiText(
               QStringLiteral("<div style='background:%1;border:1px solid %2;border-radius:10px;padding:12px;'>"
                              "<div style='font-weight:700;color:#f8fafc;'>%3</div>"
                              "<div style='margin-top:6px;color:#fde68a;'>%4</div>"
                              "<div style='margin-top:8px;color:#cbd5e1;'>%5</div>"
                              "<div style='margin-top:6px;color:#cbd5e1;'>%6</div>"
                              "</div>"),
               QStringLiteral("<div style='background:%1;border:1px solid %2;border-radius:10px;padding:12px;'>"
                              "<div style='font-weight:700;color:#f8fafc;'>%3</div>"
                              "<div style='margin-top:6px;color:#fde68a;'>%4</div>"
                              "<div style='margin-top:8px;color:#cbd5e1;'>%5</div>"
                              "<div style='margin-top:6px;color:#cbd5e1;'>%6</div>"
                              "</div>"))
        .arg(bgColor,
             borderColor,
             title.toHtmlEscaped(),
             actionLabel.toHtmlEscaped(),
             requestLine.toHtmlEscaped(),
             detail.toHtmlEscaped());
}

QList<VirtualHardwareDefinition> virtualHardwareDefinitions()
{
    return {
        {QStringLiteral("pc-q35-bios"),
         QStringLiteral("Q35 / x86_64 / Legacy BIOS"),
         QStringLiteral("x86_64"),
         QStringLiteral("q35"),
         QStringLiteral("bios"),
         true,
         uiText(QStringLiteral("当前项目默认硬件，兼容 Android / Linux / Windows。"),
                QStringLiteral("The default hardware profile for this project. Compatible with Android / Linux / Windows."))},
        {QStringLiteral("pc-q35-uefi"),
         QStringLiteral("Q35 / x86_64 / UEFI"),
         QStringLiteral("x86_64"),
         QStringLiteral("q35"),
         QStringLiteral("uefi"),
         true,
         uiText(QStringLiteral("适合 Windows 11 / 新版 Linux。需要宿主机安装 OVMF 固件。"),
                QStringLiteral("Suitable for Windows 11 / newer Linux releases. Requires OVMF firmware on the host."))},
        {QStringLiteral("pc-i440fx-bios"),
         QStringLiteral("i440FX / x86_64 / Legacy BIOS"),
         QStringLiteral("x86_64"),
         QStringLiteral("pc"),
         QStringLiteral("bios"),
         true,
         uiText(QStringLiteral("兼容旧系统和部分老安装盘。"),
                QStringLiteral("Compatible with older systems and some legacy installation media."))},
        {QStringLiteral("pc-i440fx-uefi"),
         QStringLiteral("i440FX / x86_64 / UEFI"),
         QStringLiteral("x86_64"),
         QStringLiteral("pc"),
         QStringLiteral("uefi"),
         true,
         uiText(QStringLiteral("旧平台 + UEFI 组合，需要 OVMF 固件。"),
                QStringLiteral("Legacy platform + UEFI combination; requires OVMF firmware."))},
        {QStringLiteral("virt-arm64-uefi"),
         QStringLiteral("virt / ARM64 / UEFI"),
         QStringLiteral("arm64"),
         QStringLiteral("virt"),
         QStringLiteral("uefi"),
         false,
         uiText(QStringLiteral("当前项目尚未接通 ARM64 启动链。"),
                QStringLiteral("The ARM64 boot flow is not wired up in the current project yet."))},
        {QStringLiteral("virt-arm64-bare"),
         QStringLiteral("virt / ARM64 / No Firmware"),
         QStringLiteral("arm64"),
         QStringLiteral("virt"),
         QStringLiteral("bios"),
         false,
         uiText(QStringLiteral("当前项目尚未接通 ARM64 启动链。"),
                QStringLiteral("The ARM64 boot flow is not wired up in the current project yet."))}
    };
}

QList<GuestVersionDefinition> guestVersionDefinitions()
{
    return {
        {QStringLiteral("android"), QStringLiteral("android-x86_64"), QStringLiteral("Android-x86 9.0-r2 (64-bit)"), QStringLiteral("x86_64"), {QStringLiteral("iso/android-x86_64-9.0-r2.iso")}, {QStringLiteral("pc-q35-bios"), QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-i440fx-bios"), QStringLiteral("pc-i440fx-uefi")}, QStringLiteral("pc-q35-bios"), 4, 4096, 16, true, QStringLiteral("virtio")},
        {QStringLiteral("android"), QStringLiteral("android-x86-8.1-r6-x86_64"), QStringLiteral("Android-x86 8.1-r6 (64-bit)"), QStringLiteral("x86_64"), {QStringLiteral("iso/android-x86_64-8.1-r6.iso")}, {QStringLiteral("pc-q35-bios"), QStringLiteral("pc-i440fx-bios"), QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-i440fx-uefi")}, QStringLiteral("pc-q35-bios"), 4, 3072, 16, true, QStringLiteral("virtio")},
        {QStringLiteral("android"), QStringLiteral("android-x86-7.1-r5-x86_64"), QStringLiteral("Android-x86 7.1-r5 (64-bit)"), QStringLiteral("x86_64"), {QStringLiteral("iso/android-x86_64-7.1-r5.iso")}, {QStringLiteral("pc-i440fx-bios"), QStringLiteral("pc-q35-bios"), QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-i440fx-uefi")}, QStringLiteral("pc-i440fx-bios"), 2, 2048, 16, true, QStringLiteral("virtio")},
        {QStringLiteral("android"), QStringLiteral("blissos-15-x86_64"), QStringLiteral("Bliss OS 15 (64-bit)"), QStringLiteral("x86_64"), {QStringLiteral("iso/blissos-15.iso"), QStringLiteral("iso/Bliss-v15.iso")}, {QStringLiteral("pc-q35-bios"), QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-i440fx-bios"), QStringLiteral("pc-i440fx-uefi")}, QStringLiteral("pc-q35-bios"), 4, 4096, 32, true, QStringLiteral("virtio")},

        {QStringLiteral("linux"), QStringLiteral("linux-generic-x86_64"), QStringLiteral("Linux Generic (64-bit)"), QStringLiteral("x86_64"), {}, {QStringLiteral("pc-q35-bios"), QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-i440fx-bios"), QStringLiteral("pc-i440fx-uefi")}, QStringLiteral("pc-q35-bios"), 2, 4096, 32, false, QStringLiteral("virtio")},
        {QStringLiteral("linux"), QStringLiteral("ubuntu-24.04-x86_64"), QStringLiteral("Ubuntu 24.04 LTS (64-bit)"), QStringLiteral("x86_64"), {QStringLiteral("iso/ubuntu-24.04-desktop-amd64.iso"), QStringLiteral("iso/ubuntu-24.04-live-server-amd64.iso")}, {QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-q35-bios"), QStringLiteral("pc-i440fx-uefi"), QStringLiteral("pc-i440fx-bios")}, QStringLiteral("pc-q35-uefi"), 4, 4096, 48, false, QStringLiteral("virtio")},
        {QStringLiteral("linux"), QStringLiteral("ubuntu-22.04-x86_64"), QStringLiteral("Ubuntu 22.04 LTS (64-bit)"), QStringLiteral("x86_64"), {QStringLiteral("iso/ubuntu-22.04-desktop-amd64.iso"), QStringLiteral("iso/ubuntu-22.04-live-server-amd64.iso")}, {QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-q35-bios"), QStringLiteral("pc-i440fx-uefi"), QStringLiteral("pc-i440fx-bios")}, QStringLiteral("pc-q35-uefi"), 4, 4096, 48, false, QStringLiteral("virtio")},
        {QStringLiteral("linux"), QStringLiteral("ubuntu-20.04-x86_64"), QStringLiteral("Ubuntu 20.04 LTS (64-bit)"), QStringLiteral("x86_64"), {QStringLiteral("iso/ubuntu-20.04-desktop-amd64.iso"), QStringLiteral("iso/ubuntu-20.04-live-server-amd64.iso")}, {QStringLiteral("pc-q35-bios"), QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-i440fx-bios"), QStringLiteral("pc-i440fx-uefi")}, QStringLiteral("pc-q35-bios"), 2, 4096, 40, false, QStringLiteral("virtio")},
        {QStringLiteral("linux"), QStringLiteral("debian-12-x86_64"), QStringLiteral("Debian 12 (64-bit)"), QStringLiteral("x86_64"), {QStringLiteral("iso/debian-12-amd64-netinst.iso"), QStringLiteral("iso/debian-12.0.0-amd64-netinst.iso")}, {QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-q35-bios"), QStringLiteral("pc-i440fx-uefi"), QStringLiteral("pc-i440fx-bios")}, QStringLiteral("pc-q35-uefi"), 2, 3072, 32, false, QStringLiteral("virtio")},
        {QStringLiteral("linux"), QStringLiteral("debian-11-x86_64"), QStringLiteral("Debian 11 (64-bit)"), QStringLiteral("x86_64"), {QStringLiteral("iso/debian-11-amd64-netinst.iso"), QStringLiteral("iso/debian-11.0.0-amd64-netinst.iso")}, {QStringLiteral("pc-q35-bios"), QStringLiteral("pc-i440fx-bios"), QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-i440fx-uefi")}, QStringLiteral("pc-q35-bios"), 2, 3072, 32, false, QStringLiteral("virtio")},
        {QStringLiteral("linux"), QStringLiteral("centos-7-x86_64"), QStringLiteral("CentOS 7 (64-bit)"), QStringLiteral("x86_64"), {QStringLiteral("iso/CentOS-7-x86_64-Minimal-2009.iso")}, {QStringLiteral("pc-i440fx-bios"), QStringLiteral("pc-q35-bios"), QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-i440fx-uefi")}, QStringLiteral("pc-i440fx-bios"), 2, 2048, 32, false, QStringLiteral("virtio")},
        {QStringLiteral("linux"), QStringLiteral("rocky-9-x86_64"), QStringLiteral("Rocky Linux 9 (64-bit)"), QStringLiteral("x86_64"), {QStringLiteral("iso/Rocky-9-x86_64-minimal.iso")}, {QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-q35-bios"), QStringLiteral("pc-i440fx-uefi"), QStringLiteral("pc-i440fx-bios")}, QStringLiteral("pc-q35-uefi"), 2, 4096, 40, false, QStringLiteral("virtio")},
        {QStringLiteral("linux"), QStringLiteral("almalinux-9-x86_64"), QStringLiteral("AlmaLinux 9 (64-bit)"), QStringLiteral("x86_64"), {QStringLiteral("iso/AlmaLinux-9-x86_64-minimal.iso")}, {QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-q35-bios"), QStringLiteral("pc-i440fx-uefi"), QStringLiteral("pc-i440fx-bios")}, QStringLiteral("pc-q35-uefi"), 2, 4096, 40, false, QStringLiteral("virtio")},
        {QStringLiteral("linux"), QStringLiteral("fedora-40-x86_64"), QStringLiteral("Fedora 40 (64-bit)"), QStringLiteral("x86_64"), {QStringLiteral("iso/Fedora-Workstation-Live-x86_64-40.iso"), QStringLiteral("iso/Fedora-Server-dvd-x86_64-40.iso")}, {QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-q35-bios"), QStringLiteral("pc-i440fx-uefi"), QStringLiteral("pc-i440fx-bios")}, QStringLiteral("pc-q35-uefi"), 4, 4096, 48, false, QStringLiteral("virtio")},
        {QStringLiteral("linux"), QStringLiteral("archlinux-x86_64"), QStringLiteral("Arch Linux (64-bit)"), QStringLiteral("x86_64"), {QStringLiteral("iso/archlinux-x86_64.iso")}, {QStringLiteral("pc-q35-bios"), QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-i440fx-bios"), QStringLiteral("pc-i440fx-uefi")}, QStringLiteral("pc-q35-bios"), 2, 2048, 32, false, QStringLiteral("virtio")},
        {QStringLiteral("linux"), QStringLiteral("opensuse-leap-15.6-x86_64"), QStringLiteral("openSUSE Leap 15.6 (64-bit)"), QStringLiteral("x86_64"), {QStringLiteral("iso/openSUSE-Leap-15.6-DVD-x86_64.iso")}, {QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-q35-bios"), QStringLiteral("pc-i440fx-uefi"), QStringLiteral("pc-i440fx-bios")}, QStringLiteral("pc-q35-uefi"), 2, 4096, 40, false, QStringLiteral("virtio")},

        {QStringLiteral("windows"), QStringLiteral("windows-11-x86_64"), QStringLiteral("Windows 11 (64-bit)"), QStringLiteral("x86_64"), {}, {QStringLiteral("pc-q35-uefi")}, QStringLiteral("pc-q35-uefi"), 4, 8192, 64, false, QStringLiteral("virtio")},
        {QStringLiteral("windows"), QStringLiteral("windows-10-x86_64"), QStringLiteral("Windows 10 (64-bit)"), QStringLiteral("x86_64"), {}, {QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-q35-bios"), QStringLiteral("pc-i440fx-uefi"), QStringLiteral("pc-i440fx-bios")}, QStringLiteral("pc-q35-uefi"), 4, 4096, 48, false, QStringLiteral("virtio")},
        {QStringLiteral("windows"), QStringLiteral("windows-8.1-x86_64"), QStringLiteral("Windows 8.1 (64-bit)"), QStringLiteral("x86_64"), {}, {QStringLiteral("pc-q35-bios"), QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-i440fx-bios"), QStringLiteral("pc-i440fx-uefi")}, QStringLiteral("pc-q35-bios"), 2, 4096, 40, false, QStringLiteral("ide")},
        {QStringLiteral("windows"), QStringLiteral("windows-7-x86_64"), QStringLiteral("Windows 7 (64-bit)"), QStringLiteral("x86_64"), {}, {QStringLiteral("pc-i440fx-bios"), QStringLiteral("pc-q35-bios"), QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-i440fx-uefi")}, QStringLiteral("pc-i440fx-bios"), 2, 3072, 40, false, QStringLiteral("ide")},
        {QStringLiteral("windows"), QStringLiteral("windows-server-2022-x86_64"), QStringLiteral("Windows Server 2022 (64-bit)"), QStringLiteral("x86_64"), {}, {QStringLiteral("pc-q35-uefi")}, QStringLiteral("pc-q35-uefi"), 4, 8192, 80, false, QStringLiteral("virtio")},
        {QStringLiteral("windows"), QStringLiteral("windows-server-2019-x86_64"), QStringLiteral("Windows Server 2019 (64-bit)"), QStringLiteral("x86_64"), {}, {QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-q35-bios"), QStringLiteral("pc-i440fx-bios"), QStringLiteral("pc-i440fx-uefi")}, QStringLiteral("pc-q35-uefi"), 4, 6144, 64, false, QStringLiteral("virtio")},
        {QStringLiteral("windows"), QStringLiteral("windows-server-2016-x86_64"), QStringLiteral("Windows Server 2016 (64-bit)"), QStringLiteral("x86_64"), {}, {QStringLiteral("pc-q35-bios"), QStringLiteral("pc-q35-uefi"), QStringLiteral("pc-i440fx-bios"), QStringLiteral("pc-i440fx-uefi")}, QStringLiteral("pc-q35-bios"), 4, 4096, 64, false, QStringLiteral("ide")}
    };
}

QString normalizeHostForwardText(const QString &text)
{
    QString normalized = text;
    normalized.replace(QChar(0xFF1A), QLatin1Char(':'));
    normalized.replace(QChar(0x3000), QLatin1Char(' '));
    normalized.replace(QChar(0x00A0), QLatin1Char(' '));
    normalized.replace(QRegularExpression(QStringLiteral(R"([,，;；、]+)")), QStringLiteral(" "));
    normalized.replace(QRegularExpression(QStringLiteral(R"(\s*:\s*)")), QStringLiteral(":"));
    return normalized.simplified();
}

QString hostForwardPlaceholderText()
{
    return uiText(QStringLiteral("如：80 443 或 8080:80 auto:443"),
                  QStringLiteral("e.g. 80 443 or 8080:80 auto:443"));
}

bool isRandomHostForwardKeyword(const QString &text)
{
    const QString lowered = text.trimmed().toLower();
    return text.trimmed() == QStringLiteral("随机") || lowered == QStringLiteral("auto") || lowered == QStringLiteral("random")
           || lowered == QStringLiteral("rand") || lowered == QStringLiteral("*");
}

bool parseTcpPort(const QString &text, int *port)
{
    bool ok = false;
    const int value = text.trimmed().toInt(&ok);
    if (!ok || value < 1 || value > 65535) {
        return false;
    }
    if (port) {
        *port = value;
    }
    return true;
}

bool boolConfigEnabled(const QString &text, bool fallback = false)
{
    const QString lowered = text.trimmed().toLower();
    if (lowered == QStringLiteral("1") || lowered == QStringLiteral("true") || lowered == QStringLiteral("yes")
        || lowered == QStringLiteral("on")) {
        return true;
    }
    if (lowered == QStringLiteral("0") || lowered == QStringLiteral("false") || lowered == QStringLiteral("no")
        || lowered == QStringLiteral("off")) {
        return false;
    }
    return fallback;
}

QSet<int> extractConfiguredHostForwardPorts(const QString &text)
{
    QSet<int> ports;
    const QString prepared = normalizeHostForwardText(text);
    if (prepared.isEmpty()) {
        return ports;
    }

    const QStringList mappings = prepared.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (const QString &mapping : mappings) {
        if (mapping.count(QLatin1Char(':')) != 1) {
            continue;
        }
        const QString hostPart = mapping.section(QLatin1Char(':'), 0, 0).trimmed();
        const QString guestPart = mapping.section(QLatin1Char(':'), 1, 1).trimmed();
        int hostPort = 0;
        if (isRandomHostForwardKeyword(hostPart) || !parseTcpPort(hostPart, &hostPort) || !parseTcpPort(guestPart, nullptr)) {
            continue;
        }
        ports.insert(hostPort);
    }
    return ports;
}

bool normalizeAndValidateHostForwardText(const QString &text,
                                         QString *normalized,
                                         QString *errorMessage = nullptr,
                                         QSet<int> reservedHostPorts = {})
{
    const QString prepared = normalizeHostForwardText(text);
    if (prepared.isEmpty()) {
        if (normalized) {
            normalized->clear();
        }
        return true;
    }

    QStringList canonicalMappings;
    const QStringList mappings = prepared.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (const QString &mapping : mappings) {
        if (!mapping.contains(QLatin1Char(':'))) {
            int guestPort = 0;
            if (!parseTcpPort(mapping, &guestPort)) {
                if (errorMessage) {
                    *errorMessage = uiText(
                        QStringLiteral("额外端口转发支持直接写客户机端口（默认 auto），例如 80 443；也支持 8080:80 或 auto:443。"),
                        QStringLiteral("Extra port forwarding supports guest ports directly (default auto), such as 80 443; it also supports 8080:80 or auto:443."));
                }
                return false;
            }
            canonicalMappings.push_back(QStringLiteral("auto:%1").arg(guestPort));
            continue;
        }

        if (mapping.count(QLatin1Char(':')) != 1) {
            if (errorMessage) {
                *errorMessage = uiText(
                    QStringLiteral("额外端口转发支持直接写客户机端口（默认 auto），例如 80 443；也支持 8080:80 或 auto:443。"),
                    QStringLiteral("Extra port forwarding supports guest ports directly (default auto), such as 80 443; it also supports 8080:80 or auto:443."));
            }
            return false;
        }

        const QString hostPart = mapping.section(QLatin1Char(':'), 0, 0).trimmed();
        const QString guestPart = mapping.section(QLatin1Char(':'), 1, 1).trimmed();
        int guestPort = 0;
        if (!parseTcpPort(guestPart, &guestPort)) {
            if (errorMessage) {
                *errorMessage = uiText(QStringLiteral("客户机端口必须在 1 到 65535 之间。"),
                                       QStringLiteral("Guest ports must be between 1 and 65535."));
            }
            return false;
        }

        if (isRandomHostForwardKeyword(hostPart)) {
            canonicalMappings.push_back(QStringLiteral("auto:%1").arg(guestPort));
            continue;
        }

        int hostPort = 0;
        if (!parseTcpPort(hostPart, &hostPort)) {
            if (errorMessage) {
                *errorMessage = uiText(
                    QStringLiteral("主机端口必须在 1 到 65535 之间；也可以省略主机端口，直接写 80，或写 auto:80。"),
                    QStringLiteral("Host ports must be between 1 and 65535; you can also omit the host port and write 80 directly, or use auto:80."));
            }
            return false;
        }
        if (reservedHostPorts.contains(hostPort)) {
            if (errorMessage) {
                *errorMessage = uiText(
                                    QStringLiteral("主机端口 %1 已被当前配置或其他实例占用，请改用其他端口，或使用 auto:%2。"),
                                    QStringLiteral("Host port %1 is already used by the current configuration or another instance. Please choose another port or use auto:%2."))
                                    .arg(hostPort)
                                    .arg(guestPort);
            }
            return false;
        }
        reservedHostPorts.insert(hostPort);
        canonicalMappings.push_back(QStringLiteral("%1:%2").arg(hostPort).arg(guestPort));
    }

    if (normalized) {
        *normalized = canonicalMappings.join(QLatin1Char(' '));
    }
    return true;
}

void showHostForwardValidationError(QWidget *parent, const QString &message)
{
    QMessageBox::warning(parent,
                         uiText(QStringLiteral("端口映射格式错误"), QStringLiteral("Invalid port mapping")),
                         message.isEmpty()
                             ? uiText(
                                   QStringLiteral("额外端口转发支持直接写客户机端口（默认 auto），例如 80 443；也支持 8080:80 8443:443 或 auto:80。"),
                                   QStringLiteral("Extra port forwarding supports guest ports directly (default auto), such as 80 443; it also supports 8080:80 8443:443 or auto:80."))
                             : message);
}

QList<int> discoverAndroidGuestListeningPorts(int adbHostPort, int excludeGuestPort, QString *errorMessage = nullptr)
{
    QList<int> ports;
    if (adbHostPort <= 0) {
        if (errorMessage) {
            *errorMessage = uiText(QStringLiteral("ADB 主机端口无效。"), QStringLiteral("Invalid ADB host port."));
        }
        return ports;
    }

    const QString adbBin =
        !QStandardPaths::findExecutable(QStringLiteral("adb")).isEmpty()
            ? QStandardPaths::findExecutable(QStringLiteral("adb"))
            : QStandardPaths::findExecutable(QStringLiteral("adb.exe"));
    if (adbBin.isEmpty()) {
        if (errorMessage) {
            *errorMessage = uiText(QStringLiteral("宿主机未安装 adb。"), QStringLiteral("ADB is not installed on the host."));
        }
        return ports;
    }

    const QString target = QStringLiteral("127.0.0.1:%1").arg(adbHostPort);
    auto runAdb = [&adbBin](const QStringList &args, QByteArray *stdOut, QByteArray *stdErr, int timeoutMs) -> bool {
        QProcess process;
        process.setProgram(adbBin);
        process.setArguments(args);
        process.start();
        if (!process.waitForStarted(2000)) {
            if (stdErr) {
                *stdErr = process.errorString().toUtf8();
            }
            return false;
        }
        if (!process.waitForFinished(timeoutMs)) {
            process.kill();
            process.waitForFinished(1000);
            if (stdErr) {
                *stdErr = uiText(QStringLiteral("执行 adb 超时。"),
                                 QStringLiteral("ADB command timed out.")).toUtf8();
            }
            return false;
        }
        if (stdOut) {
            *stdOut = process.readAllStandardOutput();
        }
        if (stdErr) {
            *stdErr = process.readAllStandardError();
        }
        return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    };

    QByteArray out;
    QByteArray err;
    runAdb({QStringLiteral("connect"), target}, &out, &err, 4000);
    out.clear();
    err.clear();

    if (!runAdb({QStringLiteral("-s"), target, QStringLiteral("shell"), QStringLiteral("cat"),
                 QStringLiteral("/proc/net/tcp"), QStringLiteral("/proc/net/tcp6")},
                &out,
                &err,
                5000)) {
        if (errorMessage) {
            const QString errText = decodeUtf8Text(err).trimmed();
            *errorMessage = errText.isEmpty()
                                ? uiText(QStringLiteral("无法通过 adb 读取客户机端口信息。"),
                                         QStringLiteral("Unable to read guest port information through ADB."))
                                : errText;
        }
        return ports;
    }

    QSet<int> uniquePorts;
    const QString text = decodeUtf8Text(out);
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (QString line : lines) {
        line = line.simplified();
        if (line.isEmpty() || line.startsWith(QStringLiteral("sl"))) {
            continue;
        }
        const QStringList fields = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (fields.size() < 4) {
            continue;
        }
        const QString localAddress = fields.at(1);
        const QString state = fields.at(3).trimmed().toUpper();
        if (state != QStringLiteral("0A") || !localAddress.contains(QLatin1Char(':'))) {
            continue;
        }
        bool ok = false;
        const int port = localAddress.section(QLatin1Char(':'), 1, 1).toInt(&ok, 16);
        if (!ok || port <= 0 || port == excludeGuestPort) {
            continue;
        }
        uniquePorts.insert(port);
    }

    ports = uniquePorts.values();
    std::sort(ports.begin(), ports.end());
    if (ports.isEmpty() && errorMessage) {
        *errorMessage = uiText(QStringLiteral("未发现可转发的 TCP 监听端口。"),
                               QStringLiteral("No forwardable TCP listening ports were found."));
    }
    return ports;
}

QList<int> extractGuestPortsForRandomization(const QString &text)
{
    const QString prepared = normalizeHostForwardText(text);
    QList<int> ports;
    QSet<int> seen;

    const QStringList parts = prepared.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        QString guestPart;
        if (part.contains(QLatin1Char(':'))) {
            if (part.count(QLatin1Char(':')) != 1) {
                continue;
            }
            guestPart = part.section(QLatin1Char(':'), 1, 1).trimmed();
        } else {
            guestPart = part.trimmed();
        }

        int guestPort = 0;
        if (!parseTcpPort(guestPart, &guestPort) || seen.contains(guestPort)) {
            continue;
        }
        seen.insert(guestPort);
        ports.push_back(guestPort);
    }
    return ports;
}

QString buildAutoHostForwardText(const QList<int> &ports)
{
    QStringList mappings;
    for (const int port : ports) {
        if (port > 0) {
            mappings.push_back(QStringLiteral("auto:%1").arg(port));
        }
    }
    return mappings.join(QLatin1Char(' '));
}

void installHostForwardRandomizeButton(QPushButton *button,
                                       QLineEdit *edit,
                                       QWidget *messageParent,
                                       std::function<QList<int>(QString *)> detectGuestPorts = {})
{
    if (!button || !edit || !messageParent) {
        return;
    }
    QObject::connect(button, &QPushButton::clicked, messageParent, [edit, detectGuestPorts]() {
        QList<int> guestPorts = extractGuestPortsForRandomization(edit->text());
        if (guestPorts.isEmpty() && detectGuestPorts) {
            QString detectMessage;
            guestPorts = detectGuestPorts(&detectMessage);
        }
        if (guestPorts.isEmpty()) {
            guestPorts = {80, 443};
        }
        QString randomizedText = buildAutoHostForwardText(guestPorts);
        if (randomizedText.isEmpty()) {
            randomizedText = QStringLiteral("auto:80 auto:443");
        }
        edit->setText(randomizedText);
        edit->setFocus();
        edit->selectAll();
    });
    button->setToolTip(
        uiText(QStringLiteral("一键随机：优先沿用当前端口；如果没有可用端口，就自动探测；再不行就直接生成 auto:80 auto:443。"),
               QStringLiteral("Auto-randomize: reuse current ports first; if none are usable, detect ports automatically; otherwise generate auto:80 auto:443.")));
}

GuestVersionDefinition guestVersionDefinitionForVariant(const QString &variant)
{
    for (const auto &definition : guestVersionDefinitions()) {
        if (definition.variant == variant) {
            return definition;
        }
    }
    for (const auto &definition : guestVersionDefinitions()) {
        if (definition.family == variant) {
            return definition;
        }
    }
    return {};
}

VirtualHardwareDefinition virtualHardwareDefinitionForId(const QString &id)
{
    for (const auto &definition : virtualHardwareDefinitions()) {
        if (definition.id == id) {
            return definition;
        }
    }
    return {};
}

bool isHardwareProfileAvailable(const VirtualHardwareDefinition &definition, QString *reason = nullptr)
{
    const HostFeatureSnapshot host = detectHostFeatures();
    QString why;
    if (!definition.implemented) {
        why = definition.note.isEmpty()
                  ? uiText(QStringLiteral("当前版本尚未接通该虚拟硬件。"),
                           QStringLiteral("This virtual hardware is not wired up in the current version yet."))
                  : definition.note;
    } else if (definition.arch != QStringLiteral("x86_64")) {
        why = uiText(QStringLiteral("当前项目仅接通 x86_64 启动链。"),
                     QStringLiteral("The current project only supports the x86_64 boot chain."));
    } else if (!host.hasQemuX86_64) {
        why = uiText(QStringLiteral("未检测到 qemu-system-x86_64。"),
                     QStringLiteral("qemu-system-x86_64 was not detected."));
    } else if (definition.firmware == QStringLiteral("uefi")
               && (host.ovmfCodePath.isEmpty() || host.ovmfVarsPath.isEmpty())) {
        why = uiText(QStringLiteral("宿主机缺少 OVMF UEFI 固件。"),
                     QStringLiteral("The host is missing OVMF UEFI firmware."));
    }

    if (reason) {
        *reason = why;
    }
    return why.isEmpty();
}

QStringList availableHardwareProfilesForVariant(const QString &variant, QString *reason = nullptr)
{
    const GuestVersionDefinition definition = guestVersionDefinitionForVariant(variant);
    QStringList enabledProfiles;
    QStringList reasons;
    for (const QString &profileId : definition.supportedHardwareProfiles) {
        QString hardwareReason;
        if (isHardwareProfileAvailable(virtualHardwareDefinitionForId(profileId), &hardwareReason)) {
            enabledProfiles.push_back(profileId);
        } else if (!hardwareReason.isEmpty()) {
            reasons.push_back(hardwareReason);
        }
    }
    if (reason && enabledProfiles.isEmpty()) {
        *reason = reasons.isEmpty() ? uiText(QStringLiteral("当前宿主机没有可用的虚拟硬件。"),
                                             QStringLiteral("No virtual hardware profile is available on the current host."))
                                    : reasons.first();
    }
    return enabledProfiles;
}

QString preferredHardwareProfileForVariant(const QString &variant)
{
    const GuestVersionDefinition definition = guestVersionDefinitionForVariant(variant);
    const QStringList available = availableHardwareProfilesForVariant(variant);
    if (!definition.preferredHardwareProfile.isEmpty() && available.contains(definition.preferredHardwareProfile)) {
        return definition.preferredHardwareProfile;
    }
    return available.isEmpty() ? definition.preferredHardwareProfile : available.first();
}

QString detectSuggestedIsoPath(const QString &repoRoot, const GuestVersionDefinition &definition)
{
    for (const QString &candidate : definition.isoHints) {
        const QString absolute = QDir(repoRoot).absoluteFilePath(candidate);
        if (QFileInfo::exists(absolute)) {
            return QDir::cleanPath(candidate);
        }
    }
    return {};
}

QString guestVariantLabel(const QString &variant)
{
    const GuestVersionDefinition definition = guestVersionDefinitionForVariant(variant);
    return definition.label.isEmpty() ? variant : definition.label;
}

QString virtualHardwareLabel(const QString &profileId)
{
    const VirtualHardwareDefinition definition = virtualHardwareDefinitionForId(profileId);
    return definition.label.isEmpty() ? profileId : definition.label;
}

QString guestIsoRecommendationHtml(const QString &repoRoot, const QString &variant)
{
    const GuestVersionDefinition definition = guestVersionDefinitionForVariant(variant);
    if (definition.isoHints.isEmpty()) {
        return uiText(
            QStringLiteral("<div style='font-weight:700;color:#f8fafc;'>推荐镜像文件名</div>"
                           "<div style='color:#cbd5e1;margin-top:6px;'>当前模板没有固定文件名，请手动放入对应安装镜像。</div>"),
            QStringLiteral("<div style='font-weight:700;color:#f8fafc;'>Recommended image filenames</div>"
                           "<div style='color:#cbd5e1;margin-top:6px;'>This template has no fixed filename. Please place the matching installation image manually.</div>"));
    }

    QString html = uiText(QStringLiteral("<div style='font-weight:700;color:#f8fafc;'>推荐镜像文件名</div>"
                                         "<ul style='margin:8px 0 0 18px;padding:0;color:#cbd5e1;'>"),
                          QStringLiteral("<div style='font-weight:700;color:#f8fafc;'>Recommended image filenames</div>"
                                         "<ul style='margin:8px 0 0 18px;padding:0;color:#cbd5e1;'>"));
    for (const QString &candidate : definition.isoHints) {
        const bool exists = QFileInfo::exists(QDir(repoRoot).absoluteFilePath(candidate));
        html += QStringLiteral("<li><code style='color:#bfdbfe;'>%1</code> <span style='color:%2;'>%3</span></li>")
                    .arg(candidate.toHtmlEscaped(),
                         exists ? QStringLiteral("#22c55e") : QStringLiteral("#cbd5e1"),
                         exists ? uiText(QStringLiteral("已检测到"), QStringLiteral("Detected"))
                                : uiText(QStringLiteral("未检测到"), QStringLiteral("Not detected")));
    }
    html += QStringLiteral("</ul>");
    return html;
}

QString guestHardwareCompatibilityHtml(const QString &variant, const QString &selectedProfile = QString())
{
    const GuestVersionDefinition guestDefinition = guestVersionDefinitionForVariant(variant);
    const QString preferredProfile = preferredHardwareProfileForVariant(variant);
    QString html = uiText(QStringLiteral("<div style='font-weight:700;color:#f8fafc;'>虚拟硬件兼容说明</div>"),
                          QStringLiteral("<div style='font-weight:700;color:#f8fafc;'>Virtual hardware compatibility</div>"));

    if (!preferredProfile.isEmpty()) {
        html += uiText(QStringLiteral("<div style='margin-top:6px;color:#cbd5e1;'>推荐组合：<span style='color:#bfdbfe;'>%1</span></div>"),
                       QStringLiteral("<div style='margin-top:6px;color:#cbd5e1;'>Recommended profile: <span style='color:#bfdbfe;'>%1</span></div>"))
                    .arg(virtualHardwareLabel(preferredProfile).toHtmlEscaped());
    }

    if (!selectedProfile.trimmed().isEmpty()) {
        const bool supported = guestDefinition.supportedHardwareProfiles.contains(selectedProfile);
        QString reason;
        const bool available = supported ? isHardwareProfileAvailable(virtualHardwareDefinitionForId(selectedProfile), &reason)
                                         : false;
        if (!supported && reason.isEmpty()) {
            reason = uiText(QStringLiteral("该客户机版本不支持此虚拟硬件"), QStringLiteral("This guest version does not support the selected virtual hardware"));
        }
        html += uiText(QStringLiteral("<div style='margin-top:6px;color:%1;'>当前选择：%2%3</div>"),
                       QStringLiteral("<div style='margin-top:6px;color:%1;'>Current selection: %2%3</div>"))
                    .arg(available ? QStringLiteral("#22c55e") : QStringLiteral("#fbbf24"),
                         virtualHardwareLabel(selectedProfile).toHtmlEscaped(),
                         available ? QString()
                                   : uiText(QStringLiteral("（%1）"), QStringLiteral(" (%1)")).arg(reason.toHtmlEscaped()));
    }

    QStringList blockedItems;
    for (const auto &definition : virtualHardwareDefinitions()) {
        QString reason;
        if (!guestDefinition.supportedHardwareProfiles.contains(definition.id)) {
            reason = uiText(QStringLiteral("该客户机版本不支持此虚拟硬件"),
                            QStringLiteral("This guest version does not support this virtual hardware"));
        } else if (isHardwareProfileAvailable(definition, &reason)) {
            continue;
        }
        blockedItems.push_back(QStringLiteral("<li><span style='color:#e5e7eb;'>%1</span>：<span style='color:#cbd5e1;'>%2</span></li>")
                                   .arg(definition.label.toHtmlEscaped(), reason.toHtmlEscaped()));
    }

    if (blockedItems.isEmpty()) {
        html += uiText(QStringLiteral("<div style='margin-top:8px;color:#22c55e;'>当前宿主机下，此版本支持的虚拟硬件都可用。</div>"),
                       QStringLiteral("<div style='margin-top:8px;color:#22c55e;'>All virtual hardware profiles supported by this guest are available on the current host.</div>"));
    } else {
        html += uiText(QStringLiteral("<div style='margin-top:8px;color:#f8fafc;'>当前不可用项：</div>"
                                      "<ul style='margin:6px 0 0 18px;padding:0;'>%1</ul>"),
                       QStringLiteral("<div style='margin-top:8px;color:#f8fafc;'>Unavailable on this host:</div>"
                                      "<ul style='margin:6px 0 0 18px;padding:0;'>%1</ul>"))
                    .arg(blockedItems.join(QString()));
    }
    return html;
}

QString guestSelectionHelpHtml(const QString &repoRoot, const QString &variant, const QString &selectedProfile = QString())
{
    const GuestVersionDefinition definition = guestVersionDefinitionForVariant(variant);
    QString html = QStringLiteral("<div style='font-size:15px;font-weight:700;color:#f8fafc;'>%1</div>")
                       .arg(definition.label.isEmpty() ? variant.toHtmlEscaped() : definition.label.toHtmlEscaped());
    html += QStringLiteral("<div style='margin-top:10px;'>%1</div>").arg(guestIsoRecommendationHtml(repoRoot, variant));
    html += QStringLiteral("<div style='margin-top:12px;'>%1</div>").arg(guestHardwareCompatibilityHtml(variant, selectedProfile));
    if (definition.family == QStringLiteral("windows")) {
        html += uiText(
            QStringLiteral("<div style='margin-top:10px;color:#cbd5e1;'>Windows 安装时会自动尝试挂载 <code style='color:#bfdbfe;'>iso/virtio-win*.iso</code> 驱动盘。</div>"),
            QStringLiteral("<div style='margin-top:10px;color:#cbd5e1;'>Windows installation will automatically try to mount the <code style='color:#bfdbfe;'>iso/virtio-win*.iso</code> driver disk.</div>"));
    }
    return html;
}

void setComboItemEnabled(QComboBox *combo, int index, bool enabled, const QString &reason = QString())
{
    if (!combo) {
        return;
    }
    auto *model = qobject_cast<QStandardItemModel *>(combo->model());
    if (!model) {
        return;
    }
    auto *item = model->item(index);
    if (!item) {
        return;
    }

    const QString baseLabel = item->data(ComboBaseLabelRole).toString().isEmpty()
                                  ? item->text()
                                  : item->data(ComboBaseLabelRole).toString();
    item->setText(enabled ? baseLabel
                          : uiText(QStringLiteral("%1 〔不可用〕"), QStringLiteral("%1 [Unavailable]")).arg(baseLabel));
    item->setFlags(enabled ? (item->flags() | Qt::ItemIsEnabled) : (item->flags() & ~Qt::ItemIsEnabled));
    item->setForeground(QColor(enabled ? QStringLiteral("#f8fafc") : QStringLiteral("#dbeafe")));
    item->setData(reason, Qt::ToolTipRole);
}

QString firstEnabledComboData(QComboBox *combo)
{
    if (!combo) {
        return {};
    }
    auto *model = qobject_cast<QStandardItemModel *>(combo->model());
    if (!model) {
        return combo->currentData().toString();
    }
    for (int i = 0; i < combo->count(); ++i) {
        auto *item = model->item(i);
        if (item && (item->flags() & Qt::ItemIsEnabled)) {
            return combo->itemData(i).toString();
        }
    }
    return {};
}

QString timestamp()
{
    return QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
}

QString humanReadableSize(qint64 size)
{
    static const QStringList units = {QStringLiteral("B"), QStringLiteral("KB"), QStringLiteral("MB"), QStringLiteral("GB"), QStringLiteral("TB")};
    double value = static_cast<double>(size);
    int idx = 0;
    while (value >= 1024.0 && idx < units.size() - 1) {
        value /= 1024.0;
        ++idx;
    }
    return QStringLiteral("%1 %2").arg(QString::number(value, 'f', idx == 0 ? 0 : 2), units.at(idx));
}

QString humanReadableRate(qint64 bytesPerSecond)
{
    return QStringLiteral("%1/s").arg(humanReadableSize(qMax<qint64>(0, bytesPerSecond)));
}

QString processStateDisplayText(const QString &state)
{
    const QString trimmed = state.trimmed();
    if (trimmed.isEmpty()) {
        return QStringLiteral("-");
    }

    const QChar code = trimmed.at(0).toUpper();
    switch (code.unicode()) {
    case 'R':
        return uiText(QStringLiteral("运行中 (%1)"), QStringLiteral("Running (%1)")).arg(trimmed);
    case 'S':
        return uiText(QStringLiteral("休眠 (%1)"), QStringLiteral("Sleeping (%1)")).arg(trimmed);
    case 'D':
        return uiText(QStringLiteral("不可中断 (%1)"), QStringLiteral("Uninterruptible (%1)")).arg(trimmed);
    case 'T':
        return uiText(QStringLiteral("已挂起 (%1)"), QStringLiteral("Suspended (%1)")).arg(trimmed);
    case 'Z':
        return uiText(QStringLiteral("僵尸 (%1)"), QStringLiteral("Zombie (%1)")).arg(trimmed);
    case 'I':
        return uiText(QStringLiteral("空闲 (%1)"), QStringLiteral("Idle (%1)")).arg(trimmed);
    default:
        return trimmed;
    }
}

QString guestMetricsStatusText(const QString &status, const QString &source)
{
    if (status == QStringLiteral("ok")) {
        return source == QStringLiteral("adb")
                   ? uiText(QStringLiteral("客户机实时指标：ADB"), QStringLiteral("Guest live metrics: ADB"))
                   : (source == QStringLiteral("guest-agent")
                          ? uiText(QStringLiteral("客户机实时指标：Guest Agent"), QStringLiteral("Guest live metrics: Guest Agent"))
                          : uiText(QStringLiteral("客户机实时指标：已更新"), QStringLiteral("Guest live metrics: updated")));
    }
    if (status == QStringLiteral("cached")) {
        return uiText(QStringLiteral("客户机指标：使用最近一次采样"), QStringLiteral("Guest metrics: using the latest cached sample"));
    }
    if (status == QStringLiteral("suspended")) {
        return uiText(QStringLiteral("实例已挂起，客户机指标暂停刷新"), QStringLiteral("Instance suspended; guest metrics refresh paused"));
    }
    if (status == QStringLiteral("adb_unavailable")) {
        return uiText(QStringLiteral("等待 ADB 连接后显示客户机网速/内存/进程"),
                      QStringLiteral("Waiting for ADB to show guest network / memory / process metrics"));
    }
    if (status == QStringLiteral("adb_disabled")) {
        return uiText(QStringLiteral("未启用 ADB 转发，无法读取客户机指标"),
                      QStringLiteral("ADB forwarding is disabled, so guest metrics are unavailable"));
    }
    if (status == QStringLiteral("adb_missing")) {
        return uiText(QStringLiteral("主机未安装 ADB，无法读取客户机指标"),
                      QStringLiteral("ADB is not installed on the host, so guest metrics are unavailable"));
    }
    if (status == QStringLiteral("guest_agent_unavailable")) {
        return uiText(QStringLiteral("等待 Guest Agent 就绪后显示客户机网速/内存/进程（Linux / Windows 需在客户机内安装并启动 qemu-guest-agent）"),
                      QStringLiteral("Waiting for Guest Agent to show guest network / memory / process metrics (install and start qemu-guest-agent inside Linux / Windows guests)."));
    }
    if (status == QStringLiteral("guest_agent_disabled")) {
        return uiText(QStringLiteral("当前未启用 Guest Agent，无法读取客户机指标"),
                      QStringLiteral("Guest Agent is disabled, so guest metrics are unavailable"));
    }
    if (status == QStringLiteral("python_missing")) {
        return uiText(QStringLiteral("主机缺少 Python，无法读取 Guest Agent 指标"),
                      QStringLiteral("Python is missing on the host, so Guest Agent metrics are unavailable"));
    }
    if (status == QStringLiteral("not_supported")) {
        return uiText(QStringLiteral("当前系统类型暂不支持客户机内部指标"),
                      QStringLiteral("This guest type does not currently support in-guest metrics"));
    }
    if (status == QStringLiteral("not_running")) {
        return uiText(QStringLiteral("启动后会自动显示客户机指标"), QStringLiteral("Guest metrics will appear automatically after startup"));
    }
    return uiText(QStringLiteral("运行中时会自动尝试显示客户机指标"),
                  QStringLiteral("Guest metrics will be attempted automatically while running"));
}

QList<BackupInfo> parseBackupList(const QString &output)
{
    QList<BackupInfo> backups;
    for (const QString &line : output.split('\n', Qt::SkipEmptyParts)) {
        const auto parts = line.split('\t');
        if (parts.isEmpty() || parts.at(0).trimmed().isEmpty()) {
            continue;
        }

        BackupInfo info;
        info.name = parts.value(0).trimmed();
        info.createdAt = parts.value(1).trimmed();
        info.sizeBytes = parts.value(2).trimmed().toLongLong();
        info.path = parts.value(3).trimmed();
        backups.push_back(info);
    }
    return backups;
}

QString backupDisplayText(const BackupInfo &info)
{
    const QString createdAt = info.createdAt.isEmpty() ? QStringLiteral("-") : info.createdAt;
    const QString sizeText = info.sizeBytes > 0 ? humanReadableSize(info.sizeBytes) : QStringLiteral("0 B");
    return QStringLiteral("%1 | %2 | %3").arg(info.name, createdAt, sizeText);
}

QString statusDisplayText(const QString &status)
{
    if (status == QStringLiteral("running")) {
        return uiText(QStringLiteral("运行中"), QStringLiteral("Running"));
    }
    if (status == QStringLiteral("suspended")) {
        return uiText(QStringLiteral("已挂起"), QStringLiteral("Suspended"));
    }
    if (status == QStringLiteral("stopped")) {
        return uiText(QStringLiteral("已停止"), QStringLiteral("Stopped"));
    }
    if (status == QStringLiteral("uninstalled")) {
        return uiText(QStringLiteral("未安装"), QStringLiteral("Uninstalled"));
    }
    return status;
}

QColor statusColor(const QString &status)
{
    if (status == QStringLiteral("running")) {
        return QColor(QStringLiteral("#2ecc71"));
    }
    if (status == QStringLiteral("suspended")) {
        return QColor(QStringLiteral("#3498db"));
    }
    if (status == QStringLiteral("stopped")) {
        return QColor(QStringLiteral("#c7d0d9"));
    }
    if (status == QStringLiteral("uninstalled")) {
        return QColor(QStringLiteral("#f39c12"));
    }
    return QColor(QStringLiteral("#d7dce2"));
}

QString statusBadgeStyle(const QString &status)
{
    const QColor color = statusColor(status);
    return QStringLiteral(
               "background:%1;border:1px solid %2;color:#ffffff;border-radius:999px;padding:4px 10px;font-weight:700;")
        .arg(color.darker(220).name(), color.name());
}

QList<StreamQualityProfile> streamQualityProfiles()
{
    return {
        {"smooth", uiUsesEnglish() ? "Smooth" : "流畅", 4, 8},
        {"balanced", uiUsesEnglish() ? "Balanced" : "均衡", 6, 5},
        {"hd", uiUsesEnglish() ? "HD" : "高清", 8, 2},
        {"best", uiUsesEnglish() ? "Best" : "极清", 9, 0},
    };
}

QPair<int, int> streamQualityValuesForKey(const QString &key)
{
    for (const StreamQualityProfile &profile : streamQualityProfiles()) {
        if (QString::fromLatin1(profile.key) == key) {
            return {profile.quality, profile.compression};
        }
    }
    return {6, 5};
}

QString streamQualityKeyForValues(int quality, int compression)
{
    for (const StreamQualityProfile &profile : streamQualityProfiles()) {
        if (profile.quality == quality && profile.compression == compression) {
            return QString::fromLatin1(profile.key);
        }
    }
    return QStringLiteral("balanced");
}

QString guestFamilyLabel(const QString &family);

QString guestDisplayName(const QString &family, const QString &variant)
{
    const QString familyLabel = guestFamilyLabel(family);
    const QString variantLabel = guestVariantLabel(variant);
    if (variantLabel.startsWith(familyLabel, Qt::CaseInsensitive)) {
        return variantLabel;
    }
    return QStringLiteral("%1 / %2").arg(familyLabel, variantLabel);
}

QString guestFamilyLabel(const QString &family)
{
    const QString normalizedFamily = family.trimmed().toLower();
    if (normalizedFamily == QStringLiteral("linux")) {
        return QStringLiteral("Linux");
    }
    if (normalizedFamily == QStringLiteral("windows")) {
        return QStringLiteral("Windows");
    }
    if (normalizedFamily == QStringLiteral("android") || normalizedFamily.isEmpty()) {
        return QStringLiteral("Android");
    }
    return family.trimmed().isEmpty() ? QStringLiteral("Android") : family.trimmed();
}

QString defaultDiskInterfaceForGuestFamily(const QString &family)
{
    return family.trimmed().compare(QStringLiteral("windows"), Qt::CaseInsensitive) == 0 ? QStringLiteral("ide")
                                                                                          : QStringLiteral("virtio");
}

void populateGuestVariantCombo(QComboBox *combo, const QString &family, const QString &preferredVariant = QString())
{
    if (!combo) {
        return;
    }

    const QSignalBlocker blocker(combo);
    combo->clear();
    for (const auto &definition : guestVersionDefinitions()) {
        if (definition.family != family) {
            continue;
        }
        combo->addItem(definition.label, definition.variant);
        const int index = combo->count() - 1;
        if (auto *model = qobject_cast<QStandardItemModel *>(combo->model())) {
            if (auto *item = model->item(index)) {
                item->setData(definition.label, ComboBaseLabelRole);
                item->setData(definition.label, Qt::ToolTipRole);
            }
        }
        QString reason;
        const bool enabled = !availableHardwareProfilesForVariant(definition.variant, &reason).isEmpty();
        setComboItemEnabled(combo, index, enabled, reason);
    }

    QString variant = preferredVariant.trimmed();
    int idx = variant.isEmpty() ? -1 : combo->findData(variant);
    if (idx >= 0) {
        auto *model = qobject_cast<QStandardItemModel *>(combo->model());
        auto *item = model ? model->item(idx) : nullptr;
        if (item && !(item->flags() & Qt::ItemIsEnabled)) {
            idx = -1;
        }
    }
    if (idx < 0) {
        variant = firstEnabledComboData(combo);
        idx = combo->findData(variant);
    }
    combo->setCurrentIndex(idx >= 0 ? idx : 0);
}

void populateDiskInterfaceCombo(QComboBox *combo, const QString &preferredValue = QString())
{
    if (!combo) {
        return;
    }

    const QSignalBlocker blocker(combo);
    combo->clear();
    combo->addItem(QStringLiteral("VirtIO"), QStringLiteral("virtio"));
    combo->addItem(QStringLiteral("IDE"), QStringLiteral("ide"));
    combo->addItem(QStringLiteral("SCSI"), QStringLiteral("scsi"));

    const QString value = preferredValue.trimmed().isEmpty() ? QStringLiteral("virtio") : preferredValue.trimmed();
    int idx = combo->findData(value);
    if (idx < 0) {
        combo->addItem(value.toUpper(), value);
        idx = combo->findData(value);
    }
    combo->setCurrentIndex(idx >= 0 ? idx : 0);
}

void populateVirtualHardwareCombo(QComboBox *combo, const QString &variant, const QString &preferredProfile = QString())
{
    if (!combo) {
        return;
    }

    const QSignalBlocker blocker(combo);
    combo->clear();

    const GuestVersionDefinition guestDefinition = guestVersionDefinitionForVariant(variant);
    QSet<QString> allowedProfiles;
    for (const QString &profileId : guestDefinition.supportedHardwareProfiles) {
        allowedProfiles.insert(profileId);
    }
    for (const auto &definition : virtualHardwareDefinitions()) {
        combo->addItem(definition.label, definition.id);
        const int index = combo->count() - 1;
        if (auto *model = qobject_cast<QStandardItemModel *>(combo->model())) {
            if (auto *item = model->item(index)) {
                item->setData(definition.label, ComboBaseLabelRole);
                item->setData(definition.note, Qt::ToolTipRole);
            }
        }

        QString reason;
        bool enabled = allowedProfiles.contains(definition.id);
        if (!enabled) {
            reason = uiText(QStringLiteral("该客户机版本不支持此虚拟硬件。"),
                            QStringLiteral("This guest version does not support the selected virtual hardware."));
        } else {
            enabled = isHardwareProfileAvailable(definition, &reason);
        }
        setComboItemEnabled(combo, index, enabled, reason);
    }

    QString selected = preferredProfile.trimmed();
    if (selected.isEmpty()) {
        selected = preferredHardwareProfileForVariant(variant);
    }
    int idx = selected.isEmpty() ? -1 : combo->findData(selected);
    if (idx >= 0) {
        auto *model = qobject_cast<QStandardItemModel *>(combo->model());
        auto *item = model ? model->item(idx) : nullptr;
        if (item && !(item->flags() & Qt::ItemIsEnabled)) {
            idx = -1;
        }
    }
    if (idx < 0) {
        selected = firstEnabledComboData(combo);
        idx = combo->findData(selected);
    }
    combo->setCurrentIndex(idx >= 0 ? idx : 0);
}

bool isAndroidGuestFamily(const QString &family)
{
    return family.trimmed().isEmpty() || family.trimmed().compare(QStringLiteral("android"), Qt::CaseInsensitive) == 0;
}

QList<QPair<QString, QSize>> resolutionPresets()
{
    return {
        {uiText(QStringLiteral("自定义"), QStringLiteral("Custom")), QSize(0, 0)},
        {QStringLiteral("1280 × 720 (HD)"), QSize(1280, 720)},
        {QStringLiteral("1280 × 800"), QSize(1280, 800)},
        {QStringLiteral("1366 × 768"), QSize(1366, 768)},
        {QStringLiteral("1600 × 900"), QSize(1600, 900)},
        {QStringLiteral("1920 × 1080 (FHD)"), QSize(1920, 1080)},
        {QStringLiteral("2560 × 1440 (2K)"), QSize(2560, 1440)},
    };
}

int resolutionPresetIndexForSize(int width, int height)
{
    const auto presets = resolutionPresets();
    for (int i = 1; i < presets.size(); ++i) {
        if (presets.at(i).second.width() == width && presets.at(i).second.height() == height) {
            return i;
        }
    }
    return 0;
}

QString decodeUtf8Text(const QByteArray &raw)
{
    const QString utf8 = QString::fromUtf8(raw);
    if (!utf8.contains(QChar::ReplacementCharacter)) {
        return utf8;
    }

    const QString local = QString::fromLocal8Bit(raw);
    if (local.count(QChar::ReplacementCharacter) < utf8.count(QChar::ReplacementCharacter)) {
        return local;
    }
    return utf8;
}

QProcessEnvironment ensureUtf8Environment(QProcessEnvironment env = QProcessEnvironment::systemEnvironment())
{
    const auto needsUtf8 = [](const QString &value) {
        const QString lowered = value.toLower();
        return !lowered.contains(QStringLiteral("utf-8")) && !lowered.contains(QStringLiteral("utf8"));
    };

    if (!env.contains(QStringLiteral("LANG")) || needsUtf8(env.value(QStringLiteral("LANG")))) {
        env.insert(QStringLiteral("LANG"), QStringLiteral("C.UTF-8"));
    }
    if (!env.contains(QStringLiteral("LC_ALL")) || needsUtf8(env.value(QStringLiteral("LC_ALL")))) {
        env.insert(QStringLiteral("LC_ALL"), QStringLiteral("C.UTF-8"));
    }
    return env;
}

QIcon statusIcon(const QString &status)
{
    QStyle *style = qApp ? qApp->style() : nullptr;
    if (!style) {
        return QIcon();
    }
    if (status == QStringLiteral("running")) {
        return style->standardIcon(QStyle::SP_MediaPlay);
    }
    if (status == QStringLiteral("suspended")) {
        return style->standardIcon(QStyle::SP_MediaPause);
    }
    if (status == QStringLiteral("stopped")) {
        return style->standardIcon(QStyle::SP_MediaStop);
    }
    if (status == QStringLiteral("uninstalled")) {
        return style->standardIcon(QStyle::SP_MessageBoxWarning);
    }
    return style->standardIcon(QStyle::SP_FileDialogInfoView);
}

void applyRuntimeStateLabelStyle(QLabel *label, const QString &status)
{
    if (!label) {
        return;
    }
    label->setAlignment(Qt::AlignCenter);
    label->setMinimumWidth(84);
    label->setStyleSheet(statusBadgeStyle(status));
}

QMap<QString, QString> parseSimpleConfigFile(const QString &path)
{
    QMap<QString, QString> values;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return values;
    }

    const auto lines = decodeUtf8Text(file.readAll()).split('\n');
    const QRegularExpression assignRe(QStringLiteral(R"(^\s*([A-Za-z_][A-Za-z0-9_]*)=(.*)$)"));
    for (QString line : lines) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith('#') || line.startsWith(QStringLiteral("source "))) {
            continue;
        }
        const auto match = assignRe.match(line);
        if (!match.hasMatch()) {
            continue;
        }
        QString value = match.captured(2).trimmed();
        if ((value.startsWith('"') && value.endsWith('"')) || (value.startsWith('\'') && value.endsWith('\''))) {
            value = value.mid(1, value.size() - 2);
        }
        values.insert(match.captured(1), value);
    }
    return values;
}

QString instanceNameForConfigPath(const QString &path)
{
    const QFileInfo info(path);
    if (info.fileName() == QStringLiteral("default.env")) {
        return QStringLiteral("default");
    }
    return info.completeBaseName().trimmed();
}

QSet<int> collectConfiguredLocalForwardPorts(const QString &repoRoot, const QString &excludeInstanceName = QString())
{
    QSet<int> ports;
    const QString configsRoot = QDir(repoRoot).absoluteFilePath(QStringLiteral("configs"));
    const QString defaultConfigPath = QDir(configsRoot).absoluteFilePath(QStringLiteral("default.env"));
    QStringList configPaths;
    if (QFileInfo::exists(defaultConfigPath)) {
        configPaths.push_back(defaultConfigPath);
    }

    const QDir instancesDir(QDir(configsRoot).absoluteFilePath(QStringLiteral("instances")));
    const QFileInfoList instanceFiles = instancesDir.entryInfoList({QStringLiteral("*.env")}, QDir::Files, QDir::Name);
    for (const QFileInfo &info : instanceFiles) {
        configPaths.push_back(info.absoluteFilePath());
    }

    for (const QString &configPath : configPaths) {
        const QString instanceName = instanceNameForConfigPath(configPath);
        if (!excludeInstanceName.isEmpty() && instanceName == excludeInstanceName) {
            continue;
        }

        const QMap<QString, QString> values = parseSimpleConfigFile(configPath);
        if (values.isEmpty()) {
            continue;
        }

        int adbPort = 0;
        if (boolConfigEnabled(values.value(QStringLiteral("ADB_FORWARD_ENABLED"), QStringLiteral("1")), true)
            && parseTcpPort(values.value(QStringLiteral("ADB_HOST_PORT")), &adbPort)) {
            ports.insert(adbPort);
        }
        ports.unite(extractConfiguredHostForwardPorts(values.value(QStringLiteral("HOST_FORWARD_TCP"))));
    }

    return ports;
}

class CreateInstanceWizard final : public QWizard
{
public:
    explicit CreateInstanceWizard(const CreateInstanceWizardDefaults &defaults, QWidget *parent = nullptr)
        : QWizard(parent)
        , m_defaults(defaults)
    {
        setWindowTitle(uiText(QStringLiteral("新建虚拟机向导"), QStringLiteral("New Virtual Machine Wizard")));
        setWizardStyle(QWizard::ModernStyle);
        setOption(QWizard::NoBackButtonOnStartPage, true);
        setOption(QWizard::HaveHelpButton, false);
        setButtonText(QWizard::NextButton, uiText(QStringLiteral("下一步 >"), QStringLiteral("Next >")));
        setButtonText(QWizard::BackButton, uiText(QStringLiteral("< 上一步"), QStringLiteral("< Back")));
        setButtonText(QWizard::FinishButton, uiText(QStringLiteral("完成创建"), QStringLiteral("Create")));
        setButtonText(QWizard::CancelButton, uiText(QStringLiteral("取消"), QStringLiteral("Cancel")));
        resize(1020, 700);
        setMinimumSize(980, 680);
        setStyleSheet(QStringLiteral(
            "QWizard { background:#0f1318; }"
            "QWizardPage { background:transparent; }"
            "QWizard QLabel { color:#e5e7eb; }"
            "QWizard QLineEdit, QWizard QComboBox, QWizard QSpinBox, QWizard QAbstractSpinBox {"
            "  background:#151b23; border:1px solid #334155; border-radius:6px; padding:6px; color:#f8fafc;"
            "}"
            "QWizard QScrollArea { background:transparent; border:none; }"
            "QWizard QScrollArea > QWidget > QWidget { background:transparent; }"
            "QWizard QLineEdit:focus, QWizard QComboBox:focus, QWizard QSpinBox:focus, QWizard QAbstractSpinBox:focus {"
            "  border:1px solid #3b82f6;"
            "}"
            "QWizard QPushButton {"
            "  background:#1f2937; color:#f8fafc; border:1px solid #374151; border-radius:6px; padding:6px 12px;"
            "}"
            "QWizard QPushButton:hover { background:#273244; border-color:#4b5563; }"
            "QWizard QPushButton:disabled { color:#6b7280; border-color:#2a313d; background:#111827; }"
            "QWizard QGroupBox {"
            "  border:1px solid #2a3442; border-radius:10px; margin-top:12px; padding-top:14px;"
            "}"
            "QWizard QGroupBox::title { subcontrol-origin: margin; left:10px; padding:0 6px; color:#dbeafe; }"
            "QWizard QRadioButton, QWizard QCheckBox { spacing:8px; }"));
        setSideWidget(buildSidebarWidget());

        buildPages();

        QObject::connect(this, &QWizard::currentIdChanged, this, [this](int id) {
            updateSidebarForPage(id);
            if (id == PageSummary) {
                updateSummary();
            }
        });
        updateSidebarForPage(startId());
    }

    enum class CreationMode {
        IsoInstall,
        ImportDisk,
        FromTemplate,
        CloneExisting,
    };

    QString instanceName() const
    {
        return m_nameEdit ? m_nameEdit->text().trimmed() : QString();
    }

    QString currentGuestFamily() const
    {
        return m_guestFamilyCombo ? m_guestFamilyCombo->currentData().toString() : QStringLiteral("android");
    }

    QString currentGuestVariant() const
    {
        if (!m_guestVersionCombo) {
            return QStringLiteral("android-x86_64");
        }
        const QString current = m_guestVersionCombo->currentData().toString();
        const int index = m_guestVersionCombo->currentIndex();
        auto *model = qobject_cast<QStandardItemModel *>(m_guestVersionCombo->model());
        auto *item = (model && index >= 0) ? model->item(index) : nullptr;
        if (item && (item->flags() & Qt::ItemIsEnabled)) {
            return current;
        }
        const QString fallback = firstEnabledComboData(m_guestVersionCombo);
        return fallback.isEmpty() ? current : fallback;
    }

    QString currentVirtualHardwareProfile() const
    {
        if (!m_guestMachineCombo) {
            return QStringLiteral("pc-q35-bios");
        }
        const QString current = m_guestMachineCombo->currentData().toString();
        const int index = m_guestMachineCombo->currentIndex();
        auto *model = qobject_cast<QStandardItemModel *>(m_guestMachineCombo->model());
        auto *item = (model && index >= 0) ? model->item(index) : nullptr;
        if (item && (item->flags() & Qt::ItemIsEnabled)) {
            return current;
        }
        const QString fallback = firstEnabledComboData(m_guestMachineCombo);
        return fallback.isEmpty() ? current : fallback;
    }

    QString currentGuestDisplayName() const
    {
        return guestDisplayName(currentGuestFamily(), currentGuestVariant());
    }

    CreationMode creationMode() const
    {
        if (m_modeTemplateRadio && m_modeTemplateRadio->isChecked()) {
            return CreationMode::FromTemplate;
        }
        if (m_modeCloneRadio && m_modeCloneRadio->isChecked()) {
            return CreationMode::CloneExisting;
        }
        if (m_modeImportRadio && m_modeImportRadio->isChecked()) {
            return CreationMode::ImportDisk;
        }
        return CreationMode::IsoInstall;
    }

    QString sourceName() const
    {
        switch (creationMode()) {
        case CreationMode::IsoInstall:
            return {};
        case CreationMode::ImportDisk:
            return normalizeIsoPath(m_isoPathEdit ? m_isoPathEdit->text().trimmed() : QString());
        case CreationMode::FromTemplate:
            return m_templateCombo ? m_templateCombo->currentText().trimmed() : QString();
        case CreationMode::CloneExisting:
            return m_cloneCombo ? m_cloneCombo->currentText().trimmed() : QString();
        }
        return {};
    }

    QStringList configAssignments() const
    {
        const auto qualityValues = streamQualityValuesForKey(m_streamQualityCombo ? m_streamQualityCombo->currentData().toString()
                                                                                 : QStringLiteral("balanced"));
        QStringList assignments{
            QStringLiteral("CPU_CORES=%1").arg(m_cpuSpin->value()),
            QStringLiteral("MEMORY_MIB=%1").arg(m_memorySpin->value()),
            QStringLiteral("DISPLAY_MODE=%1").arg(m_displayModeCombo->currentText()),
            QStringLiteral("ACCEL_MODE=%1").arg(m_accelModeCombo->currentText()),
            QStringLiteral("DISPLAY_GL=%1").arg(m_displayGlCheck->isChecked() ? 1 : 0),
            QStringLiteral("DISPLAY_WIDTH=%1").arg(m_displayWidthSpin->value()),
            QStringLiteral("DISPLAY_HEIGHT=%1").arg(m_displayHeightSpin->value()),
            QStringLiteral("VNC_QUALITY=%1").arg(qualityValues.first),
            QStringLiteral("VNC_COMPRESSION=%1").arg(qualityValues.second),
            QStringLiteral("VNC_DISPLAY=%1").arg(m_vncDisplaySpin->value()),
            QStringLiteral("ADB_FORWARD_ENABLED=%1").arg(m_adbEnabledCheck->isChecked() ? 1 : 0),
            QStringLiteral("ADB_HOST_PORT=%1").arg(m_adbHostPortSpin->value()),
            QStringLiteral("ADB_GUEST_PORT=%1").arg(m_adbGuestPortSpin->value()),
            QStringLiteral("HOST_FORWARD_TCP=%1").arg(m_hostForwardEdit->text().trimmed()),
            QStringLiteral("GPU_DEVICE=%1").arg(m_gpuEdit->text().trimmed())
        };

        if (creationMode() == CreationMode::IsoInstall) {
            assignments.prepend(QStringLiteral("VIRTUAL_HW_PROFILE=%1").arg(currentVirtualHardwareProfile()));
            assignments.prepend(QStringLiteral("DISK_INTERFACE=%1").arg(currentProfile().value(
                QStringLiteral("DISK_INTERFACE"), QStringLiteral("virtio"))));
            assignments.prepend(QStringLiteral("GUEST_OS_VARIANT=%1").arg(currentGuestVariant()));
            assignments.prepend(QStringLiteral("GUEST_OS_FAMILY=%1").arg(currentGuestFamily()));
            assignments.prepend(QStringLiteral("DISK_SIZE_GIB=%1").arg(m_diskSpin->value()));
            assignments.prepend(QStringLiteral("INSTALL_MEDIA_PATH=%1").arg(normalizeIsoPath(m_isoPathEdit->text().trimmed())));
        } else if (creationMode() == CreationMode::ImportDisk) {
            assignments.prepend(QStringLiteral("VIRTUAL_HW_PROFILE=%1").arg(currentVirtualHardwareProfile()));
            assignments.prepend(QStringLiteral("DISK_INTERFACE=%1").arg(currentProfile().value(
                QStringLiteral("DISK_INTERFACE"), QStringLiteral("virtio"))));
            assignments.prepend(QStringLiteral("GUEST_OS_VARIANT=%1").arg(currentGuestVariant()));
            assignments.prepend(QStringLiteral("GUEST_OS_FAMILY=%1").arg(currentGuestFamily()));
            assignments.prepend(QStringLiteral("DISK_SIZE_GIB=%1").arg(m_diskSpin->value()));
        }
        return assignments;
    }

    QStringList createCommandArguments() const
    {
        QStringList args{QStringLiteral("create-wizard"), instanceName()};
        switch (creationMode()) {
        case CreationMode::IsoInstall:
            args << QStringLiteral("iso") << QStringLiteral("-");
            break;
        case CreationMode::ImportDisk:
            args << QStringLiteral("import")
                 << normalizeIsoPath(m_isoPathEdit ? m_isoPathEdit->text().trimmed() : QString());
            break;
        case CreationMode::FromTemplate:
            args << QStringLiteral("template") << sourceName();
            break;
        case CreationMode::CloneExisting:
            args << QStringLiteral("clone") << sourceName();
            break;
        }
        args.append(configAssignments());
        return args;
    }

protected:
    void accept() override
    {
        const QString name = instanceName();
        const QRegularExpression namePattern(QStringLiteral(R"(^[A-Za-z0-9._-]+$)"));
        if (name.isEmpty()) {
            QMessageBox::warning(this,
                                 uiText(QStringLiteral("实例名为空"), QStringLiteral("Instance name is empty")),
                                 uiText(QStringLiteral("请输入新的实例名。"), QStringLiteral("Please enter a new instance name.")));
            return;
        }
        if (name == QStringLiteral("default")) {
            QMessageBox::warning(this,
                                 uiText(QStringLiteral("实例名无效"), QStringLiteral("Invalid instance name")),
                                 uiText(QStringLiteral("default 不能作为新实例名。"), QStringLiteral("default cannot be used as a new instance name.")));
            return;
        }
        if (!namePattern.match(name).hasMatch()) {
            QMessageBox::warning(this,
                                 uiText(QStringLiteral("实例名无效"), QStringLiteral("Invalid instance name")),
                                 uiText(QStringLiteral("实例名只能包含字母、数字、点、下划线和中划线。"),
                                        QStringLiteral("Instance names may only contain letters, numbers, dots, underscores, and hyphens.")));
            return;
        }
        if (m_defaults.existingNames.contains(name)) {
            QMessageBox::warning(this,
                                 uiText(QStringLiteral("实例已存在"), QStringLiteral("Instance already exists")),
                                 uiText(QStringLiteral("实例 %1 已存在。"), QStringLiteral("Instance %1 already exists.")).arg(name));
            return;
        }

        if (creationMode() == CreationMode::FromTemplate && sourceName().isEmpty()) {
            QMessageBox::warning(this,
                                 uiText(QStringLiteral("模板未选择"), QStringLiteral("No template selected")),
                                 uiText(QStringLiteral("请选择一个模板作为来源。"), QStringLiteral("Please choose a template as the source.")));
            return;
        }
        if (creationMode() == CreationMode::CloneExisting && sourceName().isEmpty()) {
            QMessageBox::warning(this,
                                 uiText(QStringLiteral("源实例未选择"), QStringLiteral("No source instance selected")),
                                 uiText(QStringLiteral("请选择一个现有实例作为克隆来源。"),
                                        QStringLiteral("Please choose an existing instance as the clone source.")));
            return;
        }

        if (creationMode() == CreationMode::IsoInstall || creationMode() == CreationMode::ImportDisk) {
            if (currentGuestVariant().trimmed().isEmpty()) {
                QMessageBox::warning(this,
                                     uiText(QStringLiteral("版本不可用"), QStringLiteral("Guest version unavailable")),
                                     uiText(QStringLiteral("当前宿主机没有可用的客户机版本。"),
                                            QStringLiteral("No guest version is available on the current host.")));
                return;
            }
            if (currentVirtualHardwareProfile().trimmed().isEmpty()) {
                QMessageBox::warning(this,
                                     uiText(QStringLiteral("虚拟硬件不可用"), QStringLiteral("Virtual hardware unavailable")),
                                     uiText(QStringLiteral("当前宿主机没有可用的虚拟硬件配置。"),
                                            QStringLiteral("No virtual hardware profile is available on the current host.")));
                return;
            }
            const QString isoText = m_isoPathEdit->text().trimmed();
            if (isoText.isEmpty()) {
                QMessageBox::warning(this,
                                     uiText(QStringLiteral("镜像未设置"), QStringLiteral("Image not set")),
                                     creationMode() == CreationMode::ImportDisk
                                         ? uiText(QStringLiteral("请指定要导入的磁盘镜像路径（支持 IMG / RAW / QCOW2 / VMDK / VDI / VHD(X)）。"),
                                                  QStringLiteral("Please specify the disk image to import (IMG / RAW / QCOW2 / VMDK / VDI / VHD(X) are supported)."))
                                         : uiText(QStringLiteral("请指定系统安装镜像路径（支持 ISO / IMG / QCOW2 等）。"),
                                                  QStringLiteral("Please specify the installation image path (ISO / IMG / QCOW2 and more are supported).")));
                return;
            }

            const QString isoPath = normalizeIsoPath(isoText);
            QString isoAbs = isoPath;
            if (QDir::isRelativePath(isoAbs)) {
                isoAbs = QDir(m_defaults.repoRoot).absoluteFilePath(isoAbs);
            }
            if (!QFileInfo::exists(isoAbs)) {
                const auto reply = QMessageBox::warning(
                    this,
                    uiText(QStringLiteral("镜像文件不存在"), QStringLiteral("Image file does not exist")),
                    uiText(QStringLiteral("当前镜像路径不存在：\n%1\n\n仍然继续创建吗？"),
                           QStringLiteral("The current image path does not exist:\n%1\n\nDo you still want to continue?")).arg(isoAbs),
                    QMessageBox::Yes | QMessageBox::No,
                    QMessageBox::No);
                if (reply != QMessageBox::Yes) {
                    return;
                }
            }
        }

        QString normalizedHostForward;
        QString hostForwardError;
        QSet<int> reservedHostPorts = collectConfiguredLocalForwardPorts(m_defaults.repoRoot);
        if (m_adbEnabledCheck && m_adbEnabledCheck->isChecked()) {
            reservedHostPorts.insert(m_adbHostPortSpin->value());
        }
        if (!normalizeAndValidateHostForwardText(m_hostForwardEdit ? m_hostForwardEdit->text() : QString(),
                                                 &normalizedHostForward,
                                                 &hostForwardError,
                                                 reservedHostPorts)) {
            showHostForwardValidationError(this, hostForwardError);
            return;
        }
        if (m_hostForwardEdit) {
            m_hostForwardEdit->setText(normalizedHostForward);
        }

        QWizard::accept();
    }

private:
    enum PageId {
        PageMode = 0,
        PageGuest = 1,
        PageBasic = 2,
        PageHardware = 3,
        PageRuntime = 4,
        PageSummary = 5,
    };

    static int intValue(const QString &text, int fallback)
    {
        bool ok = false;
        const int value = text.trimmed().toInt(&ok);
        return ok ? value : fallback;
    }

    static bool boolValue(const QString &text, bool fallback)
    {
        const QString lowered = text.trimmed().toLower();
        if (lowered == QStringLiteral("1") || lowered == QStringLiteral("true") || lowered == QStringLiteral("yes")
            || lowered == QStringLiteral("on")) {
            return true;
        }
        if (lowered == QStringLiteral("0") || lowered == QStringLiteral("false") || lowered == QStringLiteral("no")
            || lowered == QStringLiteral("off")) {
            return false;
        }
        return fallback;
    }

    QString normalizeIsoPath(const QString &path) const
    {
        if (path.trimmed().isEmpty()) {
            return {};
        }
        const QFileInfo info(path);
        const QString absolute = info.isAbsolute() ? info.absoluteFilePath()
                                                   : QDir(m_defaults.repoRoot).absoluteFilePath(path);
        const QString relative = QDir(m_defaults.repoRoot).relativeFilePath(absolute);
        if (!relative.startsWith(QStringLiteral("../"))) {
            return QDir::cleanPath(relative);
        }
        return QDir::cleanPath(absolute);
    }

    QMap<QString, QString> currentProfile() const
    {
        switch (creationMode()) {
        case CreationMode::IsoInstall:
        case CreationMode::ImportDisk:
            return guestProfileForVariant(currentGuestVariant());
        case CreationMode::FromTemplate:
            return m_defaults.templateProfiles.value(sourceName(), m_defaults.isoProfile);
        case CreationMode::CloneExisting:
            return m_defaults.cloneProfiles.value(sourceName(), m_defaults.isoProfile);
        }
        return m_defaults.isoProfile;
    }

    QMap<QString, QString> guestProfileForFamily(const QString &family) const
    {
        return m_defaults.guestProfiles.value(family, m_defaults.isoProfile);
    }

    QMap<QString, QString> guestProfileForVariant(const QString &variant) const
    {
        const GuestVersionDefinition definition = guestVersionDefinitionForVariant(variant);
        QMap<QString, QString> profile = guestProfileForFamily(definition.family.isEmpty() ? QStringLiteral("android")
                                                                                           : definition.family);
        profile.insert(QStringLiteral("GUEST_OS_FAMILY"), definition.family.isEmpty() ? QStringLiteral("android")
                                                                                      : definition.family);
        profile.insert(QStringLiteral("GUEST_OS_VARIANT"), definition.variant.isEmpty() ? variant : definition.variant);
        profile.insert(QStringLiteral("CPU_CORES"), QString::number(definition.cpu > 0 ? definition.cpu : 2));
        profile.insert(QStringLiteral("MEMORY_MIB"), QString::number(definition.memory > 0 ? definition.memory : 2048));
        profile.insert(QStringLiteral("DISK_SIZE_GIB"), QString::number(definition.disk > 0 ? definition.disk : 32));
        profile.insert(QStringLiteral("ADB_FORWARD_ENABLED"), QString::number(definition.adbEnabled ? 1 : 0));
        profile.insert(QStringLiteral("DISK_INTERFACE"),
                       definition.diskInterface.isEmpty() ? defaultDiskInterfaceForGuestFamily(definition.family)
                                                          : definition.diskInterface);

        const QString suggestedIso = detectSuggestedIsoPath(m_defaults.repoRoot, definition);
        if (!suggestedIso.isEmpty()) {
            profile.insert(QStringLiteral("INSTALL_MEDIA_PATH"), suggestedIso);
            profile.insert(QStringLiteral("INSTALL_ISO_PATH"), suggestedIso);
        } else if (!definition.isoHints.isEmpty()) {
            profile.insert(QStringLiteral("INSTALL_MEDIA_PATH"), definition.isoHints.first());
            profile.insert(QStringLiteral("INSTALL_ISO_PATH"), definition.isoHints.first());
        } else if (definition.family == QStringLiteral("windows")) {
            profile.insert(QStringLiteral("INSTALL_MEDIA_PATH"), QString());
            profile.insert(QStringLiteral("INSTALL_ISO_PATH"), QString());
        }

        const QString hardwareProfile = preferredHardwareProfileForVariant(definition.variant);
        if (!hardwareProfile.isEmpty()) {
            profile.insert(QStringLiteral("VIRTUAL_HW_PROFILE"), hardwareProfile);
        }
        const ResourceAdvice advice =
            evaluateResourceAdvice(currentResourceBudget(),
                                   profile.value(QStringLiteral("GUEST_OS_FAMILY"), QStringLiteral("android")),
                                   intValue(profile.value(QStringLiteral("CPU_CORES")), definition.cpu > 0 ? definition.cpu : 2),
                                   intValue(profile.value(QStringLiteral("MEMORY_MIB")), definition.memory > 0 ? definition.memory : 2048),
                                   QStringLiteral("auto"));
        profile.insert(QStringLiteral("CPU_CORES"), QString::number(advice.effectiveCpuCores));
        profile.insert(QStringLiteral("MEMORY_MIB"), QString::number(advice.effectiveMemoryMiB));
        return profile;
    }

    ResourceBudgetSnapshot currentResourceBudget() const
    {
        return buildResourceBudgetSnapshot(detectHostFeatures(),
                                           m_defaults.runningCpuCores,
                                           m_defaults.runningMemoryMiB,
                                           m_defaults.runningInstanceCount,
                                           m_defaults.reservedCpuCores,
                                           m_defaults.reservedMemoryMiB);
    }

    ResourceAdvice currentResourceAdvice() const
    {
        const QString family = (creationMode() == CreationMode::IsoInstall || creationMode() == CreationMode::ImportDisk)
                                   ? currentGuestFamily()
                                   : currentProfile().value(QStringLiteral("GUEST_OS_FAMILY"), QStringLiteral("android"));
        return evaluateResourceAdvice(currentResourceBudget(),
                                      family,
                                      m_cpuSpin ? m_cpuSpin->value() : 1,
                                      m_memorySpin ? m_memorySpin->value() : 1024,
                                      m_defaults.resourcePolicyMode);
    }

    void updateResourceAdviceCard()
    {
        if (!m_resourceAdviceLabel) {
            return;
        }
        const QString family = (creationMode() == CreationMode::IsoInstall || creationMode() == CreationMode::ImportDisk)
                                   ? currentGuestFamily()
                                   : currentProfile().value(QStringLiteral("GUEST_OS_FAMILY"), QStringLiteral("android"));
        m_resourceAdviceLabel->setText(resourceAdviceHtml(currentResourceBudget(), currentResourceAdvice(), family));
    }

    void setGuestUiFromProfile(const QMap<QString, QString> &profile)
    {
        if (!m_guestFamilyCombo || !m_guestVersionCombo) {
            return;
        }

        const QSignalBlocker familyBlocker(m_guestFamilyCombo);
        const QSignalBlocker versionBlocker(m_guestVersionCombo);
        const QString family = profile.value(QStringLiteral("GUEST_OS_FAMILY"), QStringLiteral("android"));
        const int familyIndex = m_guestFamilyCombo->findData(family);
        if (familyIndex >= 0) {
            m_guestFamilyCombo->setCurrentIndex(familyIndex);
        }
        updateGuestVersionChoices(family, profile.value(QStringLiteral("GUEST_OS_VARIANT")));
        updateGuestHardwareChoices(profile.value(QStringLiteral("GUEST_OS_VARIANT")),
                                   profile.value(QStringLiteral("VIRTUAL_HW_PROFILE")));
    }

    void updateGuestVersionChoices(const QString &family, const QString &preferredVariant = QString())
    {
        populateGuestVariantCombo(m_guestVersionCombo, family, preferredVariant);
    }

    void updateGuestHardwareChoices(const QString &variant, const QString &preferredProfile = QString())
    {
        populateVirtualHardwareCombo(m_guestMachineCombo, variant, preferredProfile);
        updateGuestInfoCard();
    }

    void updateGuestInfoCard()
    {
        if (!m_guestInfoLabel) {
            return;
        }
        m_guestInfoLabel->setText(guestSelectionHelpHtml(m_defaults.repoRoot,
                                                         currentGuestVariant(),
                                                         currentVirtualHardwareProfile()));
    }

    void applyProfile(const QMap<QString, QString> &profile)
    {
        if (m_isoPathEdit) {
            const QString mediaPath = profile.value(QStringLiteral("INSTALL_MEDIA_PATH"),
                                                   profile.value(QStringLiteral("INSTALL_ISO_PATH"),
                                                                 profile.value(QStringLiteral("ANDROID_ISO_PATH"),
                                                                               m_defaults.isoProfile.value(QStringLiteral("INSTALL_MEDIA_PATH"),
                                                                                                           m_defaults.isoProfile.value(QStringLiteral("INSTALL_ISO_PATH"),
                                                                                                                                       m_defaults.isoProfile.value(QStringLiteral("ANDROID_ISO_PATH")))))));
            m_isoPathEdit->setText(normalizeIsoPath(mediaPath));
        }
        if (m_cpuSpin) {
            m_cpuSpin->setValue(qMax(1, intValue(profile.value(QStringLiteral("CPU_CORES")), 4)));
        }
        if (m_memorySpin) {
            m_memorySpin->setValue(qMax(256, intValue(profile.value(QStringLiteral("MEMORY_MIB")), 4096)));
        }
        if (m_diskSpin) {
            m_diskSpin->setValue(qMax(1, intValue(profile.value(QStringLiteral("DISK_SIZE_GIB")), 16)));
        }
        if (m_displayModeCombo) {
            const QString value = profile.value(QStringLiteral("DISPLAY_MODE"), QStringLiteral("auto"));
            const int idx = m_displayModeCombo->findText(value);
            if (idx >= 0) {
                m_displayModeCombo->setCurrentIndex(idx);
            }
        }
        if (m_accelModeCombo) {
            const QString value = profile.value(QStringLiteral("ACCEL_MODE"), QStringLiteral("auto"));
            const int idx = m_accelModeCombo->findText(value);
            if (idx >= 0) {
                m_accelModeCombo->setCurrentIndex(idx);
            }
        }
        if (m_displayGlCheck) {
            m_displayGlCheck->setChecked(boolValue(profile.value(QStringLiteral("DISPLAY_GL")), false));
        }
        if (m_displayWidthSpin) {
            m_displayWidthSpin->setValue(qBound(640, intValue(profile.value(QStringLiteral("DISPLAY_WIDTH")), 1280), 7680));
        }
        if (m_displayHeightSpin) {
            m_displayHeightSpin->setValue(qBound(480, intValue(profile.value(QStringLiteral("DISPLAY_HEIGHT")), 800), 4320));
        }
        if (m_streamQualityCombo) {
            const QString qualityKey = streamQualityKeyForValues(intValue(profile.value(QStringLiteral("VNC_QUALITY")), 6),
                                                                 intValue(profile.value(QStringLiteral("VNC_COMPRESSION")), 5));
            const int idx = m_streamQualityCombo->findData(qualityKey);
            if (idx >= 0) {
                m_streamQualityCombo->setCurrentIndex(idx);
            }
        }
        if (m_vncDisplaySpin) {
            m_vncDisplaySpin->setValue(qBound(0, m_defaults.suggestedVncDisplay, 99));
        }
        if (m_adbEnabledCheck) {
            m_adbEnabledCheck->setChecked(boolValue(profile.value(QStringLiteral("ADB_FORWARD_ENABLED")), true));
        }
        if (m_adbHostPortSpin) {
            m_adbHostPortSpin->setValue(qBound(1, m_defaults.suggestedAdbPort, 65535));
        }
        if (m_adbGuestPortSpin) {
            m_adbGuestPortSpin->setValue(qBound(1, intValue(profile.value(QStringLiteral("ADB_GUEST_PORT")), 5555), 65535));
        }
        if (m_hostForwardEdit) {
            m_hostForwardEdit->setText(profile.value(QStringLiteral("HOST_FORWARD_TCP")));
        }
        if (m_gpuEdit) {
            m_gpuEdit->setText(profile.value(QStringLiteral("GPU_DEVICE"), QStringLiteral("VGA")));
        }
        updateGuestHardwareChoices(profile.value(QStringLiteral("GUEST_OS_VARIANT"), currentGuestVariant()),
                                   profile.value(QStringLiteral("VIRTUAL_HW_PROFILE"), currentVirtualHardwareProfile()));
        updateGuestInfoCard();
        updateResourceAdviceCard();
    }

    void updateSourceUi()
    {
        const auto mode = creationMode();
        if (m_sourceStack) {
            switch (mode) {
            case CreationMode::IsoInstall:
            case CreationMode::ImportDisk:
                m_sourceStack->setCurrentIndex(0);
                break;
            case CreationMode::FromTemplate:
                m_sourceStack->setCurrentIndex(1);
                break;
            case CreationMode::CloneExisting:
                m_sourceStack->setCurrentIndex(2);
                break;
            }
        }

        const bool installLikeMode = (mode == CreationMode::IsoInstall || mode == CreationMode::ImportDisk);
        if (m_guestFamilyCombo) {
            m_guestFamilyCombo->setEnabled(installLikeMode);
        }
        if (m_guestVersionCombo) {
            m_guestVersionCombo->setEnabled(installLikeMode);
        }
        if (m_guestMachineCombo) {
            m_guestMachineCombo->setEnabled(installLikeMode);
        }
        if (!installLikeMode) {
            setGuestUiFromProfile(currentProfile());
        }

        if (m_sourceImageLabel) {
            m_sourceImageLabel->setText(
                mode == CreationMode::ImportDisk
                    ? uiText(QStringLiteral("导入磁盘镜像"), QStringLiteral("Disk image to import"))
                    : uiText(QStringLiteral("安装镜像"), QStringLiteral("Install image")));
        }
        if (m_sourceImageTip) {
            m_sourceImageTip->setText(
                mode == CreationMode::ImportDisk
                    ? uiText(QStringLiteral("支持 IMG / RAW / QCOW2 / VMDK / VDI / VHD(X) 等磁盘镜像。导入模式会把选中的镜像复制或转换为实例自己的主系统盘，并自动禁用安装介质挂载。"),
                             QStringLiteral("IMG / RAW / QCOW2 / VMDK / VDI / VHD(X) disk images are supported. Import mode copies or converts the selected image into the instance's own main system disk and automatically disables installer-media mounting."))
                    : uiText(QStringLiteral("支持 ISO / IMG / QCOW2 / RAW / VMDK / VDI / VHD(X) 等镜像。建议把镜像放在仓库的 iso/ 目录下。若创建 Windows 实例，启动安装时会自动尝试挂载 iso/ 下的 virtio-win*.iso 驱动盘。"),
                             QStringLiteral("ISO / IMG / QCOW2 / RAW / VMDK / VDI / VHD(X) images are supported. It's recommended to place them under the repository's iso/ directory. When creating a Windows instance, the installer will automatically try to mount the virtio-win*.iso driver disk under iso/.")));
        }

        if (m_diskSpin) {
            const bool editableDisk = (mode == CreationMode::IsoInstall);
            m_diskSpin->setEnabled(editableDisk);
            m_diskLabel->setText(
                editableDisk
                    ? uiText(QStringLiteral("磁盘大小会创建为新的虚拟磁盘。"),
                             QStringLiteral("The disk size will be used to create a new virtual disk."))
                    : (mode == CreationMode::ImportDisk
                           ? uiText(QStringLiteral("磁盘大小会尽量按导入镜像自动推断，创建后如需扩容可再单独处理。"),
                                    QStringLiteral("The disk size will be inferred from the imported image when possible. You can expand it later if needed."))
                           : uiText(QStringLiteral("磁盘大小继承自来源，创建后如需扩容可再单独处理。"),
                                    QStringLiteral("The disk size is inherited from the source. If you need to expand it later, you can do so separately."))));
        }
    }

    void applySuggestedProfile()
    {
        if (!m_uiReady) {
            return;
        }
        applyProfile(currentProfile());
        updateSourceUi();
        updateResourceAdviceCard();
    }

    QString suggestedInstanceName() const
    {
        QString base = currentGuestFamily();
        if (creationMode() == CreationMode::ImportDisk) {
            const QFileInfo importedSource(sourceName());
            if (!importedSource.completeBaseName().trimmed().isEmpty()) {
                base = importedSource.completeBaseName().trimmed();
            }
        } else if (creationMode() == CreationMode::FromTemplate || creationMode() == CreationMode::CloneExisting) {
            const QString source = sourceName();
            if (!source.isEmpty()) {
                base = source + QStringLiteral("-copy");
            }
        }
        if (base.trimmed().isEmpty()) {
            base = QStringLiteral("android");
        }
        if (!m_defaults.existingNames.contains(base)) {
            return base;
        }
        for (int i = 1; i < 10000; ++i) {
            const QString candidate = QStringLiteral("%1-%2").arg(base).arg(i);
            if (!m_defaults.existingNames.contains(candidate)) {
                return candidate;
            }
        }
        return base + QStringLiteral("-new");
    }

    QWidget *buildSidebarWidget()
    {
        auto *panel = new QWidget(this);
        panel->setFixedWidth(220);
        panel->setStyleSheet(QStringLiteral("background:#111827;border-right:1px solid #243041;"));

        auto *layout = new QVBoxLayout(panel);
        layout->setContentsMargins(16, 16, 16, 16);
        layout->setSpacing(12);

        auto *headerCard = new QFrame(panel);
        headerCard->setStyleSheet(QStringLiteral("background:#0f172a;border:1px solid #243041;border-radius:12px;"));
        auto *headerLayout = new QVBoxLayout(headerCard);
        headerLayout->setContentsMargins(12, 12, 12, 12);
        headerLayout->setSpacing(6);
        auto *subtitleLabel = new QLabel(uiText(QStringLiteral("创建虚拟机"), QStringLiteral("Create virtual machine")), headerCard);
        subtitleLabel->setWordWrap(true);
        subtitleLabel->setStyleSheet(QStringLiteral("color:#f8fafc;font-size:18px;font-weight:700;"));
        auto *introLabel = new QLabel(
            uiText(QStringLiteral("按步骤完成配置，最后确认并创建实例。"),
                   QStringLiteral("Complete the configuration step by step, then review and create the instance.")),
            headerCard);
        introLabel->setWordWrap(true);
        introLabel->setStyleSheet(QStringLiteral("color:#94a3b8;line-height:1.45;font-size:12px;"));
        headerLayout->addWidget(subtitleLabel);
        headerLayout->addWidget(introLabel);
        layout->addWidget(headerCard);

        auto *divider = new QFrame(panel);
        divider->setFrameShape(QFrame::HLine);
        divider->setStyleSheet(QStringLiteral("color:#243041;"));
        layout->addWidget(divider);

        const QList<QPair<QString, QString>> stepMetas{
            {uiText(QStringLiteral("创建方式"), QStringLiteral("Creation mode")),
             uiText(QStringLiteral("选择镜像、模板或克隆来源"), QStringLiteral("Choose an image, template, or clone source"))},
            {uiText(QStringLiteral("客户机系统"), QStringLiteral("Guest system")),
             uiText(QStringLiteral("选择 Android、Linux 或 Windows"), QStringLiteral("Choose Android, Linux, or Windows"))},
            {uiText(QStringLiteral("名称与来源"), QStringLiteral("Name and source")),
             uiText(QStringLiteral("设置实例名和安装介质"), QStringLiteral("Set the instance name and installation media"))},
            {uiText(QStringLiteral("硬件资源"), QStringLiteral("Hardware resources")),
             uiText(QStringLiteral("设置 CPU / 内存 / 磁盘"), QStringLiteral("Configure CPU / memory / disk"))},
            {uiText(QStringLiteral("显示与网络"), QStringLiteral("Display and networking")),
             uiText(QStringLiteral("配置显示、ADB、VNC 和转发"), QStringLiteral("Configure display, ADB, VNC, and forwarding"))},
            {uiText(QStringLiteral("确认创建"), QStringLiteral("Confirm creation")),
             uiText(QStringLiteral("检查配置并完成创建"), QStringLiteral("Review the configuration and create the instance"))},
        };

        for (int i = 0; i < stepMetas.size(); ++i) {
            auto *card = new QWidget(panel);
            auto *cardLayout = new QHBoxLayout(card);
            cardLayout->setContentsMargins(10, 8, 10, 8);
            cardLayout->setSpacing(10);

            auto *indexLabel = new QLabel(QString::number(i + 1), card);
            indexLabel->setFixedSize(28, 28);
            indexLabel->setAlignment(Qt::AlignCenter);
            indexLabel->setStyleSheet(QStringLiteral(
                "border-radius:14px;background:#17202b;border:1px solid #334155;color:#93c5fd;font-weight:700;"));

            auto *textWrap = new QWidget(card);
            auto *textLayout = new QVBoxLayout(textWrap);
            textLayout->setContentsMargins(0, 0, 0, 0);
            textLayout->setSpacing(2);
            auto *titleLabel = new QLabel(stepMetas.at(i).first, textWrap);
            titleLabel->setStyleSheet(QStringLiteral("font-weight:700;color:#e5e7eb;"));
            auto *descLabel = new QLabel(stepMetas.at(i).second, textWrap);
            descLabel->setWordWrap(true);
            descLabel->setStyleSheet(QStringLiteral("color:#94a3b8;font-size:11px;"));
            textLayout->addWidget(titleLabel);
            textLayout->addWidget(descLabel);

            cardLayout->addWidget(indexLabel);
            cardLayout->addWidget(textWrap, 1);
            layout->addWidget(card);

            m_stepCards.push_back(card);
            m_stepIndexLabels.push_back(indexLabel);
            m_stepTitleLabels.push_back(titleLabel);
            m_stepDescLabels.push_back(descLabel);
        }

        layout->addStretch();

        m_sideStatusLabel = new QLabel(panel);
        m_sideStatusLabel->setWordWrap(true);
        m_sideStatusLabel->setStyleSheet(QStringLiteral(
            "background:#0b1220;border:1px solid #1e3a5f;border-radius:8px;padding:10px;color:#cbd5e1;"));
        layout->addWidget(m_sideStatusLabel);

        return panel;
    }

    void updateSidebarForPage(int pageId)
    {
        const QList<QString> pageHints{
            uiText(QStringLiteral("先决定这是全新安装、模板分发，还是克隆已有系统。"),
                   QStringLiteral("First decide whether this is a fresh installation, template-based deployment, or a clone of an existing system.")),
            uiText(QStringLiteral("镜像安装模式下可直接创建 Android、Linux 或 Windows 虚拟机。"),
                   QStringLiteral("Image installation mode can directly create Android, Linux, or Windows virtual machines.")),
            uiText(QStringLiteral("给实例取个稳定的名字，后续多开和批量管理会更方便。"),
                   QStringLiteral("Give the instance a stable name to make multi-instance and batch management easier later.")),
            uiText(QStringLiteral("建议先给足内存，后续可在配置页继续微调。"),
                   QStringLiteral("It's recommended to assign enough memory first; you can fine-tune it later in the configuration page.")),
            uiText(QStringLiteral("如果要内嵌控制，建议保持 VNC / 网络端口规划清晰。"),
                   QStringLiteral("If you want embedded control, keep VNC and network port planning clear.")),
            uiText(QStringLiteral("确认无误后点击完成，系统会按当前配置自动创建实例。"),
                   QStringLiteral("After confirming everything is correct, click Finish and the instance will be created automatically.")),
        };

        for (int i = 0; i < m_stepCards.size(); ++i) {
            const bool current = (i == pageId);
            const bool completed = (i < pageId);
            if (i < m_stepCards.size()) {
                m_stepCards.at(i)->setStyleSheet(current
                                                    ? QStringLiteral("background:#172554;border:1px solid #3b82f6;border-radius:10px;")
                                                    : QStringLiteral("background:transparent;border:1px solid transparent;border-radius:10px;"));
            }
            if (i < m_stepIndexLabels.size()) {
                QLabel *indexLabel = m_stepIndexLabels.at(i);
                indexLabel->setText(completed ? QStringLiteral("✓") : QString::number(i + 1));
                indexLabel->setStyleSheet(current
                                              ? QStringLiteral(
                                                    "border-radius:14px;background:#2563eb;border:1px solid #60a5fa;color:white;font-weight:800;")
                                              : (completed
                                                     ? QStringLiteral(
                                                           "border-radius:14px;background:#14532d;border:1px solid #22c55e;color:#dcfce7;font-weight:800;")
                                                     : QStringLiteral(
                                                           "border-radius:14px;background:#17202b;border:1px solid #334155;color:#93c5fd;font-weight:700;")));
            }
            if (i < m_stepTitleLabels.size()) {
                m_stepTitleLabels.at(i)->setStyleSheet(current
                                                           ? QStringLiteral("font-weight:800;color:#ffffff;")
                                                           : (completed ? QStringLiteral("font-weight:700;color:#d1fae5;")
                                                                        : QStringLiteral("font-weight:700;color:#e5e7eb;")));
            }
            if (i < m_stepDescLabels.size()) {
                m_stepDescLabels.at(i)->setStyleSheet(current
                                                          ? QStringLiteral("color:#dbeafe;font-size:12px;")
                                                          : QStringLiteral("color:#94a3b8;font-size:12px;"));
            }
        }

        if (m_sideStatusLabel && pageId >= 0 && pageId < pageHints.size()) {
            if (pageId == PageGuest) {
                m_sideStatusLabel->setText(
                    uiText(QStringLiteral(
                               "<div style='font-weight:700;color:#f8fafc;'>第 %1 / %2 步</div>"
                               "<div style='margin-top:4px;color:#cbd5e1;'>%3</div>"
                               "<div style='margin-top:10px;border-top:1px solid #243041;'></div>"
                               "<div style='margin-top:10px;'>%4</div>"),
                           QStringLiteral(
                               "<div style='font-weight:700;color:#f8fafc;'>Step %1 / %2</div>"
                               "<div style='margin-top:4px;color:#cbd5e1;'>%3</div>"
                               "<div style='margin-top:10px;border-top:1px solid #243041;'></div>"
                               "<div style='margin-top:10px;'>%4</div>"))
                        .arg(pageId + 1)
                        .arg(pageHints.size())
                        .arg(pageHints.at(pageId).toHtmlEscaped(),
                             guestHardwareCompatibilityHtml(currentGuestVariant(), currentVirtualHardwareProfile())));
            } else {
                m_sideStatusLabel->setText(
                    uiText(QStringLiteral("第 %1 / %2 步\n%3"),
                           QStringLiteral("Step %1 / %2\n%3"))
                        .arg(pageId + 1)
                        .arg(pageHints.size())
                        .arg(pageHints.at(pageId)));
            }
        }
    }

    void buildPages()
    {
        auto createScrollableBody = [](QWizardPage *page) {
            auto *pageLayout = new QVBoxLayout(page);
            pageLayout->setContentsMargins(0, 0, 0, 0);
            pageLayout->setSpacing(0);

            auto *scroll = new QScrollArea(page);
            scroll->setWidgetResizable(true);
            scroll->setFrameShape(QFrame::NoFrame);

            auto *body = new QWidget(scroll);
            auto *bodyLayout = new QVBoxLayout(body);
            bodyLayout->setContentsMargins(8, 8, 8, 8);
            bodyLayout->setSpacing(12);

            scroll->setWidget(body);
            pageLayout->addWidget(scroll, 1);
            return qMakePair(body, bodyLayout);
        };

        auto *modePage = new QWizardPage(this);
        modePage->setTitle(uiText(QStringLiteral("创建方式"), QStringLiteral("Creation mode")));
        modePage->setSubTitle(uiText(QStringLiteral("像 VMware 一样先选择创建来源。"),
                                     QStringLiteral("Choose the creation source first, similar to VMware.")));
        const auto modeBody = createScrollableBody(modePage);
        auto *modeLayout = modeBody.second;
        auto *modeHero = new QLabel(
            uiText(QStringLiteral("选择最适合你的创建方式：从镜像安装适合全新安装或 Live 介质；导入现有磁盘镜像适合已有系统盘；模板适合批量交付；克隆适合复制现有系统。"),
                   QStringLiteral("Choose the most suitable creation mode: install from image is ideal for fresh installs or live media; import disk image is ideal when you already have a system disk; templates are ideal for batch delivery; cloning is ideal for duplicating an existing system.")),
            modePage);
        modeHero->setWordWrap(true);
        modeHero->setStyleSheet(QStringLiteral(
            "background:#111827;border:1px solid #243041;border-radius:10px;padding:12px;color:#cbd5e1;"));
        modeLayout->addWidget(modeHero);
        m_modeIsoRadio = new QRadioButton(uiText(QStringLiteral("从镜像安装新的系统"), QStringLiteral("Install a new system from an image")), modePage);
        m_modeImportRadio = new QRadioButton(uiText(QStringLiteral("导入现有磁盘镜像"), QStringLiteral("Import an existing disk image")), modePage);
        m_modeTemplateRadio = new QRadioButton(uiText(QStringLiteral("从模板创建"), QStringLiteral("Create from template")), modePage);
        m_modeCloneRadio = new QRadioButton(uiText(QStringLiteral("克隆现有实例"), QStringLiteral("Clone existing instance")), modePage);
        m_modeIsoRadio->setChecked(true);
        m_modeTemplateRadio->setEnabled(!m_defaults.templateNames.isEmpty());
        m_modeCloneRadio->setEnabled(!m_defaults.cloneNames.isEmpty());
        modeLayout->addWidget(m_modeIsoRadio);
        modeLayout->addWidget(m_modeImportRadio);
        modeLayout->addWidget(m_modeTemplateRadio);
        modeLayout->addWidget(m_modeCloneRadio);
        auto *modeTip = new QLabel(uiText(QStringLiteral("镜像安装模式会把镜像作为安装/Live 介质挂载；导入模式会把现有磁盘镜像复制或转换为实例主系统盘。"),
                                          QStringLiteral("Install-from-image mode mounts the selected image as installation/live media; import mode copies or converts an existing disk image into the instance's main system disk.")),
                                   modePage);
        modeTip->setWordWrap(true);
        modeLayout->addWidget(modeTip);
        if (m_defaults.templateNames.isEmpty()) {
            modeLayout->addWidget(new QLabel(uiText(QStringLiteral("当前没有可用模板。"), QStringLiteral("No templates are currently available.")), modePage));
        }
        if (m_defaults.cloneNames.isEmpty()) {
            modeLayout->addWidget(new QLabel(uiText(QStringLiteral("当前没有可用的克隆来源实例。"), QStringLiteral("No clone source instances are currently available.")), modePage));
        }
        modeLayout->addStretch();
        addPage(modePage);

        auto *guestPage = new QWizardPage(this);
        guestPage->setTitle(uiText(QStringLiteral("客户机系统"), QStringLiteral("Guest system")));
        guestPage->setSubTitle(uiText(QStringLiteral("选择要创建的客户机系统类型。"),
                                      QStringLiteral("Choose the guest system type to create.")));
        const auto guestBody = createScrollableBody(guestPage);
        auto *guestHero = new QLabel(uiText(QStringLiteral("现在可以直接创建 Android、Linux 和 Windows 系统实例。不同系统会自动套用推荐资源和磁盘接口。"),
                                           QStringLiteral("You can now directly create Android, Linux, and Windows instances. Different systems automatically apply recommended resources and disk interfaces.")),
                                     guestPage);
        guestHero->setWordWrap(true);
        guestHero->setStyleSheet(QStringLiteral(
            "background:#111827;border:1px solid #243041;border-radius:10px;padding:12px;color:#cbd5e1;"));
        guestBody.second->addWidget(guestHero);
        auto *guestGroup = new QGroupBox(uiText(QStringLiteral("客户机信息"), QStringLiteral("Guest information")), guestPage);
        auto *guestForm = new QFormLayout(guestGroup);
        guestForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
        guestForm->setHorizontalSpacing(14);
        guestForm->setVerticalSpacing(10);
        m_guestFamilyCombo = new QComboBox(guestGroup);
        m_guestFamilyCombo->addItem(QStringLiteral("Android"), QStringLiteral("android"));
        m_guestFamilyCombo->addItem(QStringLiteral("Linux"), QStringLiteral("linux"));
        m_guestFamilyCombo->addItem(QStringLiteral("Windows"), QStringLiteral("windows"));
        m_guestVersionCombo = new QComboBox(guestGroup);
        updateGuestVersionChoices(QStringLiteral("android"), QStringLiteral("android-x86_64"));
        m_guestMachineCombo = new QComboBox(guestGroup);
        populateVirtualHardwareCombo(m_guestMachineCombo, QStringLiteral("android-x86_64"), QStringLiteral("pc-q35-bios"));
        guestForm->addRow(uiText(QStringLiteral("系统家族"), QStringLiteral("Guest family")), m_guestFamilyCombo);
        guestForm->addRow(uiText(QStringLiteral("版本"), QStringLiteral("Version")), m_guestVersionCombo);
        guestForm->addRow(uiText(QStringLiteral("虚拟硬件"), QStringLiteral("Virtual hardware")), m_guestMachineCombo);
        auto *guestTip =
            new QLabel(uiText(QStringLiteral("已按 VMware 风格补齐系统版本模板与虚拟硬件档位；当前宿主机不支持的选项会保留在列表中，但无法选中。"),
                              QStringLiteral("System version templates and virtual hardware profiles have been completed in a VMware-like style. Options unsupported by the current host remain visible, but cannot be selected.")),
                       guestGroup);
        guestTip->setWordWrap(true);
        guestForm->addRow(QString(), guestTip);
        auto *guestInfoCard = new QFrame(guestPage);
        guestInfoCard->setStyleSheet(QStringLiteral("background:#101827;border:1px solid #243041;border-radius:12px;"));
        auto *guestInfoLayout = new QVBoxLayout(guestInfoCard);
        guestInfoLayout->setContentsMargins(14, 14, 14, 14);
        guestInfoLayout->setSpacing(8);
        auto *guestInfoTitle = new QLabel(uiText(QStringLiteral("系统说明"), QStringLiteral("System notes")), guestInfoCard);
        guestInfoTitle->setStyleSheet(QStringLiteral("font-size:16px;font-weight:700;color:#f8fafc;"));
        m_guestInfoLabel = new QLabel(guestInfoCard);
        m_guestInfoLabel->setWordWrap(true);
        m_guestInfoLabel->setTextFormat(Qt::RichText);
        m_guestInfoLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_guestInfoLabel->setStyleSheet(QStringLiteral("color:#cbd5e1;line-height:1.6;"));
        guestInfoLayout->addWidget(guestInfoTitle);
        guestInfoLayout->addWidget(m_guestInfoLabel);

        auto *guestSplitWrap = new QWidget(guestPage);
        auto *guestSplitLayout = new QHBoxLayout(guestSplitWrap);
        guestSplitLayout->setContentsMargins(0, 0, 0, 0);
        guestSplitLayout->setSpacing(12);
        guestSplitLayout->addWidget(guestGroup, 3);
        guestSplitLayout->addWidget(guestInfoCard, 2);

        guestBody.second->addWidget(guestSplitWrap);
        guestBody.second->addStretch();
        addPage(guestPage);

        auto *basicPage = new QWizardPage(this);
        basicPage->setTitle(uiText(QStringLiteral("名称与来源"), QStringLiteral("Name and source")));
        basicPage->setSubTitle(uiText(QStringLiteral("设置实例名称，并根据创建方式选择具体来源。"),
                                      QStringLiteral("Set the instance name and choose the source based on the creation mode.")));
        const auto basicBody = createScrollableBody(basicPage);
        auto *basicLayout = basicBody.second;
        auto *basicForm = new QFormLayout();
        basicForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
        basicForm->setHorizontalSpacing(14);
        basicForm->setVerticalSpacing(10);
        m_nameEdit = new QLineEdit(basicPage);
        m_nameEdit->setPlaceholderText(uiText(QStringLiteral("例如：android-test"), QStringLiteral("e.g. android-test")));
        m_nameEdit->setText(suggestedInstanceName());
        basicForm->addRow(uiText(QStringLiteral("实例名称"), QStringLiteral("Instance name")), m_nameEdit);
        basicLayout->addLayout(basicForm);

        m_sourceStack = new QStackedWidget(basicPage);

        auto *isoPage = new QWidget(m_sourceStack);
        auto *isoForm = new QFormLayout(isoPage);
        m_isoPathEdit = new QLineEdit(normalizeIsoPath(m_defaults.isoProfile.value(QStringLiteral("INSTALL_MEDIA_PATH"),
                                                                                   m_defaults.isoProfile.value(QStringLiteral("INSTALL_ISO_PATH"),
                                                                                                               m_defaults.isoProfile.value(QStringLiteral("ANDROID_ISO_PATH"))))),
                                      isoPage);
        auto *isoRow = new QWidget(isoPage);
        auto *isoLayout = new QHBoxLayout(isoRow);
        isoLayout->setContentsMargins(0, 0, 0, 0);
        auto *browseIsoBtn = new QPushButton(uiText(QStringLiteral("浏览..."), QStringLiteral("Browse...")), isoRow);
        isoLayout->addWidget(m_isoPathEdit, 1);
        isoLayout->addWidget(browseIsoBtn);
        m_sourceImageLabel = new QLabel(uiText(QStringLiteral("安装镜像"), QStringLiteral("Install image")), isoPage);
        isoForm->addRow(m_sourceImageLabel, isoRow);
        m_sourceImageTip = new QLabel(uiText(QStringLiteral("支持 ISO / IMG / QCOW2 / RAW / VMDK / VDI / VHD(X) 等镜像。建议把镜像放在仓库的 iso/ 目录下。若创建 Windows 实例，启动安装时会自动尝试挂载 iso/ 下的 virtio-win*.iso 驱动盘。"),
                                         QStringLiteral("ISO / IMG / QCOW2 / RAW / VMDK / VDI / VHD(X) images are supported. It's recommended to place them under the repository's iso/ directory. When creating a Windows instance, the installer will automatically try to mount the virtio-win*.iso driver disk under iso/.")),
                                  isoPage);
        m_sourceImageTip->setWordWrap(true);
        isoForm->addRow(QString(), m_sourceImageTip);
        m_sourceStack->addWidget(isoPage);

        auto *templatePage = new QWidget(m_sourceStack);
        auto *templateForm = new QFormLayout(templatePage);
        m_templateCombo = new QComboBox(templatePage);
        m_templateCombo->addItems(m_defaults.templateNames);
        templateForm->addRow(uiText(QStringLiteral("模板名称"), QStringLiteral("Template name")), m_templateCombo);
        auto *templateTip = new QLabel(uiText(QStringLiteral("模板会复制一份基础系统盘，适合快速批量创建。"),
                                              QStringLiteral("Templates copy a base system disk and are suitable for quickly creating many instances.")), templatePage);
        templateTip->setWordWrap(true);
        templateForm->addRow(QString(), templateTip);
        m_sourceStack->addWidget(templatePage);

        auto *clonePage = new QWidget(m_sourceStack);
        auto *cloneForm = new QFormLayout(clonePage);
        m_cloneCombo = new QComboBox(clonePage);
        m_cloneCombo->addItems(m_defaults.cloneNames);
        cloneForm->addRow(uiText(QStringLiteral("源实例"), QStringLiteral("Source instance")), m_cloneCombo);
        auto *cloneTip = new QLabel(uiText(QStringLiteral("克隆会复制所选实例磁盘。请确保源实例已停止。"),
                                           QStringLiteral("Cloning copies the selected instance disk. Please make sure the source instance is stopped.")), clonePage);
        cloneTip->setWordWrap(true);
        cloneForm->addRow(QString(), cloneTip);
        m_sourceStack->addWidget(clonePage);

        basicLayout->addWidget(m_sourceStack);

        auto *basicTip = new QLabel(uiText(QStringLiteral("创建完成后，你仍可在右侧“配置 / 管理”继续修改实例参数。"),
                                           QStringLiteral("After creation, you can still continue editing instance parameters in the right-side Config / Manage panel.")),
                                    basicPage);
        basicTip->setWordWrap(true);
        basicLayout->addWidget(basicTip);
        basicLayout->addStretch();
        addPage(basicPage);

        QObject::connect(browseIsoBtn, &QPushButton::clicked, this, [this]() {
            const QString selected = QFileDialog::getOpenFileName(
                this,
                creationMode() == CreationMode::ImportDisk
                    ? uiText(QStringLiteral("选择要导入的磁盘镜像"), QStringLiteral("Choose disk image to import"))
                    : uiText(QStringLiteral("选择系统安装镜像"), QStringLiteral("Choose system installation image")),
                QDir(m_defaults.repoRoot).absoluteFilePath(QStringLiteral("iso")),
                QStringLiteral("Image Files (*.iso *.img *.raw *.qcow2 *.qcow *.vmdk *.vdi *.vhd *.vhdx);;All Files (*)"));
            if (!selected.isEmpty()) {
                m_isoPathEdit->setText(normalizeIsoPath(selected));
            }
        });
        QObject::connect(m_guestFamilyCombo, &QComboBox::currentTextChanged, this, [this](const QString &) {
            updateGuestVersionChoices(currentGuestFamily());
            if (creationMode() == CreationMode::IsoInstall || creationMode() == CreationMode::ImportDisk) {
                applySuggestedProfile();
            }
            updateResourceAdviceCard();
            if (currentId() == PageSummary) {
                updateSummary();
            }
        });
        QObject::connect(m_guestVersionCombo, &QComboBox::currentTextChanged, this, [this](const QString &) {
            updateGuestHardwareChoices(currentGuestVariant());
            if (creationMode() == CreationMode::IsoInstall || creationMode() == CreationMode::ImportDisk) {
                applySuggestedProfile();
            }
            updateResourceAdviceCard();
            if (currentId() == PageSummary) {
                updateSummary();
            }
        });
        QObject::connect(m_guestMachineCombo, &QComboBox::currentTextChanged, this, [this](const QString &) {
            updateGuestInfoCard();
            updateResourceAdviceCard();
            if (currentId() == PageSummary) {
                updateSummary();
            }
        });
        QObject::connect(m_cpuSpin, qOverload<int>(&QSpinBox::valueChanged), this, [this](int) {
            updateResourceAdviceCard();
            if (currentId() == PageSummary) {
                updateSummary();
            }
        });
        QObject::connect(m_memorySpin, qOverload<int>(&QSpinBox::valueChanged), this, [this](int) {
            updateResourceAdviceCard();
            if (currentId() == PageSummary) {
                updateSummary();
            }
        });
        QObject::connect(m_diskSpin, qOverload<int>(&QSpinBox::valueChanged), this, [this](int) {
            if (currentId() == PageSummary) {
                updateSummary();
            }
        });

        auto *hardwarePage = new QWizardPage(this);
        hardwarePage->setTitle(uiText(QStringLiteral("硬件资源"), QStringLiteral("Hardware resources")));
        hardwarePage->setSubTitle(uiText(QStringLiteral("设置 CPU、内存和磁盘容量。"),
                                         QStringLiteral("Configure CPU, memory, and disk capacity.")));
        const auto hardwareBody = createScrollableBody(hardwarePage);
        auto *hardwareLayout = hardwareBody.second;
        auto *hardwareHero = new QLabel(uiText(QStringLiteral("建议先分配足够的 CPU 和内存，后续仍可在实例设置中继续调整。"),
                                              QStringLiteral("It's recommended to allocate enough CPU and memory first; you can continue adjusting them later in the instance settings.")),
                                        hardwarePage);
        hardwareHero->setWordWrap(true);
        hardwareHero->setStyleSheet(QStringLiteral(
            "background:#111827;border:1px solid #243041;border-radius:10px;padding:12px;color:#cbd5e1;"));
        hardwareLayout->addWidget(hardwareHero);
        auto *hardwareGroup = new QGroupBox(uiText(QStringLiteral("硬件配置"), QStringLiteral("Hardware configuration")), hardwarePage);
        auto *hardwareForm = new QFormLayout(hardwareGroup);
        hardwareForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
        hardwareForm->setHorizontalSpacing(14);
        hardwareForm->setVerticalSpacing(10);
        m_cpuSpin = new QSpinBox(hardwareGroup);
        m_cpuSpin->setRange(1, 128);
        m_memorySpin = new QSpinBox(hardwareGroup);
        m_memorySpin->setRange(256, 262144);
        m_memorySpin->setSingleStep(256);
        m_diskSpin = new QSpinBox(hardwareGroup);
        m_diskSpin->setRange(1, 2048);
        hardwareForm->addRow(uiText(QStringLiteral("CPU 核数"), QStringLiteral("CPU cores")), m_cpuSpin);
        hardwareForm->addRow(uiText(QStringLiteral("内存 (MiB)"), QStringLiteral("Memory (MiB)")), m_memorySpin);
        hardwareForm->addRow(uiText(QStringLiteral("磁盘 (GiB)"), QStringLiteral("Disk (GiB)")), m_diskSpin);
        hardwareLayout->addWidget(hardwareGroup);
        m_diskLabel = new QLabel(hardwareGroup);
        m_diskLabel->setWordWrap(true);
        hardwareLayout->addWidget(m_diskLabel);
        m_resourceAdviceLabel = new QLabel(hardwarePage);
        m_resourceAdviceLabel->setWordWrap(true);
        m_resourceAdviceLabel->setTextFormat(Qt::RichText);
        m_resourceAdviceLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_resourceAdviceLabel->setStyleSheet(
            QStringLiteral("padding:12px;background:#0f172a;border:1px solid #243041;border-radius:10px;color:#cbd5e1;"));
        hardwareLayout->addWidget(m_resourceAdviceLabel);
        hardwareLayout->addStretch();
        addPage(hardwarePage);

        auto *runtimePage = new QWizardPage(this);
        runtimePage->setTitle(uiText(QStringLiteral("显示 / 网络 / 高级"), QStringLiteral("Display / Network / Advanced")));
        runtimePage->setSubTitle(uiText(QStringLiteral("设置显示模式、ADB、VNC 和其它高级项。"),
                                        QStringLiteral("Configure display mode, ADB, VNC, and other advanced options.")));
        const auto runtimeBody = createScrollableBody(runtimePage);
        auto *runtimeLayout = runtimeBody.second;

        auto *displayGroup = new QGroupBox(uiText(QStringLiteral("显示"), QStringLiteral("Display")), runtimePage);
        auto *displayForm = new QFormLayout(displayGroup);
        displayForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
        displayForm->setHorizontalSpacing(14);
        displayForm->setVerticalSpacing(10);
        m_displayModeCombo = new QComboBox(displayGroup);
        m_displayModeCombo->addItems({QStringLiteral("auto"), QStringLiteral("gtk"), QStringLiteral("vnc")});
        m_accelModeCombo = new QComboBox(displayGroup);
        m_accelModeCombo->addItems({QStringLiteral("auto"), QStringLiteral("kvm"), QStringLiteral("tcg")});
        m_displayGlCheck = new QCheckBox(uiText(QStringLiteral("启用 GL"), QStringLiteral("Enable GL")), displayGroup);
        m_displayWidthSpin = new QSpinBox(displayGroup);
        m_displayWidthSpin->setRange(640, 7680);
        m_displayWidthSpin->setSingleStep(160);
        m_displayHeightSpin = new QSpinBox(displayGroup);
        m_displayHeightSpin->setRange(480, 4320);
        m_displayHeightSpin->setSingleStep(90);
        m_streamQualityCombo = new QComboBox(displayGroup);
        for (const StreamQualityProfile &profile : streamQualityProfiles()) {
            m_streamQualityCombo->addItem(QString::fromUtf8(profile.label), QString::fromLatin1(profile.key));
        }
        m_vncDisplaySpin = new QSpinBox(displayGroup);
        m_vncDisplaySpin->setRange(0, 99);
        displayForm->addRow(uiText(QStringLiteral("显示模式"), QStringLiteral("Display mode")), m_displayModeCombo);
        displayForm->addRow(uiText(QStringLiteral("加速模式"), QStringLiteral("Acceleration")), m_accelModeCombo);
        displayForm->addRow(QStringLiteral("OpenGL"), m_displayGlCheck);
        displayForm->addRow(uiText(QStringLiteral("分辨率宽度"), QStringLiteral("Display width")), m_displayWidthSpin);
        displayForm->addRow(uiText(QStringLiteral("分辨率高度"), QStringLiteral("Display height")), m_displayHeightSpin);
        displayForm->addRow(uiText(QStringLiteral("控制画质"), QStringLiteral("Stream quality")), m_streamQualityCombo);
        displayForm->addRow(QStringLiteral("VNC Display"), m_vncDisplaySpin);
        runtimeLayout->addWidget(displayGroup);

        auto *networkGroup = new QGroupBox(uiText(QStringLiteral("网络 / ADB / 设备"), QStringLiteral("Network / ADB / Devices")), runtimePage);
        auto *networkForm = new QFormLayout(networkGroup);
        networkForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
        networkForm->setHorizontalSpacing(14);
        networkForm->setVerticalSpacing(10);
        m_adbEnabledCheck = new QCheckBox(uiText(QStringLiteral("启用 ADB 转发"), QStringLiteral("Enable ADB forwarding")), networkGroup);
        m_adbHostPortSpin = new QSpinBox(networkGroup);
        m_adbHostPortSpin->setRange(1, 65535);
        m_adbGuestPortSpin = new QSpinBox(networkGroup);
        m_adbGuestPortSpin->setRange(1, 65535);
        auto *hostForwardRow = new QWidget(networkGroup);
        auto *hostForwardRowLayout = new QHBoxLayout(hostForwardRow);
        hostForwardRowLayout->setContentsMargins(0, 0, 0, 0);
        hostForwardRowLayout->setSpacing(8);
        m_hostForwardEdit = new QLineEdit(hostForwardRow);
        m_hostForwardEdit->setPlaceholderText(hostForwardPlaceholderText());
        m_hostForwardEdit->setToolTip(uiText(QStringLiteral("支持固定映射，如 8080:80；也支持直接写 80 443（默认 auto），或写 auto:80。"),
                                             QStringLiteral("Supports fixed mappings such as 8080:80, direct guest ports like 80 443 (default auto), or auto:80.")));
        auto *hostForwardRandomButton = new QPushButton(uiText(QStringLiteral("随机生成"), QStringLiteral("Randomize")), hostForwardRow);
        hostForwardRowLayout->addWidget(m_hostForwardEdit, 1);
        hostForwardRowLayout->addWidget(hostForwardRandomButton);
        installHostForwardRandomizeButton(hostForwardRandomButton, m_hostForwardEdit, this);
        m_gpuEdit = new QLineEdit(networkGroup);
        networkForm->addRow(uiText(QStringLiteral("ADB 转发"), QStringLiteral("ADB forwarding")), m_adbEnabledCheck);
        networkForm->addRow(uiText(QStringLiteral("ADB 主机端口"), QStringLiteral("ADB host port")), m_adbHostPortSpin);
        networkForm->addRow(uiText(QStringLiteral("ADB Guest 端口"), QStringLiteral("ADB guest port")), m_adbGuestPortSpin);
        networkForm->addRow(uiText(QStringLiteral("额外端口转发"), QStringLiteral("Extra port forwarding")), hostForwardRow);
        networkForm->addRow(uiText(QStringLiteral("GPU 设备"), QStringLiteral("GPU device")), m_gpuEdit);
        runtimeLayout->addWidget(networkGroup);
        runtimeLayout->addStretch();
        addPage(runtimePage);

        auto *summaryPage = new QWizardPage(this);
        summaryPage->setTitle(uiText(QStringLiteral("确认创建"), QStringLiteral("Confirm creation")));
        summaryPage->setSubTitle(uiText(QStringLiteral("确认无误后点击“完成创建”。"),
                                        QStringLiteral("After confirming everything is correct, click Create.")));
        const auto summaryBody = createScrollableBody(summaryPage);
        auto *summaryLayout = summaryBody.second;
        auto *summaryTip = new QLabel(
            uiText(QStringLiteral("这里会给出最终创建结果预览。完成后，你仍然可以在主界面右侧继续修改配置。"),
                   QStringLiteral("A final preview of the creation result is shown here. After completion, you can still continue editing the configuration on the right side of the main window.")),
            summaryPage);
        summaryTip->setWordWrap(true);
        summaryTip->setStyleSheet(QStringLiteral(
            "background:#111827;border:1px solid #243041;border-radius:10px;padding:12px;color:#cbd5e1;"));
        summaryLayout->addWidget(summaryTip);
        m_summaryLabel = new QLabel(summaryPage);
        m_summaryLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_summaryLabel->setWordWrap(true);
        m_summaryLabel->setTextFormat(Qt::RichText);
        m_summaryLabel->setStyleSheet(QStringLiteral(
            "padding:14px;background:#101114;color:#d7dce2;border:1px solid #243041;border-radius:10px;"));
        summaryLayout->addWidget(m_summaryLabel);
        m_summaryCommandLabel = new QLabel(summaryPage);
        m_summaryCommandLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_summaryCommandLabel->setWordWrap(true);
        m_summaryCommandLabel->setStyleSheet(QStringLiteral(
            "padding:12px;background:#0b1220;color:#bfdbfe;border:1px solid #1d4ed8;border-radius:10px;"
            "font-family:'Monospace';"));
        summaryLayout->addWidget(m_summaryCommandLabel);
        summaryLayout->addStretch();
        addPage(summaryPage);

        QObject::connect(m_modeIsoRadio, &QRadioButton::toggled, this, [this](bool checked) {
            if (checked) {
                applySuggestedProfile();
            }
        });
        QObject::connect(m_modeImportRadio, &QRadioButton::toggled, this, [this](bool checked) {
            if (checked) {
                applySuggestedProfile();
            }
        });
        QObject::connect(m_modeTemplateRadio, &QRadioButton::toggled, this, [this](bool checked) {
            if (checked) {
                applySuggestedProfile();
            }
        });
        QObject::connect(m_modeCloneRadio, &QRadioButton::toggled, this, [this](bool checked) {
            if (checked) {
                applySuggestedProfile();
            }
        });
        QObject::connect(m_templateCombo, &QComboBox::currentTextChanged, this, [this](const QString &) {
            if (creationMode() == CreationMode::FromTemplate) {
                applySuggestedProfile();
            }
        });
        QObject::connect(m_cloneCombo, &QComboBox::currentTextChanged, this, [this](const QString &) {
            if (creationMode() == CreationMode::CloneExisting) {
                applySuggestedProfile();
            }
        });

        m_uiReady = true;
        applySuggestedProfile();
    }

    void updateSummary()
    {
        if (!m_summaryLabel || !m_summaryCommandLabel) {
            return;
        }
        QString modeText;
        QString sourceText;
        switch (creationMode()) {
        case CreationMode::IsoInstall:
            modeText = uiText(QStringLiteral("从镜像安装"), QStringLiteral("Install from image"));
            sourceText = normalizeIsoPath(m_isoPathEdit->text().trimmed());
            break;
        case CreationMode::ImportDisk:
            modeText = uiText(QStringLiteral("导入磁盘镜像"), QStringLiteral("Import disk image"));
            sourceText = normalizeIsoPath(m_isoPathEdit->text().trimmed());
            break;
        case CreationMode::FromTemplate:
            modeText = uiText(QStringLiteral("从模板创建"), QStringLiteral("Create from template"));
            sourceText = sourceName();
            break;
        case CreationMode::CloneExisting:
            modeText = uiText(QStringLiteral("克隆现有实例"), QStringLiteral("Clone existing instance"));
            sourceText = sourceName();
            break;
        }
        const QMap<QString, QString> profile = currentProfile();
        const QString guestDisplay = (creationMode() == CreationMode::IsoInstall || creationMode() == CreationMode::ImportDisk)
                                         ? currentGuestDisplayName()
                                         : guestDisplayName(profile.value(QStringLiteral("GUEST_OS_FAMILY"), QStringLiteral("android")),
                                                            profile.value(QStringLiteral("GUEST_OS_VARIANT"), QStringLiteral("android-x86_64")));
        const QString sourceDisplay = (sourceText.isEmpty() ? uiText(QStringLiteral("(无)"), QStringLiteral("(none)")) : sourceText).toHtmlEscaped();
        const QString nameDisplay = instanceName().isEmpty() ? uiText(QStringLiteral("(未填写)"), QStringLiteral("(empty)")) : instanceName().toHtmlEscaped();
        const QString diskText =
            (creationMode() == CreationMode::IsoInstall
                 ? QStringLiteral("%1 GiB").arg(m_diskSpin->value())
                 : (creationMode() == CreationMode::ImportDisk
                        ? uiText(QStringLiteral("按镜像自动推断（当前 %1 GiB）"),
                                 QStringLiteral("Auto-detected from image (currently %1 GiB)")).arg(m_diskSpin->value())
                        : uiText(QStringLiteral("%1 GiB（继承来源）"), QStringLiteral("%1 GiB (inherited from source)")).arg(m_diskSpin->value())));
        const QString qualityText = m_streamQualityCombo ? m_streamQualityCombo->currentText() : uiText(QStringLiteral("均衡"), QStringLiteral("Balanced"));
        const QString hardwareText = (creationMode() == CreationMode::IsoInstall || creationMode() == CreationMode::ImportDisk
                                          ? virtualHardwareLabel(currentVirtualHardwareProfile())
                                          : virtualHardwareLabel(profile.value(QStringLiteral("VIRTUAL_HW_PROFILE"),
                                                                               QStringLiteral("pc-q35-bios"))));
        const QString diskInterfaceText =
            (creationMode() == CreationMode::IsoInstall || creationMode() == CreationMode::ImportDisk
                 ? currentProfile().value(QStringLiteral("DISK_INTERFACE"),
                                          defaultDiskInterfaceForGuestFamily(currentGuestFamily()))
                 : profile.value(QStringLiteral("DISK_INTERFACE"),
                                 defaultDiskInterfaceForGuestFamily(profile.value(QStringLiteral("GUEST_OS_FAMILY"),
                                                                                QStringLiteral("android")))))
                .toUpper();
        const QString summary = uiText(QStringLiteral(
                                    "<div style='font-size:15px;font-weight:700;color:#f8fafc;margin-bottom:8px;'>创建配置总览</div>"
                                    "<table width='100%%' cellspacing='0' cellpadding='6' style='font-size:13px;'>"
                                    "<tr><td width='28%%' style='color:#93c5fd;'>创建方式</td><td>%1</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>来源</td><td>%2</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>客户机系统</td><td>%3</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>实例名称</td><td><b>%4</b></td></tr>"
                                    "<tr><td style='color:#93c5fd;'>CPU / 内存</td><td>%5 核 / %6 MiB</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>磁盘</td><td>%7</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>虚拟硬件</td><td>%8</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>磁盘接口</td><td>%9</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>显示 / 加速</td><td>%10 / %11</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>OpenGL</td><td>%12</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>分辨率</td><td>%13 × %14</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>控制画质</td><td>%15</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>VNC</td><td>Display %16（端口 %17）</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>ADB</td><td>%18，%19 → %20</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>额外端口转发</td><td>%21</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>GPU 设备</td><td>%22</td></tr>"
                                    "</table><div style='margin-top:12px;'>%23</div>"),
                                    QStringLiteral(
                                    "<div style='font-size:15px;font-weight:700;color:#f8fafc;margin-bottom:8px;'>Creation summary</div>"
                                    "<table width='100%%' cellspacing='0' cellpadding='6' style='font-size:13px;'>"
                                    "<tr><td width='28%%' style='color:#93c5fd;'>Creation mode</td><td>%1</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>Source</td><td>%2</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>Guest system</td><td>%3</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>Instance name</td><td><b>%4</b></td></tr>"
                                    "<tr><td style='color:#93c5fd;'>CPU / Memory</td><td>%5 cores / %6 MiB</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>Disk</td><td>%7</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>Virtual hardware</td><td>%8</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>Disk interface</td><td>%9</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>Display / Acceleration</td><td>%10 / %11</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>OpenGL</td><td>%12</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>Resolution</td><td>%13 × %14</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>Stream quality</td><td>%15</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>VNC</td><td>Display %16 (port %17)</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>ADB</td><td>%18, %19 → %20</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>Extra forwarding</td><td>%21</td></tr>"
                                    "<tr><td style='color:#93c5fd;'>GPU device</td><td>%22</td></tr>"
                                    "</table><div style='margin-top:12px;'>%23</div>"))
                                    .arg(modeText.toHtmlEscaped(),
                                         sourceDisplay,
                                         guestDisplay.toHtmlEscaped(),
                                         nameDisplay,
                                         QString::number(m_cpuSpin->value()),
                                         QString::number(m_memorySpin->value()),
                                         diskText.toHtmlEscaped(),
                                         hardwareText.toHtmlEscaped(),
                                         diskInterfaceText.toHtmlEscaped(),
                                         m_displayModeCombo->currentText().toHtmlEscaped(),
                                         m_accelModeCombo->currentText().toHtmlEscaped(),
                                         (m_displayGlCheck->isChecked() ? uiText(QStringLiteral("开启"), QStringLiteral("Enabled"))
                                                                        : uiText(QStringLiteral("关闭"), QStringLiteral("Disabled"))).toHtmlEscaped(),
                                         QString::number(m_displayWidthSpin->value()),
                                         QString::number(m_displayHeightSpin->value()),
                                         qualityText.toHtmlEscaped(),
                                         QString::number(m_vncDisplaySpin->value()),
                                         QString::number(5900 + m_vncDisplaySpin->value()),
                                         (m_adbEnabledCheck->isChecked() ? uiText(QStringLiteral("启用"), QStringLiteral("Enabled"))
                                                                        : uiText(QStringLiteral("关闭"), QStringLiteral("Disabled"))).toHtmlEscaped(),
                                         QString::number(m_adbHostPortSpin->value()),
                                         QString::number(m_adbGuestPortSpin->value()),
                                         (m_hostForwardEdit->text().trimmed().isEmpty() ? uiText(QStringLiteral("(无)"), QStringLiteral("(none)"))
                                                                                       : m_hostForwardEdit->text().trimmed())
                                             .toHtmlEscaped(),
                                         (m_gpuEdit->text().trimmed().isEmpty() ? QStringLiteral("VGA")
                                                                               : m_gpuEdit->text().trimmed())
                                             .toHtmlEscaped(),
                                         resourceAdviceHtml(currentResourceBudget(),
                                                            currentResourceAdvice(),
                                                            (creationMode() == CreationMode::IsoInstall || creationMode() == CreationMode::ImportDisk)
                                                                ? currentGuestFamily()
                                                                : profile.value(QStringLiteral("GUEST_OS_FAMILY"), QStringLiteral("android")),
                                                            true));
        m_summaryLabel->setText(summary);
        m_summaryCommandLabel->setText(uiText(QStringLiteral("执行命令预览：\nvm.sh %1"),
                                              QStringLiteral("Command preview:\nvm.sh %1")).arg(createCommandArguments().join(' ')));
    }

    CreateInstanceWizardDefaults m_defaults;
    bool m_uiReady = false;
    QList<QWidget *> m_stepCards;
    QList<QLabel *> m_stepIndexLabels;
    QList<QLabel *> m_stepTitleLabels;
    QList<QLabel *> m_stepDescLabels;
    QLabel *m_sideStatusLabel = nullptr;
    QRadioButton *m_modeIsoRadio = nullptr;
    QRadioButton *m_modeImportRadio = nullptr;
    QRadioButton *m_modeTemplateRadio = nullptr;
    QRadioButton *m_modeCloneRadio = nullptr;
    QComboBox *m_guestFamilyCombo = nullptr;
    QComboBox *m_guestVersionCombo = nullptr;
    QComboBox *m_guestMachineCombo = nullptr;
    QLabel *m_guestInfoLabel = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    QStackedWidget *m_sourceStack = nullptr;
    QLineEdit *m_isoPathEdit = nullptr;
    QLabel *m_sourceImageLabel = nullptr;
    QLabel *m_sourceImageTip = nullptr;
    QComboBox *m_templateCombo = nullptr;
    QComboBox *m_cloneCombo = nullptr;
    QSpinBox *m_cpuSpin = nullptr;
    QSpinBox *m_memorySpin = nullptr;
    QSpinBox *m_diskSpin = nullptr;
    QLabel *m_diskLabel = nullptr;
    QComboBox *m_displayModeCombo = nullptr;
    QComboBox *m_accelModeCombo = nullptr;
    QCheckBox *m_displayGlCheck = nullptr;
    QSpinBox *m_displayWidthSpin = nullptr;
    QSpinBox *m_displayHeightSpin = nullptr;
    QComboBox *m_streamQualityCombo = nullptr;
    QSpinBox *m_vncDisplaySpin = nullptr;
    QCheckBox *m_adbEnabledCheck = nullptr;
    QSpinBox *m_adbHostPortSpin = nullptr;
    QSpinBox *m_adbGuestPortSpin = nullptr;
    QLineEdit *m_hostForwardEdit = nullptr;
    QLineEdit *m_gpuEdit = nullptr;
    QLabel *m_resourceAdviceLabel = nullptr;
    QLabel *m_summaryLabel = nullptr;
    QLabel *m_summaryCommandLabel = nullptr;
};

class EmbeddedWebPage final : public QWebEnginePage
{
public:
    explicit EmbeddedWebPage(QObject *parent = nullptr)
        : QWebEnginePage(parent)
    {
    }

    std::function<void(const QString &)> consoleLogger;

protected:
    void javaScriptConsoleMessage(JavaScriptConsoleMessageLevel level,
                                  const QString &message,
                                  int lineNumber,
                                  const QString &sourceID) override
    {
        if (consoleLogger) {
            QString levelText;
            switch (level) {
            case QWebEnginePage::InfoMessageLevel:
                levelText = QStringLiteral("info");
                break;
            case QWebEnginePage::WarningMessageLevel:
                levelText = QStringLiteral("warn");
                break;
            case QWebEnginePage::ErrorMessageLevel:
                levelText = QStringLiteral("error");
                break;
            }
            consoleLogger(QStringLiteral("[%1] %2 (%3:%4)").arg(levelText, message, sourceID, QString::number(lineNumber)));
        }
        QWebEnginePage::javaScriptConsoleMessage(level, message, lineNumber, sourceID);
    }
};
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    m_repoRoot = detectRepoRoot();
    QSettings settings(QStringLiteral("and_vm"), QStringLiteral("Virtual Machine Manager"));
    uiLanguageCodeRef() = normalizeUiLanguageCode(settings.value(QStringLiteral("ui/language"),
                                                                 QStringLiteral("zh_CN")).toString());
    buildUi();
    refreshInstances();
}

void MainWindow::buildUi()
{
    auto *mainToolBar = addToolBar(uiText(QStringLiteral("主工具栏"), QStringLiteral("Main Toolbar")));
    mainToolBar->setObjectName(QStringLiteral("mainToolbar"));
    mainToolBar->setMovable(false);
    mainToolBar->setIconSize(QSize(18, 18));
    m_toolbarCreateAction = mainToolBar->addAction(style()->standardIcon(QStyle::SP_FileDialogNewFolder),
                                                   uiText(QStringLiteral("新建"), QStringLiteral("New")));
    m_toolbarRefreshAction = mainToolBar->addAction(style()->standardIcon(QStyle::SP_BrowserReload),
                                                    uiText(QStringLiteral("刷新"), QStringLiteral("Refresh")));
    mainToolBar->addSeparator();
    m_toolbarDeleteAction = mainToolBar->addAction(style()->standardIcon(QStyle::SP_TrashIcon),
                                                   uiText(QStringLiteral("删除"), QStringLiteral("Delete")));
    m_toolbarStartAction = mainToolBar->addAction(style()->standardIcon(QStyle::SP_MediaPlay),
                                                  uiText(QStringLiteral("启动"), QStringLiteral("Start")));
    m_toolbarStopAction = mainToolBar->addAction(style()->standardIcon(QStyle::SP_MediaStop),
                                                 uiText(QStringLiteral("停止"), QStringLiteral("Stop")));
    m_toolbarSuspendAction = mainToolBar->addAction(style()->standardIcon(QStyle::SP_MediaPause),
                                                    uiText(QStringLiteral("挂起"), QStringLiteral("Suspend")));
    m_toolbarResumeAction = mainToolBar->addAction(style()->standardIcon(QStyle::SP_BrowserReload),
                                                   uiText(QStringLiteral("恢复"), QStringLiteral("Resume")));
    m_toolbarStatusAction = mainToolBar->addAction(style()->standardIcon(QStyle::SP_FileDialogInfoView),
                                                   uiText(QStringLiteral("状态"), QStringLiteral("Status")));
    mainToolBar->addSeparator();
    m_toolbarSettingsAction = mainToolBar->addAction(style()->standardIcon(QStyle::SP_FileDialogDetailedView),
                                                     uiText(QStringLiteral("设置"), QStringLiteral("Settings")));

    auto *central = new QWidget(this);
    auto *rootLayout = new QHBoxLayout(central);
    rootLayout->setContentsMargins(6, 6, 6, 6);
    rootLayout->setSpacing(6);

    auto *mainSplitter = new QSplitter(Qt::Horizontal, this);

    auto *leftPanel = new QWidget(this);
    auto *leftLayout = new QVBoxLayout(leftPanel);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(8);

    auto *sectionHeader = new QWidget(leftPanel);
    auto *sectionHeaderLayout = new QVBoxLayout(sectionHeader);
    sectionHeaderLayout->setContentsMargins(12, 12, 12, 12);
    sectionHeaderLayout->setSpacing(8);
    sectionHeader->setStyleSheet(QStringLiteral("background:#1a1f27;border:1px solid #2a2f38;border-radius:8px;"));
    auto *sectionTitleLabel = new QLabel(uiText(QStringLiteral("实例"), QStringLiteral("Instances")), sectionHeader);
    sectionTitleLabel->setStyleSheet(QStringLiteral("font-size:18px;font-weight:700;"));
    sectionHeaderLayout->addWidget(sectionTitleLabel);

    auto *currentVmCard = new QFrame(sectionHeader);
    currentVmCard->setStyleSheet(QStringLiteral("background:#111827;border:1px solid #243041;border-radius:10px;"));
    auto *currentVmLayout = new QHBoxLayout(currentVmCard);
    currentVmLayout->setContentsMargins(10, 8, 10, 8);
    currentVmLayout->setSpacing(8);
    auto *currentVmTextWrap = new QWidget(currentVmCard);
    auto *currentVmTextLayout = new QVBoxLayout(currentVmTextWrap);
    currentVmTextLayout->setContentsMargins(0, 0, 0, 0);
    currentVmTextLayout->setSpacing(2);
    auto *currentVmTitle = new QLabel(uiText(QStringLiteral("当前实例"), QStringLiteral("Current instance")), currentVmTextWrap);
    currentVmTitle->setStyleSheet(QStringLiteral("font-size:12px;color:#9aa5b1;"));
    m_leftCurrentInstanceLabel = new QLabel(uiText(QStringLiteral("未选择实例"), QStringLiteral("No instance selected")), currentVmTextWrap);
    m_leftCurrentInstanceLabel->setStyleSheet(QStringLiteral("font-size:14px;font-weight:700;color:#f8fafc;"));
    currentVmTextLayout->addWidget(currentVmTitle);
    currentVmTextLayout->addWidget(m_leftCurrentInstanceLabel);
    m_leftCurrentStatusLabel = new QLabel(statusDisplayText(QStringLiteral("stopped")), currentVmCard);
    m_leftCurrentStatusLabel->setAlignment(Qt::AlignCenter);
    m_leftCurrentStatusLabel->setMinimumWidth(74);
    m_leftCurrentStatusLabel->setStyleSheet(statusBadgeStyle(QStringLiteral("stopped")));
    currentVmLayout->addWidget(currentVmTextWrap, 1);
    currentVmLayout->addWidget(m_leftCurrentStatusLabel, 0, Qt::AlignRight | Qt::AlignVCenter);
    sectionHeaderLayout->addWidget(currentVmCard);
    leftLayout->addWidget(sectionHeader);

    auto createShellCard = [](const QString &title, const QString &subtitle, QWidget *parent) {
        auto *card = new QFrame(parent);
        card->setFrameShape(QFrame::NoFrame);
        card->setStyleSheet(QStringLiteral(
            "QFrame {background:#121821;border:1px solid #243041;border-radius:12px;}"
            "QLabel[cardRole='title'] {font-size:15px;font-weight:700;color:#f8fafc;}"
            "QLabel[cardRole='subtitle'] {color:#94a3b8;font-size:12px;}"));
        auto *layout = new QVBoxLayout(card);
        layout->setContentsMargins(14, 14, 14, 14);
        layout->setSpacing(10);

        auto *titleLabel = new QLabel(title, card);
        titleLabel->setProperty("cardRole", QStringLiteral("title"));
        layout->addWidget(titleLabel);

        if (!subtitle.isEmpty()) {
            auto *subtitleLabel = new QLabel(subtitle, card);
            subtitleLabel->setProperty("cardRole", QStringLiteral("subtitle"));
            subtitleLabel->setWordWrap(true);
            layout->addWidget(subtitleLabel);
        }

        return qMakePair(card, layout);
    };

    const auto repoCard =
        createShellCard(uiText(QStringLiteral("工作目录"), QStringLiteral("Workspace")),
                        uiText(QStringLiteral("当前项目仓库与脚本运行入口。"), QStringLiteral("Current project repository and script entry point.")),
                        leftPanel);
    m_repoLabel = new QLabel(uiText(QStringLiteral("仓库目录: %1"), QStringLiteral("Repository: %1")).arg(m_repoRoot), repoCard.first);
    m_repoLabel->setWordWrap(true);
    m_repoLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_repoLabel->setStyleSheet(QStringLiteral("color:#dbeafe;background:transparent;"));
    repoCard.second->addWidget(m_repoLabel);
    leftLayout->addWidget(repoCard.first);

    const auto summaryCard =
        createShellCard(uiText(QStringLiteral("实例概览"), QStringLiteral("Instance overview")),
                        uiText(QStringLiteral("快速查看当前所有实例的状态分布。"), QStringLiteral("Quickly view the status distribution of all instances.")),
                        leftPanel);
    auto *summaryGrid = new QGridLayout();
    summaryGrid->setHorizontalSpacing(10);
    summaryGrid->setVerticalSpacing(10);
    auto createStatCard = [](const QString &title, const QString &accent, QWidget *parent) {
        auto *card = new QWidget(parent);
        card->setStyleSheet(QStringLiteral("background:#1a1f27;border:1px solid #2a2f38;border-radius:8px;"));
        auto *layout = new QVBoxLayout(card);
        layout->setContentsMargins(12, 10, 12, 10);
        layout->setSpacing(4);
        auto *titleLabel = new QLabel(title, card);
        titleLabel->setStyleSheet(QStringLiteral("color:#9aa5b1;font-size:12px;"));
        auto *valueLabel = new QLabel(QStringLiteral("0"), card);
        valueLabel->setStyleSheet(QStringLiteral("font-size:24px;font-weight:700;color:%1;").arg(accent));
        layout->addWidget(titleLabel);
        layout->addWidget(valueLabel);
        layout->addStretch();
        return qMakePair(card, valueLabel);
    };
    const auto totalCard = createStatCard(uiText(QStringLiteral("总实例"), QStringLiteral("Total")), QStringLiteral("#5dade2"), summaryCard.first);
    const auto runningCard = createStatCard(uiText(QStringLiteral("运行中"), QStringLiteral("Running")), QStringLiteral("#2ecc71"), summaryCard.first);
    const auto suspendedCard = createStatCard(uiText(QStringLiteral("已挂起"), QStringLiteral("Suspended")), QStringLiteral("#3498db"), summaryCard.first);
    const auto stoppedCard = createStatCard(uiText(QStringLiteral("已停止"), QStringLiteral("Stopped")), QStringLiteral("#c7d0d9"), summaryCard.first);
    const auto uninstalledCard = createStatCard(uiText(QStringLiteral("未安装"), QStringLiteral("Uninstalled")), QStringLiteral("#f39c12"), summaryCard.first);
    m_totalCountLabel = totalCard.second;
    m_runningCountLabel = runningCard.second;
    m_suspendedCountLabel = suspendedCard.second;
    m_stoppedCountLabel = stoppedCard.second;
    m_uninstalledCountLabel = uninstalledCard.second;
    summaryGrid->addWidget(totalCard.first, 0, 0);
    summaryGrid->addWidget(runningCard.first, 0, 1);
    summaryGrid->addWidget(suspendedCard.first, 0, 2);
    summaryGrid->addWidget(stoppedCard.first, 1, 0);
    summaryGrid->addWidget(uninstalledCard.first, 1, 1);
    summaryCard.second->addLayout(summaryGrid);
    leftLayout->addWidget(summaryCard.first);

    const auto instanceListCard =
        createShellCard(uiText(QStringLiteral("实例列表"), QStringLiteral("Instance list")),
                        uiText(QStringLiteral("支持搜索、状态筛选、多选和右键系统管理。"), QStringLiteral("Supports search, status filtering, multi-select, and right-click management.")),
                        leftPanel);
    auto *instanceListLayout = instanceListCard.second;
    auto *filterLayout = new QHBoxLayout();
    m_searchEdit = new QLineEdit(instanceListCard.first);
    m_searchEdit->setPlaceholderText(uiText(QStringLiteral("搜索实例名 / 磁盘路径"),
                                            QStringLiteral("Search instance name / disk path")));
    m_searchEdit->setClearButtonEnabled(true);
    m_statusFilterCombo = new QComboBox(instanceListCard.first);
    m_statusFilterCombo->addItem(uiText(QStringLiteral("全部状态"), QStringLiteral("All statuses")), QString());
    m_statusFilterCombo->addItem(statusDisplayText(QStringLiteral("running")), QStringLiteral("running"));
    m_statusFilterCombo->addItem(statusDisplayText(QStringLiteral("suspended")), QStringLiteral("suspended"));
    m_statusFilterCombo->addItem(statusDisplayText(QStringLiteral("stopped")), QStringLiteral("stopped"));
    m_statusFilterCombo->addItem(statusDisplayText(QStringLiteral("uninstalled")), QStringLiteral("uninstalled"));
    filterLayout->addWidget(m_searchEdit, 1);
    filterLayout->addWidget(m_statusFilterCombo);
    instanceListLayout->addLayout(filterLayout);

    m_table = new QTableWidget(instanceListCard.first);
    m_table->setColumnCount(6);
    m_table->setHorizontalHeaderLabels(
        {uiText(QStringLiteral("实例名"), QStringLiteral("Name")),
         uiText(QStringLiteral("状态"), QStringLiteral("Status")),
         uiText(QStringLiteral("系统"), QStringLiteral("Guest")),
         QStringLiteral("ADB"),
         QStringLiteral("VNC"),
         uiText(QStringLiteral("磁盘"), QStringLiteral("Disk"))});
    m_table->setShowGrid(false);
    m_table->setAlternatingRowColors(true);
    m_table->setWordWrap(false);
    m_table->verticalHeader()->hide();
    m_table->verticalHeader()->setDefaultSectionSize(38);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    m_table->setSortingEnabled(false);
    instanceListLayout->addWidget(m_table);
    leftLayout->addWidget(instanceListCard.first, 1);

    auto *detailsWidget = new QWidget(this);
    auto *detailsLayout = new QVBoxLayout(detailsWidget);
    detailsLayout->setContentsMargins(8, 8, 8, 8);
    detailsLayout->setSpacing(10);

    const auto detailsOverviewCard =
        createShellCard(uiText(QStringLiteral("实例总览"), QStringLiteral("Instance overview")),
                        uiText(QStringLiteral("查看当前实例的运行状态、路径和实时资源信息。"),
                               QStringLiteral("View runtime state, paths, and live resource metrics for the current instance.")),
                        detailsWidget);
    auto *detailsOverviewGrid = new QGridLayout();
    detailsOverviewGrid->setHorizontalSpacing(14);
    detailsOverviewGrid->setVerticalSpacing(10);

    m_instanceNameLabel = new QLabel(QStringLiteral("-"), detailsOverviewCard.first);
    m_instanceNameLabel->setStyleSheet(QStringLiteral("font-size:18px;font-weight:800;color:#f8fafc;"));
    m_runtimeStateLabel = new QLabel(QStringLiteral("-"), detailsOverviewCard.first);
    m_pidLabel = new QLabel(QStringLiteral("-"), detailsOverviewCard.first);
    m_cpuUsageLabel = new QLabel(QStringLiteral("-"), detailsOverviewCard.first);
    m_rssLabel = new QLabel(QStringLiteral("-"), detailsOverviewCard.first);
    m_vszLabel = new QLabel(QStringLiteral("-"), detailsOverviewCard.first);
    m_threadsLabel = new QLabel(QStringLiteral("-"), detailsOverviewCard.first);
    m_elapsedLabel = new QLabel(QStringLiteral("-"), detailsOverviewCard.first);
    m_processStateLabel = new QLabel(QStringLiteral("-"), detailsOverviewCard.first);
    m_guestNetRxLabel = new QLabel(QStringLiteral("-"), detailsOverviewCard.first);
    m_guestNetTxLabel = new QLabel(QStringLiteral("-"), detailsOverviewCard.first);
    m_guestMemoryLabel = new QLabel(QStringLiteral("-"), detailsOverviewCard.first);
    m_guestProcessCountLabel = new QLabel(QStringLiteral("-"), detailsOverviewCard.first);
    m_guestMetricsStatusLabel = new QLabel(guestMetricsStatusText(QString(), QString()), detailsOverviewCard.first);
    m_guestMetricsStatusLabel->setWordWrap(true);
    m_guestMetricsStatusLabel->setStyleSheet(QStringLiteral("color:#94a3b8;font-size:12px;"));
    m_guestTypeLabel = new QLabel(QStringLiteral("-"), detailsOverviewCard.first);
    m_guestTypeLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_guestTypeLabel->setWordWrap(true);
    m_diskInterfaceLabel = new QLabel(QStringLiteral("-"), detailsOverviewCard.first);
    m_diskInterfaceLabel->setStyleSheet(QStringLiteral("color:#dbeafe;font-weight:700;"));
    m_configPathLabel = new QLabel(QStringLiteral("-"), detailsOverviewCard.first);
    m_configPathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_configPathLabel->setWordWrap(true);
    m_diskPathLabel = new QLabel(QStringLiteral("-"), detailsOverviewCard.first);
    m_diskPathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_diskPathLabel->setWordWrap(true);
    m_vncPortLabel = new QLabel(QStringLiteral("-"), detailsOverviewCard.first);
    m_vncPortLabel->setStyleSheet(QStringLiteral("color:#bfdbfe;font-weight:700;"));

    auto createInfoCaption = [](const QString &title, QWidget *parent) {
        auto *label = new QLabel(title, parent);
        label->setStyleSheet(QStringLiteral("color:#94a3b8;font-size:12px;font-weight:600;"));
        return label;
    };
    auto createInfoValueBox = [](QWidget *parent) {
        auto *box = new QFrame(parent);
        box->setStyleSheet(QStringLiteral("background:#111827;border:1px solid #243041;border-radius:10px;"));
        auto *layout = new QVBoxLayout(box);
        layout->setContentsMargins(10, 8, 10, 8);
        layout->setSpacing(4);
        return qMakePair(box, layout);
    };

    const auto nameBox = createInfoValueBox(detailsOverviewCard.first);
    nameBox.second->addWidget(createInfoCaption(uiText(QStringLiteral("实例名"), QStringLiteral("Instance")), nameBox.first));
    nameBox.second->addWidget(m_instanceNameLabel);

    const auto stateBox = createInfoValueBox(detailsOverviewCard.first);
    stateBox.second->addWidget(createInfoCaption(uiText(QStringLiteral("运行状态"), QStringLiteral("Runtime state")), stateBox.first));
    stateBox.second->addWidget(m_runtimeStateLabel, 0, Qt::AlignLeft);

    const auto guestBox = createInfoValueBox(detailsOverviewCard.first);
    guestBox.second->addWidget(createInfoCaption(uiText(QStringLiteral("客户机 / 磁盘接口"), QStringLiteral("Guest / disk interface")), guestBox.first));
    guestBox.second->addWidget(m_guestTypeLabel);
    guestBox.second->addWidget(m_diskInterfaceLabel);

    const auto pidBox = createInfoValueBox(detailsOverviewCard.first);
    pidBox.second->addWidget(createInfoCaption(uiText(QStringLiteral("QEMU 进程"), QStringLiteral("QEMU process")), pidBox.first));
    auto *pidMetricsWrap = new QWidget(pidBox.first);
    auto *pidMetricsLayout = new QHBoxLayout(pidMetricsWrap);
    pidMetricsLayout->setContentsMargins(0, 0, 0, 0);
    pidMetricsLayout->setSpacing(12);
    const auto createMetricItem = [](const QString &title, QLabel *valueLabel, QWidget *parent) {
        auto *wrap = new QFrame(parent);
        wrap->setStyleSheet(QStringLiteral("background:#0f141b;border:1px solid #1f2a37;border-radius:8px;"));
        auto *layout = new QVBoxLayout(wrap);
        layout->setContentsMargins(8, 6, 8, 6);
        layout->setSpacing(2);
        auto *titleLabel = new QLabel(title, wrap);
        titleLabel->setStyleSheet(QStringLiteral("color:#94a3b8;font-size:11px;font-weight:600;"));
        valueLabel->setStyleSheet(QStringLiteral("font-size:14px;font-weight:700;color:#f8fafc;"));
        layout->addWidget(titleLabel);
        layout->addWidget(valueLabel);
        return wrap;
    };
    pidMetricsLayout->addWidget(createMetricItem(QStringLiteral("PID"), m_pidLabel, pidMetricsWrap));
    pidMetricsLayout->addWidget(createMetricItem(QStringLiteral("CPU"), m_cpuUsageLabel, pidMetricsWrap));
    pidMetricsLayout->addWidget(createMetricItem(QStringLiteral("RSS"), m_rssLabel, pidMetricsWrap));
    pidMetricsLayout->addWidget(createMetricItem(QStringLiteral("VSZ"), m_vszLabel, pidMetricsWrap));
    pidMetricsLayout->addWidget(createMetricItem(uiText(QStringLiteral("线程"), QStringLiteral("Threads")), m_threadsLabel, pidMetricsWrap));
    pidMetricsLayout->addWidget(createMetricItem(uiText(QStringLiteral("运行时长"), QStringLiteral("Uptime")), m_elapsedLabel, pidMetricsWrap));
    pidMetricsLayout->addWidget(createMetricItem(uiText(QStringLiteral("进程状态"), QStringLiteral("Process state")), m_processStateLabel, pidMetricsWrap));
    pidMetricsLayout->addStretch();
    pidBox.second->addWidget(pidMetricsWrap);

    const auto guestMetricsBox = createInfoValueBox(detailsOverviewCard.first);
    guestMetricsBox.second->addWidget(createInfoCaption(uiText(QStringLiteral("客户机网速 / 内存 / 进程"),
                                                               QStringLiteral("Guest network / memory / process")),
                                                        guestMetricsBox.first));
    auto *guestMetricsWrap = new QWidget(guestMetricsBox.first);
    auto *guestMetricsLayout = new QHBoxLayout(guestMetricsWrap);
    guestMetricsLayout->setContentsMargins(0, 0, 0, 0);
    guestMetricsLayout->setSpacing(12);
    guestMetricsLayout->addWidget(createMetricItem(uiText(QStringLiteral("下载"), QStringLiteral("Download")), m_guestNetRxLabel, guestMetricsWrap));
    guestMetricsLayout->addWidget(createMetricItem(uiText(QStringLiteral("上传"), QStringLiteral("Upload")), m_guestNetTxLabel, guestMetricsWrap));
    guestMetricsLayout->addWidget(createMetricItem(uiText(QStringLiteral("客户机内存"), QStringLiteral("Guest memory")), m_guestMemoryLabel, guestMetricsWrap));
    guestMetricsLayout->addWidget(createMetricItem(uiText(QStringLiteral("进程数"), QStringLiteral("Processes")), m_guestProcessCountLabel, guestMetricsWrap));
    guestMetricsLayout->addStretch();
    guestMetricsBox.second->addWidget(guestMetricsWrap);
    guestMetricsBox.second->addWidget(m_guestMetricsStatusLabel);

    const auto pathBox = createInfoValueBox(detailsOverviewCard.first);
    pathBox.second->addWidget(createInfoCaption(uiText(QStringLiteral("路径信息"), QStringLiteral("Paths")), pathBox.first));
    pathBox.second->addWidget(m_configPathLabel);
    pathBox.second->addWidget(m_diskPathLabel);

    const auto connectBox = createInfoValueBox(detailsOverviewCard.first);
    connectBox.second->addWidget(createInfoCaption(uiText(QStringLiteral("连接信息"), QStringLiteral("Connections")), connectBox.first));
    connectBox.second->addWidget(m_vncPortLabel);

    detailsOverviewGrid->addWidget(nameBox.first, 0, 0);
    detailsOverviewGrid->addWidget(stateBox.first, 0, 1);
    detailsOverviewGrid->addWidget(guestBox.first, 1, 0);
    detailsOverviewGrid->addWidget(connectBox.first, 1, 1);
    detailsOverviewGrid->addWidget(pidBox.first, 2, 0, 1, 2);
    detailsOverviewGrid->addWidget(guestMetricsBox.first, 3, 0, 1, 2);
    detailsOverviewGrid->addWidget(pathBox.first, 4, 0, 1, 2);
    detailsOverviewCard.second->addLayout(detailsOverviewGrid);
    detailsLayout->addWidget(detailsOverviewCard.first);

    const auto editableCard =
        createShellCard(uiText(QStringLiteral("可编辑配置"), QStringLiteral("Editable configuration")),
                        uiText(QStringLiteral("修改安装镜像、CPU、内存、图形和网络参数。"),
                               QStringLiteral("Modify the install image, CPU, memory, graphics, and network parameters.")),
                        detailsWidget);
    auto *form = new QFormLayout();
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    form->setFormAlignment(Qt::AlignTop);
    form->setHorizontalSpacing(14);
    form->setVerticalSpacing(10);

    m_guestFamilyConfigCombo = new QComboBox(editableCard.first);
    m_guestFamilyConfigCombo->addItem(QStringLiteral("Android"), QStringLiteral("android"));
    m_guestFamilyConfigCombo->addItem(QStringLiteral("Linux"), QStringLiteral("linux"));
    m_guestFamilyConfigCombo->addItem(QStringLiteral("Windows"), QStringLiteral("windows"));
    m_guestVariantConfigCombo = new QComboBox(editableCard.first);
    populateGuestVariantCombo(m_guestVariantConfigCombo, QStringLiteral("android"), QStringLiteral("android-x86_64"));
    m_virtualHardwareCombo = new QComboBox(editableCard.first);
    populateVirtualHardwareCombo(m_virtualHardwareCombo, QStringLiteral("android-x86_64"), QStringLiteral("pc-q35-bios"));
    m_diskInterfaceCombo = new QComboBox(editableCard.first);
    populateDiskInterfaceCombo(m_diskInterfaceCombo, QStringLiteral("virtio"));
    m_isoPathEdit = new QLineEdit(editableCard.first);
    m_cpuSpin = new QSpinBox(editableCard.first);
    m_cpuSpin->setRange(1, 128);
    m_memorySpin = new QSpinBox(editableCard.first);
    m_memorySpin->setRange(256, 262144);
    m_memorySpin->setSingleStep(256);
    m_diskSpin = new QSpinBox(editableCard.first);
    m_diskSpin->setRange(1, 2048);
    m_resolutionPresetCombo = new QComboBox(editableCard.first);
    for (const auto &preset : resolutionPresets()) {
        m_resolutionPresetCombo->addItem(preset.first, preset.second);
    }
    m_displayWidthSpin = new QSpinBox(editableCard.first);
    m_displayWidthSpin->setRange(640, 7680);
    m_displayWidthSpin->setSingleStep(160);
    m_displayHeightSpin = new QSpinBox(editableCard.first);
    m_displayHeightSpin->setRange(480, 4320);
    m_displayHeightSpin->setSingleStep(90);
    m_displayModeCombo = new QComboBox(editableCard.first);
    m_displayModeCombo->addItems({QStringLiteral("auto"), QStringLiteral("gtk"), QStringLiteral("vnc")});
    m_accelModeCombo = new QComboBox(editableCard.first);
    m_accelModeCombo->addItems({QStringLiteral("auto"), QStringLiteral("kvm"), QStringLiteral("tcg")});
    m_displayGlCheck = new QCheckBox(uiText(QStringLiteral("启用 GL"), QStringLiteral("Enable GL")), editableCard.first);
    m_streamQualityCombo = new QComboBox(editableCard.first);
    for (const StreamQualityProfile &profile : streamQualityProfiles()) {
        m_streamQualityCombo->addItem(QString::fromUtf8(profile.label), QString::fromLatin1(profile.key));
    }
    m_vncDisplaySpin = new QSpinBox(editableCard.first);
    m_vncDisplaySpin->setRange(0, 99);
    m_adbEnabledCheck = new QCheckBox(uiText(QStringLiteral("启用 ADB 转发"), QStringLiteral("Enable ADB forwarding")), editableCard.first);
    m_adbHostPortSpin = new QSpinBox(editableCard.first);
    m_adbHostPortSpin->setRange(1, 65535);
    m_adbGuestPortSpin = new QSpinBox(editableCard.first);
    m_adbGuestPortSpin->setRange(1, 65535);
    auto *hostForwardRow = new QWidget(editableCard.first);
    auto *hostForwardRowLayout = new QHBoxLayout(hostForwardRow);
    hostForwardRowLayout->setContentsMargins(0, 0, 0, 0);
    hostForwardRowLayout->setSpacing(8);
    m_hostForwardEdit = new QLineEdit(hostForwardRow);
    m_hostForwardEdit->setPlaceholderText(hostForwardPlaceholderText());
    m_hostForwardEdit->setToolTip(uiText(QStringLiteral("支持固定映射，如 8080:80；也支持直接写 80 443（默认 auto），或写 auto:80。"),
                                         QStringLiteral("Supports fixed mappings such as 8080:80, direct guest ports like 80 443 (default auto), or auto:80.")));
    auto *hostForwardRandomButton = new QPushButton(uiText(QStringLiteral("随机生成"), QStringLiteral("Randomize")), hostForwardRow);
    hostForwardRowLayout->addWidget(m_hostForwardEdit, 1);
    hostForwardRowLayout->addWidget(hostForwardRandomButton);
    installHostForwardRandomizeButton(hostForwardRandomButton,
                                      m_hostForwardEdit,
                                      this,
                                      [this](QString *errorMessage) -> QList<int> {
                                          const QString family = m_guestFamilyConfigCombo
                                                                     ? m_guestFamilyConfigCombo->currentData().toString()
                                                                     : m_currentGuestFamily;
                                          if (!isAndroidGuestFamily(family)) {
                                              if (errorMessage) {
                                                  *errorMessage = uiText(
                                                      QStringLiteral("当前仅支持对运行中的 Android 实例自动探测客户机端口。"),
                                                      QStringLiteral("Automatic guest port detection is currently only supported for running Android instances."));
                                              }
                                              return {};
                                          }
                                          if (!m_adbEnabledCheck || !m_adbEnabledCheck->isChecked()) {
                                              if (errorMessage) {
                                                  *errorMessage = uiText(QStringLiteral("当前实例未启用 ADB 转发，无法自动探测。"),
                                                                         QStringLiteral("ADB forwarding is not enabled for the current instance, so automatic detection is unavailable."));
                                              }
                                              return {};
                                          }
                                          return discoverAndroidGuestListeningPorts(m_adbHostPortSpin ? m_adbHostPortSpin->value() : 0,
                                                                                   m_adbGuestPortSpin ? m_adbGuestPortSpin->value() : 0,
                                                                                   errorMessage);
                                      });
    m_gpuEdit = new QLineEdit(editableCard.first);

    form->addRow(uiText(QStringLiteral("系统家族"), QStringLiteral("Guest family")), m_guestFamilyConfigCombo);
    form->addRow(uiText(QStringLiteral("系统版本"), QStringLiteral("Guest version")), m_guestVariantConfigCombo);
    form->addRow(uiText(QStringLiteral("虚拟硬件"), QStringLiteral("Virtual hardware")), m_virtualHardwareCombo);
    form->addRow(uiText(QStringLiteral("磁盘接口"), QStringLiteral("Disk interface")), m_diskInterfaceCombo);
    form->addRow(uiText(QStringLiteral("镜像路径"), QStringLiteral("Image path")), m_isoPathEdit);
    form->addRow(uiText(QStringLiteral("CPU 核数"), QStringLiteral("CPU cores")), m_cpuSpin);
    form->addRow(uiText(QStringLiteral("内存(MiB)"), QStringLiteral("Memory (MiB)")), m_memorySpin);
    form->addRow(uiText(QStringLiteral("磁盘大小(GiB)"), QStringLiteral("Disk size (GiB)")), m_diskSpin);
    form->addRow(uiText(QStringLiteral("分辨率预设"), QStringLiteral("Resolution preset")), m_resolutionPresetCombo);
    form->addRow(uiText(QStringLiteral("显示模式"), QStringLiteral("Display mode")), m_displayModeCombo);
    form->addRow(uiText(QStringLiteral("加速模式"), QStringLiteral("Acceleration")), m_accelModeCombo);
    form->addRow(QStringLiteral("OpenGL"), m_displayGlCheck);
    form->addRow(uiText(QStringLiteral("分辨率宽度"), QStringLiteral("Display width")), m_displayWidthSpin);
    form->addRow(uiText(QStringLiteral("分辨率高度"), QStringLiteral("Display height")), m_displayHeightSpin);
    form->addRow(uiText(QStringLiteral("控制画质"), QStringLiteral("Stream quality")), m_streamQualityCombo);
    form->addRow(QStringLiteral("VNC Display"), m_vncDisplaySpin);
    form->addRow(uiText(QStringLiteral("ADB 转发"), QStringLiteral("ADB forwarding")), m_adbEnabledCheck);
    form->addRow(uiText(QStringLiteral("ADB 主机端口"), QStringLiteral("ADB host port")), m_adbHostPortSpin);
    form->addRow(uiText(QStringLiteral("ADB Guest 端口"), QStringLiteral("ADB guest port")), m_adbGuestPortSpin);
    form->addRow(uiText(QStringLiteral("额外端口转发"), QStringLiteral("Extra port forwarding")), hostForwardRow);
    form->addRow(uiText(QStringLiteral("GPU 设备"), QStringLiteral("GPU device")), m_gpuEdit);
    editableCard.second->addLayout(form);
    m_guestConfigHelpLabel = new QLabel(editableCard.first);
    m_guestConfigHelpLabel->setWordWrap(true);
    m_guestConfigHelpLabel->setTextFormat(Qt::RichText);
    m_guestConfigHelpLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_guestConfigHelpLabel->setStyleSheet(QStringLiteral(
        "padding:12px;background:#0f172a;border:1px solid #243041;border-radius:10px;color:#cbd5e1;"));
    editableCard.second->addWidget(m_guestConfigHelpLabel);
    m_resourceAdvisoryLabel = new QLabel(editableCard.first);
    m_resourceAdvisoryLabel->setWordWrap(true);
    m_resourceAdvisoryLabel->setTextFormat(Qt::RichText);
    m_resourceAdvisoryLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_resourceAdvisoryLabel->setStyleSheet(
        QStringLiteral("padding:12px;background:#0b1220;border:1px solid #1d4ed8;border-radius:10px;color:#cbd5e1;"));
    editableCard.second->addWidget(m_resourceAdvisoryLabel);
    detailsLayout->addWidget(editableCard.first);

    connect(m_guestFamilyConfigCombo,
            &QComboBox::currentTextChanged,
            this,
            [this](const QString &) {
                const QString family = m_guestFamilyConfigCombo ? m_guestFamilyConfigCombo->currentData().toString()
                                                                : QStringLiteral("android");
                populateGuestVariantCombo(m_guestVariantConfigCombo, family);
                if (m_diskInterfaceCombo) {
                    const QString currentDiskInterface = m_diskInterfaceCombo->currentData().toString();
                    const QString defaultCurrent = defaultDiskInterfaceForGuestFamily(m_currentGuestFamily);
                    if (currentDiskInterface.isEmpty()
                        || currentDiskInterface == defaultCurrent
                        || currentDiskInterface == defaultDiskInterfaceForGuestFamily(QStringLiteral("android"))
                        || currentDiskInterface == defaultDiskInterfaceForGuestFamily(QStringLiteral("windows"))) {
                        populateDiskInterfaceCombo(m_diskInterfaceCombo, defaultDiskInterfaceForGuestFamily(family));
                    }
                }
                updateGuestConfigHelpText();
                updateCurrentResourceAdvisory();
            });
    connect(m_guestVariantConfigCombo,
            &QComboBox::currentTextChanged,
            this,
            [this](const QString &) {
                const QString variant =
                    m_guestVariantConfigCombo ? m_guestVariantConfigCombo->currentData().toString() : QStringLiteral("android-x86_64");
                populateVirtualHardwareCombo(m_virtualHardwareCombo, variant, m_currentVirtualHardwareProfile);
                const GuestVersionDefinition definition = guestVersionDefinitionForVariant(variant);
                if (m_diskInterfaceCombo) {
                    const QString currentDiskInterface = m_diskInterfaceCombo->currentData().toString();
                    const QString preferredInterface =
                        definition.diskInterface.isEmpty() ? defaultDiskInterfaceForGuestFamily(definition.family)
                                                           : definition.diskInterface;
                    if (currentDiskInterface.isEmpty()
                        || currentDiskInterface == defaultDiskInterfaceForGuestFamily(m_currentGuestFamily)
                        || currentDiskInterface == defaultDiskInterfaceForGuestFamily(definition.family)
                        || currentDiskInterface == QStringLiteral("ide")
                        || currentDiskInterface == QStringLiteral("virtio")) {
                        populateDiskInterfaceCombo(m_diskInterfaceCombo, preferredInterface);
                    }
                }
                updateGuestConfigHelpText();
                updateCurrentResourceAdvisory();
            });
    connect(m_virtualHardwareCombo,
            &QComboBox::currentTextChanged,
            this,
            [this](const QString &) {
                updateGuestConfigHelpText();
                updateCurrentResourceAdvisory();
            });
    connect(m_cpuSpin, qOverload<int>(&QSpinBox::valueChanged), this, [this](int) { updateCurrentResourceAdvisory(); });
    connect(m_memorySpin, qOverload<int>(&QSpinBox::valueChanged), this, [this](int) { updateCurrentResourceAdvisory(); });

    const auto actionsCard =
        createShellCard(uiText(QStringLiteral("管理动作"), QStringLiteral("Management actions")),
                        uiText(QStringLiteral("保存配置、日志、备份和快照等管理动作统一放在这里。"),
                               QStringLiteral("Configuration saving, logs, backups, and snapshots are grouped here.")),
                        detailsWidget);
    auto *detailsButtonLayout = new QGridLayout();
    detailsButtonLayout->setHorizontalSpacing(10);
    detailsButtonLayout->setVerticalSpacing(10);
    m_saveConfigButton = new QPushButton(uiText(QStringLiteral("保存配置"), QStringLiteral("Save config")), actionsCard.first);
    m_optimizeConfigButton = new QPushButton(uiText(QStringLiteral("一键优化资源"), QStringLiteral("Optimize resources")), actionsCard.first);
    m_suspendButton = new QPushButton(uiText(QStringLiteral("挂起实例"), QStringLiteral("Suspend")), actionsCard.first);
    m_resumeButton = new QPushButton(uiText(QStringLiteral("恢复实例"), QStringLiteral("Resume")), actionsCard.first);
    m_installApkButton = new QPushButton(uiText(QStringLiteral("安装 APK"), QStringLiteral("Install APK")), actionsCard.first);
    m_backupButton = new QPushButton(uiText(QStringLiteral("备份实例"), QStringLiteral("Backup")), actionsCard.first);
    m_restoreBackupButton = new QPushButton(uiText(QStringLiteral("恢复备份"), QStringLiteral("Restore backup")), actionsCard.first);
    m_exportPackageButton = new QPushButton(uiText(QStringLiteral("导出实例包"), QStringLiteral("Export package")), actionsCard.first);
    m_importPackageButton = new QPushButton(uiText(QStringLiteral("导入实例包"), QStringLiteral("Import package")), actionsCard.first);
    m_snapshotButton = new QPushButton(uiText(QStringLiteral("创建快照"), QStringLiteral("Create snapshot")), actionsCard.first);
    m_restoreSnapshotButton = new QPushButton(uiText(QStringLiteral("恢复快照"), QStringLiteral("Restore snapshot")), actionsCard.first);
    m_deleteSnapshotButton = new QPushButton(uiText(QStringLiteral("删除快照"), QStringLiteral("Delete snapshot")), actionsCard.first);
    m_renameButton = new QPushButton(uiText(QStringLiteral("重命名实例"), QStringLiteral("Rename instance")), actionsCard.first);
    m_deleteButton = new QPushButton(uiText(QStringLiteral("删除实例"), QStringLiteral("Delete instance")), actionsCard.first);
    m_openLauncherLogButton = new QPushButton(uiText(QStringLiteral("打开 launcher.log"), QStringLiteral("Open launcher.log")), actionsCard.first);
    m_openSerialLogButton = new QPushButton(uiText(QStringLiteral("打开 serial.log"), QStringLiteral("Open serial.log")), actionsCard.first);
    m_openInstanceDirButton = new QPushButton(uiText(QStringLiteral("打开实例目录"), QStringLiteral("Open instance folder")), actionsCard.first);
    detailsButtonLayout->addWidget(m_saveConfigButton, 0, 0);
    detailsButtonLayout->addWidget(m_optimizeConfigButton, 0, 1);
    detailsButtonLayout->addWidget(m_suspendButton, 0, 2);
    detailsButtonLayout->addWidget(m_resumeButton, 0, 3);
    detailsButtonLayout->addWidget(m_installApkButton, 1, 0);
    detailsButtonLayout->addWidget(m_backupButton, 1, 1);
    detailsButtonLayout->addWidget(m_restoreBackupButton, 1, 2);
    detailsButtonLayout->addWidget(m_exportPackageButton, 1, 3);
    detailsButtonLayout->addWidget(m_importPackageButton, 2, 0);
    detailsButtonLayout->addWidget(m_snapshotButton, 2, 1);
    detailsButtonLayout->addWidget(m_restoreSnapshotButton, 2, 2);
    detailsButtonLayout->addWidget(m_deleteSnapshotButton, 2, 3);
    detailsButtonLayout->addWidget(m_renameButton, 3, 0);
    detailsButtonLayout->addWidget(m_deleteButton, 3, 1);
    detailsButtonLayout->addWidget(m_openLauncherLogButton, 3, 2);
    detailsButtonLayout->addWidget(m_openSerialLogButton, 3, 3);
    detailsButtonLayout->addWidget(m_openInstanceDirButton, 4, 0);
    actionsCard.second->addLayout(detailsButtonLayout);
    detailsLayout->addWidget(actionsCard.first);
    detailsLayout->addStretch();

    auto *rightPanel = new QWidget(this);
    auto *rightLayout = new QVBoxLayout(rightPanel);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(8);

    m_rightTabs = new QTabWidget(rightPanel);
    m_rightTabs->setDocumentMode(true);
    m_rightTabs->setStyleSheet(
        QStringLiteral("QTabBar {max-height:0px; min-height:0px; padding:0; margin:0; border:0;}"
                       "QTabWidget::pane {border:1px solid #243041;background:#111827;border-radius:12px;top:0px;}"));

    auto *controlTab = new QWidget(m_rightTabs);
    auto *controlLayout = new QVBoxLayout(controlTab);
    controlLayout->setContentsMargins(0, 0, 0, 0);
    controlLayout->setSpacing(0);
    m_embedStatusLabel = new QLabel(uiText(QStringLiteral("尚未尝试内嵌控制。"),
                                           QStringLiteral("Embedded control has not been attempted yet.")),
                                    controlTab);
    m_embedStatusLabel->hide();
    m_embedRetryButton = new QPushButton(uiText(QStringLiteral("重新尝试嵌入"), QStringLiteral("Retry embedding")), controlTab);
    m_embedRetryButton->hide();
    m_embedViewport = new QWidget(controlTab);
    m_embedViewport->setMinimumSize(720, 460);
    m_embedViewport->setStyleSheet(QStringLiteral("background:#0b0f14;border:0;border-radius:0;"));
    auto *embedLayout = new QVBoxLayout(m_embedViewport);
    embedLayout->setContentsMargins(0, 0, 0, 0);
    embedLayout->setSpacing(0);
    controlLayout->addWidget(m_embedViewport, 1);

    m_instanceStatusTab = new QWidget(m_rightTabs);
    auto *instanceStatusLayout = new QVBoxLayout(m_instanceStatusTab);
    instanceStatusLayout->setContentsMargins(12, 12, 12, 12);
    instanceStatusLayout->setSpacing(10);
    m_instanceStatusSummaryLabel = new QLabel(uiText(QStringLiteral("选择实例后，这里会显示它的完整状态。"),
                                                     QStringLiteral("Select an instance to view its full status.")),
                                              m_instanceStatusTab);
    m_instanceStatusSummaryLabel->setWordWrap(true);
    m_instanceStatusSummaryLabel->setTextFormat(Qt::RichText);
    m_instanceStatusSummaryLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_instanceStatusSummaryLabel->setStyleSheet(QStringLiteral("padding:0;background:transparent;border:0;"));
    m_instanceStatusView = new QTextEdit(m_instanceStatusTab);
    m_instanceStatusView->setReadOnly(true);
    m_instanceStatusView->setPlaceholderText(uiText(QStringLiteral("这里显示当前实例的详细状态输出。"),
                                                    QStringLiteral("Detailed status output for the current instance appears here.")));
    m_instanceStatusView->setStyleSheet(
        QStringLiteral("background:#0f172a;border:1px solid #243041;border-radius:10px;color:#dbeafe;font-family:'JetBrains Mono','Noto Sans Mono',monospace;"));
    instanceStatusLayout->addWidget(m_instanceStatusSummaryLabel);
    instanceStatusLayout->addWidget(m_instanceStatusView, 1);

    auto *runtimeLogTab = new QWidget(m_rightTabs);
    auto *runtimeLogLayout = new QVBoxLayout(runtimeLogTab);
    m_runtimeLogView = new QTextEdit(runtimeLogTab);
    m_runtimeLogView->setReadOnly(true);
    m_runtimeLogView->setPlaceholderText(uiText(QStringLiteral("这里会显示 launcher.log / serial.log，便于直接查看失败原因。"),
                                                QStringLiteral("launcher.log / serial.log will appear here for quick troubleshooting.")));
    runtimeLogLayout->addWidget(m_runtimeLogView);

    m_log = new QTextEdit(m_rightTabs);
    m_log->setReadOnly(true);
    m_log->setPlaceholderText(uiText(QStringLiteral("这里显示 vm.sh 的输出日志"),
                                     QStringLiteral("vm.sh output logs appear here")));

    auto *detailsScroll = new QScrollArea(m_rightTabs);
    detailsScroll->setWidgetResizable(true);
    detailsScroll->setFrameShape(QFrame::NoFrame);
    detailsScroll->setWidget(detailsWidget);

    const int controlTabIndex = m_rightTabs->addTab(controlTab, uiText(QStringLiteral("控制区"), QStringLiteral("Console")));
    const int statusTabIndex = m_rightTabs->addTab(m_instanceStatusTab, uiText(QStringLiteral("实例状态"), QStringLiteral("Instance status")));
    const int detailsTabIndex = m_rightTabs->addTab(detailsScroll, uiText(QStringLiteral("配置 / 管理"), QStringLiteral("Config / Manage")));
    const int runtimeLogTabIndex = m_rightTabs->addTab(runtimeLogTab, uiText(QStringLiteral("运行日志"), QStringLiteral("Runtime logs")));
    const int commandOutputTabIndex = m_rightTabs->addTab(m_log, uiText(QStringLiteral("命令输出"), QStringLiteral("Command output")));

    auto *rightFunctionBar = new QFrame(rightPanel);
    rightFunctionBar->setObjectName(QStringLiteral("rightFunctionBar"));
    rightFunctionBar->setStyleSheet(
        QStringLiteral(
            "QFrame#rightFunctionBar {"
            "  background:#141922;"
            "  border:1px solid #243041;"
            "  border-radius:12px;"
            "}"
            "QFrame#rightFunctionBar QLabel#rightFunctionBarTitle {"
            "  color:#dbeafe;"
            "  font-size:12px;"
            "  font-weight:700;"
            "  letter-spacing:1px;"
            "}"
            "QFrame#rightFunctionBar QPushButton {"
            "  background:#101722;"
            "  border:1px solid #243041;"
            "  border-radius:9px;"
            "  padding:7px 14px;"
            "  color:#9fb0c2;"
            "  font-weight:600;"
            "}"
            "QFrame#rightFunctionBar QPushButton:hover {"
            "  background:#182131;"
            "  border-color:#3b82f6;"
            "  color:#dbeafe;"
            "}"
            "QFrame#rightFunctionBar QPushButton:checked {"
            "  background:#1d4ed8;"
            "  border-color:#60a5fa;"
            "  color:#ffffff;"
            "}"
            "QFrame#rightFunctionBar QPushButton:disabled {"
            "  background:#11161d;"
            "  color:#6b7280;"
            "  border-color:#202a36;"
            "}"));
    auto *rightFunctionLayout = new QHBoxLayout(rightFunctionBar);
    rightFunctionLayout->setContentsMargins(12, 10, 12, 10);
    rightFunctionLayout->setSpacing(8);

    struct SectionButtonEntry {
        QPushButton *button = nullptr;
        int index = -1;
    };
    QList<SectionButtonEntry> sectionButtons;
    const auto addSectionButton = [this, rightFunctionBar, rightFunctionLayout, &sectionButtons](const QString &text, int index) {
        auto *button = new QPushButton(text, rightFunctionBar);
        button->setCheckable(true);
        button->setAutoExclusive(true);
        button->setCursor(Qt::PointingHandCursor);
        button->setMinimumHeight(34);
        rightFunctionLayout->addWidget(button);
        sectionButtons.append({button, index});
        connect(button, &QPushButton::clicked, this, [this, index]() {
            if (m_rightTabs) {
                m_rightTabs->setCurrentIndex(index);
            }
        });
    };
    addSectionButton(uiText(QStringLiteral("控制区"), QStringLiteral("Console")), controlTabIndex);
    addSectionButton(uiText(QStringLiteral("实例状态"), QStringLiteral("Instance status")), statusTabIndex);
    addSectionButton(uiText(QStringLiteral("配置/管理"), QStringLiteral("Config / Manage")), detailsTabIndex);
    addSectionButton(uiText(QStringLiteral("运行日志"), QStringLiteral("Runtime logs")), runtimeLogTabIndex);
    addSectionButton(uiText(QStringLiteral("命令输出"), QStringLiteral("Command output")), commandOutputTabIndex);
    rightFunctionLayout->addStretch();

    const auto syncRightFunctionButtons = [this, sectionButtons]() {
        if (!m_rightTabs) {
            return;
        }
        const int currentIndex = m_rightTabs->currentIndex();
        for (const auto &entry : sectionButtons) {
            if (entry.button) {
                entry.button->setChecked(entry.index == currentIndex);
            }
        }
    };
    connect(m_rightTabs, &QTabWidget::currentChanged, this, [this, statusTabIndex, syncRightFunctionButtons](int index) {
        syncRightFunctionButtons();
        if (index == statusTabIndex) {
            refreshInstanceStatusPage();
        }
    });
    syncRightFunctionButtons();

    rightLayout->addWidget(rightFunctionBar);
    rightLayout->addWidget(m_rightTabs, 1);

    mainSplitter->addWidget(leftPanel);
    mainSplitter->addWidget(rightPanel);
    mainSplitter->setStretchFactor(0, 0);
    mainSplitter->setStretchFactor(1, 1);
    mainSplitter->setSizes({360, 1040});

    rootLayout->addWidget(mainSplitter, 1);

    setCentralWidget(central);
    resize(1540, 920);
    setWindowTitle(uiText(QStringLiteral("虚拟机管理器"), QStringLiteral("Virtual Machine Manager")));

    connect(m_toolbarCreateAction, &QAction::triggered, this, &MainWindow::createInstance);
    connect(m_toolbarRefreshAction, &QAction::triggered, this, &MainWindow::refreshInstances);
    connect(m_toolbarStartAction, &QAction::triggered, this, [this]() {
        const QStringList names = selectedInstanceNames();
        if (names.size() > 1) {
            startSelectedInstances();
        } else {
            startInstance();
        }
    });
    connect(m_toolbarStopAction, &QAction::triggered, this, [this]() {
        const QStringList names = selectedInstanceNames();
        if (names.size() > 1) {
            stopSelectedInstances();
        } else {
            stopInstance();
        }
    });
    connect(m_toolbarSuspendAction, &QAction::triggered, this, &MainWindow::suspendInstance);
    connect(m_toolbarResumeAction, &QAction::triggered, this, &MainWindow::resumeInstance);
    connect(m_toolbarStatusAction, &QAction::triggered, this, &MainWindow::showInstanceStatus);
    connect(m_toolbarSettingsAction, &QAction::triggered, this, &MainWindow::openToolbarSettingsMenu);
    connect(m_toolbarDeleteAction, &QAction::triggered, this, [this]() {
        const QStringList names = selectedInstanceNames();
        if (names.size() > 1) {
            deleteSelectedInstances();
        } else {
            deleteInstance();
        }
    });
    connect(m_saveConfigButton, &QPushButton::clicked, this, &MainWindow::saveConfig);
    connect(m_optimizeConfigButton, &QPushButton::clicked, this, &MainWindow::optimizeCurrentResources);
    connect(m_suspendButton, &QPushButton::clicked, this, &MainWindow::suspendInstance);
    connect(m_resumeButton, &QPushButton::clicked, this, &MainWindow::resumeInstance);
    connect(m_installApkButton, &QPushButton::clicked, this, &MainWindow::installApk);
    connect(m_backupButton, &QPushButton::clicked, this, &MainWindow::backupInstance);
    connect(m_restoreBackupButton, &QPushButton::clicked, this, &MainWindow::restoreBackup);
    connect(m_exportPackageButton, &QPushButton::clicked, this, &MainWindow::exportInstancePackage);
    connect(m_importPackageButton, &QPushButton::clicked, this, &MainWindow::importInstancePackage);
    connect(m_snapshotButton, &QPushButton::clicked, this, &MainWindow::snapshotInstance);
    connect(m_restoreSnapshotButton, &QPushButton::clicked, this, &MainWindow::restoreSnapshot);
    connect(m_deleteSnapshotButton, &QPushButton::clicked, this, &MainWindow::deleteSnapshot);
    connect(m_renameButton, &QPushButton::clicked, this, &MainWindow::renameInstance);
    connect(m_deleteButton, &QPushButton::clicked, this, &MainWindow::deleteInstance);
    connect(m_openLauncherLogButton, &QPushButton::clicked, this, &MainWindow::openLauncherLog);
    connect(m_openSerialLogButton, &QPushButton::clicked, this, &MainWindow::openSerialLog);
    connect(m_openInstanceDirButton, &QPushButton::clicked, this, &MainWindow::openInstanceDir);
    connect(m_embedRetryButton, &QPushButton::clicked, this, &MainWindow::retryEmbedCurrentView);
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this](const QString &) { applyInstanceFilters(); });
    connect(m_statusFilterCombo,
            qOverload<int>(&QComboBox::currentIndexChanged),
            this,
            [this](int) { applyInstanceFilters(); });
    connect(m_resolutionPresetCombo,
            qOverload<int>(&QComboBox::currentIndexChanged),
            this,
            [this](int index) {
                if (!m_resolutionPresetCombo || !m_displayWidthSpin || !m_displayHeightSpin || index < 0) {
                    return;
                }
                const QSize presetSize = m_resolutionPresetCombo->currentData().toSize();
                if (!presetSize.isValid()) {
                    return;
                }
                const QSignalBlocker blockWidth(m_displayWidthSpin);
                const QSignalBlocker blockHeight(m_displayHeightSpin);
                m_displayWidthSpin->setValue(presetSize.width());
                m_displayHeightSpin->setValue(presetSize.height());
            });
    const auto syncResolutionPreset = [this]() {
        if (!m_resolutionPresetCombo || !m_displayWidthSpin || !m_displayHeightSpin) {
            return;
        }
        const int presetIndex = resolutionPresetIndexForSize(m_displayWidthSpin->value(), m_displayHeightSpin->value());
        const QSignalBlocker blocker(m_resolutionPresetCombo);
        m_resolutionPresetCombo->setCurrentIndex(presetIndex);
    };
    connect(m_displayWidthSpin, qOverload<int>(&QSpinBox::valueChanged), this, [syncResolutionPreset](int) {
        syncResolutionPreset();
    });
    connect(m_displayHeightSpin, qOverload<int>(&QSpinBox::valueChanged), this, [syncResolutionPreset](int) {
        syncResolutionPreset();
    });
    connect(m_table, &QTableWidget::itemSelectionChanged, this, &MainWindow::loadCurrentDetails);
    connect(m_table, &QTableWidget::cellDoubleClicked, this, [this](int, int) {
        if (m_rightTabs) {
            m_rightTabs->setCurrentIndex(0);
        }
        tryEmbedCurrentInstance(true);
        appendLog(uiText(QStringLiteral("已切换到控制画面：%1"),
                         QStringLiteral("Switched to console view: %1")).arg(currentInstanceName()));
    });
    connect(m_table, &QWidget::customContextMenuRequested, this, &MainWindow::showInstanceContextMenu);

    m_runtimeLogTimer = new QTimer(this);
    m_runtimeLogTimer->setInterval(2000);
    connect(m_runtimeLogTimer, &QTimer::timeout, this, [this]() {
        loadRuntimeLogs();
        refreshRuntimeMetrics();
        tryEmbedCurrentInstance(false);
    });
    m_runtimeLogTimer->start();

    m_noVncHttpProcess = new QProcess(this);
    m_noVncHttpProcess->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_noVncHttpProcess, &QProcess::readyReadStandardOutput, this, [this]() {
        if (!m_noVncHttpProcess) {
            return;
        }
        const QString output = decodeUtf8Text(m_noVncHttpProcess->readAllStandardOutput()).trimmed();
        if (!output.isEmpty()) {
            appendLog(QStringLiteral("[noVNC] %1").arg(output));
        }
    });
    connect(m_noVncHttpProcess,
            qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            this,
            [this](int exitCode, QProcess::ExitStatus) {
                appendLog(uiText(QStringLiteral("[noVNC] 静态服务已退出: exitCode=%1"),
                                 QStringLiteral("[noVNC] Static server exited: exitCode=%1")).arg(exitCode));
                m_noVNCHttpPort = 0;
                m_currentEmbeddedUrl.clear();
            });

    clearDetails();
}

void MainWindow::rebuildUi()
{
    const QString selectedInstance = m_selectedInstanceName.trimmed();
    const int currentTabIndex = m_rightTabs ? m_rightTabs->currentIndex() : 0;

    if (m_runtimeLogTimer) {
        m_runtimeLogTimer->stop();
        m_runtimeLogTimer->deleteLater();
        m_runtimeLogTimer = nullptr;
    }

    if (m_noVncHttpProcess) {
        if (m_noVncHttpProcess->state() != QProcess::NotRunning) {
            m_noVncHttpProcess->kill();
            m_noVncHttpProcess->waitForFinished(1000);
        }
        m_noVncHttpProcess->deleteLater();
        m_noVncHttpProcess = nullptr;
    }

    const QList<QToolBar *> toolbars = findChildren<QToolBar *>(QString(), Qt::FindDirectChildrenOnly);
    for (QToolBar *toolbar : toolbars) {
        removeToolBar(toolbar);
        toolbar->deleteLater();
    }

    if (QWidget *oldCentral = takeCentralWidget()) {
        oldCentral->deleteLater();
    }

    buildUi();
    m_selectedInstanceName = selectedInstance;
    refreshInstances();
    if (m_rightTabs && currentTabIndex >= 0 && currentTabIndex < m_rightTabs->count()) {
        m_rightTabs->setCurrentIndex(currentTabIndex);
    }
}

void MainWindow::setUiLanguage(const QString &languageCode)
{
    const QString normalized = normalizeUiLanguageCode(languageCode);
    if (normalizeUiLanguageCode(uiLanguageCodeRef()) == normalized) {
        return;
    }

    uiLanguageCodeRef() = normalized;
    QSettings settings(QStringLiteral("and_vm"), QStringLiteral("Virtual Machine Manager"));
    settings.setValue(QStringLiteral("ui/language"), normalized);
    rebuildUi();
}

void MainWindow::openToolbarSettingsMenu()
{
    if (!m_toolbarSettingsAction) {
        return;
    }

    QMenu menu(this);
    menu.setTitle(uiText(QStringLiteral("设置"), QStringLiteral("Settings")));

    auto *languageMenu = menu.addMenu(uiText(QStringLiteral("语言"), QStringLiteral("Language")));
    auto *languageGroup = new QActionGroup(&menu);
    languageGroup->setExclusive(true);

    QAction *zhAction = languageMenu->addAction(uiText(QStringLiteral("中文（简体）"), QStringLiteral("Chinese (Simplified)")));
    zhAction->setCheckable(true);
    zhAction->setChecked(!uiUsesEnglish());
    zhAction->setActionGroup(languageGroup);

    QAction *enAction = languageMenu->addAction(QStringLiteral("English"));
    enAction->setCheckable(true);
    enAction->setChecked(uiUsesEnglish());
    enAction->setActionGroup(languageGroup);

    QWidget *anchor = nullptr;
    for (QToolBar *toolbar : findChildren<QToolBar *>(QString(), Qt::FindDirectChildrenOnly)) {
        anchor = toolbar->widgetForAction(m_toolbarSettingsAction);
        if (anchor) {
            break;
        }
    }

    QAction *chosen = anchor ? menu.exec(anchor->mapToGlobal(QPoint(0, anchor->height()))) : menu.exec(QCursor::pos());
    if (chosen == zhAction) {
        setUiLanguage(QStringLiteral("zh_CN"));
    } else if (chosen == enAction) {
        setUiLanguage(QStringLiteral("en_US"));
    }
}

QString MainWindow::detectRepoRoot() const
{
    const QString appDir = QApplication::applicationDirPath();
    const QString currentDir = QDir::currentPath();
    const QStringList candidates = {
        currentDir,
        appDir,
        QDir(appDir).absoluteFilePath(QStringLiteral("..")),
        QDir(appDir).absoluteFilePath(QStringLiteral("../..")),
        QDir(appDir).absoluteFilePath(QStringLiteral("../../..")),
        QDir(appDir).absoluteFilePath(QStringLiteral("../../../.."))
    };

    for (const QString &candidate : candidates) {
        if (QFileInfo::exists(QDir(candidate).absoluteFilePath(QStringLiteral("vm.sh")))) {
            return QDir(candidate).absolutePath();
        }
    }

    return currentDir;
}

QString MainWindow::vmScriptPath() const
{
    return QDir(m_repoRoot).absoluteFilePath(QStringLiteral("vm.sh"));
}

void MainWindow::appendLog(const QString &text)
{
    m_log->append(QStringLiteral("[%1] %2").arg(timestamp(), text));
}

QString MainWindow::currentInstanceName() const
{
    const auto rows = m_table->selectionModel() ? m_table->selectionModel()->selectedRows() : QModelIndexList{};
    if (rows.isEmpty()) {
        if (!m_selectedInstanceName.trimmed().isEmpty()) {
            return m_selectedInstanceName.trimmed();
        }
        if (m_table && m_table->rowCount() > 0) {
            const auto *item = m_table->item(0, 0);
            return item ? item->text().trimmed() : QString();
        }
        return {};
    }
    const auto *item = m_table->item(rows.first().row(), 0);
    return item ? item->text().trimmed() : QString();
}

QStringList MainWindow::selectedInstanceNames() const
{
    QStringList names;
    const auto rows = m_table->selectionModel() ? m_table->selectionModel()->selectedRows() : QModelIndexList{};
    for (const QModelIndex &row : rows) {
        if (!row.isValid()) {
            continue;
        }
        const auto *item = m_table->item(row.row(), 0);
        if (!item) {
            continue;
        }
        const QString name = item->text().trimmed();
        if (!name.isEmpty() && !names.contains(name)) {
            names.push_back(name);
        }
    }

    if (names.isEmpty()) {
        const QString current = currentInstanceName().trimmed();
        if (!current.isEmpty()) {
            names.push_back(current);
        }
    }

    return names;
}

QString MainWindow::runVmCommandSync(const QStringList &args, int timeoutMs, int *exitCode, QString *stdErr) const
{
    QProcess process;
    process.setProgram(vmScriptPath());
    process.setArguments(args);
    process.setWorkingDirectory(m_repoRoot);
    process.setProcessEnvironment(ensureUtf8Environment());
    process.start();
    if (!process.waitForFinished(timeoutMs)) {
        process.kill();
        if (exitCode) {
            *exitCode = -1;
        }
        if (stdErr) {
            *stdErr = uiText(QStringLiteral("命令执行超时"), QStringLiteral("Command timed out"));
        }
        return {};
    }

    if (exitCode) {
        *exitCode = process.exitCode();
    }
    if (stdErr) {
        *stdErr = decodeUtf8Text(process.readAllStandardError());
    } else {
        process.readAllStandardError();
    }
    return decodeUtf8Text(process.readAllStandardOutput());
}

QList<InstanceInfo> MainWindow::parseInstanceList(const QString &output) const
{
    QList<InstanceInfo> instances;
    const QRegularExpression regex(
        QStringLiteral(R"(^\s*[* ]?\s*([A-Za-z0-9._-]+)\s+([A-Za-z]+)(?:\s+os=([A-Za-z0-9._-]+))?\s+adb=(\d+)\s+vnc=(\d+)\s+disk=(.+)$)"));

    for (const QString &line : output.split('\n', Qt::SkipEmptyParts)) {
        const auto match = regex.match(line.trimmed());
        if (!match.hasMatch()) {
            continue;
        }

        InstanceInfo info;
        info.name = match.captured(1);
        info.status = match.captured(2);
        info.guestFamily = match.captured(3);
        info.adbPort = match.captured(4).toInt();
        info.vncPort = match.captured(5).toInt();
        info.diskPath = match.captured(6);
        instances.push_back(info);
    }

    return instances;
}

QMap<QString, QString> MainWindow::parseKeyValues(const QString &output) const
{
    QMap<QString, QString> values;
    for (const QString &line : output.split('\n', Qt::SkipEmptyParts)) {
        const int idx = line.indexOf('=');
        if (idx <= 0) {
            continue;
        }
        values.insert(line.left(idx).trimmed(), line.mid(idx + 1));
    }
    return values;
}

QMap<QString, QString> MainWindow::queryInstanceDetails(const QString &instanceName) const
{
    int exitCode = 0;
    QString stdErr;
    const QString stdOut = runVmCommandSync({QStringLiteral("details"), instanceName}, 6000, &exitCode, &stdErr);
    Q_UNUSED(stdErr);
    if (exitCode != 0) {
        return {};
    }
    return parseKeyValues(stdOut);
}

void MainWindow::updateCurrentResourceAdvisory()
{
    if (!m_resourceAdvisoryLabel) {
        return;
    }

    if (!m_table || m_table->rowCount() == 0 || currentInstanceName().trimmed().isEmpty()) {
        m_resourceAdvisoryLabel->setText(uiText(
            QStringLiteral("<div style='color:#cbd5e1;'>选择实例后，这里会显示宿主机预算、当前实例请求值和预测启动资源。</div>"),
            QStringLiteral("<div style='color:#cbd5e1;'>After selecting an instance, this area shows the host budget, the requested shape, and the predicted launch shape.</div>")));
        return;
    }

    int runningCpuCores = 0;
    int runningMemoryMiB = 0;
    int runningInstanceCount = 0;
    const QString currentName = currentInstanceName().trimmed();
    for (const InstanceInfo &info : m_allInstances) {
        if (info.name.trimmed().isEmpty() || info.name == currentName) {
            continue;
        }
        if (info.status != QStringLiteral("running") && info.status != QStringLiteral("suspended")) {
            continue;
        }
        const QMap<QString, QString> values = queryInstanceDetails(info.name);
        if (values.isEmpty()) {
            continue;
        }
        runningCpuCores += values.value(QStringLiteral("EFFECTIVE_CPU_CORES"),
                                        values.value(QStringLiteral("CPU_CORES"), QStringLiteral("0")))
                               .toInt();
        runningMemoryMiB += values.value(QStringLiteral("EFFECTIVE_MEMORY_MIB"),
                                         values.value(QStringLiteral("MEMORY_MIB"), QStringLiteral("0")))
                                .toInt();
        ++runningInstanceCount;
    }

    const HostFeatureSnapshot host = detectHostFeatures();
    const QString guestFamily = m_guestFamilyConfigCombo ? m_guestFamilyConfigCombo->currentData().toString() : m_currentGuestFamily;
    const int requestedCpu = m_cpuSpin ? m_cpuSpin->value() : 1;
    const int requestedMemory = m_memorySpin ? m_memorySpin->value() : 1024;
    const ResourceBudgetSnapshot budget = buildResourceBudgetSnapshot(host,
                                                                      runningCpuCores,
                                                                      runningMemoryMiB,
                                                                      runningInstanceCount,
                                                                      m_currentReservedCpuCores,
                                                                      m_currentReservedMemoryMiB);
    const ResourceAdvice advice = evaluateResourceAdvice(budget,
                                                         guestFamily.trimmed().isEmpty() ? QStringLiteral("android") : guestFamily,
                                                         requestedCpu,
                                                         requestedMemory,
                                                         m_currentResourcePolicyMode);
    m_resourceAdvisoryLabel->setText(
        resourceAdviceHtml(budget,
                           advice,
                           guestFamily.trimmed().isEmpty() ? QStringLiteral("android") : guestFamily));
}

bool MainWindow::confirmLaunchResourceRisk(const QString &instanceName, const QString &actionLabel)
{
    const QMap<QString, QString> values = queryInstanceDetails(instanceName);
    if (values.isEmpty()) {
        return true;
    }

    const QString runtimeState = values.value(QStringLiteral("RUNTIME_STATE")).trimmed();
    if (runtimeState == QStringLiteral("running") || runtimeState == QStringLiteral("suspended")) {
        return true;
    }

    const QString policyAction = values.value(QStringLiteral("RESOURCE_POLICY_ACTION")).trimmed();
    if (policyAction.isEmpty() || policyAction == QStringLiteral("none")) {
        return true;
    }

    const QString requestedCpu = values.value(QStringLiteral("REQUESTED_CPU_CORES"),
                                              values.value(QStringLiteral("CPU_CORES"), QStringLiteral("1")));
    const QString requestedMemory = values.value(QStringLiteral("REQUESTED_MEMORY_MIB"),
                                                 values.value(QStringLiteral("MEMORY_MIB"), QStringLiteral("1024")));
    const QString effectiveCpu = values.value(QStringLiteral("EFFECTIVE_CPU_CORES"), requestedCpu);
    const QString effectiveMemory = values.value(QStringLiteral("EFFECTIVE_MEMORY_MIB"), requestedMemory);
    const QString policyMode = values.value(QStringLiteral("RESOURCE_POLICY_MODE"), QStringLiteral("auto"));
    const QString summary = values.value(QStringLiteral("RESOURCE_POLICY_SUMMARY"));

    if (policyAction == QStringLiteral("strict-block")) {
        QMessageBox::warning(
            this,
            uiText(QStringLiteral("%1已阻止"), QStringLiteral("%1 blocked")).arg(actionLabel),
            uiText(QStringLiteral("%1前检测到资源超出安全预算，当前 strict 策略会直接拒绝启动。\n\n当前配置：%2 核 / %3 MiB\n安全启动预算：%4 核 / %5 MiB\n\n你可以先降低实例资源，或把策略改成 warn/auto。"),
                   QStringLiteral("%1 was blocked because the requested resources exceed the safe budget under the current strict policy.\n\nCurrent config: %2 cores / %3 MiB\nSafe launch budget: %4 cores / %5 MiB\n\nLower the VM resources first, or switch the policy to warn/auto."))
                .arg(actionLabel,
                     requestedCpu,
                     requestedMemory,
                     values.value(QStringLiteral("RESOURCE_AVAILABLE_CPU_CORES"), QStringLiteral("?")),
                     values.value(QStringLiteral("RESOURCE_AVAILABLE_MEMORY_MIB"), QStringLiteral("?"))));
        appendLog(uiText(QStringLiteral("%1已被资源策略阻止：%2"),
                         QStringLiteral("%1 was blocked by the resource policy: %2")).arg(actionLabel, summary));
        return false;
    }

    const QString message =
        (policyAction == QStringLiteral("auto-adjust"))
            ? uiText(QStringLiteral("%1前检测到资源超出安全预算。\n\n当前配置：%2 核 / %3 MiB\n预测启动：%4 核 / %5 MiB\n策略模式：%6\n\n继续后，本次启动会自动按较小资源运行，以降低多开卡顿风险。\n\n是否继续？"),
                     QStringLiteral("%1 detected that the requested resources exceed the safe budget.\n\nCurrent config: %2 cores / %3 MiB\nPredicted launch: %4 cores / %5 MiB\nPolicy mode: %6\n\nIf you continue, this launch will automatically use the smaller shape to reduce host lag.\n\nContinue?"))
                  .arg(actionLabel, requestedCpu, requestedMemory, effectiveCpu, effectiveMemory, policyMode)
            : uiText(QStringLiteral("%1前检测到资源超出安全预算。\n\n当前配置：%2 核 / %3 MiB\n策略模式：%4（仅警告）\n\n继续启动可能导致宿主机卡顿。\n\n是否继续？"),
                     QStringLiteral("%1 detected that the requested resources exceed the safe budget.\n\nCurrent config: %2 cores / %3 MiB\nPolicy mode: %4 (warning only)\n\nContinuing may cause host lag.\n\nContinue?"))
                  .arg(actionLabel, requestedCpu, requestedMemory, policyMode);

    const auto reply = QMessageBox::warning(this,
                                            uiText(QStringLiteral("资源风险提示"), QStringLiteral("Resource risk warning")),
                                            message,
                                            QMessageBox::Yes | QMessageBox::No,
                                            QMessageBox::No);
    if (reply == QMessageBox::Yes) {
        appendLog(uiText(QStringLiteral("%1前已确认资源风险：%2"),
                         QStringLiteral("Confirmed resource risk before %1: %2")).arg(actionLabel, summary));
        return true;
    }
    appendLog(uiText(QStringLiteral("已取消 %1：资源风险未确认。"),
                     QStringLiteral("Cancelled %1 because the resource risk was not confirmed.")).arg(actionLabel));
    return false;
}

QStringList MainWindow::confirmBatchLaunchPlan(const QStringList &instanceNames,
                                               const QMap<QString, QMap<QString, QString>> &detailCache)
{
    if (instanceNames.isEmpty()) {
        return {};
    }

    const HostFeatureSnapshot detectedHost = detectHostFeatures();
    auto readInt = [](const QMap<QString, QString> &values,
                      const QString &primaryKey,
                      int fallbackValue,
                      const QString &secondaryKey) {
        bool ok = false;
        int value = values.value(primaryKey).trimmed().toInt(&ok);
        if (!ok && !secondaryKey.isEmpty()) {
            value = values.value(secondaryKey).trimmed().toInt(&ok);
        }
        return ok ? value : fallbackValue;
    };

    int baseRunningCpu = 0;
    int baseRunningMemory = 0;
    int baseRunningCount = 0;
    QMap<QString, QMap<QString, QString>> cache = detailCache;
    for (const InstanceInfo &info : m_allInstances) {
        if (info.name.trimmed().isEmpty()) {
            continue;
        }
        if (info.status != QStringLiteral("running") && info.status != QStringLiteral("suspended")) {
            continue;
        }
        QMap<QString, QString> values = cache.value(info.name);
        if (values.isEmpty()) {
            values = queryInstanceDetails(info.name);
            if (!values.isEmpty()) {
                cache.insert(info.name, values);
            }
        }
        if (values.isEmpty()) {
            continue;
        }
        baseRunningCpu +=
            readInt(values,
                    QStringLiteral("EFFECTIVE_CPU_CORES"),
                    readInt(values, QStringLiteral("CPU_CORES"), 0, QString()),
                    QString());
        baseRunningMemory += readInt(values,
                                     QStringLiteral("EFFECTIVE_MEMORY_MIB"),
                                     readInt(values, QStringLiteral("MEMORY_MIB"), 0, QString()),
                                     QString());
        ++baseRunningCount;
    }

    int simulatedRunningCpu = baseRunningCpu;
    int simulatedRunningMemory = baseRunningMemory;
    int simulatedRunningCount = baseRunningCount;
    int batchRequestedCpu = 0;
    int batchRequestedMemory = 0;
    int batchEffectiveCpu = 0;
    int batchEffectiveMemory = 0;
    int warnCount = 0;
    int autoAdjustCount = 0;
    int blockedCount = 0;
    QStringList approvedInstances;
    QStringList blockedLines;
    QStringList adjustedLines;
    QStringList warnedLines;

    for (const QString &name : instanceNames) {
        QMap<QString, QString> values = cache.value(name);
        if (values.isEmpty()) {
            values = queryInstanceDetails(name);
            if (!values.isEmpty()) {
                cache.insert(name, values);
            }
        }

        if (values.isEmpty()) {
            approvedInstances.push_back(name);
            continue;
        }

        HostFeatureSnapshot host = detectedHost;
        host.cpuCores =
            qMax(1, readInt(values, QStringLiteral("HOST_TOTAL_CPU_CORES"), detectedHost.cpuCores, QString()));
        host.memoryMiB =
            qMax(256, readInt(values, QStringLiteral("HOST_TOTAL_MEMORY_MIB"), detectedHost.memoryMiB, QString()));

        const int requestedCpu =
            qMax(1,
                 readInt(values,
                         QStringLiteral("REQUESTED_CPU_CORES"),
                         readInt(values, QStringLiteral("CPU_CORES"), 1, QString()),
                         QStringLiteral("CPU_CORES")));
        const int requestedMemory =
            qMax(256,
                 readInt(values,
                         QStringLiteral("REQUESTED_MEMORY_MIB"),
                         readInt(values, QStringLiteral("MEMORY_MIB"), 1024, QString()),
                         QStringLiteral("MEMORY_MIB")));
        const int reservedCpu = qMax(
            1,
            readInt(values,
                    QStringLiteral("RESOURCE_RESERVED_CPU_CORES_EFFECTIVE"),
                    defaultReservedCpuCores(host.cpuCores),
                    QStringLiteral("RESOURCE_RESERVED_CPU_CORES")));
        const int reservedMemory = qMax(
            256,
            readInt(values,
                    QStringLiteral("RESOURCE_RESERVED_MEMORY_MIB_EFFECTIVE"),
                    defaultReservedMemoryMiB(host.memoryMiB),
                    QStringLiteral("RESOURCE_RESERVED_MEMORY_MIB")));
        const QString guestFamily =
            values.value(QStringLiteral("GUEST_OS_FAMILY"), QStringLiteral("android")).trimmed().isEmpty()
                ? QStringLiteral("android")
                : values.value(QStringLiteral("GUEST_OS_FAMILY"), QStringLiteral("android")).trimmed();
        const QString policyMode =
            values.value(QStringLiteral("RESOURCE_POLICY_MODE"), QStringLiteral("auto")).trimmed().isEmpty()
                ? QStringLiteral("auto")
                : values.value(QStringLiteral("RESOURCE_POLICY_MODE"), QStringLiteral("auto")).trimmed();

        const ResourceBudgetSnapshot budget = buildResourceBudgetSnapshot(host,
                                                                          simulatedRunningCpu,
                                                                          simulatedRunningMemory,
                                                                          simulatedRunningCount,
                                                                          reservedCpu,
                                                                          reservedMemory);
        const ResourceAdvice advice =
            evaluateResourceAdvice(budget, guestFamily, requestedCpu, requestedMemory, policyMode);

        batchRequestedCpu += requestedCpu;
        batchRequestedMemory += requestedMemory;

        if (advice.action == QStringLiteral("strict-block")) {
            ++blockedCount;
            blockedLines.push_back(
                uiText(QStringLiteral("- %1：请求 %2 核 / %3 MiB，可用预算仅剩 %4 核 / %5 MiB。"),
                       QStringLiteral("- %1: requested %2 cores / %3 MiB, while only %4 cores / %5 MiB remain in budget."))
                    .arg(name)
                    .arg(requestedCpu)
                    .arg(requestedMemory)
                    .arg(budget.availableCpuCores)
                    .arg(budget.availableMemoryMiB));
            continue;
        }

        approvedInstances.push_back(name);
        batchEffectiveCpu += advice.effectiveCpuCores;
        batchEffectiveMemory += advice.effectiveMemoryMiB;
        simulatedRunningCpu += advice.effectiveCpuCores;
        simulatedRunningMemory += advice.effectiveMemoryMiB;
        ++simulatedRunningCount;

        if (advice.action == QStringLiteral("auto-adjust")) {
            ++autoAdjustCount;
            adjustedLines.push_back(
                uiText(QStringLiteral("- %1：%2 核 / %3 MiB → %4 核 / %5 MiB"),
                       QStringLiteral("- %1: %2 cores / %3 MiB → %4 cores / %5 MiB"))
                    .arg(name)
                    .arg(requestedCpu)
                    .arg(requestedMemory)
                    .arg(advice.effectiveCpuCores)
                    .arg(advice.effectiveMemoryMiB));
        } else if (advice.action == QStringLiteral("warn")) {
            ++warnCount;
            warnedLines.push_back(
                uiText(QStringLiteral("- %1：请求 %2 核 / %3 MiB，策略=%4，可用预算 %5 核 / %6 MiB。"),
                       QStringLiteral("- %1: requested %2 cores / %3 MiB, policy=%4, available budget=%5 cores / %6 MiB."))
                    .arg(name)
                    .arg(requestedCpu)
                    .arg(requestedMemory)
                    .arg(policyMode)
                    .arg(budget.availableCpuCores)
                    .arg(budget.availableMemoryMiB));
        }
    }

    if (blockedCount == 0 && autoAdjustCount == 0 && warnCount == 0) {
        return approvedInstances;
    }

    const QString summary =
        uiText(QStringLiteral("当前已运行：%1 个实例（%2 核 / %3 MiB）\n本次待启动：%4 个实例，请求合计 %5 核 / %6 MiB，预测实际启动 %7 核 / %8 MiB。\n若继续，批量启动后预计总占用为 %9 个实例（%10 核 / %11 MiB）。"),
               QStringLiteral("Currently running: %1 instance(s) using %2 cores / %3 MiB\nPending start: %4 instance(s), requesting %5 cores / %6 MiB in total, with a predicted effective launch of %7 cores / %8 MiB.\nIf you continue, the post-launch total is estimated at %9 instance(s) using %10 cores / %11 MiB."))
            .arg(baseRunningCount)
            .arg(baseRunningCpu)
            .arg(baseRunningMemory)
            .arg(instanceNames.size())
            .arg(batchRequestedCpu)
            .arg(batchRequestedMemory)
            .arg(batchEffectiveCpu)
            .arg(batchEffectiveMemory)
            .arg(baseRunningCount + approvedInstances.size())
            .arg(baseRunningCpu + batchEffectiveCpu)
            .arg(baseRunningMemory + batchEffectiveMemory);

    QStringList sections;
    sections.push_back(summary);
    if (!adjustedLines.isEmpty()) {
        sections.push_back(uiText(QStringLiteral("将自动下调的实例：\n%1"),
                                  QStringLiteral("Instances that will be auto-adjusted:\n%1"))
                               .arg(adjustedLines.join(QStringLiteral("\n"))));
    }
    if (!warnedLines.isEmpty()) {
        sections.push_back(uiText(QStringLiteral("仅警告的实例：\n%1"),
                                  QStringLiteral("Instances with warning-only policy:\n%1"))
                               .arg(warnedLines.join(QStringLiteral("\n"))));
    }
    if (!blockedLines.isEmpty()) {
        sections.push_back(uiText(QStringLiteral("会被 strict 策略拦截的实例：\n%1"),
                                  QStringLiteral("Instances that will be blocked by strict policy:\n%1"))
                               .arg(blockedLines.join(QStringLiteral("\n"))));
    }

    const QString optimizeHint =
        uiText(QStringLiteral("建议先点击“一键优化资源”，或执行：\n./vm.sh optimize-many %1"),
               QStringLiteral("You may want to click \"Optimize resources\" first, or run:\n./vm.sh optimize-many %1"))
            .arg(instanceNames.join(QLatin1Char(' ')));
    sections.push_back(optimizeHint);

    if (blockedCount > 0 && approvedInstances.isEmpty()) {
        QMessageBox::warning(this,
                             uiText(QStringLiteral("批量启动已阻止"), QStringLiteral("Batch start blocked")),
                             sections.join(QStringLiteral("\n\n")));
        appendLog(uiText(QStringLiteral("批量启动已被资源策略阻止：%1 个实例均超出安全预算。"),
                         QStringLiteral("Batch start was blocked by the resource policy: all %1 instance(s) exceeded the safe budget."))
                      .arg(instanceNames.size()));
        return {};
    }

    if (blockedCount > 0) {
        sections.push_back(
            uiText(QStringLiteral("是否继续启动其余 %1 个可启动实例？"),
                   QStringLiteral("Continue starting the remaining %1 launchable instance(s)?"))
                .arg(approvedInstances.size()));
        const auto reply = QMessageBox::warning(this,
                                                uiText(QStringLiteral("批量启动部分受限"),
                                                       QStringLiteral("Batch start partially limited")),
                                                sections.join(QStringLiteral("\n\n")),
                                                QMessageBox::Yes | QMessageBox::No,
                                                QMessageBox::No);
        if (reply == QMessageBox::Yes) {
            appendLog(uiText(QStringLiteral("已确认批量启动资源风险：继续启动 %1 个实例，跳过 %2 个会被 strict 拦截的实例。"),
                             QStringLiteral("Confirmed batch-start resource risk: continuing with %1 instance(s) and skipping %2 strict-blocked instance(s)."))
                          .arg(approvedInstances.size())
                          .arg(blockedCount));
            return approvedInstances;
        }
        appendLog(uiText(QStringLiteral("已取消批量启动：未确认批量资源风险。"),
                         QStringLiteral("Cancelled batch start because the batch resource risk was not confirmed.")));
        return {};
    }

    const auto reply = QMessageBox::warning(
        this,
        uiText(QStringLiteral("批量启动资源预警"), QStringLiteral("Batch-start resource warning")),
        sections.join(QStringLiteral("\n\n")) +
            QStringLiteral("\n\n") +
            uiText(QStringLiteral("是否继续启动这 %1 个实例？"),
                   QStringLiteral("Continue starting these %1 instance(s)?"))
                .arg(approvedInstances.size()),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (reply == QMessageBox::Yes) {
        appendLog(uiText(QStringLiteral("已确认批量启动资源风险：%1 个实例将继续启动。"),
                         QStringLiteral("Confirmed batch-start resource risk: %1 instance(s) will continue to launch."))
                      .arg(approvedInstances.size()));
        return approvedInstances;
    }

    appendLog(uiText(QStringLiteral("已取消批量启动：未确认批量资源风险。"),
                     QStringLiteral("Cancelled batch start because the batch resource risk was not confirmed.")));
    return {};
}

void MainWindow::updateInstanceSummaryCards()
{
    int runningCount = 0;
    int suspendedCount = 0;
    int stoppedCount = 0;
    int uninstalledCount = 0;

    for (const InstanceInfo &info : m_allInstances) {
        if (info.status == QStringLiteral("running")) {
            ++runningCount;
        } else if (info.status == QStringLiteral("suspended")) {
            ++suspendedCount;
        } else if (info.status == QStringLiteral("stopped")) {
            ++stoppedCount;
        } else if (info.status == QStringLiteral("uninstalled")) {
            ++uninstalledCount;
        }
    }

    if (m_totalCountLabel) {
        m_totalCountLabel->setText(QString::number(m_allInstances.size()));
    }
    if (m_runningCountLabel) {
        m_runningCountLabel->setText(QString::number(runningCount));
    }
    if (m_suspendedCountLabel) {
        m_suspendedCountLabel->setText(QString::number(suspendedCount));
    }
    if (m_stoppedCountLabel) {
        m_stoppedCountLabel->setText(QString::number(stoppedCount));
    }
    if (m_uninstalledCountLabel) {
        m_uninstalledCountLabel->setText(QString::number(uninstalledCount));
    }
}

void MainWindow::applyInstanceFilters()
{
    QList<InstanceInfo> filteredInstances;
    const QString searchText = m_searchEdit ? m_searchEdit->text().trimmed() : QString();
    const QString searchNeedle = searchText.toLower();
    const QString statusFilter = m_statusFilterCombo ? m_statusFilterCombo->currentData().toString() : QString();

    for (const InstanceInfo &info : m_allInstances) {
        if (!statusFilter.isEmpty() && info.status != statusFilter) {
            continue;
        }
        if (!searchNeedle.isEmpty()) {
            const bool matchesName = info.name.toLower().contains(searchNeedle);
            const bool matchesDisk = info.diskPath.toLower().contains(searchNeedle);
            const bool matchesGuest = guestFamilyLabel(info.guestFamily).toLower().contains(searchNeedle)
                                      || info.guestFamily.toLower().contains(searchNeedle);
            if (!matchesName && !matchesDisk && !matchesGuest) {
                continue;
            }
        }
        filteredInstances.push_back(info);
    }

    populateTable(filteredInstances);
    if (m_table->rowCount() > 0) {
        loadCurrentDetails();
    } else {
        clearDetails();
    }
}

void MainWindow::populateTable(const QList<InstanceInfo> &instances)
{
    const QString selectedName = m_selectedInstanceName.isEmpty() ? currentInstanceName() : m_selectedInstanceName;

    const QSignalBlocker blocker(m_table);
    m_table->setRowCount(instances.size());
    int rowToSelect = instances.isEmpty() ? -1 : 0;
    for (int i = 0; i < instances.size(); ++i) {
        const auto &info = instances.at(i);
        auto *nameItem = new QTableWidgetItem(info.name);
        auto *statusItem = new QTableWidgetItem(statusIcon(info.status), statusDisplayText(info.status));
        auto *guestItem = new QTableWidgetItem(guestFamilyLabel(info.guestFamily));
        auto *adbItem = new QTableWidgetItem(QString::number(info.adbPort));
        auto *vncItem = new QTableWidgetItem(QString::number(info.vncPort));
        auto *diskItem = new QTableWidgetItem(info.diskPath);

        const QBrush brush(statusColor(info.status));
        nameItem->setForeground(brush);
        statusItem->setForeground(brush);

        m_table->setItem(i, 0, nameItem);
        m_table->setItem(i, 1, statusItem);
        m_table->setItem(i, 2, guestItem);
        m_table->setItem(i, 3, adbItem);
        m_table->setItem(i, 4, vncItem);
        m_table->setItem(i, 5, diskItem);
        if (info.name == selectedName) {
            rowToSelect = i;
        }
    }

    if (rowToSelect >= 0) {
        m_table->selectRow(rowToSelect);
        m_selectedInstanceName = m_table->item(rowToSelect, 0)->text();
    } else {
        m_selectedInstanceName.clear();
        clearDetails();
    }
}

void MainWindow::refreshInstances()
{
    int exitCode = 0;
    QString stdErr;
    const QString stdOut = runVmCommandSync({QStringLiteral("list")}, 8000, &exitCode, &stdErr);

    if (!stdErr.trimmed().isEmpty()) {
        appendLog(stdErr.trimmed());
    }
    if (exitCode != 0) {
        QMessageBox::warning(this,
                             uiText(QStringLiteral("刷新失败"), QStringLiteral("Refresh failed")),
                             uiText(QStringLiteral("读取实例列表失败。"), QStringLiteral("Failed to read the instance list.")));
        return;
    }

    m_allInstances = parseInstanceList(stdOut);
    updateInstanceSummaryCards();
    applyInstanceFilters();
    appendLog(uiText(QStringLiteral("实例列表已刷新"), QStringLiteral("Instance list refreshed")));
}

void MainWindow::runVmCommand(const QStringList &args, bool refreshAfter)
{
    auto *process = new QProcess(this);
    process->setProgram(vmScriptPath());
    process->setArguments(args);
    process->setWorkingDirectory(m_repoRoot);
    process->setProcessEnvironment(ensureUtf8Environment());

    connect(process, &QProcess::readyReadStandardOutput, this, [this, process]() {
        const QString output = decodeUtf8Text(process->readAllStandardOutput()).trimmed();
        if (!output.isEmpty()) {
            appendLog(output);
        }
    });
    connect(process, &QProcess::readyReadStandardError, this, [this, process]() {
        const QString output = decodeUtf8Text(process->readAllStandardError()).trimmed();
        if (!output.isEmpty()) {
            appendLog(output);
        }
    });
    connect(process,
            qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            this,
            [this, process, refreshAfter](int exitCode, QProcess::ExitStatus status) {
                appendLog(uiText(QStringLiteral("命令结束: exitCode=%1, status=%2"),
                                 QStringLiteral("Command finished: exitCode=%1, status=%2"))
                              .arg(exitCode)
                              .arg(status == QProcess::NormalExit ? QStringLiteral("Normal") : QStringLiteral("Crash")));
                if (refreshAfter) {
                    QTimer::singleShot(500, this, &MainWindow::refreshInstances);
                }
                process->deleteLater();
            });

    appendLog(uiText(QStringLiteral("执行命令: vm.sh %1"), QStringLiteral("Running command: vm.sh %1")).arg(args.join(' ')));
    process->start();
}

void MainWindow::startDetachedVmCommand(const QStringList &args, bool preferEmbedded)
{
    appendLog(uiText(QStringLiteral("后台执行命令: vm.sh %1"), QStringLiteral("Running detached command: vm.sh %1")).arg(args.join(' ')));
    QProcess process;
    process.setProgram(vmScriptPath());
    process.setArguments(args);
    process.setWorkingDirectory(m_repoRoot);

    QProcessEnvironment env = ensureUtf8Environment();
    const QString command = args.isEmpty() ? QString() : args.first();
    const bool isVmLaunch = (command == QStringLiteral("up-bg")
                             || command == QStringLiteral("install-bg")
                             || command == QStringLiteral("live-bg"));
    if (preferEmbedded && isVmLaunch && ensureEmbeddedWebAssetsReady()) {
        env.insert(QStringLiteral("AND_VM_NO_POPUP"), QStringLiteral("1"));
        appendLog(uiText(QStringLiteral("已启用 no-popup + 内嵌控制模式。"),
                         QStringLiteral("Enabled no-popup + embedded control mode.")));
    }
    process.setProcessEnvironment(env);

    const bool ok = process.startDetached();
    if (!ok) {
        QMessageBox::warning(this,
                             uiText(QStringLiteral("启动失败"), QStringLiteral("Startup failed")),
                             uiText(QStringLiteral("无法启动 vm.sh %1"), QStringLiteral("Unable to start vm.sh %1")).arg(args.join(' ')));
        appendLog(uiText(QStringLiteral("启动失败"), QStringLiteral("Startup failed")));
        return;
    }
    QTimer::singleShot(1200, this, &MainWindow::refreshInstances);
    QTimer::singleShot(3000, this, &MainWindow::refreshInstances);
}

void MainWindow::clearDetails()
{
    if (m_leftCurrentInstanceLabel) {
        m_leftCurrentInstanceLabel->setText(uiText(QStringLiteral("未选择实例"), QStringLiteral("No instance selected")));
    }
    if (m_leftCurrentStatusLabel) {
        m_leftCurrentStatusLabel->setText(uiText(QStringLiteral("未选择"), QStringLiteral("No selection")));
        m_leftCurrentStatusLabel->setStyleSheet(
            QStringLiteral("background:#1f2937;border:1px solid #374151;color:#cbd5e1;border-radius:999px;padding:4px 10px;font-weight:700;"));
    }
    m_instanceNameLabel->setText(QStringLiteral("-"));
    m_runtimeStateLabel->setText(QStringLiteral("-"));
    m_runtimeStateLabel->setStyleSheet(QString());
    m_pidLabel->setText(QStringLiteral("-"));
    m_cpuUsageLabel->setText(QStringLiteral("-"));
    m_rssLabel->setText(QStringLiteral("-"));
    if (m_vszLabel) {
        m_vszLabel->setText(QStringLiteral("-"));
    }
    if (m_threadsLabel) {
        m_threadsLabel->setText(QStringLiteral("-"));
    }
    if (m_elapsedLabel) {
        m_elapsedLabel->setText(QStringLiteral("-"));
    }
    if (m_processStateLabel) {
        m_processStateLabel->setText(QStringLiteral("-"));
    }
    if (m_guestNetRxLabel) {
        m_guestNetRxLabel->setText(QStringLiteral("-"));
    }
    if (m_guestNetTxLabel) {
        m_guestNetTxLabel->setText(QStringLiteral("-"));
    }
    if (m_guestMemoryLabel) {
        m_guestMemoryLabel->setText(QStringLiteral("-"));
    }
    if (m_guestProcessCountLabel) {
        m_guestProcessCountLabel->setText(QStringLiteral("-"));
    }
    if (m_guestMetricsStatusLabel) {
        m_guestMetricsStatusLabel->setText(guestMetricsStatusText(QString(), QString()));
    }
    if (m_guestTypeLabel) {
        m_guestTypeLabel->setText(QStringLiteral("-"));
    }
    if (m_diskInterfaceLabel) {
        m_diskInterfaceLabel->setText(QStringLiteral("-"));
    }
    m_configPathLabel->setText(QStringLiteral("-"));
    m_diskPathLabel->setText(QStringLiteral("-"));
    m_vncPortLabel->setText(QStringLiteral("-"));

    const QSignalBlocker b1(m_guestFamilyConfigCombo);
    const QSignalBlocker b2(m_guestVariantConfigCombo);
    const QSignalBlocker b3(m_virtualHardwareCombo);
    const QSignalBlocker b4(m_diskInterfaceCombo);
    const QSignalBlocker b5(m_isoPathEdit);
    const QSignalBlocker b6(m_cpuSpin);
    const QSignalBlocker b7(m_memorySpin);
    const QSignalBlocker b8(m_diskSpin);
    const QSignalBlocker b9(m_resolutionPresetCombo);
    const QSignalBlocker b10(m_displayWidthSpin);
    const QSignalBlocker b11(m_displayHeightSpin);
    const QSignalBlocker b12(m_streamQualityCombo);
    const QSignalBlocker b13(m_displayModeCombo);
    const QSignalBlocker b14(m_accelModeCombo);
    const QSignalBlocker b15(m_displayGlCheck);
    const QSignalBlocker b16(m_vncDisplaySpin);
    const QSignalBlocker b17(m_adbEnabledCheck);
    const QSignalBlocker b18(m_adbHostPortSpin);
    const QSignalBlocker b19(m_adbGuestPortSpin);
    const QSignalBlocker b20(m_hostForwardEdit);
    const QSignalBlocker b21(m_gpuEdit);

    if (m_guestFamilyConfigCombo) {
        m_guestFamilyConfigCombo->setCurrentIndex(0);
    }
    populateGuestVariantCombo(m_guestVariantConfigCombo, QStringLiteral("android"), QStringLiteral("android-x86_64"));
    populateVirtualHardwareCombo(m_virtualHardwareCombo, QStringLiteral("android-x86_64"), QStringLiteral("pc-q35-bios"));
    populateDiskInterfaceCombo(m_diskInterfaceCombo, QStringLiteral("virtio"));
    m_isoPathEdit->clear();
    m_cpuSpin->setValue(1);
    m_memorySpin->setValue(1024);
    m_diskSpin->setValue(16);
    m_displayWidthSpin->setValue(1280);
    m_displayHeightSpin->setValue(800);
    if (m_resolutionPresetCombo) {
        m_resolutionPresetCombo->setCurrentIndex(resolutionPresetIndexForSize(1280, 800));
    }
    if (m_streamQualityCombo) {
        const int idx = m_streamQualityCombo->findData(QStringLiteral("balanced"));
        m_streamQualityCombo->setCurrentIndex(idx >= 0 ? idx : 0);
    }
    m_displayModeCombo->setCurrentText(QStringLiteral("auto"));
    m_accelModeCombo->setCurrentText(QStringLiteral("auto"));
    m_displayGlCheck->setChecked(false);
    m_vncDisplaySpin->setValue(7);
    m_adbEnabledCheck->setChecked(true);
    m_adbHostPortSpin->setValue(5555);
    m_adbGuestPortSpin->setValue(5555);
    m_hostForwardEdit->clear();
    m_gpuEdit->setText(QStringLiteral("VGA"));
    m_canRenameCurrent = false;
    m_canDeleteCurrent = false;
    m_currentLauncherLogPath.clear();
    m_currentSerialLogPath.clear();
    m_currentInstanceDirPath.clear();
    m_currentVmWindowTitle.clear();
    m_currentEmbeddedUrl.clear();
    m_currentGuestFamily.clear();
    m_currentGuestVariant.clear();
    m_currentVirtualHardwareProfile.clear();
    m_currentResourcePolicyMode = QStringLiteral("auto");
    m_currentReservedCpuCores = -1;
    m_currentReservedMemoryMiB = -1;
    m_currentVncWsPort = 0;
    m_embeddedInstanceName.clear();
    m_embeddedWindowId = 0;
    updateGuestConfigHelpText();
    updateCurrentResourceAdvisory();
    if (m_runtimeLogView) {
        m_runtimeLogView->setPlainText(uiText(
            QStringLiteral("当前 Qt 管理器会优先尝试“右侧内嵌 noVNC 控制区”，失败时再回退为原生 QEMU 窗口。\n\n"
                           "点击“启动 / 安装镜像 / Live 镜像”后，若右侧没有画面，请先看这里的 launcher.log / serial.log。"),
            QStringLiteral("The Qt manager will first try the embedded noVNC console on the right. If it fails, it falls back to a native QEMU window.\n\n"
                           "After clicking Start / Install image / Live image, if nothing appears on the right, check launcher.log / serial.log here first.")));
    }
    setEmbeddedPlaceholder(uiText(
        QStringLiteral("右侧控制区尚未连接到虚拟机画面。\n\n"
                       "选择实例后，这里会优先尝试通过 noVNC 内嵌控制画面；如果当前环境不支持，则保留原生窗口回退。"),
        QStringLiteral("The console area on the right is not connected to any VM display yet.\n\n"
                       "After you select an instance, the app will try to embed the display via noVNC first; if unsupported in the current environment, it will fall back to the native window.")));
    refreshInstanceStatusPage();
    updateDetailButtons();
}

void MainWindow::loadInstanceDetails(const QString &instanceName)
{
    int exitCode = 0;
    QString stdErr;
    const QString stdOut = runVmCommandSync({QStringLiteral("details"), instanceName}, 8000, &exitCode, &stdErr);
    if (!stdErr.trimmed().isEmpty()) {
        appendLog(stdErr.trimmed());
    }
    if (exitCode != 0) {
        clearDetails();
        return;
    }

    const auto values = parseKeyValues(stdOut);
    m_selectedInstanceName = values.value(QStringLiteral("INSTANCE_NAME"), instanceName);
    const bool running = values.value(QStringLiteral("RUNNING")) == QStringLiteral("1");
    const bool diskPresent = values.value(QStringLiteral("DISK_PRESENT"), QStringLiteral("0")) == QStringLiteral("1");
    const QString runtimeState = values.value(QStringLiteral("RUNTIME_STATE")).trimmed().isEmpty()
                                     ? (running ? QStringLiteral("running")
                                                : (diskPresent ? QStringLiteral("stopped")
                                                               : QStringLiteral("uninstalled")))
                                     : values.value(QStringLiteral("RUNTIME_STATE")).trimmed();

    m_instanceNameLabel->setText(m_selectedInstanceName);
    m_runtimeStateLabel->setText(runtimeState);
    applyRuntimeStateLabelStyle(m_runtimeStateLabel, runtimeState);
    if (m_leftCurrentInstanceLabel) {
        m_leftCurrentInstanceLabel->setText(m_selectedInstanceName);
    }
    if (m_leftCurrentStatusLabel) {
        m_leftCurrentStatusLabel->setText(statusDisplayText(runtimeState));
        m_leftCurrentStatusLabel->setStyleSheet(statusBadgeStyle(runtimeState));
    }
    m_pidLabel->setText(values.value(QStringLiteral("PID"), QStringLiteral("-")));
    m_cpuUsageLabel->setText(QStringLiteral("-"));
    m_rssLabel->setText(QStringLiteral("-"));
    if (m_vszLabel) {
        m_vszLabel->setText(QStringLiteral("-"));
    }
    if (m_threadsLabel) {
        m_threadsLabel->setText(QStringLiteral("-"));
    }
    if (m_elapsedLabel) {
        m_elapsedLabel->setText(QStringLiteral("-"));
    }
    if (m_processStateLabel) {
        m_processStateLabel->setText(processStateDisplayText(values.value(QStringLiteral("PROCESS_STATE"))));
    }
    if (m_guestNetRxLabel) {
        m_guestNetRxLabel->setText(QStringLiteral("-"));
    }
    if (m_guestNetTxLabel) {
        m_guestNetTxLabel->setText(QStringLiteral("-"));
    }
    if (m_guestMemoryLabel) {
        m_guestMemoryLabel->setText(QStringLiteral("-"));
    }
    if (m_guestProcessCountLabel) {
        m_guestProcessCountLabel->setText(QStringLiteral("-"));
    }
    if (m_guestMetricsStatusLabel) {
        m_guestMetricsStatusLabel->setText(guestMetricsStatusText(QStringLiteral("not_running"), QString()));
    }
    m_currentGuestFamily = values.value(QStringLiteral("GUEST_OS_FAMILY"), QStringLiteral("android")).trimmed();
    m_currentGuestVariant = values.value(QStringLiteral("GUEST_OS_VARIANT"), QStringLiteral("android-x86_64")).trimmed();
    m_currentVirtualHardwareProfile = values.value(QStringLiteral("VIRTUAL_HW_PROFILE"), QStringLiteral("pc-q35-bios")).trimmed();
    m_currentResourcePolicyMode = values.value(QStringLiteral("RESOURCE_POLICY_MODE"), QStringLiteral("auto")).trimmed();
    m_currentReservedCpuCores = values.value(QStringLiteral("RESOURCE_RESERVED_CPU_CORES_EFFECTIVE"), QStringLiteral("-1")).toInt();
    m_currentReservedMemoryMiB = values.value(QStringLiteral("RESOURCE_RESERVED_MEMORY_MIB_EFFECTIVE"), QStringLiteral("-1")).toInt();
    if (m_guestTypeLabel) {
        m_guestTypeLabel->setText(guestDisplayName(m_currentGuestFamily, m_currentGuestVariant));
    }
    if (m_diskInterfaceLabel) {
        const QString diskInterface = values.value(QStringLiteral("DISK_INTERFACE"),
                                                   defaultDiskInterfaceForGuestFamily(m_currentGuestFamily));
        const QString firmware = values.value(QStringLiteral("BOOT_FIRMWARE"), QStringLiteral("bios")).toUpper();
        const QString virtioHint =
            (m_currentGuestFamily == QStringLiteral("windows")
             ? (values.value(QStringLiteral("WINDOWS_VIRTIO_ISO")).trimmed().isEmpty()
                    ? uiText(QStringLiteral("\nVirtIO 驱动盘：未检测到"),
                             QStringLiteral("\nVirtIO driver disk: not detected"))
                    : uiText(QStringLiteral("\nVirtIO 驱动盘：已检测到"),
                             QStringLiteral("\nVirtIO driver disk: detected")))
             : QString());
        m_diskInterfaceLabel->setText(
            uiText(QStringLiteral("虚拟硬件：%1\n启动固件：%2\n磁盘接口：%3%4"),
                   QStringLiteral("Virtual hardware: %1\nBoot firmware: %2\nDisk interface: %3%4"))
                .arg(virtualHardwareLabel(m_currentVirtualHardwareProfile), firmware, diskInterface.toUpper(), virtioHint));
    }
    m_configPathLabel->setText(values.value(QStringLiteral("CONFIG_PATH"), QStringLiteral("-")));
    m_diskPathLabel->setText(values.value(QStringLiteral("DISK_IMAGE"), QStringLiteral("-")));
    m_vncPortLabel->setText(QStringLiteral("127.0.0.1:%1").arg(values.value(QStringLiteral("VNC_PORT"), QStringLiteral("-"))));

    const QSignalBlocker b1(m_guestFamilyConfigCombo);
    const QSignalBlocker b2(m_guestVariantConfigCombo);
    const QSignalBlocker b3(m_virtualHardwareCombo);
    const QSignalBlocker b4(m_diskInterfaceCombo);
    const QSignalBlocker b5(m_isoPathEdit);
    const QSignalBlocker b6(m_cpuSpin);
    const QSignalBlocker b7(m_memorySpin);
    const QSignalBlocker b8(m_diskSpin);
    const QSignalBlocker b9(m_resolutionPresetCombo);
    const QSignalBlocker b10(m_displayWidthSpin);
    const QSignalBlocker b11(m_displayHeightSpin);
    const QSignalBlocker b12(m_streamQualityCombo);
    const QSignalBlocker b13(m_displayModeCombo);
    const QSignalBlocker b14(m_accelModeCombo);
    const QSignalBlocker b15(m_displayGlCheck);
    const QSignalBlocker b16(m_vncDisplaySpin);
    const QSignalBlocker b17(m_adbEnabledCheck);
    const QSignalBlocker b18(m_adbHostPortSpin);
    const QSignalBlocker b19(m_adbGuestPortSpin);
    const QSignalBlocker b20(m_hostForwardEdit);
    const QSignalBlocker b21(m_gpuEdit);

    if (m_guestFamilyConfigCombo) {
        const int familyIndex = m_guestFamilyConfigCombo->findData(m_currentGuestFamily);
        m_guestFamilyConfigCombo->setCurrentIndex(familyIndex >= 0 ? familyIndex : 0);
    }
    populateGuestVariantCombo(m_guestVariantConfigCombo, m_currentGuestFamily, m_currentGuestVariant);
    populateVirtualHardwareCombo(m_virtualHardwareCombo, m_currentGuestVariant, m_currentVirtualHardwareProfile);
    populateDiskInterfaceCombo(m_diskInterfaceCombo,
                               values.value(QStringLiteral("DISK_INTERFACE"),
                                            defaultDiskInterfaceForGuestFamily(m_currentGuestFamily)));
    m_isoPathEdit->setText(values.value(QStringLiteral("INSTALL_MEDIA_PATH"),
                                        values.value(QStringLiteral("INSTALL_ISO_PATH"),
                                                     values.value(QStringLiteral("ANDROID_ISO_PATH")))));
    m_cpuSpin->setValue(values.value(QStringLiteral("CPU_CORES"), QStringLiteral("1")).toInt());
    m_memorySpin->setValue(values.value(QStringLiteral("MEMORY_MIB"), QStringLiteral("1024")).toInt());
    m_diskSpin->setValue(values.value(QStringLiteral("DISK_SIZE_GIB"), QStringLiteral("16")).toInt());
    const int displayWidth = values.value(QStringLiteral("DISPLAY_WIDTH"), QStringLiteral("1280")).toInt();
    const int displayHeight = values.value(QStringLiteral("DISPLAY_HEIGHT"), QStringLiteral("800")).toInt();
    m_displayWidthSpin->setValue(displayWidth);
    m_displayHeightSpin->setValue(displayHeight);
    if (m_resolutionPresetCombo) {
        m_resolutionPresetCombo->setCurrentIndex(resolutionPresetIndexForSize(displayWidth, displayHeight));
    }
    if (m_streamQualityCombo) {
        const QString qualityKey = streamQualityKeyForValues(values.value(QStringLiteral("VNC_QUALITY"), QStringLiteral("6")).toInt(),
                                                             values.value(QStringLiteral("VNC_COMPRESSION"), QStringLiteral("5")).toInt());
        const int qualityIndex = m_streamQualityCombo->findData(qualityKey);
        if (qualityIndex >= 0) {
            m_streamQualityCombo->setCurrentIndex(qualityIndex);
        }
    }
    const QString displayMode = values.value(QStringLiteral("DISPLAY_MODE"), QStringLiteral("auto"));
    const int displayIndex = m_displayModeCombo->findText(displayMode);
    if (displayIndex >= 0) {
        m_displayModeCombo->setCurrentIndex(displayIndex);
    }
    const QString accelMode = values.value(QStringLiteral("ACCEL_MODE"), QStringLiteral("auto"));
    const int accelIndex = m_accelModeCombo->findText(accelMode);
    if (accelIndex >= 0) {
        m_accelModeCombo->setCurrentIndex(accelIndex);
    }
    m_displayGlCheck->setChecked(values.value(QStringLiteral("DISPLAY_GL")) == QStringLiteral("1"));
    m_vncDisplaySpin->setValue(values.value(QStringLiteral("VNC_DISPLAY"), QStringLiteral("7")).toInt());
    m_adbEnabledCheck->setChecked(values.value(QStringLiteral("ADB_FORWARD_ENABLED"), QStringLiteral("1")) == QStringLiteral("1"));
    m_adbHostPortSpin->setValue(values.value(QStringLiteral("ADB_HOST_PORT"), QStringLiteral("5555")).toInt());
    m_adbGuestPortSpin->setValue(values.value(QStringLiteral("ADB_GUEST_PORT"), QStringLiteral("5555")).toInt());
    m_hostForwardEdit->setText(values.value(QStringLiteral("HOST_FORWARD_TCP")));
    m_gpuEdit->setText(values.value(QStringLiteral("GPU_DEVICE"), QStringLiteral("VGA")));

    m_currentLauncherLogPath = values.value(QStringLiteral("LAUNCHER_LOG"));
    m_currentSerialLogPath = values.value(QStringLiteral("SERIAL_LOG"));
    m_currentInstanceDirPath = values.value(QStringLiteral("VM_DIR"));
    m_currentVmWindowTitle = values.value(QStringLiteral("VM_NAME"));
    m_currentVncWsPort = values.value(QStringLiteral("VNC_WS_PORT"), QStringLiteral("0")).toInt();
    m_canRenameCurrent = values.value(QStringLiteral("CAN_RENAME")) == QStringLiteral("1");
    m_canDeleteCurrent = values.value(QStringLiteral("CAN_DELETE")) == QStringLiteral("1");
    updateGuestConfigHelpText();
    updateCurrentResourceAdvisory();
    loadRuntimeLogs();
    refreshRuntimeMetrics();
    tryEmbedCurrentInstance(false);
    updateDetailButtons();
}

void MainWindow::updateDetailButtons()
{
    const bool hasSelection = m_table->rowCount() > 0;
    const bool multiSelection = selectedInstanceNames().size() > 1;
    const bool androidGuest = isAndroidGuestFamily(m_currentGuestFamily);
    m_saveConfigButton->setEnabled(hasSelection);
    if (m_optimizeConfigButton) {
        m_optimizeConfigButton->setEnabled(hasSelection);
        m_optimizeConfigButton->setToolTip(
            hasSelection
                ? uiText(QStringLiteral("按当前宿主机预算与已运行实例，回写推荐的 CPU / 内存配置"),
                         QStringLiteral("Write back recommended CPU / memory values based on the current host budget and running instances"))
                : uiText(QStringLiteral("选择实例后可根据当前宿主机预算一键优化资源"),
                         QStringLiteral("Select an instance to optimize its resources against the current host budget")));
    }
    m_installApkButton->setEnabled(hasSelection && androidGuest);
    m_installApkButton->setToolTip(androidGuest
                                       ? uiText(QStringLiteral("向当前 Android 实例安装 APK"),
                                                QStringLiteral("Install an APK into the current Android instance"))
                                       : uiText(QStringLiteral("仅 Android 实例支持 APK 安装"),
                                                QStringLiteral("APK installation is only supported for Android instances")));
    m_backupButton->setEnabled(hasSelection);
    m_restoreBackupButton->setEnabled(hasSelection);
    if (m_exportPackageButton) {
        m_exportPackageButton->setEnabled(hasSelection);
    }
    if (m_importPackageButton) {
        m_importPackageButton->setEnabled(true);
    }
    m_snapshotButton->setEnabled(hasSelection);
    m_restoreSnapshotButton->setEnabled(hasSelection);
    m_deleteSnapshotButton->setEnabled(hasSelection);
    m_renameButton->setEnabled(hasSelection && m_canRenameCurrent);
    m_deleteButton->setEnabled(hasSelection && m_canDeleteCurrent);
    m_openLauncherLogButton->setEnabled(hasSelection && !m_currentLauncherLogPath.isEmpty());
    m_openSerialLogButton->setEnabled(hasSelection && !m_currentSerialLogPath.isEmpty());
    m_openInstanceDirButton->setEnabled(hasSelection);
    if (m_embedRetryButton) {
        m_embedRetryButton->setEnabled(hasSelection);
    }
    if (m_toolbarCreateAction) {
        m_toolbarCreateAction->setEnabled(true);
    }
    if (m_toolbarRefreshAction) {
        m_toolbarRefreshAction->setEnabled(true);
    }
    if (m_toolbarDeleteAction) {
        m_toolbarDeleteAction->setEnabled(hasSelection && (multiSelection || m_canDeleteCurrent));
        m_toolbarDeleteAction->setText(multiSelection ? uiText(QStringLiteral("删除所选"), QStringLiteral("Delete selected"))
                                                      : uiText(QStringLiteral("删除"), QStringLiteral("Delete")));
        m_toolbarDeleteAction->setToolTip(multiSelection
                                              ? uiText(QStringLiteral("删除当前选中的多个实例"),
                                                       QStringLiteral("Delete the currently selected instances"))
                                              : uiText(QStringLiteral("删除当前实例"),
                                                       QStringLiteral("Delete the current instance")));
    }
    updatePowerButtons();
}

void MainWindow::updatePowerButtons()
{
    const bool hasSelection = m_table && m_table->rowCount() > 0;
    const bool multiSelection = hasSelection && selectedInstanceNames().size() > 1;
    const QString runtimeState = m_runtimeStateLabel ? m_runtimeStateLabel->text() : QString();
    const bool running = (runtimeState == QStringLiteral("running"));
    const bool suspended = (runtimeState == QStringLiteral("suspended"));
    const bool active = running || suspended;
    const bool uninstalled = (runtimeState == QStringLiteral("uninstalled"));

    if (m_powerButton) {
        m_powerButton->setEnabled(hasSelection);
        m_powerButton->setText(active ? uiText(QStringLiteral("停止"), QStringLiteral("Stop"))
                                      : (suspended ? uiText(QStringLiteral("恢复"), QStringLiteral("Resume"))
                                                   : uiText(QStringLiteral("启动"), QStringLiteral("Start"))));
        m_powerButton->setIcon(style()->standardIcon(active ? QStyle::SP_MediaStop
                                                            : (suspended ? QStyle::SP_BrowserReload
                                                                         : QStyle::SP_MediaPlay)));
        m_powerButton->setToolTip(active
                                      ? uiText(QStringLiteral("停止当前实例"), QStringLiteral("Stop the current instance"))
                                      : (suspended
                                             ? uiText(QStringLiteral("恢复当前实例"), QStringLiteral("Resume the current instance"))
                                             : (uninstalled
                                                    ? uiText(QStringLiteral("启动并重新创建虚拟磁盘"),
                                                             QStringLiteral("Start and recreate the virtual disk if needed"))
                                                    : uiText(QStringLiteral("启动当前实例"), QStringLiteral("Start the current instance")))));
    }
    if (m_stopButton) {
        m_stopButton->setEnabled(hasSelection && active);
        m_stopButton->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
    }
    if (m_suspendButton) {
        m_suspendButton->setEnabled(hasSelection && !multiSelection && running);
    }
    if (m_resumeButton) {
        m_resumeButton->setEnabled(hasSelection && !multiSelection && suspended);
    }
    if (m_toolbarStartAction) {
        m_toolbarStartAction->setEnabled(hasSelection && (multiSelection || !active || suspended));
        m_toolbarStartAction->setText(multiSelection
                                          ? uiText(QStringLiteral("启动/恢复所选"), QStringLiteral("Start/Resume selected"))
                                          : (suspended ? uiText(QStringLiteral("恢复"), QStringLiteral("Resume"))
                                                       : (uninstalled ? uiText(QStringLiteral("启动/安装"), QStringLiteral("Start/Install"))
                                                                      : uiText(QStringLiteral("启动"), QStringLiteral("Start")))));
        m_toolbarStartAction->setToolTip(multiSelection
                                             ? uiText(QStringLiteral("启动或恢复当前选中的多个实例"),
                                                      QStringLiteral("Start or resume the selected instances"))
                                             : (suspended
                                                    ? uiText(QStringLiteral("恢复当前实例"), QStringLiteral("Resume the current instance"))
                                                    : (uninstalled
                                                           ? uiText(QStringLiteral("启动并在缺失时重新创建虚拟磁盘"),
                                                                    QStringLiteral("Start and recreate the virtual disk if it is missing"))
                                                           : uiText(QStringLiteral("启动当前实例"), QStringLiteral("Start the current instance")))));
    }
    if (m_toolbarStopAction) {
        m_toolbarStopAction->setEnabled(hasSelection && (multiSelection || active));
        m_toolbarStopAction->setText(multiSelection ? uiText(QStringLiteral("停止所选"), QStringLiteral("Stop selected"))
                                                    : uiText(QStringLiteral("停止"), QStringLiteral("Stop")));
        m_toolbarStopAction->setToolTip(multiSelection
                                            ? uiText(QStringLiteral("停止当前选中的多个实例"),
                                                     QStringLiteral("Stop the currently selected instances"))
                                            : uiText(QStringLiteral("停止当前实例"),
                                                     QStringLiteral("Stop the current instance")));
    }
    if (m_toolbarSuspendAction) {
        m_toolbarSuspendAction->setEnabled(hasSelection && !multiSelection && running);
        m_toolbarSuspendAction->setToolTip(uiText(QStringLiteral("挂起当前实例"), QStringLiteral("Suspend the current instance")));
    }
    if (m_toolbarResumeAction) {
        m_toolbarResumeAction->setEnabled(hasSelection && !multiSelection && suspended);
        m_toolbarResumeAction->setToolTip(uiText(QStringLiteral("恢复当前实例"), QStringLiteral("Resume the current instance")));
    }
    if (m_toolbarStatusAction) {
        m_toolbarStatusAction->setEnabled(hasSelection && !multiSelection);
        m_toolbarStatusAction->setToolTip(multiSelection
                                              ? uiText(QStringLiteral("请先只选中一个实例后再查看状态"),
                                                       QStringLiteral("Select a single instance to view status"))
                                              : uiText(QStringLiteral("查看当前实例的详细状态"),
                                                       QStringLiteral("View detailed status for the current instance")));
    }
    if (m_toolbarSettingsAction) {
        m_toolbarSettingsAction->setToolTip(uiText(QStringLiteral("打开设置并切换界面语言"),
                                                   QStringLiteral("Open settings and switch interface language")));
    }
}

void MainWindow::updateGuestConfigHelpText()
{
    if (!m_guestConfigHelpLabel) {
        return;
    }

    if (!m_table || m_table->rowCount() == 0 || m_selectedInstanceName.trimmed().isEmpty()) {
        m_guestConfigHelpLabel->setText(uiText(
            QStringLiteral("<div style='color:#cbd5e1;'>选择实例后，这里会显示推荐镜像文件名和虚拟硬件兼容说明。</div>"),
            QStringLiteral("<div style='color:#cbd5e1;'>After selecting an instance, recommended image filenames and virtual hardware compatibility notes will appear here.</div>")));
        return;
    }

    QString variant = m_currentGuestVariant;
    if (m_guestVariantConfigCombo) {
        const QString comboVariant = m_guestVariantConfigCombo->currentData().toString().trimmed();
        if (!comboVariant.isEmpty()) {
            variant = comboVariant;
        }
    }

    QString hardwareProfile = m_currentVirtualHardwareProfile;
    if (m_virtualHardwareCombo) {
        const QString comboHardware = m_virtualHardwareCombo->currentData().toString().trimmed();
        if (!comboHardware.isEmpty()) {
            hardwareProfile = comboHardware;
        }
    }

    if (variant.trimmed().isEmpty()) {
        m_guestConfigHelpLabel->setText(uiText(
            QStringLiteral("<div style='color:#cbd5e1;'>选择系统版本后，这里会显示推荐镜像文件名和虚拟硬件兼容说明。</div>"),
            QStringLiteral("<div style='color:#cbd5e1;'>After selecting a guest version, recommended image filenames and virtual hardware compatibility notes will appear here.</div>")));
        return;
    }

    m_guestConfigHelpLabel->setText(guestSelectionHelpHtml(m_repoRoot, variant, hardwareProfile));
}

void MainWindow::loadCurrentDetails()
{
    if (m_table->rowCount() == 0) {
        clearDetails();
        return;
    }
    loadInstanceDetails(currentInstanceName());
}

void MainWindow::togglePowerForCurrent()
{
    if (m_runtimeStateLabel
        && (m_runtimeStateLabel->text() == QStringLiteral("running")
            || m_runtimeStateLabel->text() == QStringLiteral("suspended"))) {
        stopInstance();
        return;
    }
    startInstance();
}

void MainWindow::openCurrentSettings()
{
    if (!m_table || m_table->rowCount() == 0) {
        return;
    }

    loadCurrentDetails();
    const QString instanceName = currentInstanceName();

    QDialog dialog(this);
    dialog.setWindowTitle(uiText(QStringLiteral("实例设置 - %1"), QStringLiteral("Instance settings - %1")).arg(instanceName));
    dialog.setModal(true);
    dialog.resize(760, 760);

    auto *rootLayout = new QVBoxLayout(&dialog);
    rootLayout->setContentsMargins(16, 16, 16, 16);
    rootLayout->setSpacing(12);

    auto *header = new QFrame(&dialog);
    header->setStyleSheet(QStringLiteral("background:#121821;border:1px solid #243041;border-radius:12px;"));
    auto *headerLayout = new QVBoxLayout(header);
    headerLayout->setContentsMargins(14, 12, 14, 12);
    headerLayout->setSpacing(6);
    auto *titleLabel = new QLabel(uiText(QStringLiteral("编辑实例配置"), QStringLiteral("Edit instance configuration")), header);
    titleLabel->setStyleSheet(QStringLiteral("font-size:18px;font-weight:700;color:#f8fafc;"));
    auto *descLabel =
        new QLabel(uiText(QStringLiteral("像 VMware 的设置窗口一样，修改后直接保存即可应用到当前实例。"),
                          QStringLiteral("Like VMware's settings window, changes are applied to the current instance after you save them.")),
                   header);
    descLabel->setWordWrap(true);
    descLabel->setStyleSheet(QStringLiteral("color:#94a3b8;"));
    auto *metaLabel = new QLabel(
        uiText(QStringLiteral("实例：%1    当前状态：%2"), QStringLiteral("Instance: %1    Current status: %2"))
            .arg(instanceName, statusDisplayText(m_runtimeStateLabel->text())),
        header);
    metaLabel->setStyleSheet(QStringLiteral("color:#dbeafe;font-weight:600;"));
    headerLayout->addWidget(titleLabel);
    headerLayout->addWidget(descLabel);
    headerLayout->addWidget(metaLabel);
    rootLayout->addWidget(header);

    auto *scroll = new QScrollArea(&dialog);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *content = new QWidget(scroll);
    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(12);

    auto *guestGroup = new QGroupBox(uiText(QStringLiteral("客户机系统"), QStringLiteral("Guest system")), content);
    auto *guestForm = new QFormLayout(guestGroup);
    guestForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    guestForm->setHorizontalSpacing(14);
    guestForm->setVerticalSpacing(10);
    auto *guestFamilyCombo = new QComboBox(guestGroup);
    guestFamilyCombo->addItem(QStringLiteral("Android"), QStringLiteral("android"));
    guestFamilyCombo->addItem(QStringLiteral("Linux"), QStringLiteral("linux"));
    guestFamilyCombo->addItem(QStringLiteral("Windows"), QStringLiteral("windows"));
    auto *guestVariantCombo = new QComboBox(guestGroup);
    populateGuestVariantCombo(guestVariantCombo, m_currentGuestFamily, m_currentGuestVariant);
    auto *virtualHardwareCombo = new QComboBox(guestGroup);
    populateVirtualHardwareCombo(virtualHardwareCombo,
                                 m_currentGuestVariant,
                                 m_currentVirtualHardwareProfile.isEmpty() ? QStringLiteral("pc-q35-bios")
                                                                           : m_currentVirtualHardwareProfile);
    auto *diskInterfaceCombo = new QComboBox(guestGroup);
    populateDiskInterfaceCombo(diskInterfaceCombo,
                               m_diskInterfaceCombo ? m_diskInterfaceCombo->currentData().toString()
                                                   : defaultDiskInterfaceForGuestFamily(m_currentGuestFamily));
    const int guestFamilyIndex = guestFamilyCombo->findData(m_currentGuestFamily);
    guestFamilyCombo->setCurrentIndex(guestFamilyIndex >= 0 ? guestFamilyIndex : 0);
    guestForm->addRow(uiText(QStringLiteral("系统家族"), QStringLiteral("Guest family")), guestFamilyCombo);
    guestForm->addRow(uiText(QStringLiteral("系统版本"), QStringLiteral("Guest version")), guestVariantCombo);
    guestForm->addRow(uiText(QStringLiteral("虚拟硬件"), QStringLiteral("Virtual hardware")), virtualHardwareCombo);
    guestForm->addRow(uiText(QStringLiteral("磁盘接口"), QStringLiteral("Disk interface")), diskInterfaceCombo);
    auto *guestInfoCard = new QFrame(content);
    guestInfoCard->setStyleSheet(QStringLiteral("background:#0f172a;border:1px solid #243041;border-radius:10px;"));
    auto *guestInfoLayout = new QVBoxLayout(guestInfoCard);
    guestInfoLayout->setContentsMargins(12, 12, 12, 12);
    guestInfoLayout->setSpacing(6);
    auto *guestInfoHeader = new QLabel(uiText(QStringLiteral("系统说明"), QStringLiteral("System notes")), guestInfoCard);
    guestInfoHeader->setStyleSheet(QStringLiteral("font-size:15px;font-weight:700;color:#f8fafc;"));
    auto *guestInfoLabel = new QLabel(guestInfoCard);
    guestInfoLabel->setWordWrap(true);
    guestInfoLabel->setTextFormat(Qt::RichText);
    guestInfoLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    guestInfoLabel->setStyleSheet(QStringLiteral("color:#cbd5e1;line-height:1.55;"));
    guestInfoLayout->addWidget(guestInfoHeader);
    guestInfoLayout->addWidget(guestInfoLabel);

    auto *guestSection = new QWidget(content);
    auto *guestSectionLayout = new QHBoxLayout(guestSection);
    guestSectionLayout->setContentsMargins(0, 0, 0, 0);
    guestSectionLayout->setSpacing(12);
    guestSectionLayout->addWidget(guestGroup, 3);
    guestSectionLayout->addWidget(guestInfoCard, 2);
    contentLayout->addWidget(guestSection);

    auto *hardwareGroup = new QGroupBox(uiText(QStringLiteral("硬件"), QStringLiteral("Hardware")), content);
    auto *hardwareForm = new QFormLayout(hardwareGroup);
    hardwareForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    hardwareForm->setHorizontalSpacing(14);
    hardwareForm->setVerticalSpacing(10);

    auto *isoRow = new QWidget(hardwareGroup);
    auto *isoRowLayout = new QHBoxLayout(isoRow);
    isoRowLayout->setContentsMargins(0, 0, 0, 0);
    isoRowLayout->setSpacing(8);
    auto *isoEdit = new QLineEdit(m_isoPathEdit->text(), isoRow);
    auto *isoBrowseButton = new QPushButton(uiText(QStringLiteral("浏览"), QStringLiteral("Browse")), isoRow);
    isoRowLayout->addWidget(isoEdit, 1);
    isoRowLayout->addWidget(isoBrowseButton);

    auto *cpuSpin = new QSpinBox(hardwareGroup);
    cpuSpin->setRange(1, 128);
    cpuSpin->setValue(m_cpuSpin->value());
    auto *memorySpin = new QSpinBox(hardwareGroup);
    memorySpin->setRange(256, 262144);
    memorySpin->setSingleStep(256);
    memorySpin->setValue(m_memorySpin->value());
    auto *diskSpin = new QSpinBox(hardwareGroup);
    diskSpin->setRange(1, 2048);
    diskSpin->setValue(m_diskSpin->value());

    hardwareForm->addRow(uiText(QStringLiteral("镜像路径"), QStringLiteral("Image path")), isoRow);
    hardwareForm->addRow(uiText(QStringLiteral("CPU 核数"), QStringLiteral("CPU cores")), cpuSpin);
    hardwareForm->addRow(uiText(QStringLiteral("内存(MiB)"), QStringLiteral("Memory (MiB)")), memorySpin);
    hardwareForm->addRow(uiText(QStringLiteral("磁盘大小(GiB)"), QStringLiteral("Disk size (GiB)")), diskSpin);
    contentLayout->addWidget(hardwareGroup);

    auto *displayGroup = new QGroupBox(uiText(QStringLiteral("显示"), QStringLiteral("Display")), content);
    auto *displayForm = new QFormLayout(displayGroup);
    displayForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    displayForm->setHorizontalSpacing(14);
    displayForm->setVerticalSpacing(10);

    auto *resolutionPresetCombo = new QComboBox(displayGroup);
    for (const auto &preset : resolutionPresets()) {
        resolutionPresetCombo->addItem(preset.first, preset.second);
    }
    resolutionPresetCombo->setCurrentIndex(
        resolutionPresetIndexForSize(m_displayWidthSpin->value(), m_displayHeightSpin->value()));

    auto *displayModeCombo = new QComboBox(displayGroup);
    displayModeCombo->addItems({QStringLiteral("auto"), QStringLiteral("gtk"), QStringLiteral("vnc")});
    displayModeCombo->setCurrentText(m_displayModeCombo->currentText());

    auto *accelModeCombo = new QComboBox(displayGroup);
    accelModeCombo->addItems({QStringLiteral("auto"), QStringLiteral("kvm"), QStringLiteral("tcg")});
    accelModeCombo->setCurrentText(m_accelModeCombo->currentText());

    auto *displayGlCheck = new QCheckBox(uiText(QStringLiteral("启用 GL"), QStringLiteral("Enable GL")), displayGroup);
    displayGlCheck->setChecked(m_displayGlCheck->isChecked());

    auto *displayWidthSpin = new QSpinBox(displayGroup);
    displayWidthSpin->setRange(640, 7680);
    displayWidthSpin->setSingleStep(160);
    displayWidthSpin->setValue(m_displayWidthSpin->value());

    auto *displayHeightSpin = new QSpinBox(displayGroup);
    displayHeightSpin->setRange(480, 4320);
    displayHeightSpin->setSingleStep(90);
    displayHeightSpin->setValue(m_displayHeightSpin->value());

    auto *streamQualityCombo = new QComboBox(displayGroup);
    for (const StreamQualityProfile &profile : streamQualityProfiles()) {
        streamQualityCombo->addItem(QString::fromUtf8(profile.label), QString::fromLatin1(profile.key));
    }
    {
        const int idx = streamQualityCombo->findData(m_streamQualityCombo->currentData());
        streamQualityCombo->setCurrentIndex(idx >= 0 ? idx : 0);
    }

    auto *vncDisplaySpin = new QSpinBox(displayGroup);
    vncDisplaySpin->setRange(0, 99);
    vncDisplaySpin->setValue(m_vncDisplaySpin->value());

    displayForm->addRow(uiText(QStringLiteral("分辨率预设"), QStringLiteral("Resolution preset")), resolutionPresetCombo);
    displayForm->addRow(uiText(QStringLiteral("显示模式"), QStringLiteral("Display mode")), displayModeCombo);
    displayForm->addRow(uiText(QStringLiteral("加速模式"), QStringLiteral("Acceleration")), accelModeCombo);
    displayForm->addRow(QStringLiteral("OpenGL"), displayGlCheck);
    displayForm->addRow(uiText(QStringLiteral("分辨率宽度"), QStringLiteral("Display width")), displayWidthSpin);
    displayForm->addRow(uiText(QStringLiteral("分辨率高度"), QStringLiteral("Display height")), displayHeightSpin);
    displayForm->addRow(uiText(QStringLiteral("控制画质"), QStringLiteral("Stream quality")), streamQualityCombo);
    displayForm->addRow(QStringLiteral("VNC Display"), vncDisplaySpin);
    contentLayout->addWidget(displayGroup);

    auto *networkGroup = new QGroupBox(uiText(QStringLiteral("ADB / 网络"), QStringLiteral("ADB / Network")), content);
    auto *networkForm = new QFormLayout(networkGroup);
    networkForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    networkForm->setHorizontalSpacing(14);
    networkForm->setVerticalSpacing(10);

    auto *adbEnabledCheck = new QCheckBox(uiText(QStringLiteral("启用 ADB 转发"), QStringLiteral("Enable ADB forwarding")), networkGroup);
    adbEnabledCheck->setChecked(m_adbEnabledCheck->isChecked());
    auto *adbHostPortSpin = new QSpinBox(networkGroup);
    adbHostPortSpin->setRange(1, 65535);
    adbHostPortSpin->setValue(m_adbHostPortSpin->value());
    auto *adbGuestPortSpin = new QSpinBox(networkGroup);
    adbGuestPortSpin->setRange(1, 65535);
    adbGuestPortSpin->setValue(m_adbGuestPortSpin->value());
    auto *hostForwardRow = new QWidget(networkGroup);
    auto *hostForwardRowLayout = new QHBoxLayout(hostForwardRow);
    hostForwardRowLayout->setContentsMargins(0, 0, 0, 0);
    hostForwardRowLayout->setSpacing(8);
    auto *hostForwardEdit = new QLineEdit(m_hostForwardEdit->text(), hostForwardRow);
    hostForwardEdit->setPlaceholderText(hostForwardPlaceholderText());
    hostForwardEdit->setToolTip(uiText(QStringLiteral("支持固定映射，如 8080:80；也支持直接写 80 443（默认 auto），或写 auto:80。"),
                                       QStringLiteral("Supports fixed mappings such as 8080:80, direct guest ports like 80 443 (default auto), or auto:80.")));
    auto *hostForwardRandomButton = new QPushButton(uiText(QStringLiteral("随机生成"), QStringLiteral("Randomize")), hostForwardRow);
    hostForwardRowLayout->addWidget(hostForwardEdit, 1);
    hostForwardRowLayout->addWidget(hostForwardRandomButton);
    installHostForwardRandomizeButton(hostForwardRandomButton,
                                      hostForwardEdit,
                                      &dialog,
                                      [guestFamilyCombo, adbEnabledCheck, adbHostPortSpin, adbGuestPortSpin](QString *errorMessage)
                                          -> QList<int> {
                                          const QString family = guestFamilyCombo ? guestFamilyCombo->currentData().toString()
                                                                                  : QStringLiteral("android");
                                          if (!isAndroidGuestFamily(family)) {
                                              if (errorMessage) {
                                                  *errorMessage = uiText(
                                                      QStringLiteral("当前仅支持对运行中的 Android 实例自动探测客户机端口。"),
                                                      QStringLiteral("Automatic guest port detection is currently only supported for running Android instances."));
                                              }
                                              return {};
                                          }
                                          if (!adbEnabledCheck || !adbEnabledCheck->isChecked()) {
                                              if (errorMessage) {
                                                  *errorMessage = uiText(QStringLiteral("当前实例未启用 ADB 转发，无法自动探测。"),
                                                                         QStringLiteral("ADB forwarding is not enabled for the current instance, so automatic detection is unavailable."));
                                              }
                                              return {};
                                          }
                                          return discoverAndroidGuestListeningPorts(adbHostPortSpin ? adbHostPortSpin->value() : 0,
                                                                                   adbGuestPortSpin ? adbGuestPortSpin->value() : 0,
                                                                                   errorMessage);
                                      });
    auto *gpuEdit = new QLineEdit(m_gpuEdit->text(), networkGroup);

    networkForm->addRow(uiText(QStringLiteral("ADB 转发"), QStringLiteral("ADB forwarding")), adbEnabledCheck);
    networkForm->addRow(uiText(QStringLiteral("ADB 主机端口"), QStringLiteral("ADB host port")), adbHostPortSpin);
    networkForm->addRow(uiText(QStringLiteral("ADB Guest 端口"), QStringLiteral("ADB guest port")), adbGuestPortSpin);
    networkForm->addRow(uiText(QStringLiteral("额外端口转发"), QStringLiteral("Extra port forwarding")), hostForwardRow);
    networkForm->addRow(uiText(QStringLiteral("GPU 设备"), QStringLiteral("GPU device")), gpuEdit);
    contentLayout->addWidget(networkGroup);
    contentLayout->addStretch();

    scroll->setWidget(content);
    rootLayout->addWidget(scroll, 1);

    connect(isoBrowseButton, &QPushButton::clicked, &dialog, [&dialog, isoEdit]() {
        const QString path = QFileDialog::getOpenFileName(&dialog,
                                                          uiText(QStringLiteral("选择镜像"), QStringLiteral("Choose image")),
                                                          QDir::homePath(),
                                                          QStringLiteral("Image Files (*.iso *.img *.raw *.qcow2 *.qcow *.vmdk *.vdi *.vhd *.vhdx);;All Files (*)"));
        if (!path.isEmpty()) {
            isoEdit->setText(path);
        }
    });

    connect(guestFamilyCombo,
            &QComboBox::currentTextChanged,
            &dialog,
            [this, guestFamilyCombo, guestVariantCombo, virtualHardwareCombo, diskInterfaceCombo, guestInfoLabel]() {
                const QString family = guestFamilyCombo->currentData().toString();
                populateGuestVariantCombo(guestVariantCombo, family);
                const QString variant = guestVariantCombo->currentData().toString();
                populateVirtualHardwareCombo(virtualHardwareCombo, variant);
                const GuestVersionDefinition definition = guestVersionDefinitionForVariant(variant);
                populateDiskInterfaceCombo(diskInterfaceCombo,
                                           definition.diskInterface.isEmpty() ? defaultDiskInterfaceForGuestFamily(family)
                                                                              : definition.diskInterface);
                guestInfoLabel->setText(guestSelectionHelpHtml(m_repoRoot, variant, virtualHardwareCombo->currentData().toString()));
            });
    connect(guestVariantCombo,
            &QComboBox::currentTextChanged,
            &dialog,
            [this, guestVariantCombo, virtualHardwareCombo, diskInterfaceCombo, guestInfoLabel]() {
                const QString variant = guestVariantCombo->currentData().toString();
                populateVirtualHardwareCombo(virtualHardwareCombo, variant);
                const GuestVersionDefinition definition = guestVersionDefinitionForVariant(variant);
                populateDiskInterfaceCombo(diskInterfaceCombo,
                                           definition.diskInterface.isEmpty() ? defaultDiskInterfaceForGuestFamily(definition.family)
                                                                              : definition.diskInterface);
                guestInfoLabel->setText(guestSelectionHelpHtml(m_repoRoot, variant, virtualHardwareCombo->currentData().toString()));
            });
    connect(virtualHardwareCombo,
            &QComboBox::currentTextChanged,
            &dialog,
            [this, guestVariantCombo, virtualHardwareCombo, guestInfoLabel](const QString &) {
                guestInfoLabel->setText(guestSelectionHelpHtml(m_repoRoot,
                                                               guestVariantCombo->currentData().toString(),
                                                               virtualHardwareCombo->currentData().toString()));
            });
    guestInfoLabel->setText(
        guestSelectionHelpHtml(m_repoRoot, guestVariantCombo->currentData().toString(), virtualHardwareCombo->currentData().toString()));

    connect(resolutionPresetCombo,
            qOverload<int>(&QComboBox::currentIndexChanged),
            &dialog,
            [resolutionPresetCombo, displayWidthSpin, displayHeightSpin](int) {
                const QSize preset = resolutionPresetCombo->currentData().toSize();
                if (!preset.isValid()) {
                    return;
                }
                const QSignalBlocker b1(displayWidthSpin);
                const QSignalBlocker b2(displayHeightSpin);
                displayWidthSpin->setValue(preset.width());
                displayHeightSpin->setValue(preset.height());
            });
    const auto syncDialogPreset = [resolutionPresetCombo, displayWidthSpin, displayHeightSpin]() {
        const int idx = resolutionPresetIndexForSize(displayWidthSpin->value(), displayHeightSpin->value());
        const QSignalBlocker blocker(resolutionPresetCombo);
        resolutionPresetCombo->setCurrentIndex(idx);
    };
    connect(displayWidthSpin, qOverload<int>(&QSpinBox::valueChanged), &dialog, [syncDialogPreset](int) {
        syncDialogPreset();
    });
    connect(displayHeightSpin, qOverload<int>(&QSpinBox::valueChanged), &dialog, [syncDialogPreset](int) {
        syncDialogPreset();
    });

    auto *buttonRow = new QHBoxLayout();
    auto *openLogButton = new QPushButton(uiText(QStringLiteral("打开 launcher.log"),
                                                 QStringLiteral("Open launcher.log")),
                                          &dialog);
    auto *openDirButton = new QPushButton(uiText(QStringLiteral("打开实例目录"),
                                                 QStringLiteral("Open instance directory")),
                                          &dialog);
    auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    buttonRow->addWidget(openLogButton);
    buttonRow->addWidget(openDirButton);
    buttonRow->addStretch();
    buttonRow->addWidget(buttonBox);
    rootLayout->addLayout(buttonRow);

    openLogButton->setEnabled(!m_currentLauncherLogPath.isEmpty());
    openDirButton->setEnabled(!m_currentInstanceDirPath.isEmpty());

    connect(openLogButton, &QPushButton::clicked, this, &MainWindow::openLauncherLog);
    connect(openDirButton, &QPushButton::clicked, this, &MainWindow::openInstanceDir);
    connect(buttonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttonBox, &QDialogButtonBox::accepted, &dialog, [this,
                                                               &dialog,
                                                               instanceName,
                                                               guestFamilyCombo,
                                                               guestVariantCombo,
                                                               virtualHardwareCombo,
                                                               diskInterfaceCombo,
                                                               isoEdit,
                                                               cpuSpin,
                                                               memorySpin,
                                                               diskSpin,
                                                               resolutionPresetCombo,
                                                               displayModeCombo,
                                                               accelModeCombo,
                                                               displayGlCheck,
                                                               displayWidthSpin,
                                                               displayHeightSpin,
                                                               streamQualityCombo,
                                                               vncDisplaySpin,
                                                               adbEnabledCheck,
                                                               adbHostPortSpin,
                                                               adbGuestPortSpin,
                                                               hostForwardEdit,
                                                               gpuEdit]() {
        const int guestFamilyIndex = m_guestFamilyConfigCombo->findData(guestFamilyCombo->currentData());
        if (guestFamilyIndex >= 0) {
            m_guestFamilyConfigCombo->setCurrentIndex(guestFamilyIndex);
        }
        populateGuestVariantCombo(m_guestVariantConfigCombo,
                                  guestFamilyCombo->currentData().toString(),
                                  guestVariantCombo->currentData().toString());
        const int variantIndex = m_guestVariantConfigCombo->findData(guestVariantCombo->currentData());
        if (variantIndex >= 0) {
            m_guestVariantConfigCombo->setCurrentIndex(variantIndex);
        }
        populateVirtualHardwareCombo(m_virtualHardwareCombo,
                                     guestVariantCombo->currentData().toString(),
                                     virtualHardwareCombo->currentData().toString());
        const int hwIndex = m_virtualHardwareCombo->findData(virtualHardwareCombo->currentData());
        if (hwIndex >= 0) {
            m_virtualHardwareCombo->setCurrentIndex(hwIndex);
        }
        populateDiskInterfaceCombo(m_diskInterfaceCombo, diskInterfaceCombo->currentData().toString());
        const int diskIndex = m_diskInterfaceCombo->findData(diskInterfaceCombo->currentData());
        if (diskIndex >= 0) {
            m_diskInterfaceCombo->setCurrentIndex(diskIndex);
        }
        m_isoPathEdit->setText(isoEdit->text().trimmed());
        m_cpuSpin->setValue(cpuSpin->value());
        m_memorySpin->setValue(memorySpin->value());
        m_diskSpin->setValue(diskSpin->value());
        m_resolutionPresetCombo->setCurrentIndex(resolutionPresetCombo->currentIndex());
        m_displayModeCombo->setCurrentText(displayModeCombo->currentText());
        m_accelModeCombo->setCurrentText(accelModeCombo->currentText());
        m_displayGlCheck->setChecked(displayGlCheck->isChecked());
        m_displayWidthSpin->setValue(displayWidthSpin->value());
        m_displayHeightSpin->setValue(displayHeightSpin->value());
        const int qualityIndex = m_streamQualityCombo->findData(streamQualityCombo->currentData());
        if (qualityIndex >= 0) {
            m_streamQualityCombo->setCurrentIndex(qualityIndex);
        }
        m_vncDisplaySpin->setValue(vncDisplaySpin->value());
        m_adbEnabledCheck->setChecked(adbEnabledCheck->isChecked());
        m_adbHostPortSpin->setValue(adbHostPortSpin->value());
        m_adbGuestPortSpin->setValue(adbGuestPortSpin->value());
        QString normalizedHostForward;
        QString hostForwardError;
        QSet<int> reservedHostPorts = collectConfiguredLocalForwardPorts(m_repoRoot, instanceName);
        if (adbEnabledCheck->isChecked()) {
            reservedHostPorts.insert(adbHostPortSpin->value());
        }
        if (!normalizeAndValidateHostForwardText(hostForwardEdit->text(),
                                                 &normalizedHostForward,
                                                 &hostForwardError,
                                                 reservedHostPorts)) {
            showHostForwardValidationError(&dialog, hostForwardError);
            return;
        }
        m_hostForwardEdit->setText(normalizedHostForward);
        m_gpuEdit->setText(gpuEdit->text().trimmed());
        saveConfig();
        dialog.accept();
    });

    appendLog(uiText(QStringLiteral("已打开实例设置弹窗：%1"),
                     QStringLiteral("Opened instance settings dialog: %1")).arg(instanceName));
    dialog.exec();
}

void MainWindow::showInstanceContextMenu(const QPoint &pos)
{
    if (!m_table) {
        return;
    }

    QTableWidgetItem *item = m_table->itemAt(pos);
    if (item) {
        const int row = item->row();
        if (m_table->selectionModel() && !m_table->selectionModel()->isRowSelected(row, QModelIndex())) {
            m_table->clearSelection();
            m_table->selectRow(row);
        }
    }

    const bool hasRows = m_table->rowCount() > 0;
    const QStringList names = hasRows ? selectedInstanceNames() : QStringList{};
    const bool hasTarget = hasRows && !names.isEmpty();

    const bool multi = names.size() > 1;
    const bool running = (hasTarget && !multi && m_runtimeStateLabel
                          && m_runtimeStateLabel->text() == QStringLiteral("running"));
    const bool suspended = (hasTarget && !multi && m_runtimeStateLabel
                            && m_runtimeStateLabel->text() == QStringLiteral("suspended"));
    const bool active = running || suspended;
    const bool androidGuest = (!multi && isAndroidGuestFamily(m_currentGuestFamily));
    const QString currentName = (!names.isEmpty() ? names.first() : QString());
    const bool deletingDefault = (!multi && currentName == QStringLiteral("default"));
    QMenu menu(this);
    menu.setTitle(uiText(QStringLiteral("系统管理"), QStringLiteral("System management")));

    QAction *createAction = menu.addAction(uiText(QStringLiteral("新建系统实例"), QStringLiteral("Create system instance")));
    createAction->setIcon(style()->standardIcon(QStyle::SP_FileDialogNewFolder));

    QAction *createFromTemplateAction = menu.addAction(uiText(QStringLiteral("从模板创建"), QStringLiteral("Create from template")));
    createFromTemplateAction->setIcon(style()->standardIcon(QStyle::SP_DialogOpenButton));

    menu.addSeparator();

    QAction *openConsoleAction = menu.addAction(uiText(QStringLiteral("打开控制台"), QStringLiteral("Open console")));
    openConsoleAction->setIcon(style()->standardIcon(QStyle::SP_ComputerIcon));
    openConsoleAction->setEnabled(hasTarget && !multi);

    menu.addSeparator();

    QAction *startAction = menu.addAction(multi ? uiText(QStringLiteral("启动/恢复所选实例 (%1)"),
                                                         QStringLiteral("Start/Resume selected (%1)")).arg(names.size())
                                                : (suspended ? uiText(QStringLiteral("恢复"), QStringLiteral("Resume"))
                                                             : uiText(QStringLiteral("启动"), QStringLiteral("Start"))));
    startAction->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    QAction *stopAction = menu.addAction(multi ? uiText(QStringLiteral("停止所选实例 (%1)"),
                                                        QStringLiteral("Stop selected (%1)")).arg(names.size())
                                               : uiText(QStringLiteral("停止"), QStringLiteral("Stop")));
    stopAction->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
    QAction *suspendAction = menu.addAction(uiText(QStringLiteral("挂起"), QStringLiteral("Suspend")));
    suspendAction->setIcon(style()->standardIcon(QStyle::SP_MediaPause));
    QAction *resumeAction = menu.addAction(uiText(QStringLiteral("恢复"), QStringLiteral("Resume")));
    resumeAction->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
    QAction *startBgAction = menu.addAction(uiText(QStringLiteral("后台启动"), QStringLiteral("Start in background")));
    startBgAction->setIcon(style()->standardIcon(QStyle::SP_ArrowRight));
    startBgAction->setEnabled(hasTarget && !multi && !active);
    if (!hasTarget) {
        startAction->setEnabled(false);
        stopAction->setEnabled(false);
        suspendAction->setEnabled(false);
        resumeAction->setEnabled(false);
    } else if (multi) {
        startAction->setEnabled(true);
        stopAction->setEnabled(true);
        suspendAction->setEnabled(false);
        resumeAction->setEnabled(false);
    } else {
        startAction->setEnabled(!running);
        stopAction->setEnabled(active);
        suspendAction->setEnabled(running);
        resumeAction->setEnabled(suspended);
    }

    menu.addSeparator();

    QAction *settingsAction = menu.addAction(uiText(QStringLiteral("设置"), QStringLiteral("Settings")));
    settingsAction->setIcon(style()->standardIcon(QStyle::SP_FileDialogDetailedView));
    settingsAction->setEnabled(hasTarget && !multi);
    QAction *renameAction = menu.addAction(uiText(QStringLiteral("重命名"), QStringLiteral("Rename")));
    renameAction->setIcon(style()->standardIcon(QStyle::SP_FileDialogContentsView));
    renameAction->setEnabled(hasTarget && !multi && m_canRenameCurrent);
    QAction *cloneAction = menu.addAction(uiText(QStringLiteral("克隆实例"), QStringLiteral("Clone instance")));
    cloneAction->setIcon(style()->standardIcon(QStyle::SP_FileDialogNewFolder));
    cloneAction->setEnabled(hasTarget && !multi);
    QAction *exportPackageAction = menu.addAction(uiText(QStringLiteral("导出实例包"), QStringLiteral("Export package")));
    exportPackageAction->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
    exportPackageAction->setEnabled(hasTarget && !multi);
    QAction *importPackageAction = menu.addAction(uiText(QStringLiteral("导入实例包"), QStringLiteral("Import package")));
    importPackageAction->setIcon(style()->standardIcon(QStyle::SP_DialogOpenButton));
    QAction *deleteAction = menu.addAction(multi ? uiText(QStringLiteral("删除所选实例 (%1)"),
                                                          QStringLiteral("Delete selected (%1)")).arg(names.size())
                                                 : (deletingDefault ? uiText(QStringLiteral("删除 default 实例"),
                                                                             QStringLiteral("Delete default instance"))
                                                                    : uiText(QStringLiteral("删除实例"),
                                                                             QStringLiteral("Delete instance"))));
    deleteAction->setIcon(style()->standardIcon(QStyle::SP_TrashIcon));
    deleteAction->setEnabled(hasTarget && (multi || m_canDeleteCurrent));

    menu.addSeparator();

    QAction *installIsoAction = menu.addAction(uiText(QStringLiteral("安装镜像"), QStringLiteral("Install image")));
    installIsoAction->setIcon(style()->standardIcon(QStyle::SP_DriveCDIcon));
    installIsoAction->setEnabled(hasTarget && !multi);
    QAction *liveIsoAction = menu.addAction(uiText(QStringLiteral("Live 镜像"), QStringLiteral("Live image")));
    liveIsoAction->setIcon(style()->standardIcon(QStyle::SP_DialogOpenButton));
    liveIsoAction->setEnabled(hasTarget && !multi);
    QAction *adbAction = menu.addAction(uiText(QStringLiteral("连接 ADB"), QStringLiteral("Connect ADB")));
    adbAction->setIcon(style()->standardIcon(QStyle::SP_DriveNetIcon));
    adbAction->setEnabled(hasTarget && !multi && androidGuest);
    QAction *statusAction = menu.addAction(uiText(QStringLiteral("查看状态"), QStringLiteral("View status")));
    statusAction->setIcon(style()->standardIcon(QStyle::SP_FileDialogInfoView));
    statusAction->setEnabled(hasTarget && !multi);
    QAction *openDirAction = menu.addAction(uiText(QStringLiteral("打开实例目录"), QStringLiteral("Open instance folder")));
    openDirAction->setIcon(style()->standardIcon(QStyle::SP_DirOpenIcon));
    openDirAction->setEnabled(hasTarget && !multi);

    menu.addSeparator();

    QAction *refreshAction = menu.addAction(uiText(QStringLiteral("刷新列表"), QStringLiteral("Refresh list")));
    refreshAction->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));

    QAction *chosen = menu.exec(m_table->viewport()->mapToGlobal(pos));
    if (!chosen) {
        return;
    }

    if (chosen == createAction) {
        createInstance();
    } else if (chosen == createFromTemplateAction) {
        createInstanceFromTemplate();
    } else if (chosen == openConsoleAction) {
        if (m_rightTabs) {
            m_rightTabs->setCurrentIndex(0);
        }
        tryEmbedCurrentInstance(true);
        appendLog(uiText(QStringLiteral("已从右键菜单切换到控制台：%1"),
                         QStringLiteral("Switched to console from context menu: %1")).arg(currentInstanceName()));
    } else if (chosen == startAction) {
        if (multi) {
            startSelectedInstances();
        } else {
            startInstance();
        }
    } else if (chosen == stopAction) {
        if (multi) {
            stopSelectedInstances();
        } else {
            stopInstance();
        }
    } else if (chosen == suspendAction) {
        suspendInstance();
    } else if (chosen == resumeAction) {
        resumeInstance();
    } else if (chosen == startBgAction) {
        startInstanceBackground();
    } else if (chosen == installIsoAction) {
        installIso();
    } else if (chosen == liveIsoAction) {
        liveIso();
    } else if (chosen == statusAction) {
        showInstanceStatus();
    } else if (chosen == adbAction) {
        connectAdb();
    } else if (chosen == settingsAction) {
        openCurrentSettings();
    } else if (chosen == renameAction) {
        renameInstance();
    } else if (chosen == cloneAction) {
        cloneInstance();
    } else if (chosen == exportPackageAction) {
        exportInstancePackage();
    } else if (chosen == importPackageAction) {
        importInstancePackage();
    } else if (chosen == deleteAction) {
        if (multi) {
            deleteSelectedInstances();
        } else {
            deleteInstance();
        }
    } else if (chosen == openDirAction) {
        openInstanceDir();
    } else if (chosen == refreshAction) {
        refreshInstances();
    }
}

void MainWindow::showStatusPage()
{
    if (!m_rightTabs || !m_instanceStatusTab) {
        return;
    }
    const int index = m_rightTabs->indexOf(m_instanceStatusTab);
    if (index >= 0) {
        m_rightTabs->setCurrentIndex(index);
    }
}

void MainWindow::refreshInstanceStatusPage()
{
    if (!m_instanceStatusView || !m_instanceStatusSummaryLabel) {
        return;
    }

    if (!m_table || m_table->rowCount() == 0) {
        m_instanceStatusSummaryLabel->setText(uiText(
            QStringLiteral("<div style='padding:14px;background:#111827;border:1px solid #243041;border-radius:12px;color:#dbeafe;font-weight:700;'>当前未选择实例。</div>"),
            QStringLiteral("<div style='padding:14px;background:#111827;border:1px solid #243041;border-radius:12px;color:#dbeafe;font-weight:700;'>No instance selected.</div>")));
        m_instanceStatusView->setPlainText(uiText(QStringLiteral("选择实例后，这里会显示该实例的详细状态。"),
                                                  QStringLiteral("Select an instance to view its detailed status.")));
        return;
    }

    const QString instanceName = currentInstanceName().trimmed();
    if (instanceName.isEmpty()) {
        m_instanceStatusSummaryLabel->setText(uiText(
            QStringLiteral("<div style='padding:14px;background:#111827;border:1px solid #243041;border-radius:12px;color:#dbeafe;font-weight:700;'>当前未选择实例。</div>"),
            QStringLiteral("<div style='padding:14px;background:#111827;border:1px solid #243041;border-radius:12px;color:#dbeafe;font-weight:700;'>No instance selected.</div>")));
        m_instanceStatusView->setPlainText(uiText(QStringLiteral("选择实例后，这里会显示该实例的详细状态。"),
                                                  QStringLiteral("Select an instance to view its detailed status.")));
        return;
    }

    int exitCode = 0;
    QString stdErr;
    const QString statusOutput = runVmCommandSync({QStringLiteral("status"), instanceName}, 8000, &exitCode, &stdErr);
    if (!stdErr.trimmed().isEmpty()) {
        appendLog(stdErr.trimmed());
    }

    const QString runtimeState = m_runtimeStateLabel ? m_runtimeStateLabel->text().trimmed() : QString();
    const QString guestDisplay = guestDisplayName(m_currentGuestFamily, m_currentGuestVariant);
    const QString statusText = statusDisplayText(runtimeState);
    const QColor badgeColor = statusColor(runtimeState);
    const QString badgeHtml = QStringLiteral(
                                  "<span style='display:inline-block;padding:4px 12px;border-radius:999px;"
                                  "background:%1;color:#ffffff;font-weight:800;'>%2</span>")
                                  .arg(badgeColor.darker(180).name(), statusText.toHtmlEscaped());
    const QString adbInfo = (m_adbEnabledCheck && m_adbEnabledCheck->isChecked())
                                ? QStringLiteral("127.0.0.1:%1").arg(m_adbHostPortSpin ? m_adbHostPortSpin->value() : 0)
                                : uiText(QStringLiteral("未启用"), QStringLiteral("Disabled"));
    const QString vncInfo = m_vncPortLabel ? m_vncPortLabel->text().trimmed() : QStringLiteral("-");
    const QString processInfo = m_processStateLabel ? m_processStateLabel->text().trimmed() : QStringLiteral("-");
    const QString guestNote =
        m_guestMetricsStatusLabel
            ? m_guestMetricsStatusLabel->text().trimmed()
            : guestMetricsStatusText(QString(), QString());
    const auto infoLine = [](const QString &label, const QString &value) {
        return QStringLiteral("<div style='margin-top:4px;'><span style='color:#94a3b8;'>%1：</span>"
                              "<span style='color:#f8fafc;font-weight:700;'>%2</span></div>")
            .arg(label.toHtmlEscaped(), value.toHtmlEscaped());
    };
    const auto infoLineMultiline = [](const QString &label, const QString &value) {
        QString escaped = value.toHtmlEscaped();
        escaped.replace(QStringLiteral("\n"), QStringLiteral("<br/>"));
        return QStringLiteral("<div style='margin-top:4px;'><span style='color:#94a3b8;'>%1：</span>"
                              "<span style='color:#cbd5e1;'>%2</span></div>")
            .arg(label.toHtmlEscaped(), escaped);
    };
    const auto makeCard = [](const QString &title, const QString &bodyHtml) {
        return QStringLiteral(
                   "<td valign='top' width='50%'>"
                   "<div style='background:#111827;border:1px solid #243041;border-radius:12px;padding:12px 14px;height:100%;'>"
                   "<div style='color:#93c5fd;font-size:13px;font-weight:800;margin-bottom:6px;'>%1</div>%2</div></td>")
            .arg(title.toHtmlEscaped(), bodyHtml);
    };

    QString baseCard;
    baseCard += QStringLiteral("<div style='font-size:20px;font-weight:900;color:#f8fafc;'>%1</div>")
                    .arg(instanceName.toHtmlEscaped());
    baseCard += QStringLiteral("<div style='margin-top:8px;'>%1</div>").arg(badgeHtml);
    baseCard += infoLine(uiText(QStringLiteral("系统"), QStringLiteral("Guest")), guestDisplay);
    baseCard += infoLine(uiText(QStringLiteral("刷新时间"), QStringLiteral("Refreshed")), timestamp());
    baseCard += infoLine(uiText(QStringLiteral("配置资源"), QStringLiteral("Resources")),
                         uiText(QStringLiteral("%1 核 / %2 MiB / %3 GiB"),
                                QStringLiteral("%1 cores / %2 MiB / %3 GiB"))
                             .arg(m_cpuSpin ? m_cpuSpin->value() : 0)
                             .arg(m_memorySpin ? m_memorySpin->value() : 0)
                             .arg(m_diskSpin ? m_diskSpin->value() : 0));
    baseCard += infoLine(uiText(QStringLiteral("连接"), QStringLiteral("Connections")),
                         QStringLiteral("VNC %1 | ADB %2").arg(vncInfo, adbInfo));
    baseCard += infoLine(uiText(QStringLiteral("客户机采集"), QStringLiteral("Guest metrics")), guestNote);

    QString qemuCard;
    qemuCard += infoLine(QStringLiteral("PID"), m_pidLabel ? m_pidLabel->text().trimmed() : QStringLiteral("-"));
    qemuCard += infoLine(QStringLiteral("CPU"), m_cpuUsageLabel ? m_cpuUsageLabel->text().trimmed() : QStringLiteral("-"));
    qemuCard += infoLine(QStringLiteral("RSS"), m_rssLabel ? m_rssLabel->text().trimmed() : QStringLiteral("-"));
    qemuCard += infoLine(QStringLiteral("VSZ"), m_vszLabel ? m_vszLabel->text().trimmed() : QStringLiteral("-"));
    qemuCard += infoLine(uiText(QStringLiteral("线程数"), QStringLiteral("Threads")), m_threadsLabel ? m_threadsLabel->text().trimmed() : QStringLiteral("-"));
    qemuCard += infoLine(uiText(QStringLiteral("运行时长"), QStringLiteral("Uptime")), m_elapsedLabel ? m_elapsedLabel->text().trimmed() : QStringLiteral("-"));
    qemuCard += infoLine(uiText(QStringLiteral("进程状态"), QStringLiteral("Process state")), processInfo);

    QString guestCard;
    guestCard += infoLine(uiText(QStringLiteral("下载"), QStringLiteral("Download")), m_guestNetRxLabel ? m_guestNetRxLabel->text().trimmed() : QStringLiteral("-"));
    guestCard += infoLine(uiText(QStringLiteral("上传"), QStringLiteral("Upload")), m_guestNetTxLabel ? m_guestNetTxLabel->text().trimmed() : QStringLiteral("-"));
    guestCard += infoLine(uiText(QStringLiteral("客户机内存"), QStringLiteral("Guest memory")),
                          m_guestMemoryLabel ? m_guestMemoryLabel->text().trimmed() : QStringLiteral("-"));
    guestCard += infoLine(uiText(QStringLiteral("客户机进程数"), QStringLiteral("Guest processes")),
                          m_guestProcessCountLabel ? m_guestProcessCountLabel->text().trimmed() : QStringLiteral("-"));
    guestCard += infoLineMultiline(uiText(QStringLiteral("说明"), QStringLiteral("Notes")), guestNote);

    QString pathCard;
    pathCard += infoLineMultiline(uiText(QStringLiteral("配置文件"), QStringLiteral("Config file")),
                                  m_configPathLabel ? m_configPathLabel->text().trimmed() : QStringLiteral("-"));
    pathCard += infoLineMultiline(uiText(QStringLiteral("磁盘路径"), QStringLiteral("Disk path")),
                                  m_diskPathLabel ? m_diskPathLabel->text().trimmed() : QStringLiteral("-"));
    pathCard += infoLine(uiText(QStringLiteral("显示模式"), QStringLiteral("Display mode")),
                         m_displayModeCombo ? m_displayModeCombo->currentText().trimmed() : QStringLiteral("-"));
    pathCard += infoLine(uiText(QStringLiteral("加速模式"), QStringLiteral("Acceleration")),
                         m_accelModeCombo ? m_accelModeCombo->currentText().trimmed() : QStringLiteral("-"));

    QString summaryHtml;
    summaryHtml += QStringLiteral("<div style='background:#0f172a;border:1px solid #243041;border-radius:14px;padding:14px;'>");
    summaryHtml += QStringLiteral("<table width='100%' cellspacing='10' cellpadding='0'>");
    summaryHtml += QStringLiteral("<tr>%1%2</tr>").arg(makeCard(uiText(QStringLiteral("基础状态"), QStringLiteral("Base status")), baseCard),
                                                       makeCard(uiText(QStringLiteral("QEMU 运行指标"), QStringLiteral("QEMU metrics")), qemuCard));
    summaryHtml += QStringLiteral("<tr>%1%2</tr>").arg(makeCard(uiText(QStringLiteral("客户机指标"), QStringLiteral("Guest metrics")), guestCard),
                                                       makeCard(uiText(QStringLiteral("路径 / 运行配置"), QStringLiteral("Paths / runtime config")), pathCard));
    summaryHtml += QStringLiteral("</table></div>");
    m_instanceStatusSummaryLabel->setText(summaryHtml);

    if (exitCode != 0) {
        m_instanceStatusView->setPlainText(uiText(QStringLiteral("读取实例状态失败。"),
                                                  QStringLiteral("Failed to read instance status.")));
        return;
    }

    m_instanceStatusView->setPlainText(statusOutput.trimmed().isEmpty() ? uiText(QStringLiteral("(空)"), QStringLiteral("(empty)"))
                                                                       : statusOutput);
}

void MainWindow::loadRuntimeLogs()
{
    if (!m_runtimeLogView) {
        return;
    }

    QString text = uiText(QStringLiteral("显示模式：Qt 管理 + 原生 QEMU 窗口\n\n"),
                          QStringLiteral("Display mode: Qt manager + native QEMU window\n\n"));

    const auto appendFile = [&text](const QString &title, const QString &path) {
        text += QStringLiteral("==== %1 ====\n").arg(title);
        if (path.trimmed().isEmpty()) {
            text += uiText(QStringLiteral("(未提供路径)\n\n"),
                           QStringLiteral("(path not provided)\n\n"));
            return;
        }

        QFile file(path);
        if (!file.exists()) {
            text += uiText(QStringLiteral("文件不存在：%1\n\n"),
                           QStringLiteral("File does not exist: %1\n\n")).arg(path);
            return;
        }
        if (!file.open(QIODevice::ReadOnly)) {
            text += uiText(QStringLiteral("无法读取：%1\n\n"),
                           QStringLiteral("Unable to read: %1\n\n")).arg(path);
            return;
        }
        const QByteArray raw = file.readAll();
        QString content = decodeUtf8Text(raw);
        if (content.trimmed().isEmpty()) {
            content = uiText(QStringLiteral("(空)\n"), QStringLiteral("(empty)\n"));
        }
        text += uiText(QStringLiteral("路径：%1\n"), QStringLiteral("Path: %1\n")).arg(path);
        text += content;
        if (!text.endsWith('\n')) {
            text += '\n';
        }
        text += '\n';
    };

    appendFile(QStringLiteral("launcher.log"), m_currentLauncherLogPath);
    appendFile(QStringLiteral("serial.log"), m_currentSerialLogPath);

    m_runtimeLogView->setPlainText(text);
}

void MainWindow::clearEmbeddedControl()
{
    if (!m_embedViewport || !m_embedViewport->layout()) {
        return;
    }

    while (QLayoutItem *item = m_embedViewport->layout()->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            widget->deleteLater();
        }
        delete item;
    }
    m_embedWebView = nullptr;
}

void MainWindow::setEmbeddedPlaceholder(const QString &text)
{
    if (!m_embedViewport) {
        return;
    }

    clearEmbeddedControl();

    auto *label = new QLabel(text, m_embedViewport);
    label->setAlignment(Qt::AlignCenter);
    label->setWordWrap(true);
    label->setStyleSheet(QStringLiteral("color:#d7dce2;padding:24px;font-size:14px;"));
    m_embedViewport->layout()->addWidget(label);

    if (m_embedStatusLabel && m_embedStatusLabel->text().trimmed().isEmpty()) {
        m_embedStatusLabel->setText(uiText(QStringLiteral("等待尝试内嵌。"),
                                           QStringLiteral("Waiting to attempt embedding.")));
    }
}

QString MainWindow::detectNoVNCRoot() const
{
    const QStringList candidates = {
        qEnvironmentVariable("NOVNC_ROOT"),
        QDir(m_repoRoot).absoluteFilePath(QStringLiteral("third_party/noVNC")),
        QDir(m_repoRoot).absoluteFilePath(QStringLiteral("noVNC")),
        QDir::home().absoluteFilePath(QStringLiteral("noVNC")),
        QStringLiteral("/usr/share/novnc"),
        QStringLiteral("/usr/share/noVNC")
    };

    for (const QString &candidate : candidates) {
        if (candidate.trimmed().isEmpty()) {
            continue;
        }
        if (QFileInfo::exists(QDir(candidate).absoluteFilePath(QStringLiteral("vnc.html")))) {
            return QDir(candidate).absolutePath();
        }
    }
    return {};
}

bool MainWindow::ensureEmbeddedWebAssetsReady()
{
    if (m_noVNCRoot.isEmpty()) {
        m_noVNCRoot = detectNoVNCRoot();
        if (!m_noVNCRoot.isEmpty()) {
            appendLog(uiText(QStringLiteral("使用 noVNC 目录: %1"),
                             QStringLiteral("Using noVNC directory: %1")).arg(m_noVNCRoot));
        }
    }
    if (m_noVNCRoot.isEmpty()) {
        appendLog(uiText(QStringLiteral("未找到 noVNC 目录，内嵌控制无法启用。"),
                         QStringLiteral("noVNC directory not found; embedded control cannot be enabled.")));
        return false;
    }
    return QFileInfo::exists(QDir(m_noVNCRoot).absoluteFilePath(QStringLiteral("vnc_lite.html")));
}

int MainWindow::allocateFreeLocalPort() const
{
    QTcpServer server;
    if (!server.listen(QHostAddress::LocalHost, 0)) {
        return 0;
    }
    return static_cast<int>(server.serverPort());
}

bool MainWindow::ensureNoVNCHttpServerReady()
{
    if (!ensureEmbeddedWebAssetsReady()) {
        return false;
    }
    if (!m_noVncHttpProcess) {
        appendLog(uiText(QStringLiteral("noVNC 静态服务进程未初始化。"),
                         QStringLiteral("noVNC static server process is not initialized.")));
        return false;
    }
    if (m_noVncHttpProcess->state() != QProcess::NotRunning && m_noVNCHttpPort > 0) {
        return true;
    }

    QString pythonBin = QStandardPaths::findExecutable(QStringLiteral("python3"));
    if (pythonBin.isEmpty()) {
        pythonBin = QStandardPaths::findExecutable(QStringLiteral("python"));
    }
    if (pythonBin.isEmpty()) {
        appendLog(uiText(QStringLiteral("未找到 python3/python，无法启动 noVNC 静态服务。"),
                         QStringLiteral("python3/python was not found, so the noVNC static server cannot be started.")));
        return false;
    }

    const int port = allocateFreeLocalPort();
    if (port <= 0) {
        appendLog(uiText(QStringLiteral("无法为 noVNC 静态服务分配本地端口。"),
                         QStringLiteral("Unable to allocate a local port for the noVNC static server.")));
        return false;
    }

    m_noVncHttpProcess->setWorkingDirectory(m_noVNCRoot);
    m_noVncHttpProcess->setProgram(pythonBin);
    m_noVncHttpProcess->setProcessEnvironment(ensureUtf8Environment());
    m_noVncHttpProcess->setArguments({
        QStringLiteral("-m"),
        QStringLiteral("http.server"),
        QString::number(port),
        QStringLiteral("--bind"),
        QStringLiteral("127.0.0.1"),
        QStringLiteral("--directory"),
        m_noVNCRoot
    });
    m_noVncHttpProcess->start();
    if (!m_noVncHttpProcess->waitForStarted(2500)) {
        appendLog(uiText(QStringLiteral("启动 noVNC 静态服务失败: %1"),
                         QStringLiteral("Failed to start noVNC static server: %1")).arg(m_noVncHttpProcess->errorString()));
        m_noVNCHttpPort = 0;
        return false;
    }

    bool connected = false;
    for (int i = 0; i < 20; ++i) {
        QTcpSocket socket;
        socket.connectToHost(QHostAddress::LocalHost, static_cast<quint16>(port));
        if (socket.waitForConnected(150)) {
            connected = true;
            socket.disconnectFromHost();
            if (socket.state() != QAbstractSocket::UnconnectedState) {
                socket.waitForDisconnected(150);
            }
            break;
        }
        QThread::msleep(100);
    }

    if (!connected) {
        appendLog(uiText(QStringLiteral("noVNC 静态服务已启动，但 %1 端口未就绪。"),
                         QStringLiteral("The noVNC static server started, but port %1 is not ready.")).arg(port));
        m_noVncHttpProcess->kill();
        m_noVncHttpProcess->waitForFinished(1000);
        m_noVNCHttpPort = 0;
        return false;
    }

    m_noVNCHttpPort = port;
    appendLog(uiText(QStringLiteral("noVNC 静态服务已就绪: http://127.0.0.1:%1/vnc_lite.html"),
                     QStringLiteral("noVNC static server is ready: http://127.0.0.1:%1/vnc_lite.html")).arg(port));
    return true;
}

void MainWindow::installEmbeddedStatusHooks(const QString &instanceName)
{
    if (!m_embedWebView || !m_embedWebView->page()) {
        return;
    }

    auto *page = m_embedWebView->page();
    page->runJavaScript(QStringLiteral(R"JS(
        (() => {
            const statusEl = document.getElementById('status');
            if (!statusEl || window.__and_vm_status_hooked) {
                return statusEl ? statusEl.textContent : '';
            }
            window.__and_vm_status_hooked = true;
            const emit = () => console.info('[and_vm_status] ' + (statusEl.textContent || ''));
            emit();
            new MutationObserver(emit).observe(statusEl, {
                childList: true,
                characterData: true,
                subtree: true
            });
            return statusEl.textContent || '';
        })();
    )JS"),
                        [this, instanceName](const QVariant &value) {
                            const QString statusText = value.toString().trimmed();
                            if (!statusText.isEmpty()) {
                                appendLog(uiText(QStringLiteral("[控制区/%1] 初始状态: %2"),
                                                 QStringLiteral("[Console/%1] Initial status: %2")).arg(instanceName, statusText));
                                if (m_embedStatusLabel && currentInstanceName() == instanceName) {
                                    m_embedStatusLabel->setText(uiText(QStringLiteral("内嵌控制区状态：%1"),
                                                                       QStringLiteral("Embedded console status: %1")).arg(statusText));
                                }
                            }
                        });
}

void MainWindow::pollEmbeddedConnectionState(const QString &instanceName, int attempt)
{
    if (!m_embedWebView || !m_embedWebView->page() || currentInstanceName() != instanceName) {
        return;
    }

    auto *page = m_embedWebView->page();
    page->runJavaScript(QStringLiteral(R"JS(
        (() => JSON.stringify({
            readyState: document.readyState || '',
            status: (document.getElementById('status') || {}).textContent || '',
            canvasCount: document.querySelectorAll('#screen canvas').length,
            hasCanvas: !!document.querySelector('#screen canvas'),
            bodyText: (document.body || {}).innerText || ''
        }))();
    )JS"),
                        [this, instanceName, attempt](const QVariant &value) {
                            const QString raw = value.toString().trimmed();
                            if (raw.isEmpty()) {
                                if (attempt < 5) {
                                    QTimer::singleShot(700, this, [this, instanceName, attempt]() {
                                        pollEmbeddedConnectionState(instanceName, attempt + 1);
                                    });
                                }
                                return;
                            }

                            QJsonParseError parseError;
                            const QJsonDocument doc = QJsonDocument::fromJson(raw.toUtf8(), &parseError);
                            QString statusText;
                            bool hasCanvas = false;
                            int canvasCount = 0;
                            QString bodyText;
                            if (parseError.error == QJsonParseError::NoError && doc.isObject()) {
                                const QJsonObject obj = doc.object();
                                statusText = obj.value(QStringLiteral("status")).toString().trimmed();
                                hasCanvas = obj.value(QStringLiteral("hasCanvas")).toBool();
                                canvasCount = obj.value(QStringLiteral("canvasCount")).toInt();
                                bodyText = obj.value(QStringLiteral("bodyText")).toString().trimmed();
                            }

                            QString statusLine = statusText;
                            if (statusLine.isEmpty()) {
                                statusLine = uiText(QStringLiteral("页面已加载，等待 noVNC 连接..."),
                                                    QStringLiteral("Page loaded, waiting for noVNC connection..."));
                            }
                            if (canvasCount > 0) {
                                statusLine += QStringLiteral(" | canvas=%1").arg(canvasCount);
                            }

                            appendLog(uiText(QStringLiteral("[控制区/%1] %2"),
                                             QStringLiteral("[Console/%1] %2")).arg(instanceName, statusLine));
                            if (m_embedStatusLabel && currentInstanceName() == instanceName) {
                                m_embedStatusLabel->setText(uiText(QStringLiteral("内嵌控制区状态：%1"),
                                                                   QStringLiteral("Embedded console status: %1")).arg(statusLine));
                            }

                            const QString bodyLower = bodyText.toLower();
                            const QString statusLower = statusText.toLower();
                            const bool failed =
                                statusLower.contains(QStringLiteral("something went wrong"))
                                || statusLower.contains(QStringLiteral("disconnected"))
                                || bodyLower.contains(QStringLiteral("error"));

                            if (!failed && !hasCanvas && attempt < 5) {
                                QTimer::singleShot(1000, this, [this, instanceName, attempt]() {
                                    pollEmbeddedConnectionState(instanceName, attempt + 1);
                                });
                            }
                        });
}

void MainWindow::tryEmbedCurrentInstance(bool force)
{
    if (!m_embedViewport || !m_embedStatusLabel) {
        return;
    }
    if (m_table->rowCount() == 0) {
        setEmbeddedPlaceholder(uiText(QStringLiteral("当前没有可用实例。"), QStringLiteral("No available instances.")));
        return;
    }

    const QString instanceName = currentInstanceName();
    const QString runtimeState = m_runtimeStateLabel ? m_runtimeStateLabel->text() : QString();
    if (runtimeState != QStringLiteral("running")) {
        const bool suspended = (runtimeState == QStringLiteral("suspended"));
        m_embedStatusLabel->setText(suspended
                                        ? uiText(QStringLiteral("实例已挂起，恢复后再尝试内嵌。"),
                                                 QStringLiteral("The instance is suspended. Retry embedding after resuming."))
                                        : uiText(QStringLiteral("实例未运行，暂不尝试内嵌。"),
                                                 QStringLiteral("The instance is not running. Embedding will not be attempted for now.")));
        if (m_embeddedInstanceName != instanceName || force) {
            setEmbeddedPlaceholder(
                suspended
                    ? uiText(QStringLiteral("实例当前处于挂起状态。\n\n恢复后会自动重新尝试把控制画面嵌入右侧区域。"),
                             QStringLiteral("The instance is currently suspended.\n\nAfter resuming, the app will automatically try embedding the console into the right-side area again."))
                    : uiText(QStringLiteral("实例当前未运行。\n\n启动后会自动尝试把控制画面嵌入右侧区域。"),
                             QStringLiteral("The instance is not currently running.\n\nAfter startup, the app will automatically try embedding the console into the right-side area.")));
        }
        return;
    }

    if (m_currentVncWsPort > 0 && ensureNoVNCHttpServerReady()) {
        const auto qualityValues =
            streamQualityValuesForKey(m_streamQualityCombo ? m_streamQualityCombo->currentData().toString()
                                                           : QStringLiteral("balanced"));
        const QString urlText = QStringLiteral(
                                    "http://127.0.0.1:%1/vnc_lite.html"
                                    "?scale=true&view_only=false&quality=%3&compression=%4&host=127.0.0.1&port=%2&path=")
                                    .arg(m_noVNCHttpPort)
                                    .arg(m_currentVncWsPort)
                                    .arg(qualityValues.first)
                                    .arg(qualityValues.second);
        const QUrl url(urlText);

        if (!force && m_currentEmbeddedUrl == urlText && m_embeddedInstanceName == instanceName && m_embedWebView) {
            m_embedStatusLabel->setText(
                uiText(QStringLiteral("已内嵌 noVNC 控制画面 (ws=%1)"),
                       QStringLiteral("Embedded noVNC console loaded (ws=%1)")).arg(m_currentVncWsPort));
            return;
        }

        clearEmbeddedControl();
        m_embedWebView = new QWebEngineView(m_embedViewport);
        m_embedWebView->setFocusPolicy(Qt::StrongFocus);
        auto *page = new EmbeddedWebPage(m_embedWebView);
        page->consoleLogger = [this, instanceName](const QString &message) {
            appendLog(uiText(QStringLiteral("[控制区/%1] %2"),
                             QStringLiteral("[Console/%1] %2")).arg(instanceName, message));
            static const QString prefix = QStringLiteral("[info] [and_vm_status] ");
            if (message.startsWith(prefix) && m_embedStatusLabel && currentInstanceName() == instanceName) {
                m_embedStatusLabel->setText(uiText(QStringLiteral("内嵌控制区状态：%1"),
                                                   QStringLiteral("Embedded console status: %1")).arg(message.mid(prefix.size()).trimmed()));
            }
        };
        m_embedWebView->setPage(page);
        m_embedWebView->setContextMenuPolicy(Qt::NoContextMenu);
        m_embedWebView->settings()->setAttribute(QWebEngineSettings::LocalContentCanAccessRemoteUrls, true);
        m_embedWebView->settings()->setAttribute(QWebEngineSettings::LocalContentCanAccessFileUrls, true);
        m_embedWebView->settings()->setAttribute(QWebEngineSettings::ErrorPageEnabled, true);
        connect(page, &QWebEnginePage::loadStarted, this, [this, instanceName]() {
            m_embedStatusLabel->setText(uiText(QStringLiteral("正在加载内嵌控制页：%1"),
                                               QStringLiteral("Loading embedded console page: %1")).arg(instanceName));
        });
        connect(page, &QWebEnginePage::loadProgress, this, [this](int progress) {
            if (m_embedStatusLabel) {
                m_embedStatusLabel->setText(uiText(QStringLiteral("正在加载内嵌控制页... %1%"),
                                                   QStringLiteral("Loading embedded console page... %1%")).arg(progress));
            }
        });
        connect(page,
                &QWebEnginePage::renderProcessTerminated,
                this,
                [this, instanceName](QWebEnginePage::RenderProcessTerminationStatus status, int exitCode) {
                    appendLog(uiText(QStringLiteral("[控制区/%1] WebEngine 渲染进程退出: status=%2 exitCode=%3"),
                                     QStringLiteral("[Console/%1] WebEngine render process terminated: status=%2 exitCode=%3"))
                                  .arg(instanceName)
                                  .arg(static_cast<int>(status))
                                  .arg(exitCode));
                    if (m_embedStatusLabel && currentInstanceName() == instanceName) {
                        m_embedStatusLabel->setText(uiText(QStringLiteral("WebEngine 渲染进程已退出，请点击“重新尝试嵌入”。"),
                                                           QStringLiteral("The WebEngine render process exited. Please click Retry embedding.")));
                    }
                });
        m_embedWebView->setUrl(url);
        connect(m_embedWebView, &QWebEngineView::loadFinished, this, [this, instanceName, urlText](bool ok) {
            if (ok) {
                if (m_embedWebView && m_embedWebView->page()) {
                    m_embedWebView->page()->runJavaScript(QStringLiteral(R"JS(
                        (() => {
                            const topBar = document.getElementById('top_bar');
                            if (topBar) {
                                topBar.style.display = 'none';
                            }
                            const sendCtrlAltDelButton = document.getElementById('sendCtrlAltDelButton');
                            if (sendCtrlAltDelButton) {
                                sendCtrlAltDelButton.style.display = 'none';
                            }
                            const html = document.documentElement;
                            const body = document.body;
                            if (html) {
                                html.style.height = '100%';
                                html.style.background = '#000000';
                                html.style.overflow = 'hidden';
                            }
                            if (body) {
                                body.style.margin = '0';
                                body.style.height = '100%';
                                body.style.background = '#000000';
                                body.style.overflow = 'hidden';
                                body.style.display = 'flex';
                                body.style.flexDirection = 'column';
                            }
                            const screen = document.getElementById('screen');
                            if (screen) {
                                screen.style.flex = '1 1 auto';
                                screen.style.width = '100%';
                                screen.style.height = '100vh';
                                screen.style.background = '#000000';
                                screen.style.overflow = 'hidden';
                            }
                            if (window.rfb) {
                                window.rfb.focusOnClick = true;
                                try {
                                    window.rfb.focus({ preventScroll: true });
                                } catch (e) {
                                }
                            }
                            window.focus();
                        })();
                    )JS"));
                }
                if (m_embedWebView) {
                    m_embedWebView->setFocus(Qt::OtherFocusReason);
                }
                m_embedStatusLabel->setText(
                    uiText(QStringLiteral("noVNC 页面已加载，正在连接虚拟机画面：%1"),
                           QStringLiteral("The noVNC page has loaded and is connecting to the virtual machine display: %1")).arg(instanceName));
                m_currentEmbeddedUrl = urlText;
                m_embeddedInstanceName = instanceName;
                appendLog(uiText(QStringLiteral("[控制区/%1] noVNC 访问地址: %2"),
                                 QStringLiteral("[Console/%1] noVNC URL: %2")).arg(instanceName, urlText));
                installEmbeddedStatusHooks(instanceName);
                pollEmbeddedConnectionState(instanceName, 0);
                return;
            }
            m_embedStatusLabel->setText(uiText(QStringLiteral("noVNC 页面加载失败，回退到原生窗口/日志模式。"),
                                               QStringLiteral("Failed to load the noVNC page; falling back to native window / log mode.")));
            appendLog(uiText(QStringLiteral("[控制区/%1] noVNC 页面加载失败: %2"),
                             QStringLiteral("[Console/%1] Failed to load noVNC page: %2")).arg(instanceName, urlText));
            setEmbeddedPlaceholder(uiText(QStringLiteral(
                                              "noVNC 页面加载失败。\n\n"
                                              "你仍可使用原生 QEMU 窗口，或查看右侧日志。\n"
                                              "若想重试，请点击“重新尝试嵌入”。"),
                                          QStringLiteral(
                                              "The noVNC page failed to load.\n\n"
                                              "You can still use the native QEMU window or check the logs on the right.\n"
                                              "To retry, click Retry embedding.")));
        });
        m_embedViewport->layout()->addWidget(m_embedWebView);
        m_embedStatusLabel->setText(uiText(QStringLiteral("正在通过本地 noVNC 服务连接虚拟机画面..."),
                                           QStringLiteral("Connecting to the virtual machine display through the local noVNC service...")));
        return;
    }

    if (m_currentVmWindowTitle.trimmed().isEmpty()) {
        m_embedStatusLabel->setText(uiText(QStringLiteral("缺少窗口标题，无法定位 QEMU 窗口。"),
                                           QStringLiteral("Window title is missing, so the QEMU window cannot be located.")));
        setEmbeddedPlaceholder(uiText(QStringLiteral("当前未拿到 QEMU 窗口标题，暂时无法尝试内嵌。"),
                                      QStringLiteral("No QEMU window title is currently available, so embedding cannot be attempted for now.")));
        return;
    }

    QProcess whichProcess;
    whichProcess.start(QStringLiteral("bash"),
                       {QStringLiteral("-lc"), QStringLiteral("command -v xdotool >/dev/null 2>&1 && echo ok")});
    whichProcess.waitForFinished(1500);
    if (!decodeUtf8Text(whichProcess.readAllStandardOutput()).contains(QStringLiteral("ok"))) {
        m_embedStatusLabel->setText(uiText(QStringLiteral("未检测到 xdotool，无法自动捕获外部窗口。"),
                                           QStringLiteral("xdotool was not detected, so external windows cannot be captured automatically.")));
        setEmbeddedPlaceholder(uiText(QStringLiteral(
                                          "当前系统未检测到 xdotool。\n\n"
                                          "若要尝试把 QEMU 原生窗口嵌入到右侧控制区，请先安装 xdotool，然后点击“重新尝试嵌入”。"),
                                      QStringLiteral(
                                          "xdotool was not detected on the current system.\n\n"
                                          "To try embedding the native QEMU window into the right-side console area, please install xdotool first and then click Retry embedding.")));
        return;
    }

    const QString pattern = QStringLiteral("^%1$").arg(QRegularExpression::escape(m_currentVmWindowTitle));
    QProcess searchProcess;
    searchProcess.setWorkingDirectory(m_repoRoot);
    searchProcess.start(QStringLiteral("xdotool"), {QStringLiteral("search"), QStringLiteral("--name"), pattern});
    if (!searchProcess.waitForFinished(2500) || searchProcess.exitCode() != 0) {
        const QString platform = QGuiApplication::platformName();
        m_embedStatusLabel->setText(uiText(QStringLiteral("尚未找到 QEMU 窗口，稍后会继续重试。"),
                                           QStringLiteral("The QEMU window has not been found yet. It will be retried later.")));
        setEmbeddedPlaceholder(uiText(QStringLiteral(
                                          "暂时没有找到可嵌入的 QEMU 窗口。\n\n"
                                          "可能原因：\n"
                                          "1. 虚拟机仍在启动\n"
                                          "2. 当前是 VNC / 无弹窗模式\n"
                                          "3. 当前是 Wayland，会话下嵌入成功率较低（当前平台：%1）\n\n"
                                          "你也可以继续使用外部原生窗口。").arg(platform),
                                      QStringLiteral(
                                          "No embeddable QEMU window was found for now.\n\n"
                                          "Possible reasons:\n"
                                          "1. The virtual machine is still starting\n"
                                          "2. The current mode is VNC / no-popup\n"
                                          "3. The current session is Wayland, where embedding is less reliable (current platform: %1)\n\n"
                                          "You can also continue using the external native window.").arg(platform)));
        return;
    }

    const QStringList ids = decodeUtf8Text(searchProcess.readAllStandardOutput())
                                .split(QRegularExpression(QStringLiteral("[\\r\\n]+")), Qt::SkipEmptyParts);
    if (ids.isEmpty()) {
        m_embedStatusLabel->setText(uiText(QStringLiteral("未返回有效窗口 ID。"),
                                           QStringLiteral("No valid window ID was returned.")));
        setEmbeddedPlaceholder(uiText(QStringLiteral("捕获窗口时没有拿到有效窗口 ID。"),
                                      QStringLiteral("No valid window ID was obtained while capturing the window.")));
        return;
    }

    bool ok = false;
    const qulonglong windowId = ids.constLast().trimmed().toULongLong(&ok);
    if (!ok || windowId == 0) {
        m_embedStatusLabel->setText(uiText(QStringLiteral("窗口 ID 无效。"),
                                           QStringLiteral("The window ID is invalid.")));
        setEmbeddedPlaceholder(uiText(QStringLiteral("捕获到了窗口信息，但窗口 ID 无法解析。"),
                                      QStringLiteral("Window information was captured, but the window ID could not be parsed.")));
        return;
    }

    if (!force && m_embeddedWindowId == windowId && m_embeddedInstanceName == instanceName) {
        return;
    }

    clearEmbeddedControl();

    if (QWindow *foreignWindow = QWindow::fromWinId(static_cast<WId>(windowId))) {
        auto *container = QWidget::createWindowContainer(foreignWindow, m_embedViewport);
        container->setFocusPolicy(Qt::StrongFocus);
        container->setMinimumSize(640, 400);
        m_embedViewport->layout()->addWidget(container);
        m_embeddedWindowId = windowId;
        m_embeddedInstanceName = instanceName;
        m_embedStatusLabel->setText(
            uiText(QStringLiteral("已尝试内嵌窗口：%1 (wid=%2)"),
                   QStringLiteral("Attempted to embed window: %1 (wid=%2)")).arg(m_currentVmWindowTitle, QString::number(windowId)));
        return;
    }

    m_embedStatusLabel->setText(uiText(QStringLiteral("Qt 无法接管该外部窗口。"),
                                       QStringLiteral("Qt cannot take over this external window.")));
    setEmbeddedPlaceholder(uiText(QStringLiteral("Qt 无法把当前 QEMU 窗口转换为可嵌入窗口，已保留原生窗口回退。"),
                                  QStringLiteral("Qt could not convert the current QEMU window into an embeddable window, so the native-window fallback has been kept.")));
}

void MainWindow::retryEmbedCurrentView()
{
    m_currentEmbeddedUrl.clear();
    tryEmbedCurrentInstance(true);
}

void MainWindow::refreshRuntimeMetrics()
{
    if (!m_cpuUsageLabel || !m_rssLabel || m_table->rowCount() == 0) {
        return;
    }

    int exitCode = 0;
    QString stdErr;
    const QString stdOut = runVmCommandSync({QStringLiteral("metrics"), currentInstanceName()}, 4000, &exitCode, &stdErr);
    if (exitCode != 0) {
        m_cpuUsageLabel->setText(QStringLiteral("-"));
        m_rssLabel->setText(QStringLiteral("-"));
        if (m_vszLabel) {
            m_vszLabel->setText(QStringLiteral("-"));
        }
        if (m_threadsLabel) {
            m_threadsLabel->setText(QStringLiteral("-"));
        }
        if (m_elapsedLabel) {
            m_elapsedLabel->setText(QStringLiteral("-"));
        }
        if (m_processStateLabel) {
            m_processStateLabel->setText(QStringLiteral("-"));
        }
        if (m_guestNetRxLabel) {
            m_guestNetRxLabel->setText(QStringLiteral("-"));
        }
        if (m_guestNetTxLabel) {
            m_guestNetTxLabel->setText(QStringLiteral("-"));
        }
        if (m_guestMemoryLabel) {
            m_guestMemoryLabel->setText(QStringLiteral("-"));
        }
        if (m_guestProcessCountLabel) {
            m_guestProcessCountLabel->setText(QStringLiteral("-"));
        }
        if (m_guestMetricsStatusLabel) {
            m_guestMetricsStatusLabel->setText(uiText(QStringLiteral("客户机指标读取失败"),
                                                      QStringLiteral("Failed to read guest metrics")));
        }
        refreshInstanceStatusPage();
        updatePowerButtons();
        return;
    }

    const auto values = parseKeyValues(stdOut);
    const bool alive = values.value(QStringLiteral("RUNNING")) == QStringLiteral("1");
    const QString pid = values.value(QStringLiteral("PID")).trimmed();
    const bool diskPresent = QFileInfo::exists(m_diskPathLabel ? m_diskPathLabel->text().trimmed() : QString());
    const QString runtimeState = values.value(QStringLiteral("RUNTIME_STATE")).trimmed().isEmpty()
                                     ? (alive ? QStringLiteral("running")
                                              : (diskPresent ? QStringLiteral("stopped")
                                                             : QStringLiteral("uninstalled")))
                                     : values.value(QStringLiteral("RUNTIME_STATE")).trimmed();
    m_runtimeStateLabel->setText(runtimeState);
    applyRuntimeStateLabelStyle(m_runtimeStateLabel, runtimeState);
    if (m_leftCurrentStatusLabel) {
        m_leftCurrentStatusLabel->setText(statusDisplayText(runtimeState));
        m_leftCurrentStatusLabel->setStyleSheet(statusBadgeStyle(runtimeState));
    }
    m_pidLabel->setText(pid.isEmpty() ? QStringLiteral("-") : pid);

    if (!alive) {
        m_cpuUsageLabel->setText(QStringLiteral("-"));
        m_rssLabel->setText(QStringLiteral("-"));
        if (m_vszLabel) {
            m_vszLabel->setText(QStringLiteral("-"));
        }
        if (m_threadsLabel) {
            m_threadsLabel->setText(QStringLiteral("-"));
        }
        if (m_elapsedLabel) {
            m_elapsedLabel->setText(QStringLiteral("-"));
        }
        if (m_processStateLabel) {
            m_processStateLabel->setText(QStringLiteral("-"));
        }
    } else {
        const QString cpu = values.value(QStringLiteral("CPU_PERCENT")).trimmed();
        m_cpuUsageLabel->setText(cpu.isEmpty() ? QStringLiteral("-") : cpu + QStringLiteral("%"));

        bool ok = false;
        const qint64 rssKiB = values.value(QStringLiteral("RSS_KIB")).trimmed().toLongLong(&ok);
        if (ok && rssKiB >= 0) {
            m_rssLabel->setText(humanReadableSize(rssKiB * 1024));
        } else {
            m_rssLabel->setText(QStringLiteral("-"));
        }

        const qint64 vszKiB = values.value(QStringLiteral("VSZ_KIB")).trimmed().toLongLong(&ok);
        if (m_vszLabel) {
            m_vszLabel->setText(ok && vszKiB >= 0 ? humanReadableSize(vszKiB * 1024) : QStringLiteral("-"));
        }
        if (m_threadsLabel) {
            const QString threads = values.value(QStringLiteral("THREADS")).trimmed();
            m_threadsLabel->setText(threads.isEmpty() ? QStringLiteral("-") : threads);
        }
        if (m_elapsedLabel) {
            const QString elapsed = values.value(QStringLiteral("ELAPSED")).trimmed();
            m_elapsedLabel->setText(elapsed.isEmpty() ? QStringLiteral("-") : elapsed);
        }
        if (m_processStateLabel) {
            m_processStateLabel->setText(processStateDisplayText(values.value(QStringLiteral("PROCESS_STATE"))));
        }
    }

    const bool guestAvailable = values.value(QStringLiteral("GUEST_METRICS_AVAILABLE")) == QStringLiteral("1");
    const QString guestStatus = values.value(QStringLiteral("GUEST_METRICS_STATUS")).trimmed();
    const QString guestSource = values.value(QStringLiteral("GUEST_METRICS_SOURCE")).trimmed();
    if (m_guestMetricsStatusLabel) {
        m_guestMetricsStatusLabel->setText(guestMetricsStatusText(guestStatus, guestSource));
    }

    if (guestAvailable) {
        bool ok = false;
        const qint64 rxBps = values.value(QStringLiteral("NET_RX_BPS")).trimmed().toLongLong(&ok);
        if (m_guestNetRxLabel) {
            m_guestNetRxLabel->setText(ok ? humanReadableRate(rxBps) : QStringLiteral("-"));
        }
        const qint64 txBps = values.value(QStringLiteral("NET_TX_BPS")).trimmed().toLongLong(&ok);
        if (m_guestNetTxLabel) {
            m_guestNetTxLabel->setText(ok ? humanReadableRate(txBps) : QStringLiteral("-"));
        }

        const qint64 guestMemUsedKiB = values.value(QStringLiteral("GUEST_MEM_USED_KIB")).trimmed().toLongLong(&ok);
        const bool haveUsed = ok && guestMemUsedKiB >= 0;
        const qint64 guestMemTotalKiB = values.value(QStringLiteral("GUEST_MEM_TOTAL_KIB")).trimmed().toLongLong(&ok);
        const bool haveTotal = ok && guestMemTotalKiB > 0;
        if (m_guestMemoryLabel) {
            if (haveUsed && haveTotal) {
                m_guestMemoryLabel->setText(QStringLiteral("%1 / %2")
                                                .arg(humanReadableSize(guestMemUsedKiB * 1024),
                                                     humanReadableSize(guestMemTotalKiB * 1024)));
            } else if (haveTotal) {
                m_guestMemoryLabel->setText(humanReadableSize(guestMemTotalKiB * 1024));
            } else {
                m_guestMemoryLabel->setText(QStringLiteral("-"));
            }
        }

        if (m_guestProcessCountLabel) {
            const QString processCount = values.value(QStringLiteral("GUEST_PROCESS_COUNT")).trimmed();
            m_guestProcessCountLabel->setText(processCount.isEmpty() ? QStringLiteral("-") : processCount);
        }
    } else {
        if (m_guestNetRxLabel) {
            m_guestNetRxLabel->setText(QStringLiteral("-"));
        }
        if (m_guestNetTxLabel) {
            m_guestNetTxLabel->setText(QStringLiteral("-"));
        }
        if (m_guestMemoryLabel) {
            m_guestMemoryLabel->setText(QStringLiteral("-"));
        }
        if (m_guestProcessCountLabel) {
            m_guestProcessCountLabel->setText(QStringLiteral("-"));
        }
    }
    refreshInstanceStatusPage();
    updatePowerButtons();
}

void MainWindow::createInstance()
{
    int exitCode = 0;
    QString stdErr;
    const QString listOutput = runVmCommandSync({QStringLiteral("list")}, 8000, &exitCode, &stdErr);
    if (!stdErr.trimmed().isEmpty()) {
        appendLog(stdErr.trimmed());
    }
    const QList<InstanceInfo> instances = exitCode == 0 ? parseInstanceList(listOutput) : QList<InstanceInfo>{};

    QSet<QString> existingNames;
    QSet<int> usedAdbPorts;
    QSet<int> usedVncDisplays;
    int runningCpuCores = 0;
    int runningMemoryMiB = 0;
    int runningInstanceCount = 0;
    for (const auto &info : instances) {
        existingNames.insert(info.name);
        if (info.adbPort > 0) {
            usedAdbPorts.insert(info.adbPort);
        }
        if (info.vncPort >= 5900) {
            usedVncDisplays.insert(info.vncPort - 5900);
        }
    }
    const HostFeatureSnapshot host = detectHostFeatures();

    auto nextFree = [](QSet<int> used, int startValue) {
        int candidate = startValue;
        while (used.contains(candidate)) {
            ++candidate;
        }
        return candidate;
    };

    exitCode = 0;
    stdErr.clear();
    const QString defaultDetails = runVmCommandSync({QStringLiteral("details"), QStringLiteral("default")}, 8000, &exitCode, &stdErr);
    if (!stdErr.trimmed().isEmpty()) {
        appendLog(stdErr.trimmed());
    }
    QMap<QString, QString> defaults = exitCode == 0 ? parseKeyValues(defaultDetails) : QMap<QString, QString>{};
    if (defaults.isEmpty()) {
        defaults = parseSimpleConfigFile(QDir(m_repoRoot).absoluteFilePath(QStringLiteral("configs/android-x86.env")));
    }

    exitCode = 0;
    stdErr.clear();
    const QString templateOutput = runVmCommandSync({QStringLiteral("templates")}, 8000, &exitCode, &stdErr);
    if (!stdErr.trimmed().isEmpty()) {
        appendLog(stdErr.trimmed());
    }
    const QList<BackupInfo> templates = exitCode == 0 ? parseBackupList(templateOutput) : QList<BackupInfo>{};

    CreateInstanceWizardDefaults wizardDefaults;
    wizardDefaults.repoRoot = m_repoRoot;
    wizardDefaults.existingNames = existingNames;
    wizardDefaults.resourcePolicyMode = defaults.value(QStringLiteral("RESOURCE_POLICY_MODE"), QStringLiteral("auto")).trimmed();
    wizardDefaults.reservedCpuCores = defaults.value(QStringLiteral("RESOURCE_RESERVED_CPU_CORES"), QStringLiteral("-1")).toInt();
    wizardDefaults.reservedMemoryMiB = defaults.value(QStringLiteral("RESOURCE_RESERVED_MEMORY_MIB"), QStringLiteral("-1")).toInt();
    wizardDefaults.hostCpuCores = host.cpuCores;
    wizardDefaults.hostMemoryMiB = host.memoryMiB;
    wizardDefaults.isoProfile = defaults;
    if (wizardDefaults.isoProfile.isEmpty()) {
        wizardDefaults.isoProfile.insert(QStringLiteral("INSTALL_MEDIA_PATH"), QStringLiteral("iso/android-x86_64-9.0-r2.iso"));
        wizardDefaults.isoProfile.insert(QStringLiteral("INSTALL_ISO_PATH"), QStringLiteral("iso/android-x86_64-9.0-r2.iso"));
        wizardDefaults.isoProfile.insert(QStringLiteral("GUEST_OS_FAMILY"), QStringLiteral("android"));
        wizardDefaults.isoProfile.insert(QStringLiteral("GUEST_OS_VARIANT"), QStringLiteral("android-x86_64"));
        wizardDefaults.isoProfile.insert(QStringLiteral("CPU_CORES"), QStringLiteral("4"));
        wizardDefaults.isoProfile.insert(QStringLiteral("MEMORY_MIB"), QStringLiteral("4096"));
        wizardDefaults.isoProfile.insert(QStringLiteral("DISK_SIZE_GIB"), QStringLiteral("16"));
        wizardDefaults.isoProfile.insert(QStringLiteral("DISPLAY_MODE"), QStringLiteral("auto"));
        wizardDefaults.isoProfile.insert(QStringLiteral("ACCEL_MODE"), QStringLiteral("auto"));
        wizardDefaults.isoProfile.insert(QStringLiteral("DISPLAY_GL"), QStringLiteral("0"));
        wizardDefaults.isoProfile.insert(QStringLiteral("DISPLAY_WIDTH"), QStringLiteral("1280"));
        wizardDefaults.isoProfile.insert(QStringLiteral("DISPLAY_HEIGHT"), QStringLiteral("800"));
        wizardDefaults.isoProfile.insert(QStringLiteral("VNC_QUALITY"), QStringLiteral("6"));
        wizardDefaults.isoProfile.insert(QStringLiteral("VNC_COMPRESSION"), QStringLiteral("5"));
        wizardDefaults.isoProfile.insert(QStringLiteral("ADB_FORWARD_ENABLED"), QStringLiteral("1"));
        wizardDefaults.isoProfile.insert(QStringLiteral("ADB_GUEST_PORT"), QStringLiteral("5555"));
        wizardDefaults.isoProfile.insert(QStringLiteral("GUEST_AGENT_ENABLED"), QStringLiteral("0"));
        wizardDefaults.isoProfile.insert(QStringLiteral("HOST_FORWARD_TCP"), QString());
        wizardDefaults.isoProfile.insert(QStringLiteral("GPU_DEVICE"), QStringLiteral("VGA"));
        wizardDefaults.isoProfile.insert(QStringLiteral("DISK_INTERFACE"), QStringLiteral("virtio"));
        wizardDefaults.isoProfile.insert(QStringLiteral("VIRTUAL_HW_PROFILE"), QStringLiteral("pc-q35-bios"));
    } else {
        if (!wizardDefaults.isoProfile.contains(QStringLiteral("INSTALL_MEDIA_PATH"))
            && wizardDefaults.isoProfile.contains(QStringLiteral("INSTALL_ISO_PATH"))) {
            wizardDefaults.isoProfile.insert(QStringLiteral("INSTALL_MEDIA_PATH"),
                                             wizardDefaults.isoProfile.value(QStringLiteral("INSTALL_ISO_PATH")));
        }
        if (!wizardDefaults.isoProfile.contains(QStringLiteral("INSTALL_ISO_PATH"))
            && wizardDefaults.isoProfile.contains(QStringLiteral("ANDROID_ISO_PATH"))) {
            wizardDefaults.isoProfile.insert(QStringLiteral("INSTALL_ISO_PATH"),
                                             wizardDefaults.isoProfile.value(QStringLiteral("ANDROID_ISO_PATH")));
        }
        wizardDefaults.isoProfile.insert(QStringLiteral("GUEST_OS_FAMILY"),
                                         wizardDefaults.isoProfile.value(QStringLiteral("GUEST_OS_FAMILY"), QStringLiteral("android")));
        wizardDefaults.isoProfile.insert(QStringLiteral("GUEST_OS_VARIANT"),
                                         wizardDefaults.isoProfile.value(QStringLiteral("GUEST_OS_VARIANT"), QStringLiteral("android-x86_64")));
        wizardDefaults.isoProfile.insert(QStringLiteral("DISK_INTERFACE"),
                                         wizardDefaults.isoProfile.value(QStringLiteral("DISK_INTERFACE"), QStringLiteral("virtio")));
        wizardDefaults.isoProfile.insert(QStringLiteral("VIRTUAL_HW_PROFILE"),
                                         wizardDefaults.isoProfile.value(QStringLiteral("VIRTUAL_HW_PROFILE"),
                                                                         QStringLiteral("pc-q35-bios")));
    }

    wizardDefaults.guestProfiles.insert(QStringLiteral("android"), wizardDefaults.isoProfile);

    QMap<QString, QString> linuxProfile = wizardDefaults.isoProfile;
    linuxProfile.insert(QStringLiteral("GUEST_OS_FAMILY"), QStringLiteral("linux"));
    linuxProfile.insert(QStringLiteral("GUEST_OS_VARIANT"), QStringLiteral("linux-generic-x86_64"));
    linuxProfile.insert(QStringLiteral("INSTALL_MEDIA_PATH"),
                        QFileInfo::exists(QDir(m_repoRoot).absoluteFilePath(QStringLiteral("iso/CentOS-7-x86_64-Minimal-2009.iso")))
                            ? QStringLiteral("iso/CentOS-7-x86_64-Minimal-2009.iso")
                            : QString());
    linuxProfile.insert(QStringLiteral("INSTALL_ISO_PATH"),
                        QFileInfo::exists(QDir(m_repoRoot).absoluteFilePath(QStringLiteral("iso/CentOS-7-x86_64-Minimal-2009.iso")))
                            ? QStringLiteral("iso/CentOS-7-x86_64-Minimal-2009.iso")
                            : QString());
    linuxProfile.insert(QStringLiteral("CPU_CORES"), QStringLiteral("2"));
    linuxProfile.insert(QStringLiteral("MEMORY_MIB"), QStringLiteral("4096"));
    linuxProfile.insert(QStringLiteral("DISK_SIZE_GIB"), QStringLiteral("32"));
    linuxProfile.insert(QStringLiteral("ADB_FORWARD_ENABLED"), QStringLiteral("0"));
    linuxProfile.insert(QStringLiteral("GUEST_AGENT_ENABLED"), QStringLiteral("1"));
    linuxProfile.insert(QStringLiteral("HOST_FORWARD_TCP"), QString());
    linuxProfile.insert(QStringLiteral("DISK_INTERFACE"), QStringLiteral("virtio"));
    linuxProfile.insert(QStringLiteral("VIRTUAL_HW_PROFILE"), QStringLiteral("pc-q35-bios"));
    wizardDefaults.guestProfiles.insert(QStringLiteral("linux"), linuxProfile);

    QMap<QString, QString> windowsProfile = wizardDefaults.isoProfile;
    windowsProfile.insert(QStringLiteral("GUEST_OS_FAMILY"), QStringLiteral("windows"));
    windowsProfile.insert(QStringLiteral("GUEST_OS_VARIANT"), QStringLiteral("windows-generic-x86_64"));
    windowsProfile.insert(QStringLiteral("INSTALL_MEDIA_PATH"), QString());
    windowsProfile.insert(QStringLiteral("INSTALL_ISO_PATH"), QString());
    windowsProfile.insert(QStringLiteral("CPU_CORES"), QStringLiteral("4"));
    windowsProfile.insert(QStringLiteral("MEMORY_MIB"), QStringLiteral("4096"));
    windowsProfile.insert(QStringLiteral("DISK_SIZE_GIB"), QStringLiteral("48"));
    windowsProfile.insert(QStringLiteral("ADB_FORWARD_ENABLED"), QStringLiteral("0"));
    windowsProfile.insert(QStringLiteral("GUEST_AGENT_ENABLED"), QStringLiteral("1"));
    windowsProfile.insert(QStringLiteral("HOST_FORWARD_TCP"), QString());
    windowsProfile.insert(QStringLiteral("DISPLAY_GL"), QStringLiteral("0"));
    windowsProfile.insert(QStringLiteral("GPU_DEVICE"), QStringLiteral("VGA"));
    windowsProfile.insert(QStringLiteral("DISK_INTERFACE"), QStringLiteral("virtio"));
    windowsProfile.insert(QStringLiteral("VIRTUAL_HW_PROFILE"), QStringLiteral("pc-q35-uefi"));
    wizardDefaults.guestProfiles.insert(QStringLiteral("windows"), windowsProfile);

    wizardDefaults.suggestedVncDisplay = nextFree(usedVncDisplays, 7);
    wizardDefaults.suggestedAdbPort = nextFree(usedAdbPorts, 5555);

    for (const auto &info : instances) {
        wizardDefaults.cloneNames.push_back(info.name);
        int detailExitCode = 0;
        QString detailStdErr;
        const QString detailsOutput =
            runVmCommandSync({QStringLiteral("details"), info.name}, 8000, &detailExitCode, &detailStdErr);
        if (!detailStdErr.trimmed().isEmpty()) {
            appendLog(detailStdErr.trimmed());
        }
        if (detailExitCode == 0) {
            const auto detailValues = parseKeyValues(detailsOutput);
            wizardDefaults.cloneProfiles.insert(info.name, detailValues);
            const QString runtimeState = detailValues.value(QStringLiteral("RUNTIME_STATE")).trimmed();
            if (runtimeState == QStringLiteral("running") || runtimeState == QStringLiteral("suspended")) {
                runningCpuCores += detailValues.value(QStringLiteral("EFFECTIVE_CPU_CORES"),
                                                      detailValues.value(QStringLiteral("CPU_CORES"), QStringLiteral("0")))
                                       .toInt();
                runningMemoryMiB += detailValues.value(QStringLiteral("EFFECTIVE_MEMORY_MIB"),
                                                       detailValues.value(QStringLiteral("MEMORY_MIB"), QStringLiteral("0")))
                                         .toInt();
                ++runningInstanceCount;
            }
        }
    }

    wizardDefaults.runningCpuCores = runningCpuCores;
    wizardDefaults.runningMemoryMiB = runningMemoryMiB;
    wizardDefaults.runningInstanceCount = runningInstanceCount;

    for (const auto &tpl : templates) {
        wizardDefaults.templateNames.push_back(tpl.name);
        const QString configPath = QDir(tpl.path).absoluteFilePath(QStringLiteral("config.env"));
        const QMap<QString, QString> templateConfig = parseSimpleConfigFile(configPath);
        if (!templateConfig.isEmpty()) {
            wizardDefaults.templateProfiles.insert(tpl.name, templateConfig);
        }
    }

    CreateInstanceWizard wizard(wizardDefaults, this);
    if (wizard.exec() != QDialog::Accepted) {
        return;
    }

    const QString name = wizard.instanceName();
    if (name.isEmpty()) {
        return;
    }

    m_selectedInstanceName = name;
    runVmCommand(wizard.createCommandArguments(), true);
}

void MainWindow::createInstanceFromTemplate()
{
    int exitCode = 0;
    QString stdErr;
    const QString stdOut = runVmCommandSync({QStringLiteral("templates")}, 8000, &exitCode, &stdErr);
    if (!stdErr.trimmed().isEmpty()) {
        appendLog(stdErr.trimmed());
    }
    if (exitCode != 0) {
        QMessageBox::warning(this,
                             uiText(QStringLiteral("读取模板失败"), QStringLiteral("Failed to read templates")),
                             uiText(QStringLiteral("无法读取模板列表。"), QStringLiteral("Unable to read the template list.")));
        return;
    }

    const QList<BackupInfo> templates = parseBackupList(stdOut);
    QStringList templateItems;
    for (const auto &item : templates) {
        templateItems.push_back(backupDisplayText(item));
    }
    if (templateItems.isEmpty()) {
        QMessageBox::information(this,
                                 uiText(QStringLiteral("没有模板"), QStringLiteral("No templates")),
                                 uiText(QStringLiteral("当前还没有可用模板。"), QStringLiteral("There are no available templates yet.")));
        return;
    }

    bool ok = false;
    const QString selectedItem = QInputDialog::getItem(this,
                                                       uiText(QStringLiteral("从模板创建"), QStringLiteral("Create from template")),
                                                       uiText(QStringLiteral("选择一个模板："), QStringLiteral("Choose a template:")),
                                                       templateItems,
                                                       0,
                                                       false,
                                                       &ok);
    if (!ok || selectedItem.trimmed().isEmpty()) {
        return;
    }
    const int templateIndex = templateItems.indexOf(selectedItem);
    if (templateIndex < 0 || templateIndex >= templates.size()) {
        return;
    }
    const BackupInfo tpl = templates.at(templateIndex);

    const QString defaultName = tpl.name + QStringLiteral("-instance");
    const QString newName = QInputDialog::getText(this,
                                                  uiText(QStringLiteral("从模板创建"), QStringLiteral("Create from template")),
                                                  uiText(QStringLiteral("请输入新实例名："), QStringLiteral("Enter the new instance name:")),
                                                  QLineEdit::Normal,
                                                  defaultName,
                                                  &ok);
    if (!ok || newName.trimmed().isEmpty()) {
        return;
    }

    m_selectedInstanceName = newName.trimmed();
    runVmCommand({QStringLiteral("create-from-template"), newName.trimmed(), tpl.name}, true);
}

void MainWindow::createInstancesFromTemplateBatch()
{
    int exitCode = 0;
    QString stdErr;
    const QString stdOut = runVmCommandSync({QStringLiteral("templates")}, 8000, &exitCode, &stdErr);
    if (!stdErr.trimmed().isEmpty()) {
        appendLog(stdErr.trimmed());
    }
    if (exitCode != 0) {
        QMessageBox::warning(this,
                             uiText(QStringLiteral("读取模板失败"), QStringLiteral("Failed to read templates")),
                             uiText(QStringLiteral("无法读取模板列表。"), QStringLiteral("Unable to read the template list.")));
        return;
    }

    const QList<BackupInfo> templates = parseBackupList(stdOut);
    QStringList templateItems;
    for (const auto &item : templates) {
        templateItems.push_back(backupDisplayText(item));
    }
    if (templateItems.isEmpty()) {
        QMessageBox::information(this,
                                 uiText(QStringLiteral("没有模板"), QStringLiteral("No templates")),
                                 uiText(QStringLiteral("当前还没有可用模板。"), QStringLiteral("There are no available templates yet.")));
        return;
    }

    bool ok = false;
    const QString selectedItem = QInputDialog::getItem(this,
                                                       uiText(QStringLiteral("批量模板创建"), QStringLiteral("Batch create from template")),
                                                       uiText(QStringLiteral("选择一个模板："), QStringLiteral("Choose a template:")),
                                                       templateItems,
                                                       0,
                                                       false,
                                                       &ok);
    if (!ok || selectedItem.trimmed().isEmpty()) {
        return;
    }
    const int templateIndex = templateItems.indexOf(selectedItem);
    if (templateIndex < 0 || templateIndex >= templates.size()) {
        return;
    }
    const BackupInfo tpl = templates.at(templateIndex);

    const QString prefix = QInputDialog::getText(this,
                                                 uiText(QStringLiteral("批量模板创建"), QStringLiteral("Batch create from template")),
                                                 uiText(QStringLiteral("请输入实例名前缀："), QStringLiteral("Enter the instance name prefix:")),
                                                 QLineEdit::Normal,
                                                 tpl.name + QStringLiteral("-node"),
                                                 &ok).trimmed();
    if (!ok || prefix.isEmpty()) {
        return;
    }

    const int count = QInputDialog::getInt(this,
                                           uiText(QStringLiteral("批量模板创建"), QStringLiteral("Batch create from template")),
                                           uiText(QStringLiteral("请输入创建数量："), QStringLiteral("Enter the number of instances to create:")),
                                           2,
                                           1,
                                           999,
                                           1,
                                           &ok);
    if (!ok) {
        return;
    }

    QStringList names;
    for (int i = 1; i <= count; ++i) {
        names.push_back(QStringLiteral("%1-%2").arg(prefix, QString::number(i)));
    }

    const auto reply = QMessageBox::question(
        this,
        uiText(QStringLiteral("确认批量创建"), QStringLiteral("Confirm batch creation")),
        uiText(QStringLiteral("将基于模板 %1 创建 %2 个实例：\n\n%3\n\n这些实例创建后都可以继续重命名。"),
               QStringLiteral("Create %2 instances from template %1:\n\n%3\n\nYou can rename these instances later."))
            .arg(tpl.name)
            .arg(count)
            .arg(names.join(QStringLiteral("\n"))),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::Yes);
    if (reply != QMessageBox::Yes) {
        return;
    }

    m_selectedInstanceName = names.first();
    runVmCommand(QStringList{QStringLiteral("create-many-from-template"), tpl.name} + names, true);
}

void MainWindow::cloneInstance()
{
    const QString source = currentInstanceName();
    bool ok = false;
    const QString target = QInputDialog::getText(this,
                                                 uiText(QStringLiteral("克隆实例"), QStringLiteral("Clone instance")),
                                                 uiText(QStringLiteral("请输入新实例名："), QStringLiteral("Enter the new instance name:")),
                                                 QLineEdit::Normal,
                                                 source + QStringLiteral("-clone"),
                                                 &ok);
    if (!ok || target.trimmed().isEmpty()) {
        return;
    }
    runVmCommand({QStringLiteral("clone"), target.trimmed(), source}, true);
}

void MainWindow::createTemplate()
{
    const QString instanceName = currentInstanceName();
    const QString defaultName = QStringLiteral("%1-template-%2").arg(
        instanceName,
        QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
    bool ok = false;
    const QString templateName = QInputDialog::getText(this,
                                                       uiText(QStringLiteral("保存为模板"), QStringLiteral("Save as template")),
                                                       uiText(QStringLiteral("请输入模板名："), QStringLiteral("Enter the template name:")),
                                                       QLineEdit::Normal,
                                                       defaultName,
                                                       &ok);
    if (!ok || templateName.trimmed().isEmpty()) {
        return;
    }

    runVmCommand({QStringLiteral("template"), instanceName, templateName.trimmed()}, false);
}

void MainWindow::deleteTemplate()
{
    int exitCode = 0;
    QString stdErr;
    const QString stdOut = runVmCommandSync({QStringLiteral("templates")}, 8000, &exitCode, &stdErr);
    if (!stdErr.trimmed().isEmpty()) {
        appendLog(stdErr.trimmed());
    }
    if (exitCode != 0) {
        QMessageBox::warning(this,
                             uiText(QStringLiteral("读取模板失败"), QStringLiteral("Failed to read templates")),
                             uiText(QStringLiteral("无法读取模板列表。"), QStringLiteral("Unable to read the template list.")));
        return;
    }

    const QList<BackupInfo> templates = parseBackupList(stdOut);
    QStringList templateItems;
    for (const auto &item : templates) {
        templateItems.push_back(backupDisplayText(item));
    }
    if (templateItems.isEmpty()) {
        QMessageBox::information(this,
                                 uiText(QStringLiteral("没有模板"), QStringLiteral("No templates")),
                                 uiText(QStringLiteral("当前还没有可删除的模板。"), QStringLiteral("There are no templates to delete yet.")));
        return;
    }

    bool ok = false;
    const QString selectedItem = QInputDialog::getItem(this,
                                                       uiText(QStringLiteral("删除模板"), QStringLiteral("Delete template")),
                                                       uiText(QStringLiteral("选择要删除的模板："), QStringLiteral("Choose the template to delete:")),
                                                       templateItems,
                                                       0,
                                                       false,
                                                       &ok);
    if (!ok || selectedItem.trimmed().isEmpty()) {
        return;
    }
    const int templateIndex = templateItems.indexOf(selectedItem);
    if (templateIndex < 0 || templateIndex >= templates.size()) {
        return;
    }
    const BackupInfo tpl = templates.at(templateIndex);

    const auto reply = QMessageBox::warning(
        this,
        uiText(QStringLiteral("删除模板"), QStringLiteral("Delete template")),
        uiText(QStringLiteral("确定删除模板 %1 吗？\n\n创建时间：%2\n大小：%3"),
               QStringLiteral("Delete template %1?\n\nCreated: %2\nSize: %3"))
            .arg(tpl.name,
                 tpl.createdAt.isEmpty() ? QStringLiteral("-") : tpl.createdAt,
                 tpl.sizeBytes > 0 ? humanReadableSize(tpl.sizeBytes) : QStringLiteral("0 B")),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }

    runVmCommand({QStringLiteral("delete-template"), tpl.name}, false);
}

void MainWindow::startInstance()
{
    const QString instanceName = currentInstanceName();
    const QString runtimeState = m_runtimeStateLabel ? m_runtimeStateLabel->text() : QString();
    if (runtimeState == QStringLiteral("running")) {
        appendLog(uiText(QStringLiteral("实例已在运行，切换到实例状态页。"),
                         QStringLiteral("The instance is already running. Switched to the instance status page.")));
        refreshInstanceStatusPage();
        showStatusPage();
        return;
    }
    if (runtimeState == QStringLiteral("suspended")) {
        resumeInstance();
        return;
    }
    if (!confirmLaunchResourceRisk(instanceName, uiText(QStringLiteral("启动"), QStringLiteral("Start")))) {
        return;
    }
    showStatusPage();
    startDetachedVmCommand({QStringLiteral("up-bg"), instanceName});
    scheduleLaunchCheck(instanceName,
                        uiText(QStringLiteral("启动"), QStringLiteral("Start")),
                        QStringLiteral("up-bg"));
    appendLog(uiText(QStringLiteral("已请求启动实例。正常情况下会弹出原生 QEMU 窗口；若失败，请看右侧日志。"),
                     QStringLiteral("Start requested. A native QEMU window should appear normally; if not, check the logs on the right.")));
}

void MainWindow::startInstanceBackground()
{
    const QString instanceName = currentInstanceName();
    const QString runtimeState = m_runtimeStateLabel ? m_runtimeStateLabel->text() : QString();
    if (runtimeState == QStringLiteral("running")) {
        appendLog(uiText(QStringLiteral("实例已在运行，无需重复启动。"),
                         QStringLiteral("The instance is already running. No need to start it again.")));
        refreshInstanceStatusPage();
        showStatusPage();
        return;
    }
    if (runtimeState == QStringLiteral("suspended")) {
        resumeInstance();
        return;
    }
    if (!confirmLaunchResourceRisk(instanceName, uiText(QStringLiteral("后台启动"), QStringLiteral("Start in background")))) {
        return;
    }
    showStatusPage();
    startDetachedVmCommand({QStringLiteral("up-bg"), instanceName});
    scheduleLaunchCheck(instanceName,
                        uiText(QStringLiteral("后台启动"), QStringLiteral("Start in background")),
                        QStringLiteral("up-bg"));
    appendLog(uiText(QStringLiteral("已后台启动实例。正常情况下会弹出原生 QEMU 窗口；若失败，请看右侧日志。"),
                     QStringLiteral("Background start requested. A native QEMU window should appear normally; if not, check the logs on the right.")));
}

void MainWindow::startSelectedInstances()
{
    const QStringList instances = selectedInstanceNames();
    if (instances.isEmpty()) {
        return;
    }
    if (instances.size() == 1) {
        startInstanceBackground();
        return;
    }

    int startedCount = 0;
    int resumedCount = 0;
    int skippedCount = 0;
    QStringList startedInstances;
    QStringList pendingStartInstances;
    QMap<QString, QMap<QString, QString>> detailCache;
    showStatusPage();
    for (const QString &instanceName : instances) {
        int exitCode = 0;
        QString stdErr;
        const QString stdOut = runVmCommandSync({QStringLiteral("details"), instanceName}, 4000, &exitCode, &stdErr);
        if (exitCode == 0) {
            const auto values = parseKeyValues(stdOut);
            detailCache.insert(instanceName, values);
            const QString runtimeState = values.value(QStringLiteral("RUNTIME_STATE")).trimmed();
            if (runtimeState == QStringLiteral("running")) {
                appendLog(uiText(QStringLiteral("实例已在运行，跳过重复启动: %1"),
                                 QStringLiteral("Instance is already running, skipping duplicate start: %1")).arg(instanceName));
                ++skippedCount;
                continue;
            }
            if (runtimeState == QStringLiteral("suspended")) {
                runVmCommand({QStringLiteral("resume"), instanceName}, false);
                ++resumedCount;
                continue;
            }
        }
        pendingStartInstances.push_back(instanceName);
    }

    QStringList launchableInstances = pendingStartInstances;
    if (pendingStartInstances.size() > 1) {
        launchableInstances = confirmBatchLaunchPlan(pendingStartInstances, detailCache);
        if (launchableInstances.isEmpty()) {
            QTimer::singleShot(500, this, &MainWindow::refreshInstances);
            return;
        }
    } else if (pendingStartInstances.size() == 1) {
        const QString onlyInstance = pendingStartInstances.first();
        if (!confirmLaunchResourceRisk(onlyInstance, uiText(QStringLiteral("批量启动"), QStringLiteral("Batch start")))) {
            QTimer::singleShot(500, this, &MainWindow::refreshInstances);
            return;
        }
    }

    skippedCount += qMax(0, pendingStartInstances.size() - launchableInstances.size());
    for (const QString &instanceName : launchableInstances) {
        startDetachedVmCommand({QStringLiteral("up-bg"), instanceName});
        ++startedCount;
        startedInstances.push_back(instanceName);
    }
    for (const QString &instanceName : startedInstances) {
        scheduleLaunchCheck(instanceName,
                            uiText(QStringLiteral("批量启动"), QStringLiteral("Batch start")),
                            QStringLiteral("up-bg"));
    }
    QTimer::singleShot(800, this, &MainWindow::refreshInstances);
    appendLog(uiText(QStringLiteral("已请求启动 %1 个实例，恢复 %2 个实例，跳过 %3 个实例。"),
                     QStringLiteral("Requested start for %1 instance(s), resumed %2 instance(s), and skipped %3 instance(s)."))
                  .arg(startedCount)
                  .arg(resumedCount)
                  .arg(skippedCount));
}

void MainWindow::installIso()
{
    const QString instanceName = currentInstanceName();
    if (!confirmLaunchResourceRisk(instanceName, uiText(QStringLiteral("安装镜像"), QStringLiteral("Install image")))) {
        return;
    }
    showStatusPage();
    appendLog(uiText(QStringLiteral("已请求启动安装镜像。现在使用原生 QEMU 窗口显示；若失败，请看右侧日志。"),
                     QStringLiteral("Install-image start requested. It now uses a native QEMU window; if it fails, check the logs on the right.")));
    startDetachedVmCommand({QStringLiteral("install-bg"), instanceName});
    scheduleLaunchCheck(instanceName,
                        uiText(QStringLiteral("安装镜像"), QStringLiteral("Install image")),
                        QStringLiteral("install-bg"));
}

void MainWindow::liveIso()
{
    const QString instanceName = currentInstanceName();
    if (!confirmLaunchResourceRisk(instanceName, uiText(QStringLiteral("Live 镜像"), QStringLiteral("Live image")))) {
        return;
    }
    showStatusPage();
    appendLog(uiText(QStringLiteral("已请求启动 Live 镜像。现在使用原生 QEMU 窗口显示；若失败，请看右侧日志。"),
                     QStringLiteral("Live-image start requested. It now uses a native QEMU window; if it fails, check the logs on the right.")));
    startDetachedVmCommand({QStringLiteral("live-bg"), instanceName});
    scheduleLaunchCheck(instanceName,
                        uiText(QStringLiteral("Live 镜像"), QStringLiteral("Live image")),
                        QStringLiteral("live-bg"));
}

void MainWindow::stopInstance()
{
    showStatusPage();
    runVmCommand({QStringLiteral("stop"), currentInstanceName()}, true);
}

void MainWindow::suspendInstance()
{
    const QString runtimeState = m_runtimeStateLabel ? m_runtimeStateLabel->text() : QString();
    if (runtimeState == QStringLiteral("suspended")) {
        appendLog(uiText(QStringLiteral("实例已经处于挂起状态。"),
                         QStringLiteral("The instance is already suspended.")));
        return;
    }
    if (runtimeState != QStringLiteral("running")) {
        QMessageBox::information(this,
                                 uiText(QStringLiteral("无法挂起"), QStringLiteral("Cannot suspend")),
                                 uiText(QStringLiteral("只有运行中的实例才能挂起。"),
                                        QStringLiteral("Only running instances can be suspended.")));
        return;
    }
    showStatusPage();
    runVmCommand({QStringLiteral("suspend"), currentInstanceName()}, true);
}

void MainWindow::resumeInstance()
{
    const QString runtimeState = m_runtimeStateLabel ? m_runtimeStateLabel->text() : QString();
    if (runtimeState == QStringLiteral("running")) {
        appendLog(uiText(QStringLiteral("实例已在运行，无需恢复。"),
                         QStringLiteral("The instance is already running. No resume is needed.")));
        refreshInstanceStatusPage();
        showStatusPage();
        return;
    }
    if (runtimeState != QStringLiteral("suspended")) {
        QMessageBox::information(this,
                                 uiText(QStringLiteral("无法恢复"), QStringLiteral("Cannot resume")),
                                 uiText(QStringLiteral("当前实例并未处于挂起状态。"),
                                        QStringLiteral("The current instance is not suspended.")));
        return;
    }
    showStatusPage();
    runVmCommand({QStringLiteral("resume"), currentInstanceName()}, true);
    QTimer::singleShot(1000, this, [this]() { tryEmbedCurrentInstance(true); });
}

void MainWindow::stopSelectedInstances()
{
    const QStringList instances = selectedInstanceNames();
    if (instances.isEmpty()) {
        return;
    }
    if (instances.size() == 1) {
        stopInstance();
        return;
    }

    const auto reply = QMessageBox::warning(this,
                                            uiText(QStringLiteral("批量停止"), QStringLiteral("Batch stop")),
                                            uiText(QStringLiteral("确定停止这 %1 个实例吗？\n\n%2"),
                                                   QStringLiteral("Stop these %1 instances?\n\n%2"))
                                                .arg(instances.size())
                                                .arg(instances.join(QStringLiteral("\n"))),
                                            QMessageBox::Yes | QMessageBox::No,
                                            QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }

    runVmCommand(QStringList{QStringLiteral("stop-many")} + instances, true);
}

void MainWindow::showInstanceStatus()
{
    refreshInstanceStatusPage();
    showStatusPage();
    appendLog(uiText(QStringLiteral("已切换到实例状态页：%1"),
                     QStringLiteral("Switched to instance status page: %1")).arg(currentInstanceName()));
}

void MainWindow::connectAdb()
{
    if (!isAndroidGuestFamily(m_currentGuestFamily)) {
        QMessageBox::information(this,
                                 uiText(QStringLiteral("不支持"), QStringLiteral("Unsupported")),
                                 uiText(QStringLiteral("当前实例不是 Android 系统，不能使用 ADB 连接。"),
                                        QStringLiteral("The current instance is not an Android system, so ADB connect is unavailable.")));
        return;
    }
    runVmCommand({QStringLiteral("adb"), currentInstanceName()}, false);
}

void MainWindow::renameSelectedInstances()
{
    const QStringList instances = selectedInstanceNames();
    if (instances.isEmpty()) {
        return;
    }
    if (instances.size() == 1) {
        renameInstance();
        return;
    }
    if (instances.contains(QStringLiteral("default"))) {
        QMessageBox::information(this,
                                 uiText(QStringLiteral("提示"), QStringLiteral("Notice")),
                                 uiText(QStringLiteral("default 实例不支持重命名，请取消选中 default 后再执行批量重命名。"),
                                        QStringLiteral("The default instance cannot be renamed. Deselect default before running batch rename.")));
        return;
    }

    bool ok = false;
    const QString prefix = QInputDialog::getText(this,
                                                 uiText(QStringLiteral("批量重命名"), QStringLiteral("Batch rename")),
                                                 uiText(QStringLiteral("请输入新的实例名前缀："), QStringLiteral("Enter the new instance name prefix:")),
                                                 QLineEdit::Normal,
                                                 QStringLiteral("instance"),
                                                 &ok).trimmed();
    if (!ok || prefix.isEmpty()) {
        return;
    }

    const int startIndex = QInputDialog::getInt(this,
                                                uiText(QStringLiteral("批量重命名"), QStringLiteral("Batch rename")),
                                                uiText(QStringLiteral("起始序号："), QStringLiteral("Starting index:")),
                                                1,
                                                0,
                                                999999,
                                                1,
                                                &ok);
    if (!ok) {
        return;
    }

    QStringList pairs;
    QStringList preview;
    for (int i = 0; i < instances.size(); ++i) {
        const QString newName = QStringLiteral("%1-%2").arg(prefix, QString::number(startIndex + i));
        pairs.push_back(QStringLiteral("%1=%2").arg(instances.at(i), newName));
        preview.push_back(QStringLiteral("%1 -> %2").arg(instances.at(i), newName));
    }

    const auto reply = QMessageBox::question(this,
                                             uiText(QStringLiteral("确认批量重命名"), QStringLiteral("Confirm batch rename")),
                                             uiText(QStringLiteral("将重命名以下 %1 个实例：\n\n%2"),
                                                    QStringLiteral("Rename the following %1 instances:\n\n%2"))
                                                 .arg(instances.size())
                                                 .arg(preview.join(QStringLiteral("\n"))),
                                             QMessageBox::Yes | QMessageBox::No,
                                             QMessageBox::Yes);
    if (reply != QMessageBox::Yes) {
        return;
    }

    m_selectedInstanceName = QStringLiteral("%1-%2").arg(prefix, QString::number(startIndex));
    runVmCommand(QStringList{QStringLiteral("rename-many")} + pairs, true);
}

void MainWindow::renameInstance()
{
    if (!m_canRenameCurrent) {
        QMessageBox::information(this,
                                 uiText(QStringLiteral("提示"), QStringLiteral("Notice")),
                                 uiText(QStringLiteral("当前实例不支持重命名。"), QStringLiteral("The current instance cannot be renamed.")));
        return;
    }

    const QString source = currentInstanceName();
    bool ok = false;
    const QString target = QInputDialog::getText(this,
                                                 uiText(QStringLiteral("重命名实例"), QStringLiteral("Rename instance")),
                                                 uiText(QStringLiteral("请输入新的实例名："), QStringLiteral("Enter the new instance name:")),
                                                 QLineEdit::Normal,
                                                 source,
                                                 &ok);
    if (!ok || target.trimmed().isEmpty() || target.trimmed() == source) {
        return;
    }

    m_selectedInstanceName = target.trimmed();
    runVmCommand({QStringLiteral("rename"), source, target.trimmed()}, true);
}

void MainWindow::deleteInstance()
{
    if (!m_canDeleteCurrent) {
        QMessageBox::information(this,
                                 uiText(QStringLiteral("提示"), QStringLiteral("Notice")),
                                 uiText(QStringLiteral("当前实例不支持删除。"), QStringLiteral("The current instance cannot be deleted.")));
        return;
    }

    const QString name = currentInstanceName();
    const QFileInfo diskInfo(m_diskPathLabel->text());
    const QString diskDesc = (diskInfo.exists() && diskInfo.isFile())
                                 ? uiText(QStringLiteral("磁盘文件大小约：%1\n路径：%2"),
                                          QStringLiteral("Approximate disk file size: %1\nPath: %2"))
                                       .arg(humanReadableSize(diskInfo.size()), diskInfo.absoluteFilePath())
                                 : uiText(QStringLiteral("磁盘路径：%1"),
                                          QStringLiteral("Disk path: %1"))
                                       .arg(m_diskPathLabel->text());
    const bool isDefault = (name == QStringLiteral("default"));
    const auto reply = QMessageBox::warning(this,
                                            uiText(QStringLiteral("删除实例"), QStringLiteral("Delete instance")),
                                            isDefault
                                                ? uiText(QStringLiteral("确定彻底删除 default 实例吗？\n\n这会删除 default 的配置、磁盘和运行数据。删除后系统将允许处于无 default 实例状态。\n\n%1"),
                                                         QStringLiteral("Delete the default instance permanently?\n\nThis will remove the default configuration, disk, and runtime data. After deletion, the system will allow a state without a default instance.\n\n%1"))
                                                      .arg(diskDesc)
                                                : uiText(QStringLiteral("确定删除实例 %1 吗？这会删除它的配置和磁盘数据。\n\n%2"),
                                                         QStringLiteral("Delete instance %1? This will remove its configuration and disk data.\n\n%2")).arg(name, diskDesc),
                                            QMessageBox::Yes | QMessageBox::No,
                                            QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }

    if (m_runtimeStateLabel
        && (m_runtimeStateLabel->text() == QStringLiteral("running")
            || m_runtimeStateLabel->text() == QStringLiteral("suspended"))) {
        const auto stopReply = QMessageBox::question(
            this,
            uiText(QStringLiteral("实例仍在活动"), QStringLiteral("Instance still active")),
            uiText(QStringLiteral("实例 %1 当前仍在运行或挂起。\n\n是否先停止再删除？"),
                   QStringLiteral("Instance %1 is still running or suspended.\n\nStop it first and then delete it?")).arg(name),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::Yes);
        if (stopReply != QMessageBox::Yes) {
            return;
        }
        m_selectedInstanceName.clear();
        runVmCommand({QStringLiteral("delete-force"), name}, true);
        return;
    }

    m_selectedInstanceName.clear();
    runVmCommand({QStringLiteral("delete"), name}, true);
}

void MainWindow::deleteSelectedInstances()
{
    const QStringList instances = selectedInstanceNames();
    if (instances.isEmpty()) {
        return;
    }
    if (instances.size() == 1) {
        deleteInstance();
        return;
    }

    const auto reply = QMessageBox::warning(this,
                                            uiText(QStringLiteral("批量删除实例"), QStringLiteral("Batch delete instances")),
                                            uiText(QStringLiteral("确定删除这 %1 个实例吗？\n\n所有选中实例都会删除配置和磁盘数据；若包含 default，也会被一并彻底删除。\n\n%2"),
                                                   QStringLiteral("Delete these %1 instances?\n\nAll selected instances will lose their configuration and disk data; if default is included, it will also be deleted permanently.\n\n%2"))
                                                .arg(instances.size())
                                                .arg(instances.join(QStringLiteral("\n"))),
                                            QMessageBox::Yes | QMessageBox::No,
                                            QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }

    QStringList runningInstances;
    for (const QString &name : instances) {
        int exitCode = 0;
        QString stdErr;
        const QString stdOut = runVmCommandSync({QStringLiteral("details"), name}, 4000, &exitCode, &stdErr);
        if (!stdErr.trimmed().isEmpty()) {
            appendLog(stdErr.trimmed());
        }
        if (exitCode == 0) {
            const auto values = parseKeyValues(stdOut);
            if (values.value(QStringLiteral("RUNNING")) == QStringLiteral("1")) {
                runningInstances.push_back(name);
            }
        }
    }

    if (!runningInstances.isEmpty()) {
        const auto stopReply = QMessageBox::question(
            this,
            uiText(QStringLiteral("包含运行中实例"), QStringLiteral("Running instances included")),
            uiText(QStringLiteral("以下实例正在运行，将先停止再删除：\n\n%1"),
                   QStringLiteral("The following instances are running and will be stopped before deletion:\n\n%1"))
                .arg(runningInstances.join(QStringLiteral("\n"))),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::Yes);
        if (stopReply != QMessageBox::Yes) {
            return;
        }
    }

    for (const QString &name : instances) {
        runVmCommand({runningInstances.contains(name) ? QStringLiteral("delete-force") : QStringLiteral("delete"), name}, false);
    }
    m_selectedInstanceName.clear();
    QTimer::singleShot(1000, this, &MainWindow::refreshInstances);
    appendLog(uiText(QStringLiteral("已请求批量删除 %1 个实例。"),
                     QStringLiteral("Requested batch deletion for %1 instance(s).")).arg(instances.size()));
}

void MainWindow::optimizeCurrentResources()
{
    const QString name = currentInstanceName();
    if (name.isEmpty()) {
        return;
    }

    const auto reply =
        QMessageBox::question(this,
                              uiText(QStringLiteral("一键优化资源"), QStringLiteral("Optimize resources")),
                              uiText(QStringLiteral("将根据当前宿主机预算和已运行实例，为该实例回写推荐的 CPU / 内存配置。\n\n若实例当前正在运行，新配置将在下次启动后生效。\n\n是否继续？"),
                                     QStringLiteral("This will write back recommended CPU / memory values for the instance based on the current host budget and running instances.\n\nIf the instance is currently running, the new values will take effect on the next start.\n\nContinue?")),
                              QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::Yes);
    if (reply != QMessageBox::Yes) {
        return;
    }

    runVmCommand({QStringLiteral("optimize"), name}, true);
    QTimer::singleShot(900, this, &MainWindow::loadCurrentDetails);
}

void MainWindow::saveConfig()
{
    const QString name = currentInstanceName();
    if (name.isEmpty()) {
        return;
    }

    QString normalizedHostForward;
    QString hostForwardError;
    QSet<int> reservedHostPorts = collectConfiguredLocalForwardPorts(m_repoRoot, name);
    if (m_adbEnabledCheck && m_adbEnabledCheck->isChecked()) {
        reservedHostPorts.insert(m_adbHostPortSpin->value());
    }
    if (!normalizeAndValidateHostForwardText(m_hostForwardEdit ? m_hostForwardEdit->text() : QString(),
                                             &normalizedHostForward,
                                             &hostForwardError,
                                             reservedHostPorts)) {
        showHostForwardValidationError(this, hostForwardError);
        return;
    }
    if (m_hostForwardEdit) {
        const QSignalBlocker blocker(m_hostForwardEdit);
        m_hostForwardEdit->setText(normalizedHostForward);
    }

    auto normalizeIsoPathForRepo = [this](const QString &path) {
        const QString trimmed = path.trimmed();
        if (trimmed.isEmpty()) {
            return QString();
        }
        const QFileInfo info(trimmed);
        const QString absolute = info.isAbsolute() ? info.absoluteFilePath()
                                                   : QDir(m_repoRoot).absoluteFilePath(trimmed);
        const QString relative = QDir(m_repoRoot).relativeFilePath(absolute);
        if (!relative.startsWith(QStringLiteral("../"))) {
            return QDir::cleanPath(relative);
        }
        return QDir::cleanPath(absolute);
    };
    const auto qualityValues =
        streamQualityValuesForKey(m_streamQualityCombo ? m_streamQualityCombo->currentData().toString()
                                                       : QStringLiteral("balanced"));
    QStringList args{QStringLiteral("config-set"),
                     name,
                     QStringLiteral("GUEST_OS_FAMILY=%1").arg(m_guestFamilyConfigCombo ? m_guestFamilyConfigCombo->currentData().toString()
                                                                                       : QStringLiteral("android")),
                     QStringLiteral("GUEST_OS_VARIANT=%1").arg(m_guestVariantConfigCombo ? m_guestVariantConfigCombo->currentData().toString()
                                                                                         : QStringLiteral("android-x86_64")),
                     QStringLiteral("VIRTUAL_HW_PROFILE=%1").arg(m_virtualHardwareCombo ? m_virtualHardwareCombo->currentData().toString()
                                                                                         : QStringLiteral("pc-q35-bios")),
                     QStringLiteral("DISK_INTERFACE=%1").arg(m_diskInterfaceCombo ? m_diskInterfaceCombo->currentData().toString()
                                                                                   : QStringLiteral("virtio")),
                     QStringLiteral("INSTALL_MEDIA_PATH=%1").arg(normalizeIsoPathForRepo(m_isoPathEdit->text())),
                     QStringLiteral("CPU_CORES=%1").arg(m_cpuSpin->value()),
                     QStringLiteral("MEMORY_MIB=%1").arg(m_memorySpin->value()),
                     QStringLiteral("DISK_SIZE_GIB=%1").arg(m_diskSpin->value()),
                     QStringLiteral("DISPLAY_MODE=%1").arg(m_displayModeCombo->currentText()),
                     QStringLiteral("ACCEL_MODE=%1").arg(m_accelModeCombo->currentText()),
                     QStringLiteral("DISPLAY_GL=%1").arg(m_displayGlCheck->isChecked() ? 1 : 0),
                     QStringLiteral("DISPLAY_WIDTH=%1").arg(m_displayWidthSpin->value()),
                     QStringLiteral("DISPLAY_HEIGHT=%1").arg(m_displayHeightSpin->value()),
                     QStringLiteral("VNC_QUALITY=%1").arg(qualityValues.first),
                     QStringLiteral("VNC_COMPRESSION=%1").arg(qualityValues.second),
                     QStringLiteral("VNC_DISPLAY=%1").arg(m_vncDisplaySpin->value()),
                     QStringLiteral("ADB_FORWARD_ENABLED=%1").arg(m_adbEnabledCheck->isChecked() ? 1 : 0),
                     QStringLiteral("ADB_HOST_PORT=%1").arg(m_adbHostPortSpin->value()),
                     QStringLiteral("ADB_GUEST_PORT=%1").arg(m_adbGuestPortSpin->value()),
                     QStringLiteral("HOST_FORWARD_TCP=%1").arg(normalizedHostForward),
                     QStringLiteral("GPU_DEVICE=%1").arg(m_gpuEdit->text().trimmed())};

    runVmCommand(args, true);
}

void MainWindow::installApk()
{
    if (!isAndroidGuestFamily(m_currentGuestFamily)) {
        QMessageBox::information(this,
                                 uiText(QStringLiteral("不支持"), QStringLiteral("Unsupported")),
                                 uiText(QStringLiteral("当前实例不是 Android 系统，不能安装 APK。"),
                                        QStringLiteral("The current instance is not an Android system, so APK installation is unavailable.")));
        return;
    }
    const QString apkPath = QFileDialog::getOpenFileName(this,
                                                         uiText(QStringLiteral("选择 APK"), QStringLiteral("Choose APK")),
                                                         QDir::homePath(),
                                                         QStringLiteral("APK Files (*.apk)"));
    if (apkPath.isEmpty()) {
        return;
    }

    runVmCommand({QStringLiteral("install-apk"), currentInstanceName(), apkPath}, false);
}

void MainWindow::installApks()
{
    if (!isAndroidGuestFamily(m_currentGuestFamily)) {
        QMessageBox::information(this,
                                 uiText(QStringLiteral("不支持"), QStringLiteral("Unsupported")),
                                 uiText(QStringLiteral("当前实例不是 Android 系统，不能安装 APK。"),
                                        QStringLiteral("The current instance is not an Android system, so APK installation is unavailable.")));
        return;
    }
    const QStringList apkPaths = QFileDialog::getOpenFileNames(this,
                                                               uiText(QStringLiteral("选择多个 APK"), QStringLiteral("Choose multiple APKs")),
                                                               QDir::homePath(),
                                                               QStringLiteral("APK Files (*.apk)"));
    if (apkPaths.isEmpty()) {
        return;
    }

    QStringList args{QStringLiteral("install-apks"), currentInstanceName()};
    args.append(apkPaths);
    runVmCommand(args, false);
}

void MainWindow::backupInstance()
{
    const QString instanceName = currentInstanceName();
    const QString defaultName = QStringLiteral("backup-%1").arg(
        QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
    bool ok = false;
    const QString backupName = QInputDialog::getText(this,
                                                     uiText(QStringLiteral("备份实例"), QStringLiteral("Back up instance")),
                                                     uiText(QStringLiteral("请输入备份名："), QStringLiteral("Enter the backup name:")),
                                                     QLineEdit::Normal,
                                                     defaultName,
                                                     &ok);
    if (!ok || backupName.trimmed().isEmpty()) {
        return;
    }

    runVmCommand({QStringLiteral("backup"), instanceName, backupName.trimmed()}, false);
}

void MainWindow::restoreBackup()
{
    const QString instanceName = currentInstanceName();
    int exitCode = 0;
    QString stdErr;
    const QString stdOut = runVmCommandSync({QStringLiteral("backups"), instanceName}, 8000, &exitCode, &stdErr);
    if (!stdErr.trimmed().isEmpty()) {
        appendLog(stdErr.trimmed());
    }
    if (exitCode != 0) {
        QMessageBox::warning(this,
                             uiText(QStringLiteral("读取备份失败"), QStringLiteral("Failed to read backups")),
                             uiText(QStringLiteral("无法读取备份列表。"), QStringLiteral("Unable to read the backup list.")));
        return;
    }

    const QList<BackupInfo> backups = parseBackupList(stdOut);
    QStringList backupItems;
    for (const auto &backup : backups) {
        backupItems.push_back(backupDisplayText(backup));
    }

    if (backupItems.isEmpty()) {
        QMessageBox::information(this,
                                 uiText(QStringLiteral("没有备份"), QStringLiteral("No backups")),
                                 uiText(QStringLiteral("当前实例还没有可恢复的备份。"), QStringLiteral("The current instance has no backups to restore yet.")));
        return;
    }

    bool ok = false;
    const QString selectedItem = QInputDialog::getItem(this,
                                                       uiText(QStringLiteral("恢复备份"), QStringLiteral("Restore backup")),
                                                       uiText(QStringLiteral("选择一个备份："), QStringLiteral("Choose a backup:")),
                                                       backupItems,
                                                       0,
                                                       false,
                                                       &ok);
    if (!ok || selectedItem.trimmed().isEmpty()) {
        return;
    }
    const int backupIndex = backupItems.indexOf(selectedItem);
    if (backupIndex < 0 || backupIndex >= backups.size()) {
        return;
    }
    const BackupInfo backup = backups.at(backupIndex);

    const auto reply = QMessageBox::warning(this,
                                            uiText(QStringLiteral("恢复备份"), QStringLiteral("Restore backup")),
                                            uiText(QStringLiteral("确定将实例 %1 恢复到备份 %2 吗？\n这会覆盖当前磁盘与配置。"),
                                                   QStringLiteral("Restore instance %1 to backup %2?\nThis will overwrite the current disk and configuration."))
                                                .arg(instanceName, backup.name),
                                            QMessageBox::Yes | QMessageBox::No,
                                            QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }

    runVmCommand({QStringLiteral("restore"), instanceName, backup.name}, true);
}

void MainWindow::deleteBackup()
{
    const QString instanceName = currentInstanceName();
    int exitCode = 0;
    QString stdErr;
    const QString stdOut = runVmCommandSync({QStringLiteral("backups"), instanceName}, 8000, &exitCode, &stdErr);
    if (!stdErr.trimmed().isEmpty()) {
        appendLog(stdErr.trimmed());
    }
    if (exitCode != 0) {
        QMessageBox::warning(this,
                             uiText(QStringLiteral("读取备份失败"), QStringLiteral("Failed to read backups")),
                             uiText(QStringLiteral("无法读取备份列表。"), QStringLiteral("Unable to read the backup list.")));
        return;
    }

    const QList<BackupInfo> backups = parseBackupList(stdOut);
    QStringList backupItems;
    for (const auto &backup : backups) {
        backupItems.push_back(backupDisplayText(backup));
    }

    if (backupItems.isEmpty()) {
        QMessageBox::information(this,
                                 uiText(QStringLiteral("没有备份"), QStringLiteral("No backups")),
                                 uiText(QStringLiteral("当前实例还没有可删除的备份。"), QStringLiteral("The current instance has no backups to delete yet.")));
        return;
    }

    bool ok = false;
    const QString selectedItem = QInputDialog::getItem(this,
                                                       uiText(QStringLiteral("删除备份"), QStringLiteral("Delete backup")),
                                                       uiText(QStringLiteral("选择要删除的备份："), QStringLiteral("Choose the backup to delete:")),
                                                       backupItems,
                                                       0,
                                                       false,
                                                       &ok);
    if (!ok || selectedItem.trimmed().isEmpty()) {
        return;
    }
    const int backupIndex = backupItems.indexOf(selectedItem);
    if (backupIndex < 0 || backupIndex >= backups.size()) {
        return;
    }
    const BackupInfo backup = backups.at(backupIndex);

    const auto reply = QMessageBox::warning(
        this,
        uiText(QStringLiteral("删除备份"), QStringLiteral("Delete backup")),
        uiText(QStringLiteral("确定删除备份 %1 吗？\n\n创建时间：%2\n大小：%3"),
               QStringLiteral("Delete backup %1?\n\nCreated: %2\nSize: %3"))
            .arg(backup.name,
                 backup.createdAt.isEmpty() ? QStringLiteral("-") : backup.createdAt,
                 backup.sizeBytes > 0 ? humanReadableSize(backup.sizeBytes) : QStringLiteral("0 B")),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }

    runVmCommand({QStringLiteral("delete-backup"), instanceName, backup.name}, false);
}

void MainWindow::exportInstancePackage()
{
    const QString instanceName = currentInstanceName();
    if (instanceName.isEmpty()) {
        QMessageBox::information(this,
                                 uiText(QStringLiteral("没有实例"), QStringLiteral("No instance selected")),
                                 uiText(QStringLiteral("请先选择一个要导出的实例。"),
                                        QStringLiteral("Please select an instance to export first.")));
        return;
    }

    bool ok = false;
    const QStringList formatItems = {
        uiText(QStringLiteral("tar.gz（推荐，体积更小）"), QStringLiteral("tar.gz (Recommended, smaller size)")),
        uiText(QStringLiteral("tar（更快，便于调试）"), QStringLiteral("tar (Faster, easier to inspect)"))
    };
    const QString selectedFormat = QInputDialog::getItem(this,
                                                         uiText(QStringLiteral("导出实例包"), QStringLiteral("Export instance package")),
                                                         uiText(QStringLiteral("选择导出格式："), QStringLiteral("Choose the export format:")),
                                                         formatItems,
                                                         0,
                                                         false,
                                                         &ok);
    if (!ok || selectedFormat.isEmpty()) {
        return;
    }

    const bool useGzip = (selectedFormat == formatItems.first());
    int compressLevel = 6;
    if (useGzip) {
        compressLevel = QInputDialog::getInt(this,
                                             uiText(QStringLiteral("压缩等级"), QStringLiteral("Compression level")),
                                             uiText(QStringLiteral("选择 gzip 压缩等级（1-9，越大越小但越慢）："),
                                                    QStringLiteral("Choose the gzip compression level (1-9, higher is smaller but slower):")),
                                             6,
                                             1,
                                             9,
                                             1,
                                             &ok);
        if (!ok) {
            return;
        }
    }

    const QString defaultFile =
        QDir(m_repoRoot).absoluteFilePath(QStringLiteral(".andvm/exports/%1.%2").arg(instanceName,
                                                                                      useGzip ? QStringLiteral("tar.gz")
                                                                                              : QStringLiteral("tar")));
    const QString selectedPath = QFileDialog::getSaveFileName(
        this,
        uiText(QStringLiteral("导出实例包"), QStringLiteral("Export instance package")),
        defaultFile,
        uiText(QStringLiteral("实例包 (*.tar.gz *.tar)"), QStringLiteral("Instance packages (*.tar.gz *.tar)")));
    if (selectedPath.isEmpty()) {
        return;
    }

    QStringList args{QStringLiteral("export"),
                     instanceName,
                     selectedPath,
                     QStringLiteral("FORMAT=%1").arg(useGzip ? QStringLiteral("tar.gz") : QStringLiteral("tar"))};
    if (useGzip) {
        args.push_back(QStringLiteral("COMPRESS_LEVEL=%1").arg(compressLevel));
    }

    appendLog(uiText(QStringLiteral("已请求导出实例包：%1"), QStringLiteral("Requested package export: %1")).arg(instanceName));
    runVmCommand(args, false);
}

void MainWindow::importInstancePackage()
{
    const QString packagePath = QFileDialog::getOpenFileName(
        this,
        uiText(QStringLiteral("选择实例包"), QStringLiteral("Choose instance package")),
        QDir(m_repoRoot).absoluteFilePath(QStringLiteral(".andvm/exports")),
        uiText(QStringLiteral("实例包 (*.tar.gz *.tgz *.tar)"), QStringLiteral("Instance packages (*.tar.gz *.tgz *.tar)")));
    if (packagePath.isEmpty()) {
        return;
    }

    QString suggestedName = QFileInfo(packagePath).fileName();
    if (suggestedName.endsWith(QStringLiteral(".tar.gz"), Qt::CaseInsensitive)) {
        suggestedName.chop(7);
    } else if (suggestedName.endsWith(QStringLiteral(".tgz"), Qt::CaseInsensitive)) {
        suggestedName.chop(4);
    } else if (suggestedName.endsWith(QStringLiteral(".tar"), Qt::CaseInsensitive)) {
        suggestedName.chop(4);
    }
    suggestedName.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")), QStringLiteral("-"));
    if (suggestedName.isEmpty()) {
        suggestedName = QStringLiteral("imported-instance");
    }

    bool ok = false;
    const QString instanceName = QInputDialog::getText(this,
                                                       uiText(QStringLiteral("导入实例包"), QStringLiteral("Import instance package")),
                                                       uiText(QStringLiteral("请输入新实例名："), QStringLiteral("Enter the new instance name:")),
                                                       QLineEdit::Normal,
                                                       suggestedName,
                                                       &ok)
                                     .trimmed();
    if (!ok || instanceName.isEmpty()) {
        return;
    }

    appendLog(uiText(QStringLiteral("已请求导入实例包：%1 <- %2"),
                     QStringLiteral("Requested package import: %1 <- %2"))
                  .arg(instanceName, packagePath));
    runVmCommand({QStringLiteral("import-package"), instanceName, packagePath}, true);
}

void MainWindow::snapshotInstance()
{
    const QString instanceName = currentInstanceName();
    const QString defaultName = QStringLiteral("snapshot-%1").arg(
        QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
    bool ok = false;
    const QString snapshotName = QInputDialog::getText(this,
                                                       uiText(QStringLiteral("创建快照"), QStringLiteral("Create snapshot")),
                                                       uiText(QStringLiteral("请输入快照名："), QStringLiteral("Enter the snapshot name:")),
                                                       QLineEdit::Normal,
                                                       defaultName,
                                                       &ok);
    if (!ok || snapshotName.trimmed().isEmpty()) {
        return;
    }

    runVmCommand({QStringLiteral("snapshot"), instanceName, snapshotName.trimmed()}, false);
}

void MainWindow::restoreSnapshot()
{
    const QString instanceName = currentInstanceName();
    int exitCode = 0;
    QString stdErr;
    const QString stdOut = runVmCommandSync({QStringLiteral("snapshots"), instanceName}, 8000, &exitCode, &stdErr);
    if (!stdErr.trimmed().isEmpty()) {
        appendLog(stdErr.trimmed());
    }
    if (exitCode != 0) {
        QMessageBox::warning(this,
                             uiText(QStringLiteral("读取快照失败"), QStringLiteral("Failed to read snapshots")),
                             uiText(QStringLiteral("无法读取快照列表。"), QStringLiteral("Unable to read the snapshot list.")));
        return;
    }

    const QList<BackupInfo> snapshots = parseBackupList(stdOut);
    QStringList snapshotItems;
    for (const auto &snapshot : snapshots) {
        snapshotItems.push_back(backupDisplayText(snapshot));
    }

    if (snapshotItems.isEmpty()) {
        QMessageBox::information(this,
                                 uiText(QStringLiteral("没有快照"), QStringLiteral("No snapshots")),
                                 uiText(QStringLiteral("当前实例还没有可恢复的快照。"), QStringLiteral("The current instance has no snapshots to restore yet.")));
        return;
    }

    bool ok = false;
    const QString selectedItem = QInputDialog::getItem(this,
                                                       uiText(QStringLiteral("恢复快照"), QStringLiteral("Restore snapshot")),
                                                       uiText(QStringLiteral("选择一个快照："), QStringLiteral("Choose a snapshot:")),
                                                       snapshotItems,
                                                       0,
                                                       false,
                                                       &ok);
    if (!ok || selectedItem.trimmed().isEmpty()) {
        return;
    }
    const int snapshotIndex = snapshotItems.indexOf(selectedItem);
    if (snapshotIndex < 0 || snapshotIndex >= snapshots.size()) {
        return;
    }
    const BackupInfo snapshot = snapshots.at(snapshotIndex);

    const auto reply = QMessageBox::warning(this,
                                            uiText(QStringLiteral("恢复快照"), QStringLiteral("Restore snapshot")),
                                            uiText(QStringLiteral("确定将实例 %1 恢复到快照 %2 吗？\n这会覆盖当前磁盘与配置。"),
                                                   QStringLiteral("Restore instance %1 to snapshot %2?\nThis will overwrite the current disk and configuration."))
                                                .arg(instanceName, snapshot.name),
                                            QMessageBox::Yes | QMessageBox::No,
                                            QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }

    runVmCommand({QStringLiteral("restore-snapshot"), instanceName, snapshot.name}, true);
}

void MainWindow::deleteSnapshot()
{
    const QString instanceName = currentInstanceName();
    int exitCode = 0;
    QString stdErr;
    const QString stdOut = runVmCommandSync({QStringLiteral("snapshots"), instanceName}, 8000, &exitCode, &stdErr);
    if (!stdErr.trimmed().isEmpty()) {
        appendLog(stdErr.trimmed());
    }
    if (exitCode != 0) {
        QMessageBox::warning(this,
                             uiText(QStringLiteral("读取快照失败"), QStringLiteral("Failed to read snapshots")),
                             uiText(QStringLiteral("无法读取快照列表。"), QStringLiteral("Unable to read the snapshot list.")));
        return;
    }

    const QList<BackupInfo> snapshots = parseBackupList(stdOut);
    QStringList snapshotItems;
    for (const auto &snapshot : snapshots) {
        snapshotItems.push_back(backupDisplayText(snapshot));
    }

    if (snapshotItems.isEmpty()) {
        QMessageBox::information(this,
                                 uiText(QStringLiteral("没有快照"), QStringLiteral("No snapshots")),
                                 uiText(QStringLiteral("当前实例还没有可删除的快照。"), QStringLiteral("The current instance has no snapshots to delete yet.")));
        return;
    }

    bool ok = false;
    const QString selectedItem = QInputDialog::getItem(this,
                                                       uiText(QStringLiteral("删除快照"), QStringLiteral("Delete snapshot")),
                                                       uiText(QStringLiteral("选择要删除的快照："), QStringLiteral("Choose the snapshot to delete:")),
                                                       snapshotItems,
                                                       0,
                                                       false,
                                                       &ok);
    if (!ok || selectedItem.trimmed().isEmpty()) {
        return;
    }
    const int snapshotIndex = snapshotItems.indexOf(selectedItem);
    if (snapshotIndex < 0 || snapshotIndex >= snapshots.size()) {
        return;
    }
    const BackupInfo snapshot = snapshots.at(snapshotIndex);

    const auto reply = QMessageBox::warning(
        this,
        uiText(QStringLiteral("删除快照"), QStringLiteral("Delete snapshot")),
        uiText(QStringLiteral("确定删除快照 %1 吗？\n\n创建时间：%2\n大小：%3"),
               QStringLiteral("Delete snapshot %1?\n\nCreated: %2\nSize: %3"))
            .arg(snapshot.name,
                 snapshot.createdAt.isEmpty() ? QStringLiteral("-") : snapshot.createdAt,
                 snapshot.sizeBytes > 0 ? humanReadableSize(snapshot.sizeBytes) : QStringLiteral("0 B")),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }

    runVmCommand({QStringLiteral("delete-snapshot"), instanceName, snapshot.name}, false);
}

void MainWindow::openLauncherLog()
{
    if (m_currentLauncherLogPath.isEmpty()) {
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_currentLauncherLogPath));
}

void MainWindow::openSerialLog()
{
    if (m_currentSerialLogPath.isEmpty()) {
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_currentSerialLogPath));
}

void MainWindow::openInstanceDir()
{
    QString path = m_currentInstanceDirPath;
    if (path.isEmpty()) {
        path = QFileInfo(m_currentLauncherLogPath).absolutePath();
    }
    if (path.isEmpty()) {
        path = QFileInfo(m_currentSerialLogPath).absolutePath();
    }
    if (path.isEmpty()) {
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

void MainWindow::scheduleLaunchCheck(const QString &instanceName, const QString &action, const QString &command, bool allowFallback)
{
    QTimer::singleShot(3500, this, [this, instanceName, action, command, allowFallback]() {
        checkLaunchResult(instanceName, action, command, allowFallback);
    });
}

void MainWindow::checkLaunchResult(const QString &instanceName, const QString &action, const QString &command, bool allowFallback)
{
    int exitCode = 0;
    QString stdErr;
    const QString stdOut = runVmCommandSync({QStringLiteral("details"), instanceName}, 5000, &exitCode, &stdErr);
    if (exitCode != 0) {
        return;
    }

    const auto values = parseKeyValues(stdOut);
    if (values.value(QStringLiteral("RUNNING")) == QStringLiteral("1")) {
        if (instanceName == currentInstanceName()) {
            if (m_rightTabs) {
                m_rightTabs->setCurrentIndex(0);
            }
            QTimer::singleShot(1200, this, [this]() { tryEmbedCurrentInstance(true); });
        }
        return;
    }

    QString errorText;
    const QString launcherPath = values.value(QStringLiteral("LAUNCHER_LOG"));
    const QString serialPath = values.value(QStringLiteral("SERIAL_LOG"));
    const auto appendFile = [&errorText](const QString &title, const QString &path) {
        if (path.isEmpty()) {
            return;
        }
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            return;
        }
        QString content = decodeUtf8Text(file.readAll()).trimmed();
        if (content.isEmpty()) {
            return;
        }
        if (!errorText.isEmpty()) {
            errorText += QStringLiteral("\n\n");
        }
        errorText += QStringLiteral("[%1]\n%2").arg(title, content);
    };

    appendFile(QStringLiteral("launcher.log"), launcherPath);
    appendFile(QStringLiteral("serial.log"), serialPath);

    if (errorText.isEmpty()) {
        return;
    }

    const bool embeddedSocketFailure =
        errorText.contains(QStringLiteral("websocket"), Qt::CaseInsensitive)
        && (errorText.contains(QStringLiteral("operation not permitted"), Qt::CaseInsensitive)
            || errorText.contains(QStringLiteral("failed to create a socket"), Qt::CaseInsensitive)
            || errorText.contains(QStringLiteral("address already in use"), Qt::CaseInsensitive));

    if (allowFallback && embeddedSocketFailure && !command.isEmpty()) {
        appendLog(uiText(QStringLiteral("%1：内嵌控制链路启动失败，自动回退为原生窗口模式。"),
                         QStringLiteral("%1: embedded control startup failed, automatically falling back to native window mode.")).arg(action));
        startDetachedVmCommand({command, instanceName}, false);
        scheduleLaunchCheck(instanceName,
                            action + uiText(QStringLiteral("（回退）"), QStringLiteral(" (fallback)")),
                            command,
                            false);
        return;
    }

    if (errorText.contains(QStringLiteral("failed"), Qt::CaseInsensitive)
        || errorText.contains(QStringLiteral("error"), Qt::CaseInsensitive)
        || errorText.contains(QStringLiteral("permission denied"), Qt::CaseInsensitive)
        || errorText.contains(QStringLiteral("operation not permitted"), Qt::CaseInsensitive)
        || errorText.contains(QStringLiteral("could not"), Qt::CaseInsensitive)) {
        appendLog(uiText(QStringLiteral("%1失败，已在右侧显示日志。"),
                         QStringLiteral("%1 failed; logs are now shown on the right.")).arg(action));
        if (m_rightTabs && m_runtimeLogView) {
            const int index = m_rightTabs->indexOf(m_runtimeLogView->parentWidget());
            if (index >= 0) {
                m_rightTabs->setCurrentIndex(index);
            }
        }
        QMessageBox::warning(this,
                             uiText(QStringLiteral("%1失败"), QStringLiteral("%1 failed")).arg(action),
                             uiText(QStringLiteral("%1失败。\n\n请查看右侧日志区，或点击“打开 launcher.log”。"),
                                    QStringLiteral("%1 failed.\n\nPlease check the log area on the right, or click Open launcher.log.")).arg(action));
    }
}
