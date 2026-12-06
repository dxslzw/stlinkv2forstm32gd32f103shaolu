#include <QApplication>
#include <QMainWindow>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QLineEdit>
#include <QLabel>
#include <QProgressBar>
#include <QTextEdit>
#include <QFileDialog>
#include <QProcess>
#include <QMessageBox>
#include <QGroupBox>
#include <QComboBox>
#include <QDir>
#include <QDateTime>
#include <QLabel>
#include <QPixmap>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QUrl>
#include <QIcon>
#include <QTimer>
#include <QPainter>
#include <QFontMetrics>
#include <QColor>
#include <QList>

// 底部滚动字幕：自右向左循环滚动的文字条，风格与日志一致（白底黑字、同字体）
class MarqueeLabel : public QWidget
{
public:
    explicit MarqueeLabel(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumHeight(24);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        m_timer = new QTimer(this);
        connect(m_timer, &QTimer::timeout, this, [this]() { advance(); });
        m_timer->start(30);
    }

    void setText(const QString &t)
    {
        m_text = t;
        recalc();
        update();
    }

    void setTextStyle(const QFont &f, const QColor &c)
    {
        m_font = f;
        m_color = c;
        recalc();
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), Qt::white);
        if (m_text.isEmpty()) return;
        p.setRenderHint(QPainter::TextAntialiasing, true);
        p.setFont(m_font);
        p.setPen(m_color);
        QFontMetrics fm(m_font);
        int baseline = height() / 2 + (fm.ascent() - fm.descent()) / 2;
        const qreal gap = 60.0;
        const qreal period = m_textWidth + gap;
        for (qreal x = -m_offset; x < width(); x += period)
            p.drawText(QPointF(x, baseline), m_text);
    }

private:
    void recalc()
    {
        QFontMetrics fm(m_font);
        m_textWidth = fm.horizontalAdvance(m_text);
    }

    void advance()
    {
        if (m_text.isEmpty()) return;
        const qreal gap = 60.0;
        const qreal period = m_textWidth + gap;
        m_offset += 1.5;           // 每 30ms 左移 1.5px，形成向左滚动
        if (m_offset >= period) m_offset -= period;
        update();
    }

    QTimer *m_timer;
    QString m_text;
    QFont m_font;
    QColor m_color = QColor(Qt::black);
    int m_textWidth = 0;
    qreal m_offset = 0;
};

// 主控芯片档案：型号 -> OpenOCD 目标配置 + 烧录流程
//
// 说明：GD32F103 / AT32F403A / MM32F103 / APM32F103 都属于 F1 兼容系列，
// SWD 调试接口与 STM32F1 一致，因此统一使用 stm32f1x 驱动，
// 烧录前同样执行 stm32f1x unlock 解除读保护。
// 注意：非 ST 原厂芯片的 FLASH 控制器存在细微差异，若某型号擦除/写入报错，
// 请改用该厂商官方烧录工具，或按厂商提供的 OpenOCD 支持包替换 target 配置。
struct ChipProfile
{
    QString name;        // 界面显示名
    QString targetCfg;   // OpenOCD target 配置文件
    QString unlockCmd;   // 烧录前解锁命令，为空表示不自动解锁
    bool    f1Flow;      // true：走 stm32f1x 的 unlock + erase_sector 流程
    QString note;        // 型号备注，写进日志
};

inline const QList<ChipProfile> &chipProfiles()
{
    static const QList<ChipProfile> list = {
        { "STM32F103", "target/stm32f1x.cfg", "stm32f1x unlock 0", true,
          "STM32F103 / ST 原厂 Cortex-M3" },
        { "GD32F103",  "target/stm32f1x.cfg", "stm32f1x unlock 0", true,
          "GD32F103 / 兆易创新，引脚与寄存器兼容 STM32F1" },
        { "AT32F403A", "target/stm32f1x.cfg", "stm32f1x unlock 0", true,
          "AT32F403A / 雅特力，SWD 兼容 F1，烧录走 stm32f1x 驱动" },
        { "MM32F103",  "target/stm32f1x.cfg", "stm32f1x unlock 0", true,
          "MM32F103 / 灵动微，兼容 STM32F1" },
        { "APM32F103", "target/stm32f1x.cfg", "stm32f1x unlock 0", true,
          "APM32F103 / 极海，兼容 STM32F1" },
    };
    return list;
}

