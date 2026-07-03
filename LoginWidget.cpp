#include "LoginWidget.h"
#include <QJsonObject>
#include <QJsonDocument>
#include <QDebug>

LoginWidget::LoginWidget(QWidget *parent)
    : QWidget(parent)
    , networkManager(nullptr)
    , isLoginMode(true)
{
    setupUI();
}

void LoginWidget::setNetworkManager(QNetworkAccessManager *manager, const QString &baseUrl)
{
    this->networkManager = manager;
    this->baseUrl = baseUrl;

    if (networkManager) {
        statusLabel->setText("已连接到服务器");
        actionButton->setEnabled(true);
        qDebug() << "NetworkManager set in LoginWidget, baseUrl:" << baseUrl;
    } else {
        statusLabel->setText("服务器连接失败");
        actionButton->setEnabled(false);
    }
}

void LoginWidget::setupUI()
{
    // 设置白色背景
    this->setAutoFillBackground(true);
    QPalette palette = this->palette();
    palette.setColor(QPalette::Window, Qt::white);
    this->setPalette(palette);

    // 主布局
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(20);
    mainLayout->setContentsMargins(50, 40, 50, 40);

    // 返回按钮
    QHBoxLayout *topLayout = new QHBoxLayout();
    returnButton = new QPushButton("← 返回", this);
    returnButton->setStyleSheet(
        "QPushButton {"
        "    background-color: transparent;"
        "    border: none;"
        "    color: black;"
        "    font-weight: bold;"
        "    font-family: 'Microsoft YaHei';"
        "    font-size: 12px;"
        "    padding: 5px;"
        "}"
        "QPushButton:hover {"
        "    color: #4A90E2;"
        "}"
        );
    topLayout->addWidget(returnButton);
    topLayout->addStretch();
    mainLayout->addLayout(topLayout);

    // 标题
    QLabel *titleLabel = new QLabel("用户登录/注册", this);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    titleLabel->setAlignment(Qt::AlignCenter);
    titleLabel->setStyleSheet("color: black;");
    mainLayout->addWidget(titleLabel);

    mainLayout->addSpacing(20);

    // 模式选择
    QHBoxLayout *modeLayout = new QHBoxLayout();
    loginRadio = new QRadioButton("登录", this);
    registerRadio = new QRadioButton("注册", this);

    QString radioStyle =
        "QRadioButton {"
        "    color: black;"
        "    font-family: 'Microsoft YaHei';"
        "    font-size: 13px;"
        "    font-weight: bold;"
        "}"
        "QRadioButton::indicator {"
        "    width: 13px;"
        "    height: 13px;"
        "}"
        "QRadioButton::indicator:checked {"
        "    background-color: #4A90E2;"
        "    border: 2px solid #4A90E2;"
        "    border-radius: 7px;"
        "}";

    loginRadio->setStyleSheet(radioStyle);
    registerRadio->setStyleSheet(radioStyle);
    loginRadio->setChecked(true);

    modeGroup = new QButtonGroup(this);
    modeGroup->addButton(loginRadio, 0);
    modeGroup->addButton(registerRadio, 1);

    modeLayout->addStretch();
    modeLayout->addWidget(loginRadio);
    modeLayout->addSpacing(20);
    modeLayout->addWidget(registerRadio);
    modeLayout->addStretch();
    mainLayout->addLayout(modeLayout);

    mainLayout->addSpacing(20);

    // 用户名输入
    QHBoxLayout *usernameLayout = new QHBoxLayout();
    QLabel *usernameLabel = new QLabel("用户名:", this);
    usernameLabel->setStyleSheet("color: black; font-weight: bold;");
    usernameLabel->setFixedWidth(80);

    usernameEdit = new QLineEdit(this);
    usernameEdit->setPlaceholderText("请输入用户名（注册时使用）");
    usernameEdit->setStyleSheet(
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

    usernameLayout->addWidget(usernameLabel);
    usernameLayout->addWidget(usernameEdit);
    mainLayout->addLayout(usernameLayout);

    // 账号输入
    QHBoxLayout *accountLayout = new QHBoxLayout();
    QLabel *accountLabel = new QLabel("账号:", this);
    accountLabel->setStyleSheet("color: black; font-weight: bold;");
    accountLabel->setFixedWidth(80);

    accountEdit = new QLineEdit(this);
    accountEdit->setPlaceholderText("请输入账号");
    accountEdit->setStyleSheet(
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

    accountLayout->addWidget(accountLabel);
    accountLayout->addWidget(accountEdit);
    mainLayout->addLayout(accountLayout);

    // 密码输入
    QHBoxLayout *passwordLayout = new QHBoxLayout();
    QLabel *passwordLabel = new QLabel("密码:", this);
    passwordLabel->setStyleSheet("color: black; font-weight: bold;");
    passwordLabel->setFixedWidth(80);

    passwordEdit = new QLineEdit(this);
    passwordEdit->setPlaceholderText("请输入密码");
    passwordEdit->setEchoMode(QLineEdit::Password);
    passwordEdit->setStyleSheet(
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

    passwordLayout->addWidget(passwordLabel);
    passwordLayout->addWidget(passwordEdit);
    mainLayout->addLayout(passwordLayout);

    // 确认密码输入
    QHBoxLayout *confirmLayout = new QHBoxLayout();
    QLabel *confirmLabel = new QLabel("确认密码:", this);
    confirmLabel->setStyleSheet("color: black; font-weight: bold;");
    confirmLabel->setFixedWidth(80);

    confirmPasswordEdit = new QLineEdit(this);
    confirmPasswordEdit->setPlaceholderText("请再次输入密码");
    confirmPasswordEdit->setEchoMode(QLineEdit::Password);
    confirmPasswordEdit->setStyleSheet(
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

    confirmLayout->addWidget(confirmLabel);
    confirmLayout->addWidget(confirmPasswordEdit);
    mainLayout->addLayout(confirmLayout);

    mainLayout->addSpacing(20);

    // 操作按钮
    actionButton = new QPushButton("登录", this);
    actionButton->setStyleSheet(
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
    actionButton->setMinimumHeight(45);
    mainLayout->addWidget(actionButton);

    // 状态标签
    statusLabel = new QLabel("", this);
    statusLabel->setAlignment(Qt::AlignCenter);
    statusLabel->setStyleSheet("color: black;");
    mainLayout->addWidget(statusLabel);

    mainLayout->addStretch();

    updateMode();

    // 连接信号槽
    connect(loginRadio, &QRadioButton::toggled, this, [this](bool checked) {
        if (checked) {
            isLoginMode = true;
            updateMode();
        }
    });

    connect(registerRadio, &QRadioButton::toggled, this, [this](bool checked) {
        if (checked) {
            isLoginMode = false;
            updateMode();
        }
    });

    connect(actionButton, &QPushButton::clicked, this, [this]() {
        if (isLoginMode) {
            onLoginClicked();
        } else {
            onRegisterClicked();
        }
    });

    connect(returnButton, &QPushButton::clicked, this, &LoginWidget::onReturnClicked);
}

void LoginWidget::updateMode()
{
    if (isLoginMode) {
        actionButton->setText("登录");
        usernameEdit->hide();
        confirmPasswordEdit->hide();
    } else {
        actionButton->setText("注册");
        usernameEdit->show();
        confirmPasswordEdit->show();
    }
}

void LoginWidget::onLoginClicked()
{
    QString account = accountEdit->text().trimmed();
    QString password = passwordEdit->text().trimmed();

    if (account.isEmpty()) {
        QMessageBox::warning(this, "输入错误", "请输入账号");
        accountEdit->setFocus();
        return;
    }

    if (password.isEmpty()) {
        QMessageBox::warning(this, "输入错误", "请输入密码");
        passwordEdit->setFocus();
        return;
    }

    if (!networkManager) {
        QMessageBox::warning(this, "连接错误", "与服务器的连接已断开，请重新连接");
        emit returnToConnection();
        return;
    }

    QJsonObject data;
    data["account"] = account;
    data["password"] = password;

    qDebug() << "Sending login request for account:" << account;
    sendRequest("/api/login", data);
    statusLabel->setText("正在登录...");
    actionButton->setEnabled(false);
}

void LoginWidget::onRegisterClicked()
{
    QString username = usernameEdit->text().trimmed();
    QString account = accountEdit->text().trimmed();
    QString password = passwordEdit->text().trimmed();
    QString confirmPassword = confirmPasswordEdit->text().trimmed();

    if (username.isEmpty()) {
        QMessageBox::warning(this, "输入错误", "请输入用户名");
        usernameEdit->setFocus();
        return;
    }

    if (account.isEmpty()) {
        QMessageBox::warning(this, "输入错误", "请输入账号");
        accountEdit->setFocus();
        return;
    }

    if (password.isEmpty()) {
        QMessageBox::warning(this, "输入错误", "请输入密码");
        passwordEdit->setFocus();
        return;
    }

    if (password != confirmPassword) {
        QMessageBox::warning(this, "输入错误", "两次输入的密码不一致");
        confirmPasswordEdit->setFocus();
        return;
    }

    if (!networkManager) {
        QMessageBox::warning(this, "连接错误", "与服务器的连接已断开，请重新连接");
        emit returnToConnection();
        return;
    }

    QJsonObject data;
    data["username"] = username;
    data["account"] = account;
    data["password"] = password;

    qDebug() << "Sending register request for account:" << account;
    sendRequest("/api/register", data);
    statusLabel->setText("正在注册...");
    actionButton->setEnabled(false);
}

void LoginWidget::onReturnClicked()
{
    qDebug() << "LoginWidget: Return button clicked";

    accountEdit->clear();
    passwordEdit->clear();
    usernameEdit->clear();
    confirmPasswordEdit->clear();
    statusLabel->setText("");
    actionButton->setEnabled(true);

    emit returnToConnection();
}

void LoginWidget::sendRequest(const QString &endpoint, const QJsonObject &data)
{
    if (!networkManager) {
        QMessageBox::warning(this, "错误", "未连接到服务器");
        actionButton->setEnabled(true);
        return;
    }

    QUrl url(baseUrl + endpoint);
    qDebug() << "LoginWidget: Sending request to URL:" << url.toString();
    qDebug() << "LoginWidget: Request data:" << QJsonDocument(data).toJson();

    QNetworkRequest request(url);

    // 设置必要的请求头
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setHeader(QNetworkRequest::UserAgentHeader, "NetSharingClient/1.0");

    // 添加 keep-alive 头，告诉服务器保持连接
    request.setRawHeader("Connection", "keep-alive");
    request.setRawHeader("Keep-Alive", "timeout=60, max=1000");

    // 添加接受类型
    request.setRawHeader("Accept", "application/json");

    // 设置超时（15秒）
    request.setTransferTimeout(15000);

    QJsonDocument doc(data);
    QByteArray jsonData = doc.toJson();

    qDebug() << "LoginWidget: Request headers:" << request.rawHeaderList();
    qDebug() << "LoginWidget: Sending POST request with data size:" << jsonData.size();

    QNetworkReply *reply = networkManager->post(request, jsonData);
    reply->setParent(this);

    // 连接信号
    connect(reply, &QNetworkReply::errorOccurred, this, [this, reply](QNetworkReply::NetworkError error) {
        qDebug() << "LoginWidget: Network error occurred:" << error;
        qDebug() << "LoginWidget: Error string:" << reply->errorString();
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        onNetworkReply(reply);
    });

    connect(reply, &QNetworkReply::uploadProgress, this, [](qint64 bytesSent, qint64 bytesTotal) {
        if (bytesTotal > 0) {
            qDebug() << "LoginWidget: Upload progress:" << bytesSent << "/" << bytesTotal;
        }
    });
}

void LoginWidget::onNetworkReply(QNetworkReply *reply)
{
    actionButton->setEnabled(true);

    qDebug() << "================= LoginWidget: onNetworkReply =================";
    qDebug() << "LoginWidget: Reply URL:" << reply->url().toString();
    qDebug() << "LoginWidget: Reply error:" << reply->error();
    qDebug() << "LoginWidget: Reply parent:" << reply->parent();
    qDebug() << "LoginWidget: networkManager still valid?" << (networkManager != nullptr);

    // 检查网络错误
    if (reply->error() != QNetworkReply::NoError) {
        QString errorMsg = reply->errorString();
        int httpCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

        qDebug() << "LoginWidget: Network error:" << errorMsg;
        qDebug() << "LoginWidget: HTTP status code:" << httpCode;

        // 读取错误响应（如果有）
        if (reply->isReadable()) {
            QByteArray errorData = reply->readAll();
            if (!errorData.isEmpty()) {
                qDebug() << "LoginWidget: Error response data:" << QString(errorData);
            }
        }

        QString displayError;
        if (reply->error() == QNetworkReply::OperationCanceledError) {
            displayError = "请求被取消，请检查网络连接";
            qDebug() << "LoginWidget: Operation was canceled - likely due to network manager being destroyed";

            // 尝试重新连接
            QMessageBox::warning(this, "连接错误",
                                 "连接被中断，请返回连接界面重新连接。\n"
                                 "可能是网络不稳定或服务器端关闭了连接。");

            // 返回连接界面
            emit returnToConnection();
        } else if (httpCode > 0) {
            displayError = QString("HTTP错误 %1: ").arg(httpCode) + errorMsg;
            QMessageBox::warning(this, "HTTP错误", displayError);
        } else {
            displayError = "网络错误: " + errorMsg;
            QMessageBox::warning(this, "网络错误", displayError);
        }

        statusLabel->setText(displayError);

        reply->deleteLater();
        return;
    }

    // 检查HTTP状态码
    int httpCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    qDebug() << "LoginWidget: HTTP status code:" << httpCode;

    // 读取响应数据
    QByteArray responseData = reply->readAll();
    qDebug() << "LoginWidget: Response data size:" << responseData.size();

    if (responseData.isEmpty()) {
        qDebug() << "LoginWidget: Empty response";
        statusLabel->setText("服务器返回空响应");
        QMessageBox::warning(this, "错误", "服务器返回空响应");
        reply->deleteLater();
        return;
    }

    // 打印原始响应（调试用）
    QString responseString = QString(responseData);
    qDebug() << "LoginWidget: Raw response:" << responseString.left(500);

    // 解析JSON
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(responseData, &error);

    if (error.error != QJsonParseError::NoError) {
        qDebug() << "LoginWidget: JSON parse error:" << error.errorString();
        qDebug() << "LoginWidget: Error at position:" << error.offset;

        statusLabel->setText("服务器响应格式错误");
        QMessageBox::warning(this, "错误", "服务器响应格式错误: " + error.errorString());

        reply->deleteLater();
        return;
    }

    if (!doc.isObject()) {
        qDebug() << "LoginWidget: Response is not a JSON object";
        statusLabel->setText("服务器响应格式错误");
        QMessageBox::warning(this, "错误", "服务器响应不是有效的JSON对象");
        reply->deleteLater();
        return;
    }

    QJsonObject response = doc.object();
    qDebug() << "LoginWidget: Response object keys:" << response.keys();

    // 检查响应格式（兼容两种格式）
    int code = -1;
    QString message;
    QJsonObject data;

    if (response.contains("code")) {
        // 新格式：{"code":200, "message":"...", "data":{...}}
        code = response["code"].toInt();
        message = response["message"].toString();
        data = response["data"].toObject();
    } else if (response.contains("type") && response["type"].toInt() == 100) {
        // 旧格式：{"type":100, "data":{"code":200, "message":"...", "data":{...}}}
        if (response.contains("data") && response["data"].isObject()) {
            QJsonObject innerData = response["data"].toObject();
            code = innerData["code"].toInt();
            message = innerData["message"].toString();
            data = innerData["data"].toObject();
        }
    }

    qDebug() << "LoginWidget: Parsed code:" << code << ", message:" << message;

    if (code == 200) {
        if (isLoginMode) {
            // 登录成功
            QString username = data["username"].toString();
            QString account = data["account"].toString();
            QString token = data["token"].toString();

            if (token.isEmpty()) {
                // 如果没有token，使用账号作为token（简化版）
                token = account;
            }

            qDebug() << "LoginWidget: Login successful!";
            qDebug() << "LoginWidget: username:" << username;
            qDebug() << "LoginWidget: account:" << account;
            qDebug() << "LoginWidget: token:" << token;

            statusLabel->setText("登录成功！");

            // 发射登录成功信号
            emit loginSuccessful(username, account, token);
            qDebug() << "LoginWidget: Emitted loginSuccessful signal";
        } else {
            // 注册成功
            QString username = data["username"].toString();
            QString account = data["account"].toString();

            qDebug() << "LoginWidget: Register successful - username:" << username << ", account:" << account;

            statusLabel->setText("注册成功！");

            // 切换到登录模式
            isLoginMode = true;
            loginRadio->setChecked(true);
            updateMode();

            passwordEdit->clear();
            confirmPasswordEdit->clear();

            emit registerSuccessful(username, account);

            QMessageBox::information(this, "注册成功", "注册成功，请登录");
        }
    } else {
        QString errorMsg = message.isEmpty() ? "未知错误" : message;
        statusLabel->setText(errorMsg);
        QMessageBox::warning(this, "操作失败", errorMsg);
    }

    reply->deleteLater();
    qDebug() << "================= LoginWidget: onNetworkReply END =================";
}

void LoginWidget::resetState()
{
    accountEdit->clear();
    passwordEdit->clear();
    usernameEdit->clear();
    confirmPasswordEdit->clear();

    isLoginMode = true;
    loginRadio->setChecked(true);
    updateMode();

    statusLabel->setText("");
    actionButton->setEnabled(true);
}
