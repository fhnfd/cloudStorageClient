#include "ConnectionWidget.h"
#include <QDebug>

ConnectionWidget::ConnectionWidget(QWidget *parent)
    : QWidget(parent)
    , timeoutTimer(nullptr)
    , isConnecting(false)
{
    setupUI();

    // 创建超时定时器
    timeoutTimer = new QTimer(this);
    timeoutTimer->setSingleShot(true);
    connect(timeoutTimer, &QTimer::timeout, this, &ConnectionWidget::onTimeout);
}

void ConnectionWidget::resetState()
{
    setConnectingState(false);
    statusLabel->setText("");

    if (timeoutTimer && timeoutTimer->isActive()) {
        timeoutTimer->stop();
    }

    isConnecting = false;
}

void ConnectionWidget::setupUI()
{
    // 设置白色背景
    this->setAutoFillBackground(true);
    QPalette palette = this->palette();
    palette.setColor(QPalette::Window, Qt::white);
    this->setPalette(palette);

    // 主布局
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(20);
    mainLayout->setContentsMargins(50, 50, 50, 50);

    // 标题
    QLabel *titleLabel = new QLabel("连接服务器", this);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    titleLabel->setAlignment(Qt::AlignCenter);
    titleLabel->setStyleSheet("color: black;");
    mainLayout->addWidget(titleLabel);

    mainLayout->addSpacing(30);

    // IP地址输入
    QHBoxLayout *ipLayout = new QHBoxLayout();
    QLabel *ipLabel = new QLabel("服务器IP:", this);
    ipLabel->setStyleSheet("color: black; font-weight: bold;");
    ipLabel->setFixedWidth(80);

    ipEdit = new QLineEdit(this);
    ipEdit->setPlaceholderText("请输入服务器IP地址");
    ipEdit->setStyleSheet(
        "QLineEdit {"
        "    border: 2px solid #CCCCCC;"
        "    border-radius: 5px;"
        "    padding: 10px;"
        "    background-color: white;"
        "    color: black;"
        "    font-family: 'Microsoft YaHei';"
        "    font-size: 12px;"
        "}"
        "QLineEdit:focus {"
        "    border-color: #4A90E2;"
        "}"
        );
    ipEdit->setText("127.0.0.1");

    ipLayout->addWidget(ipLabel);
    ipLayout->addWidget(ipEdit);
    mainLayout->addLayout(ipLayout);

    // 端口输入
    QHBoxLayout *portLayout = new QHBoxLayout();
    QLabel *portLabel = new QLabel("端口号:", this);
    portLabel->setStyleSheet("color: black; font-weight: bold;");
    portLabel->setFixedWidth(80);

    portEdit = new QLineEdit(this);
    portEdit->setPlaceholderText("请输入端口号");
    portEdit->setStyleSheet(
        "QLineEdit {"
        "    border: 2px solid #CCCCCC;"
        "    border-radius: 5px;"
        "    padding: 10px;"
        "    background-color: white;"
        "    color: black;"
        "    font-family: 'Microsoft YaHei';"
        "    font-size: 12px;"
        "}"
        "QLineEdit:focus {"
        "    border-color: #4A90E2;"
        "}"
        );
    portEdit->setText("8080");  // HTTP默认端口
    portEdit->setValidator(new QIntValidator(1, 65535, this));

    portLayout->addWidget(portLabel);
    portLayout->addWidget(portEdit);
    mainLayout->addLayout(portLayout);

    mainLayout->addSpacing(20);

    // 连接按钮
    connectButton = new QPushButton("连接", this);
    connectButton->setStyleSheet(
        "QPushButton {"
        "    background-color: #F0F0F0;"
        "    border: 2px solid #CCCCCC;"
        "    border-radius: 5px;"
        "    padding: 12px 0;"
        "    color: black;"
        "    font-weight: bold;"
        "    font-family: 'Microsoft YaHei';"
        "    font-size: 14px;"
        "}"
        "QPushButton:hover {"
        "    background-color: #E0E0E0;"
        "    border-color: #999999;"
        "}"
        "QPushButton:pressed {"
        "    background-color: #D0D0D0;"
        "}"
        "QPushButton:disabled {"
        "    background-color: #F5F5F5;"
        "    color: #999999;"
        "}"
        );
    connectButton->setMinimumHeight(45);
    mainLayout->addWidget(connectButton);

    // 状态标签
    statusLabel = new QLabel("", this);
    statusLabel->setAlignment(Qt::AlignCenter);
    statusLabel->setStyleSheet("color: black;");
    mainLayout->addWidget(statusLabel);

    mainLayout->addStretch();

    // 连接信号槽
    connect(connectButton, &QPushButton::clicked, this, &ConnectionWidget::onConnectClicked);
}

void ConnectionWidget::onConnectClicked()
{
    resetState();

    QString ip = ipEdit->text().trimmed();
    QString portStr = portEdit->text().trimmed();

    if (ip.isEmpty()) {
        QMessageBox::warning(this, "输入错误", "请输入服务器IP地址");
        ipEdit->setFocus();
        return;
    }

    if (portStr.isEmpty()) {
        QMessageBox::warning(this, "输入错误", "请输入端口号");
        portEdit->setFocus();
        return;
    }

    bool ok;
    quint16 port = portStr.toUShort(&ok);
    if (!ok || port == 0) {
        QMessageBox::warning(this, "输入错误", "请输入有效的端口号(1-65535)");
        portEdit->setFocus();
        return;
    }

    setConnectingState(true);
    isConnecting = true;
    statusLabel->setText("正在连接服务器...");

    // HTTP连接不需要超时定时器，但保留用于UI反馈
    timeoutTimer->start(5000);

    qDebug() << "ConnectionWidget: Requesting connection to" << ip << ":" << port;
    emit connectRequested(ip, port);
}

void ConnectionWidget::onTimeout()
{
    if (isConnecting) {
        isConnecting = false;
        setConnectingState(false);
        statusLabel->setText("连接超时");
        QMessageBox::warning(this, "连接超时",
                             "连接服务器超时，请检查网络或服务器状态");
        emit connectionTimeout();
    }
}

void ConnectionWidget::setConnectingState(bool connecting)
{
    connectButton->setEnabled(!connecting);
    ipEdit->setEnabled(!connecting);
    portEdit->setEnabled(!connecting);

    if (connecting) {
        connectButton->setText("连接中...");
    } else {
        connectButton->setText("连接");
    }
}