class STLinkFlasher : public QMainWindow
{
    Q_OBJECT

public:
    STLinkFlasher(QWidget *parent = nullptr) : QMainWindow(parent)
    {
        setWindowTitle("长春笨鸟主板烧录工具 适配STlink V2下载器 | www.xbbcar.com");
        setMinimumSize(700, 500);
        
        QWidget *centralWidget = new QWidget(this);
        setCentralWidget(centralWidget);
        QVBoxLayout *mainLayout = new QVBoxLayout(centralWidget);
        
        // 固件文件选择
        QGroupBox *fileGroup = new QGroupBox();
        QVBoxLayout *fileGroupLayout = new QVBoxLayout(fileGroup);
        
        QHBoxLayout *fileLayout = new QHBoxLayout;
        m_firmwarePath = new QLineEdit(this);
        // 默认固件放在软件同目录 firmware 子文件夹下，路径跟随软件位置，整个文件夹可一起分发
        m_firmwarePath->setText(QCoreApplication::applicationDirPath() + "/firmware/36v经典四档卡丁车.bin");
        QPushButton *browseBtn = new QPushButton("浏览...", this);
        fileLayout->addWidget(new QLabel("浏览本地固件:"));
        fileLayout->addWidget(m_firmwarePath);
        fileLayout->addWidget(browseBtn);
        fileGroupLayout->addLayout(fileLayout);
        
        // 选择固件：自动列出 firmware 子文件夹下的 .bin/.hex
        QHBoxLayout *builtinLayout = new QHBoxLayout;
        m_builtinCombo = new QComboBox(this);
        m_builtinCombo->addItem("（无固件文件）");
        QDir appDir(QCoreApplication::applicationDirPath() + "/firmware");
        QStringList filters = { "*.bin", "*.hex" };
        QStringList fwList = appDir.entryList(filters, QDir::Files, QDir::Name);
        for (const QString &f : fwList) {
            m_builtinCombo->addItem(f, appDir.absoluteFilePath(f));
        }
        builtinLayout->addWidget(new QLabel("选择内置固件:"));
        builtinLayout->addWidget(m_builtinCombo, 1);
        fileGroupLayout->addLayout(builtinLayout);

        // 主控芯片型号：决定 OpenOCD 使用的 target 配置与烧录/解锁命令
        QHBoxLayout *chipLayout = new QHBoxLayout;
        m_chipCombo = new QComboBox(this);
        for (const ChipProfile &p : chipProfiles())
            m_chipCombo->addItem(p.name, p.targetCfg);
        chipLayout->addWidget(new QLabel("主控芯片:"));
        chipLayout->addWidget(m_chipCombo);
        QLabel *chipHint = new QLabel("（型号需与板上的主控一致）", this);
        chipHint->setStyleSheet("color:#666;");
        chipLayout->addWidget(chipHint);
        chipLayout->addStretch(1);
        fileGroupLayout->addLayout(chipLayout);
        
        // 默认选中默认固件
        int defIdx = m_builtinCombo->findText("36v经典四档卡丁车.bin");
        if (defIdx >= 0) m_builtinCombo->setCurrentIndex(defIdx);
        
        mainLayout->addWidget(fileGroup);
        
        // 提示区域（无标题）：默认显示文字，联网加载到图片则显示图片
        QGroupBox *tipGroup = new QGroupBox();
        QHBoxLayout *tipLayout = new QHBoxLayout(tipGroup);
        m_tipLabel = new QLabel(tipGroup);
        m_tipLabel->setAlignment(Qt::AlignCenter);
        m_tipLabel->setMinimumHeight(60);
        m_tipLabel->setText("更多教程资料关注长春笨鸟抖音，周边物料采购可闲鱼找长春笨鸟同名店铺");
        tipLayout->addWidget(m_tipLabel);
        mainLayout->addWidget(tipGroup);
        
        // 联网加载提示区图片（URL），成功后替换文字；失败则保留文字
        m_netMgr = new QNetworkAccessManager(this);
        QNetworkRequest req(QUrl("http://www.xbbcar.com/ruanjian.gif"));
        req.setTransferTimeout(10000);
        QNetworkReply *reply = m_netMgr->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            QByteArray data = reply->readAll();
            if (reply->error() == QNetworkReply::NoError && !data.isEmpty()) {
                QPixmap pm;
                if (pm.loadFromData(data)) {
                    // 图片按比例缩放：超过显示上限宽度则缩小，保持纵横比不被裁切
                    QPixmap show = pm;
                    const int maxW = 900;
                    if (pm.width() > maxW)
                        show = pm.scaledToWidth(maxW, Qt::SmoothTransformation);
                    m_tipLabel->setPixmap(show);
                }
            }
            reply->deleteLater();
        });
        
        // 操作按钮
        QHBoxLayout *btnLayout = new QHBoxLayout;
        
        m_checkBtn = new QPushButton("检测连接", this);
        m_flashBtn = new QPushButton("开始烧录", this);
        
        btnLayout->addWidget(m_checkBtn);
        btnLayout->addWidget(m_flashBtn);
        
        mainLayout->addLayout(btnLayout);
        
        // 进度条
        m_progressBar = new QProgressBar(this);
        m_progressBar->setVisible(false);
        mainLayout->addWidget(m_progressBar);
        
        // 日志输出
        QGroupBox *logGroup = new QGroupBox("输出日志");
        QVBoxLayout *logLayout = new QVBoxLayout(logGroup);
        
        m_logOutput = new QTextEdit(this);
        m_logOutput->setReadOnly(true);
        m_logOutput->setMinimumHeight(200);
        logLayout->addWidget(m_logOutput);
        
        QPushButton *clearLogBtn = new QPushButton("清空日志", this);
        logLayout->addWidget(clearLogBtn);
        
        // 最底部滚动字幕（仿日志风格，固定在日志框底部），内容为 firmware/tip 下文件标题，用 " | " 分隔
        m_tipMarquee = new MarqueeLabel(this);
        m_tipMarquee->setTextStyle(m_logOutput->font(), QColor(0, 0, 0));
        m_tipMarquee->setText(loadTipTitles());
        logLayout->addWidget(m_tipMarquee);
        
        mainLayout->addWidget(logGroup);
        
        // 连接信号槽
        connect(browseBtn, &QPushButton::clicked, this, &STLinkFlasher::browseFirmware);
        // 选择固件下拉：选中即把完整路径填入固件文件框
        connect(m_builtinCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this](int) {
            QVariant data = m_builtinCombo->currentData();
            if (data.isValid()) m_firmwarePath->setText(data.toString());
        });
        connect(m_checkBtn, &QPushButton::clicked, this, &STLinkFlasher::checkConnection);
        connect(m_flashBtn, &QPushButton::clicked, this, &STLinkFlasher::startFlash);
        connect(clearLogBtn, &QPushButton::clicked, m_logOutput, &QTextEdit::clear);
        
        // 初始化进程
        m_process = new QProcess(this);
        connect(m_process, &QProcess::readyReadStandardOutput, this, [this]() {
            QString output = QString::fromLocal8Bit(m_process->readAllStandardOutput());
            m_lastOutput += output;
            m_logOutput->append(output);
        });
        connect(m_process, &QProcess::readyReadStandardError, this, [this]() {
            QString error = QString::fromLocal8Bit(m_process->readAllStandardError());
            m_lastOutput += error;
            m_logOutput->append(error);
        });
        connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                this, &STLinkFlasher::processFinished);
        
        log("长春笨鸟STLink 烧录工具已启动（支持STM32/GD32f103主控芯片的主板）。卡丁车/遥控车等相关视频可关注长春笨鸟抖音，相关物料可在电商平台搜索长春笨鸟。\n");
    }
    
    ~STLinkFlasher()
    {
        if (m_process->state() == QProcess::Running) {
            m_process->kill();
            m_process->waitForFinished();
        }
    }

private slots:
    void browseFirmware()
    {
        QString fileName = QFileDialog::getOpenFileName(this, "选择固件文件", "", "二进制文件 (*.bin *.hex);;所有文件 (*.*)");
        if (!fileName.isEmpty()) {
            m_firmwarePath->setText(fileName);
        }
    }
    
    void log(const QString &message)
    {
        QString timeStamp = QDateTime::currentDateTime().toString("[hh:mm:ss] ");
        m_logOutput->append(timeStamp + message);
    }
    
    // 查找可用的 OpenOCD 程序（标准 openocd.exe，接受 -s/-f/-c 参数）
    QString findOpenOCD(const QString &configDir) const
    {
        // 1. test 目录下的 openocd.exe（与 DLL 同目录，可直接运行）
        QString p = configDir + "/openocd.exe";
        if (QFileInfo::exists(p))
            return p;
        // 2. test/tcl 目录下的 openocd.exe
        p = configDir + "/tcl/openocd.exe";
        if (QFileInfo::exists(p))
            return p;
        // 3. 上一级 test
        p = QApplication::applicationDirPath() + "/../test/openocd.exe";
        if (QFileInfo::exists(p))
            return p;
        // 4. STLinkFlasher 子目录
        p = QApplication::applicationDirPath() + "/STLinkFlasher/test/openocd.exe";
        if (QFileInfo::exists(p))
            return p;
        return QString();
    }
    
    // 定位配置目录（含 interface/target/tcl）
    QString findConfigDir() const
    {
        QString configDir = QApplication::applicationDirPath() + "/test";
        if (QDir(configDir).exists())
            return configDir;
        configDir = QApplication::applicationDirPath() + "/../test";
        if (QDir(configDir).exists())
            return configDir;
        configDir = QApplication::applicationDirPath() + "/STLinkFlasher/test";
        if (QDir(configDir).exists())
            return configDir;
        return QApplication::applicationDirPath() + "/test";
    }
    
    // 读取 firmware/tip 文件夹下各文件标题（去掉扩展名），用 " | " 连接成滚动文字
    QString loadTipTitles() const
    {
        QDir tipDir(QCoreApplication::applicationDirPath() + "/firmware/tip");
        QStringList titles;
        const QStringList files = tipDir.entryList(QDir::Files, QDir::Name);
        for (const QString &f : files) {
            QFileInfo fi(f);
            titles << fi.completeBaseName();
        }
        return titles.join(" | ");
    }
    
    void checkConnection()
    {
        const ChipProfile &chip = currentChip();
        log(QString("正在检测STLink连接...（主控芯片：%1，目标配置：%2）")
                .arg(chip.name, chip.targetCfg));
        m_curOp = "check";
        
        QString configDir = findConfigDir();
        QStringList args;
        args << "-f" << "interface/stlink.cfg";
        args << "-f" << getTargetConfig();
        args << "-c" << "transport select swd; init; exit";
        
        runOpenOCD(configDir, args);
    }
    
    void startFlash()
    {
        QString firmwarePath = m_firmwarePath->text().trimmed();
        if (firmwarePath.isEmpty()) {
            QMessageBox::warning(this, "警告", "请先选择固件文件！");
            return;
        }
        
        QFileInfo info(firmwarePath);
        if (!info.exists()) {
            QMessageBox::warning(this, "错误", "固件文件不存在！");
            return;
        }
        
        const ChipProfile &chip = currentChip();
        log(QString("开始烧录固件: %1").arg(firmwarePath));
        log(QString("主控芯片: %1（%2）").arg(chip.name, chip.note));
        m_curOp = "flash";
        
        QString configDir = findConfigDir();
        QStringList args;
        args << "-f" << "interface/stlink.cfg";
        args << "-f" << getTargetConfig();
        
        // 注意：OpenOCD 的 -c 命令按 Tcl 语法解析，反斜杠是转义符。
        // 固件路径必须把 \ 换成 /，否则路径会被 Tcl 破坏导致找不到文件。
        QString fw = firmwarePath;
        fw.replace('\\', '/');
        
        // F1 兼容系列常被读保护锁死（stm32x device protected），烧录前必须先解锁。
        // 解锁命令随型号档案走：f1Flow 为真时执行 unlock + 扇区擦除，否则直接 write_image。
        QString cmd;
        if (chip.f1Flow) {
            QString unlock = chip.unlockCmd.isEmpty() ? QString() : chip.unlockCmd + "; ";
            if (firmwarePath.endsWith(".hex", Qt::CaseInsensitive)) {
                cmd = QString("transport select swd; init; reset halt; %1flash erase_sector 0 0 last; program \"%2\" verify; reset run; exit")
                          .arg(unlock, fw);
            } else {
                cmd = QString("transport select swd; init; reset halt; %1flash erase_sector 0 0 last; program \"%2\" 0x08000000 verify; reset run; exit")
                          .arg(unlock, fw);
            }
        } else {
            if (firmwarePath.endsWith(".hex", Qt::CaseInsensitive)) {
                cmd = QString("transport select swd; init; reset halt; flash write_image erase \"%1\"; reset run; exit").arg(fw);
            } else {
                cmd = QString("transport select swd; init; reset halt; flash write_image erase \"%1\" 0x08000000; reset run; exit").arg(fw);
            }
        }
        args << "-c" << cmd;
        
        runOpenOCD(configDir, args);
    }
    
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus)
    {
        m_progressBar->setVisible(false);
        
        bool normalOk = (exitCode == 0 && exitStatus == QProcess::NormalExit);
        bool adapterDetected = m_lastOutput.contains("Info : STLINK", Qt::CaseInsensitive)
                            || m_lastOutput.contains("Info : ST-Link", Qt::CaseInsensitive)
                            || m_lastOutput.contains("STLINK V", Qt::CaseInsensitive);
        bool targetNotConnected = m_lastOutput.contains("unable to connect to the target", Qt::CaseInsensitive)
                               || m_lastOutput.contains("init mode failed", Qt::CaseInsensitive);
        
        if (normalOk) {
            if (m_curOp == "flash") {
                log("固件烧录成功 ✓\n");
                QMessageBox::information(this, "完成", "固件烧录成功！");
            } else {
                log("目标芯片已连接 ✓\n");
                QMessageBox::information(this, "完成", "目标芯片已连接！");
            }
        } else if (adapterDetected && targetNotConnected) {
            log("已识别到 ST-Link 烧录器，但目标芯片未能连接。\n");
            QMessageBox::warning(this, "连接异常",
                "已识别到 ST-Link 烧录器（USB 正常），但无法连接目标芯片。\n\n"
                "请检查：\n"
                "1. SWD 接线：SWDIO / SWCLK / GND 是否接对（必要时接 3V3）\n"
                "2. 目标板是否已供电\n"
                "3. 芯片是否被读保护锁死（烧录时如失败，需先解锁芯片）");
        } else {
            log("操作失败 ✗\n");
            QMessageBox::critical(this, "错误", "操作失败，请检查日志信息！");
        }
        
        m_checkBtn->setEnabled(true);
        m_flashBtn->setEnabled(true);
    }
    
private:
    // 当前选中的主控芯片档案（索引越界时回退到第一项，即 STM32F103）
    const ChipProfile &currentChip() const
    {
        int idx = m_chipCombo ? m_chipCombo->currentIndex() : 0;
        const QList<ChipProfile> &list = chipProfiles();
        if (idx < 0 || idx >= list.size()) idx = 0;
        return list.at(idx);
    }

    QString getTargetConfig() const
    {
        // 按界面选择的主控芯片返回对应 target 配置
        return currentChip().targetCfg;
    }
    
    void runOpenOCD(const QString &configDir, const QStringList &args)
    {
        m_checkBtn->setEnabled(false);
        m_flashBtn->setEnabled(false);
        
        m_progressBar->setVisible(true);
        m_progressBar->setRange(0, 0);
        
        QString openocdPath = findOpenOCD(configDir);
        if (openocdPath.isEmpty()) {
            QMessageBox::critical(this, "错误", "未找到OpenOCD程序！\n请确保 test 目录下存在 openocd.exe（或 test/tcl/openocd.exe）。");
            processFinished(-1, QProcess::CrashExit);
            return;
        }
        
        // 构造完整参数：搜索路径(配置目录 + tcl目录) + 用户操作参数
        QStringList fullArgs;
        fullArgs << "-s" << configDir;
        QString tclDir = configDir + "/tcl";
        if (QDir(tclDir).exists())
            fullArgs << "-s" << tclDir;
        fullArgs << args;
        
        // 工作目录设为 test 目录，确保 openocd 能加载同目录下的 DLL
        m_process->setWorkingDirectory(configDir);
        m_lastOutput.clear();
        
        m_process->start(openocdPath, fullArgs);
    }
    
private:
    QLineEdit *m_firmwarePath;
    QComboBox *m_builtinCombo;
    QComboBox *m_chipCombo;      // 主控芯片型号下拉
    QPushButton *m_checkBtn;
    QPushButton *m_flashBtn;
    QProgressBar *m_progressBar;
    QTextEdit *m_logOutput;
    QProcess *m_process;
    QString m_lastOutput;
    QString m_curOp;   // 当前操作类型："check" 检测连接 / "flash" 烧录固件
    QLabel *m_tipLabel;
    QNetworkAccessManager *m_netMgr;
    MarqueeLabel *m_tipMarquee;
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    
    // 窗口 / 任务栏图标（内嵌资源）
    app.setWindowIcon(QIcon(":/app.ico"));
    
    STLinkFlasher window;
    window.show();
    
    return app.exec();
}

#include "main.moc"
