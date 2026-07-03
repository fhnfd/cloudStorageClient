#include "FileListWidget.h"
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QFile>
#include <QDateTime>
#include <QTimer>
#include <QTextEdit>
#include <QScrollArea>
#include <QImage>
#include <QPixmap>
#include <QCloseEvent>
#include <QApplication>

FileListWidget::FileListWidget(QWidget *parent)
    : QWidget(parent)
    , networkManager(nullptr)
    , baseUrl("")
    , authToken("")
    , username("")
    , account("")
    , userInfoLabel(nullptr)
    , fileListWidget(nullptr)
    , refreshButton(nullptr)
    , uploadButton(nullptr)
    , logoutButton(nullptr)
    , contextMenu(nullptr)
    , openAction(nullptr)
    , downloadAction(nullptr)
    , renameAction(nullptr)
    , deleteAction(nullptr)
    , selectedRow(-1)
    , m_heartbeatTimer(nullptr)
    , m_serverAlive(true)
    , m_isDownloading(false)
    , m_downloadFilename("")
    , m_downloadSavePath("")
    , m_downloadTotalSize(0)
    , m_downloadReceived(0)
    , m_downloadFile(nullptr)
    , m_isUploading(false)
    , m_uploadFilename("")
    , m_uploadFilePath("")
    , m_uploadTotalSize(0)
    , m_uploadSent(0)
    , m_uploadFile(nullptr)
    , m_mediaPlayer(nullptr)
    , m_videoWidget(nullptr)
    , m_audioOutput(nullptr)
    , m_videoDialog(nullptr)
    , m_videoSlider(nullptr)
    , m_timeLabel(nullptr)
    , m_playPauseBtn(nullptr)
    , m_isSliderPressed(false)
    , m_currentDuration(0)
    , pauseUploadBtn(nullptr)
    , resumeUploadBtn(nullptr)
    , pauseDownloadBtn(nullptr)
    , resumeDownloadBtn(nullptr)
    , uploadProgressBar(nullptr)
    , downloadProgressBar(nullptr)
    , m_autoResumeDone(false)
    , m_recycleBinButtonContainer(nullptr)
    , restoreFromRecycleAction(nullptr)
    , permanentDeleteFromRecycleAction(nullptr)
    , recycleBinButton(nullptr)
    , emptyRecycleBinButton(nullptr)
    , restoreFileButton(nullptr)
    , restoreAllButton(nullptr)
    , permanentDeleteButton(nullptr)
    , recycleBinInfoLabel(nullptr)
    , m_isRecycleBinMode(false)
    , m_shareDownloadProgressBar(nullptr)
    , m_pauseShareDownloadBtn(nullptr)
    , m_resumeShareDownloadBtn(nullptr)
{
    setupUI();

    m_heartbeatTimer = new QTimer(this);
    m_heartbeatTimer->setInterval(5000); // 5秒一次
    connect(m_heartbeatTimer, &QTimer::timeout, this, &FileListWidget::checkServerAlive);

    // 加载保存的分享下载会话
    loadShareDownloadSessions();


}

FileListWidget::~FileListWidget()
{
    qDebug() << "FileListWidget: Destructor called";

    // 停止视频播放（确保在析构前清理）
    stopVideoPlayback();


    // 保存所有活跃的分享下载会话
    for (auto it = m_shareDownloadSessions.begin(); it != m_shareDownloadSessions.end(); ++it) {
        const ShareDownloadSession &session = it.value();
        if (session.receivedSize < session.totalSize && session.receivedSize > 0) {
            saveShareDownloadSession(it.key(), session.savePath,
                                     session.receivedSize, session.totalSize);
        }
        if (session.file) {
            if (session.file->isOpen()) {
                session.file->flush();
                session.file->close();
            }
            delete session.file;
        }
    }
    m_shareDownloadSessions.clear();

    if (m_heartbeatTimer) {
        m_heartbeatTimer->stop();
        delete m_heartbeatTimer;
        m_heartbeatTimer = nullptr;
    }

    // 清理下载和上传
    cleanupDownload();
    cleanupUpload();
}

void FileListWidget::setNetworkManager(QNetworkAccessManager *manager, const QString &baseUrl, const QString &token)
{
    qDebug() << "FileListWidget: setNetworkManager called";
    qDebug() << "FileListWidget: manager =" << manager;
    qDebug() << "FileListWidget: baseUrl =" << baseUrl;
    qDebug() << "FileListWidget: token =" << token;

    if (!manager) {
        qDebug() << "FileListWidget: ERROR - manager is null!";
        return;
    }

    this->networkManager = manager;
    this->baseUrl = baseUrl;
    this->authToken = token;

    qDebug() << "FileListWidget: NetworkManager set successfully";


    // 重置回收站模式状态（重新登录时）
    resetState();

    // 重置状态
    m_serverAlive = true;
    m_autoResumeDone = false;

    // 先停止可能正在运行的定时器
    if (m_heartbeatTimer->isActive()) {
        m_heartbeatTimer->stop();
    }

    //  加载保存的下载会话（从本地配置文件中读取）
    loadDownloadSessions();
    qDebug() << "[AutoResume] Loaded" << m_savedDownloadPaths.size() << "saved sessions";

    // 立即刷新文件列表
    refreshFileList();

    // 启动心跳检测
    m_heartbeatTimer->start();
    qDebug() << "Heartbeat timer started";

    QTimer::singleShot(3000, this, &FileListWidget::checkAndResumeDownloads);
}

//  重试函数
void FileListWidget::retryAutoResume(int retryCount)
{
    qDebug() << "[AutoResume] Retry attempt" << retryCount << ", file list count:" << fileListWidget->count();

    if (fileListWidget->count() == 0 && retryCount < 5) {
        // 文件列表还没加载完成，1秒后重试
        QTimer::singleShot(1000, this, [this, retryCount]() {
            retryAutoResume(retryCount + 1);
        });
        return;
    }

    if (!m_autoResumeDone) {
        m_autoResumeDone = true;
        qDebug() << "[AutoResume] Starting auto-resume, file list count:" << fileListWidget->count();
        autoResumePendingDownloads();
    }
}

void FileListWidget::setUserInfo(const QString &username, const QString &account)
{
    this->username = username;
    this->account = account;
    userInfoLabel->setText(QString("欢迎，%1 (%2)").arg(username).arg(account));
}

void FileListWidget::setupUI()
{
    // 设置白色背景
    this->setAutoFillBackground(true);
    QPalette palette = this->palette();
    palette.setColor(QPalette::Window, Qt::white);
    this->setPalette(palette);

    // 主布局
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(15);
    mainLayout->setContentsMargins(30, 30, 30, 30);

    // 顶部用户信息区域
    userInfoLabel = new QLabel(this);
    QFont infoFont = userInfoLabel->font();
    infoFont.setPointSize(12);
    infoFont.setBold(true);
    userInfoLabel->setFont(infoFont);
    userInfoLabel->setAlignment(Qt::AlignCenter);
    userInfoLabel->setStyleSheet("color: black;");
    mainLayout->addWidget(userInfoLabel);

    // 文件列表区域
    fileListWidget = new QListWidget(this);

    QString listStyle =
        "QListWidget {"
        "    border: 2px solid #CCCCCC;"
        "    border-radius: 8px;"
        "    background-color: white;"
        "    padding: 5px;"
        "    outline: none;"
        "}"
        "QListWidget::item {"
        "    background-color: transparent;"
        "    border: none;"
        "    padding: 0px;"
        "    margin: 2px;"
        "}"
        "QListWidget::item:selected {"
        "    background-color: transparent;"
        "}"
        "QListWidget::item:focus {"
        "    outline: none;"
        "}";

    fileListWidget->setStyleSheet(listStyle);
    fileListWidget->setSpacing(2);
    mainLayout->addWidget(fileListWidget, 1);

    // ============ 进度条区域 ============
    QWidget *progressWidget = new QWidget(this);
    QVBoxLayout *progressLayout = new QVBoxLayout(progressWidget);
    progressLayout->setContentsMargins(0, 5, 0, 5);
    progressLayout->setSpacing(5);

    // 上传进度条区域
    QHBoxLayout *uploadProgressLayout = new QHBoxLayout();
    uploadProgressLayout->setSpacing(10);

    QLabel *uploadLabel = new QLabel("上传进度:", this);
    uploadLabel->setFixedWidth(70);
    uploadLabel->setStyleSheet("color: black; font-weight: bold;");

    uploadProgressBar = new QProgressBar(this);
    uploadProgressBar->setRange(0, 100);
    uploadProgressBar->setValue(0);
    // 将上传进度条颜色改为蓝色，与下载进度条一致
    uploadProgressBar->setStyleSheet(
        "QProgressBar {"
        "    border: 1px solid #CCCCCC;"
        "    border-radius: 3px;"
        "    text-align: center;"
        "    background-color: #F0F0F0;"
        "}"
        "QProgressBar::chunk {"
        "    background-color: #2196F3;"  // 改为蓝色 (#2196F3)
        "    border-radius: 3px;"
        "}"
        );

    pauseUploadBtn = new QPushButton("暂停上传", this);
    pauseUploadBtn->setFixedWidth(80);
    pauseUploadBtn->setStyleSheet(
        "QPushButton {"
        "    background-color: #FFC107;"
        "    border: 1px solid #FFA000;"
        "    border-radius: 3px;"
        "    padding: 5px;"
        "    color: black;"
        "    font-weight: bold;"
        "}"
        "QPushButton:hover {"
        "    background-color: #FFB300;"
        "}"
        "QPushButton:pressed {"
        "    background-color: #FFA000;"
        "}"
        );

    resumeUploadBtn = new QPushButton("恢复上传", this);
    resumeUploadBtn->setFixedWidth(80);
    resumeUploadBtn->setStyleSheet(
        "QPushButton {"
        "    background-color: #2196F3;"
        "    border: 1px solid #1976D2;"
        "    border-radius: 3px;"
        "    padding: 5px;"
        "    color: white;"
        "    font-weight: bold;"
        "}"
        "QPushButton:hover {"
        "    background-color: #1E88E5;"
        "}"
        "QPushButton:pressed {"
        "    background-color: #1976D2;"
        "}"
        );

    uploadProgressBar->hide();
    pauseUploadBtn->hide();
    resumeUploadBtn->hide();

    uploadProgressLayout->addWidget(uploadLabel);
    uploadProgressLayout->addWidget(uploadProgressBar, 1);
    uploadProgressLayout->addWidget(pauseUploadBtn);
    uploadProgressLayout->addWidget(resumeUploadBtn);

    // 下载进度条区域
    QHBoxLayout *downloadProgressLayout = new QHBoxLayout();
    downloadProgressLayout->setSpacing(10);

    QLabel *downloadLabel = new QLabel("下载进度:", this);
    downloadLabel->setFixedWidth(70);
    downloadLabel->setStyleSheet("color: black; font-weight: bold;");

    downloadProgressBar = new QProgressBar(this);
    downloadProgressBar->setRange(0, 100);
    downloadProgressBar->setValue(0);
    downloadProgressBar->setStyleSheet(
        "QProgressBar {"
        "    border: 1px solid #CCCCCC;"
        "    border-radius: 3px;"
        "    text-align: center;"
        "    background-color: #F0F0F0;"
        "}"
        "QProgressBar::chunk {"
        "    background-color: #2196F3;"
        "    border-radius: 3px;"
        "}"
        );

    pauseDownloadBtn = new QPushButton("暂停下载", this);
    pauseDownloadBtn->setFixedWidth(80);
    pauseDownloadBtn->setStyleSheet(
        "QPushButton {"
        "    background-color: #FFC107;"
        "    border: 1px solid #FFA000;"
        "    border-radius: 3px;"
        "    padding: 5px;"
        "    color: black;"
        "    font-weight: bold;"
        "}"
        "QPushButton:hover {"
        "    background-color: #FFB300;"
        "}"
        "QPushButton:pressed {"
        "    background-color: #FFA000;"
        "}"
        );

    resumeDownloadBtn = new QPushButton("恢复下载", this);
    resumeDownloadBtn->setFixedWidth(80);
    resumeDownloadBtn->setStyleSheet(
        "QPushButton {"
        "    background-color: #2196F3;"
        "    border: 1px solid #1976D2;"
        "    border-radius: 3px;"
        "    padding: 5px;"
        "    color: white;"
        "    font-weight: bold;"
        "}"
        "QPushButton:hover {"
        "    background-color: #1E88E5;"
        "}"
        "QPushButton:pressed {"
        "    background-color: #1976D2;"
        "}"
        );

    downloadProgressBar->hide();
    pauseDownloadBtn->hide();
    resumeDownloadBtn->hide();

    downloadProgressLayout->addWidget(downloadLabel);
    downloadProgressLayout->addWidget(downloadProgressBar, 1);
    downloadProgressLayout->addWidget(pauseDownloadBtn);
    downloadProgressLayout->addWidget(resumeDownloadBtn);

    // 分享下载进度条区域
    QHBoxLayout *shareDownloadProgressLayout = new QHBoxLayout();
    shareDownloadProgressLayout->setSpacing(10);

    QLabel *shareDownloadLabel = new QLabel("分享下载:", this);
    shareDownloadLabel->setFixedWidth(70);
    shareDownloadLabel->setStyleSheet("color: black; font-weight: bold;");

    m_shareDownloadProgressBar = new QProgressBar(this);
    m_shareDownloadProgressBar->setRange(0, 100);
    m_shareDownloadProgressBar->setValue(0);
    m_shareDownloadProgressBar->setStyleSheet(
        "QProgressBar {"
        "    border: 1px solid #CCCCCC;"
        "    border-radius: 3px;"
        "    text-align: center;"
        "    background-color: #F0F0F0;"
        "}"
        "QProgressBar::chunk {"
        "    background-color: #9C27B0;"  // 紫色区分于普通下载
        "    border-radius: 3px;"
        "}"
        );

    m_pauseShareDownloadBtn = new QPushButton("暂停分享下载", this);
    m_pauseShareDownloadBtn->setFixedWidth(90);
    m_pauseShareDownloadBtn->setStyleSheet(
        "QPushButton {"
        "    background-color: #FFC107;"
        "    border: 1px solid #FFA000;"
        "    border-radius: 3px;"
        "    padding: 5px;"
        "    color: black;"
        "    font-weight: bold;"
        "}"
        "QPushButton:hover { background-color: #FFB300; }"
        );

    m_resumeShareDownloadBtn = new QPushButton("恢复分享下载", this);
    m_resumeShareDownloadBtn->setFixedWidth(90);
    m_resumeShareDownloadBtn->setStyleSheet(
        "QPushButton {"
        "    background-color: #2196F3;"
        "    border: 1px solid #1976D2;"
        "    border-radius: 3px;"
        "    padding: 5px;"
        "    color: white;"
        "    font-weight: bold;"
        "}"
        "QPushButton:hover { background-color: #1E88E5; }"
        );

    m_shareDownloadProgressBar->hide();
    m_pauseShareDownloadBtn->hide();
    m_resumeShareDownloadBtn->hide();

    shareDownloadProgressLayout->addWidget(shareDownloadLabel);
    shareDownloadProgressLayout->addWidget(m_shareDownloadProgressBar, 1);
    shareDownloadProgressLayout->addWidget(m_pauseShareDownloadBtn);
    shareDownloadProgressLayout->addWidget(m_resumeShareDownloadBtn);

    // 将上传和下载进度条添加到垂直布局
    progressLayout->addLayout(uploadProgressLayout);
    progressLayout->addLayout(downloadProgressLayout);
    progressLayout->addLayout(shareDownloadProgressLayout);

    // 添加分隔线
    QFrame *line = new QFrame(this);
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    line->setStyleSheet("background-color: #CCCCCC; max-height: 1px;");
    progressLayout->addWidget(line);

    // 将进度条区域添加到主布局
    mainLayout->addWidget(progressWidget);
    // ====================================


    QString buttonStyle =
        "QPushButton {"
        "    background-color: #F0F0F0;"
        "    border: 1px solid #CCCCCC;"
        "    border-radius: 3px;"
        "    padding: 10px 25px;"
        "    color: black;"
        "    font-weight: bold;"
        "    font-family: 'Microsoft YaHei';"
        "    font-size: 11px;"
        "    min-width: 80px;"
        "}"
        "QPushButton:hover {"
        "    background-color: #E0E0E0;"
        "}"
        "QPushButton:pressed {"
        "    background-color: #D0D0D0;"
        "}"
        "QPushButton:disabled {"
        "    background-color: #F5F5F5;"
        "    color: #AAAAAA;"
        "    border: 1px solid #DDDDDD;"
        "}";


    // 底部按钮区域
    QHBoxLayout *buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(15);

    refreshButton = new QPushButton("刷新", this);
    uploadButton = new QPushButton("上传文件", this);
    // ========== 分享码下载按钮 ==========
    QPushButton *downloadByCodeBtn = new QPushButton("分享码下载", this);
    downloadByCodeBtn->setStyleSheet(buttonStyle);
    // ========================================

    // ========== 我的分享按钮 ==========
    QPushButton *mySharesBtn = new QPushButton("我的分享", this);
    mySharesBtn->setStyleSheet(buttonStyle);
    // ========================================
    recycleBinButton = new QPushButton("回收站", this);  // 回收站按钮
    logoutButton = new QPushButton("退出登录", this);

    // 回收站模式初始为 false
    m_isRecycleBinMode = false;



    refreshButton->setStyleSheet(buttonStyle);
    uploadButton->setStyleSheet(buttonStyle);
    recycleBinButton->setStyleSheet(buttonStyle);
    logoutButton->setStyleSheet(buttonStyle);

    buttonLayout->addWidget(refreshButton);
    buttonLayout->addStretch();
    buttonLayout->addWidget(uploadButton);
    buttonLayout->addWidget(downloadByCodeBtn);
    buttonLayout->addWidget(mySharesBtn);
    buttonLayout->addWidget(recycleBinButton);
    buttonLayout->addWidget(logoutButton);

    mainLayout->addLayout(buttonLayout);

    // 右键菜单
    contextMenu = new QMenu(this);
    contextMenu->setStyleSheet(
        "QMenu {"
        "    background-color: white;"
        "    border: 1px solid #CCCCCC;"
        "    padding: 5px;"
        "}"
        "QMenu::item {"
        "    padding: 5px 20px;"
        "    color: black;"
        "}"
        "QMenu::item:selected {"
        "    background-color: #E0E0E0;"
        "}"
        "QMenu::item:pressed {"
        "    background-color: #D0D0D0;"
        "}"
        );


    openAction = contextMenu->addAction("在线浏览");
    downloadAction = contextMenu->addAction("下载");
    renameAction = contextMenu->addAction("重命名");
    deleteAction = contextMenu->addAction("删除");


    // 添加回收站专用的右键菜单项（先创建，稍后根据模式显示/隐藏）
    restoreFromRecycleAction = contextMenu->addAction("从回收站恢复");
    permanentDeleteFromRecycleAction = contextMenu->addAction("永久删除");

    // 默认隐藏回收站专用菜单项
    restoreFromRecycleAction->setVisible(false);
    permanentDeleteFromRecycleAction->setVisible(false);

    // 连接回收站专用菜单信号
    connect(restoreFromRecycleAction, &QAction::triggered, this, &FileListWidget::onRestoreFile);
    connect(permanentDeleteFromRecycleAction, &QAction::triggered, this, &FileListWidget::onPermanentDeleteFile);




    // 连接信号槽
    connect(refreshButton, &QPushButton::clicked, this, &FileListWidget::onRefreshClicked);
    connect(uploadButton, &QPushButton::clicked, this, &FileListWidget::onUploadClicked);
    connect(logoutButton, &QPushButton::clicked, this, &FileListWidget::onLogoutClicked);

    // ========== 连接新按钮的信号槽 ==========
    connect(downloadByCodeBtn, &QPushButton::clicked, this, &FileListWidget::onDownloadByShareCode);
    connect(mySharesBtn, &QPushButton::clicked, this, &FileListWidget::onViewMyShares);


    connect(fileListWidget, &QListWidget::itemClicked, this, &FileListWidget::onFileItemClicked);
    connect(fileListWidget, &QListWidget::itemDoubleClicked, this, &FileListWidget::onFileItemDoubleClicked);
    connect(fileListWidget, &QListWidget::customContextMenuRequested, this, &FileListWidget::onFileItemRightClicked);

    connect(openAction, &QAction::triggered, this, &FileListWidget::onOpenFile);
    connect(downloadAction, &QAction::triggered, this, &FileListWidget::onDownloadFile);
    connect(renameAction, &QAction::triggered, this, &FileListWidget::onRenameFile);
    connect(deleteAction, &QAction::triggered, this, &FileListWidget::onDeleteFile);

    // 连接进度条按钮信号
    connect(pauseUploadBtn, &QPushButton::clicked, this, &FileListWidget::onPauseUploadClicked);
    connect(resumeUploadBtn, &QPushButton::clicked, this, &FileListWidget::onResumeUploadClicked);
    connect(pauseDownloadBtn, &QPushButton::clicked, this, &FileListWidget::onPauseDownloadClicked);
    connect(resumeDownloadBtn, &QPushButton::clicked, this, &FileListWidget::onResumeDownloadClicked);


    // 连接按钮信号
    connect(m_pauseShareDownloadBtn, &QPushButton::clicked, this, &FileListWidget::onPauseShareDownload);
    connect(m_resumeShareDownloadBtn, &QPushButton::clicked, this, &FileListWidget::onResumeShareDownload);

    // 连接回收站按钮信号
    connect(recycleBinButton, &QPushButton::clicked, this, &FileListWidget::onRecycleBinClicked);

    // 启用右键菜单
    fileListWidget->setContextMenuPolicy(Qt::CustomContextMenu);
}

void FileListWidget::sendRequest(const QString &endpoint, const QJsonObject &data,
                                 QHttpMultiPart *multiPart,
                                 QNetworkAccessManager::Operation method)
{
    if (!networkManager) {
        QMessageBox::warning(this, "错误", "未连接到服务器");
        return;
    }

    // 检查服务器状态，如果标记为断开，直接退出
    if (!m_serverAlive) {
        qDebug() << "Server marked as down, logging out";
        resetState();
        emit logout();
        return;
    }

    QUrl url;
    if (endpoint.startsWith("http")) {
        url = QUrl(endpoint);
    } else {
        url = QUrl(baseUrl + endpoint);
    }

    qDebug() << "FileListWidget: Sending request to URL:" << url.toString();
    qDebug() << "FileListWidget: URL encoded path:" << url.path();
    qDebug() << "FileListWidget: URL query:" << url.query();

    QString methodStr;
    switch (method) {
    case QNetworkAccessManager::GetOperation:
        methodStr = "GET";
        break;
    case QNetworkAccessManager::PostOperation:
        methodStr = "POST";
        break;
    case QNetworkAccessManager::PutOperation:
        methodStr = "PUT";
        break;
    case QNetworkAccessManager::DeleteOperation:
        methodStr = "DELETE";
        break;
    default:
        methodStr = "UNKNOWN";
    }
    qDebug() << "FileListWidget: Request method:" << methodStr;

    QNetworkRequest request(url);

    if (!authToken.isEmpty()) {
        request.setRawHeader("Authorization", ("Bearer " + authToken).toUtf8());
        qDebug() << "FileListWidget: Auth token:" << authToken;
    }

    request.setHeader(QNetworkRequest::UserAgentHeader, "NetSharingClient/1.0");
    request.setRawHeader("Connection", "keep-alive");
    request.setRawHeader("Accept", "application/json");
    request.setTransferTimeout(10000); // 增加到10秒

    QNetworkReply *reply = nullptr;

    if (multiPart) {
        // 上传文件使用 multipart
        qDebug() << "FileListWidget: Sending multipart request";
        request.setHeader(QNetworkRequest::ContentTypeHeader, "multipart/form-data");
        reply = networkManager->post(request, multiPart);
        multiPart->setParent(reply);
    } else if (!data.isEmpty()) {
        // JSON请求
        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        QJsonDocument doc(data);
        QByteArray jsonData = doc.toJson();
        qDebug() << "FileListWidget: Sending JSON data:" << jsonData;

        // 根据方法选择不同的操作
        switch (method) {
        case QNetworkAccessManager::PutOperation:
            reply = networkManager->put(request, jsonData);
            break;
        case QNetworkAccessManager::PostOperation:
        default:
            reply = networkManager->post(request, jsonData);
            break;
        }
    } else {
        // GET/DELETE请求
        qDebug() << "FileListWidget: Sending" << methodStr << "request";
        if (method == QNetworkAccessManager::DeleteOperation) {
            reply = networkManager->deleteResource(request);
        } else {
            reply = networkManager->get(request);
        }
    }

    if (reply) {
        reply->setParent(this);

        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            onNetworkReply(reply);
        });

        connect(reply, &QNetworkReply::errorOccurred, this, [this](QNetworkReply::NetworkError error) {
            QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
            if (reply) {
                qDebug() << "FileListWidget: Network error occurred:" << error;
                qDebug() << "FileListWidget: Error string:" << reply->errorString();
                qDebug() << "FileListWidget: URL:" << reply->url().toString();

                // 如果是连接被拒绝，标记服务器为不可用
                if (error == QNetworkReply::ConnectionRefusedError) {
                    m_serverAlive = false;
                    if (m_heartbeatTimer) {
                        m_heartbeatTimer->stop();
                    }
                }
            }
        });
    }
}

void FileListWidget::onNetworkReply(QNetworkReply *reply)
{
    qDebug() << "========== FileListWidget: onNetworkReply START ==========";
    qDebug() << "URL:" << reply->url().toString();
    qDebug() << "Error:" << reply->error();


    // 检查HTTP状态码，如果是401，立即退出登录
    int httpCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (httpCode == 401) {
        qDebug() << "Unauthorized - token invalid, logging out";

        if (m_heartbeatTimer) {
            m_heartbeatTimer->stop();
        }

        QMessageBox::warning(this, "会话已过期",
                             "您的登录会话已过期，请重新登录。");

        emit logout();
        reply->deleteLater();
        return;
    }


    if (reply->error() != QNetworkReply::NoError) {
        QString errorMsg = reply->errorString();
        int httpCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

        qDebug() << "Network error:" << errorMsg;
        qDebug() << "HTTP status code:" << httpCode;

        // 如果是下载过程中的错误
        if (m_isDownloading) {
            QMessageBox::warning(this, "下载错误", "下载过程中发生错误: " + errorMsg);
            cleanupDownload();
        } else if (m_isUploading) {
            QMessageBox::warning(this, "上传错误", "上传过程中发生错误: " + errorMsg);
            cleanupUpload();
        } else {
            // 检查是否是文件太大的错误
            if (errorMsg.contains("Bad Request", Qt::CaseInsensitive)) {
                QMessageBox::information(this, "预览失败",
                                         "文件太大无法预览，请使用下载功能。");
            } else {
                QMessageBox::warning(this, "网络错误", errorMsg);
            }
        }

        reply->deleteLater();
        qDebug() << "========== FileListWidget: onNetworkReply END (Error) ==========";
        return;
    }

    // 检查是否是文件下载
    QString contentType = reply->header(QNetworkRequest::ContentTypeHeader).toString();
    qDebug() << "Content-Type:" << contentType;

    if (contentType.contains("application/octet-stream") && m_isDownloading) {
        // 处理文件下载
        QByteArray fileData = reply->readAll();
        qDebug() << "Download received:" << fileData.size() << "bytes";

        if (m_downloadFile && m_downloadFile->isOpen()) {
            m_downloadFile->write(fileData);
            m_downloadReceived += fileData.size();
            m_downloadFile->close();

            qDebug() << "Download completed: received" << m_downloadReceived << "bytes";

            if (verifyDownloadedFile()) {
                QMessageBox::information(this, "下载完成",
                                         QString("文件 '%1' 下载成功\n保存路径: %2\n大小: %3 字节 (%4 MB)")
                                             .arg(m_downloadFilename)
                                             .arg(m_downloadSavePath)
                                             .arg(m_downloadReceived)
                                             .arg(m_downloadReceived / (1024.0 * 1024.0), 0, 'f', 2));
            } else {
                QMessageBox::warning(this, "下载失败",
                                     QString("文件下载可能已损坏\n文件名: %1").arg(m_downloadFilename));
            }

            cleanupDownload();
            refreshFileList();
        }

        reply->deleteLater();
        qDebug() << "========== FileListWidget: onNetworkReply END (Download) ==========";
        return;
    }

    // 处理JSON响应
    QByteArray responseData = reply->readAll();
    qDebug() << "Response data size:" << responseData.size();
    qDebug() << "Response data preview:" << QString(responseData).left(500);

    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(responseData, &error);

    if (error.error != QJsonParseError::NoError) {
        qDebug() << "JSON parse error:" << error.errorString();
        qDebug() << "Error at position:" << error.offset;
        QMessageBox::warning(this, "错误", "服务器响应格式错误");
        reply->deleteLater();
        qDebug() << "========== FileListWidget: onNetworkReply END (JSON Error) ==========";
        return;
    }

    if (!doc.isObject()) {
        qDebug() << "Response is not a JSON object";
        QMessageBox::warning(this, "错误", "服务器响应不是有效的JSON对象");
        reply->deleteLater();
        qDebug() << "========== FileListWidget: onNetworkReply END (Not Object) ==========";
        return;
    }

    QJsonObject response = doc.object();
    qDebug() << "Response keys:" << response.keys();

    int code = response["code"].toInt();
    QString message = response["message"].toString();
    QJsonObject data = response["data"].toObject();

    qDebug() << "Response code:" << code << ", message:" << message;

    if (code == 200) {
        // 1. 文件列表响应
        if (data.contains("files")) {
            qDebug() << "Processing file list response";

            fileListWidget->clear();
            selectedRow = -1;

            QJsonArray files = data["files"].toArray();
            qDebug() << "Found" << files.size() << "files";

            for (const QJsonValue &file : files) {
                if (!file.isObject()) continue;

                QJsonObject fileObj = file.toObject();
                QString fileName = fileObj["name"].toString();
                QString fileType = fileObj.value("type").toString("other");
                qint64 fileSize = fileObj["size"].toVariant().toLongLong();
                QString lastModifiedStr = fileObj["lastModified"].toString();
                QDateTime modifiedTime = QDateTime::fromString(lastModifiedStr, Qt::ISODate);

                addFileItem(fileName, fileType, fileSize, modifiedTime);
            }

            updateItemColors();
        }
        // 2. 文件预览响应
        else if (data.contains("content")) {
            qDebug() << "Processing file preview response";

            QString fileName = data["filename"].toString();
            QString base64Content = data["content"].toString();
            qint64 fileSize = data["size"].toVariant().toLongLong();

            qDebug() << "Preview file:" << fileName << ", size:" << fileSize << "bytes";
            qDebug() << "Base64 content length:" << base64Content.length();

            QByteArray fileContent = QByteArray::fromBase64(base64Content.toUtf8());
            qDebug() << "Decoded content size:" << fileContent.size() << "bytes";

            // 调用新的 showFileContent 方法
            showFileContent(fileName, fileContent);
        }
        // 3. 文件删除完成响应
        else if (message == "File deleted successfully" || message == "File moved to recycle bin") {
            QString filename = data["filename"].toString();
            QString deleteTime = data["deleteTime"].toString();
            bool recycled = data.value("recycled").toBool(false);

            qDebug() << "File processed:" << filename << "at" << deleteTime << "recycled:" << recycled;

            QString successMsg = recycled ? QString("文件 '%1' 已移至回收站").arg(filename)
                                          : QString("文件 '%1' 删除成功").arg(filename);
            QMessageBox::information(this, "操作成功", successMsg);

            // 刷新文件列表
            refreshFileList();
        }
        // 4. 文件重命名完成响应
        else if (message == "File renamed successfully") {
            QString oldName = data["oldName"].toString();
            QString newName = data["newName"].toString();
            QString renameTime = data["renameTime"].toString();

            qDebug() << "File renamed:" << oldName << "->" << newName << "at" << renameTime;

            QMessageBox::information(this, "重命名成功",
                                     QString("文件重命名成功:\n'%1' -> '%2'").arg(oldName).arg(newName));
            refreshFileList();
        }
        // 5. 文件上传成功响应
        else if (message == "File uploaded successfully") {
            QString filename = data["filename"].toString();
            qint64 size = data["size"].toVariant().toLongLong();
            QString uploadTime = data["uploadTime"].toString();

            qDebug() << "Upload successful:" << filename << ", size:" << size << "at" << uploadTime;

            QMessageBox::information(this, "上传成功",
                                     QString("文件 '%1' 上传成功\n大小: %2 字节 (%3 MB)")
                                         .arg(filename)
                                         .arg(size)
                                         .arg(size / (1024.0 * 1024.0), 0, 'f', 2));

            cleanupUpload();
            refreshFileList();
        }
        // 6. 登出成功响应
        else if (message == "Logout successful") {
            QString account = data["account"].toString();
            QString logoutTime = data["logoutTime"].toString();

            qDebug() << "Logout successful for account:" << account << "at" << logoutTime;
            // 登出逻辑已在 onLogoutClicked 中处理
        }
        // 7. 其他成功响应
        else {
            qDebug() << "Unknown success response:" << message;
            qDebug() << "Response data:" << data;
        }
    } else {
        // 操作失败
        qDebug() << "Operation failed:" << message;
        qDebug() << "Error data:" << data;

        QString errorTitle = "操作失败";
        QString errorMessage = message;

        // 检查是否是文件太大的错误
        if (data.contains("maxSize")) {
            qint64 fileSize = data["size"].toVariant().toLongLong();
            QString maxSize = data["maxSize"].toString();

            errorMessage = QString("文件太大，无法预览\n\n"
                                   "文件大小: %1 MB\n"
                                   "预览限制: %2\n\n"
                                   "请使用下载功能获取文件。")
                               .arg(fileSize / (1024.0 * 1024.0), 0, 'f', 2)
                               .arg(maxSize);
            errorTitle = "预览限制";
        }
        // 根据错误类型设置标题
        else if (message.contains("upload", Qt::CaseInsensitive)) {
            errorTitle = "上传失败";
            cleanupUpload();
        } else if (message.contains("download", Qt::CaseInsensitive)) {
            errorTitle = "下载失败";
            cleanupDownload();
        } else if (message.contains("delete", Qt::CaseInsensitive)) {
            errorTitle = "删除失败";
        } else if (message.contains("rename", Qt::CaseInsensitive)) {
            errorTitle = "重命名失败";
        } else if (message.contains("preview", Qt::CaseInsensitive)) {
            errorTitle = "预览失败";
        } else if (message.contains("login", Qt::CaseInsensitive)) {
            errorTitle = "登录失败";
        } else if (message.contains("register", Qt::CaseInsensitive)) {
            errorTitle = "注册失败";
        }

        QMessageBox::warning(this, errorTitle, errorMessage);
    }

    reply->deleteLater();
    qDebug() << "========== FileListWidget: onNetworkReply END ==========";
}

void FileListWidget::onErrorOccurred(QNetworkReply::NetworkError error)
{
    Q_UNUSED(error);
    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) return;

    QString errorMsg = reply->errorString();
    qDebug() << "Network error occurred:" << errorMsg;

    if (m_isDownloading) {
        QMessageBox::warning(this, "下载错误", "下载过程中连接断开: " + errorMsg);
        cleanupDownload();
    } else if (m_isUploading) {
        QMessageBox::warning(this, "上传错误", "上传过程中连接断开: " + errorMsg);
        cleanupUpload();
    }

    reply->deleteLater();
}

void FileListWidget::addFileItem(const QString &fileName, const QString &fileType,
                                 qint64 fileSize, const QDateTime &modifiedTime)
{
    QWidget *itemWidget = new QWidget();

    if (fileListWidget->count() % 2 == 0) {
        itemWidget->setStyleSheet(
            "QWidget {"
            "    background-color: #F0F8FF;"
            "    border: 1px solid #B0E0E6;"
            "    border-radius: 6px;"
            "    padding: 0px;"
            "}"
            "QLabel {"
            "    background: transparent;"
            "    border: none;"
            "    color: black;"
            "}"
            );
    } else {
        itemWidget->setStyleSheet(
            "QWidget {"
            "    background-color: #E6F2FF;"
            "    border: 1px solid #A0D0E0;"
            "    border-radius: 6px;"
            "    padding: 0px;"
            "}"
            "QLabel {"
            "    background: transparent;"
            "    border: none;"
            "    color: black;"
            "}"
            );
    }

    QGridLayout *layout = new QGridLayout(itemWidget);
    layout->setContentsMargins(12, 8, 12, 8);
    layout->setHorizontalSpacing(15);
    layout->setVerticalSpacing(0);

    QLabel *nameLabel = new QLabel(fileName);
    QFont nameFont("Microsoft YaHei", 9, QFont::Bold);
    nameLabel->setFont(nameFont);
    nameLabel->setStyleSheet("color: black;");
    nameLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    QString typeText;
    if (fileType == "image") {
        typeText = "图片";
    } else if (fileType == "video") {
        typeText = "视频";
    } else {
        typeText = "文件";
    }

    QString sizeText;
    if (fileSize < 1024) {
        sizeText = QString("%1 B").arg(fileSize);
    } else if (fileSize < 1024 * 1024) {
        sizeText = QString("%1 KB").arg(fileSize / 1024.0, 0, 'f', 1);
    } else {
        sizeText = QString("%1 MB").arg(fileSize / (1024.0 * 1024.0), 0, 'f', 1);
    }

    QLabel *dateLabel = new QLabel(modifiedTime.toString("yyyy/MM/dd hh:mm"));
    QFont dateFont("Microsoft YaHei", 9);
    dateLabel->setFont(dateFont);
    dateLabel->setStyleSheet("color: #333333;");
    dateLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    dateLabel->setFixedWidth(140);

    QLabel *typeLabel = new QLabel(typeText);
    QFont typeFont("Microsoft YaHei", 9);
    typeLabel->setFont(typeFont);
    typeLabel->setStyleSheet("color: #333333;");
    typeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    typeLabel->setFixedWidth(60);

    QLabel *sizeLabel = new QLabel(sizeText);
    QFont sizeFont("Microsoft YaHei", 9);
    sizeLabel->setFont(sizeFont);
    sizeLabel->setStyleSheet("color: #333333;");
    sizeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    sizeLabel->setFixedWidth(80);

    layout->addWidget(nameLabel, 0, 0, 1, 1);
    layout->addWidget(dateLabel, 0, 1, 1, 1);
    layout->addWidget(typeLabel, 0, 2, 1, 1);
    layout->addWidget(sizeLabel, 0, 3, 1, 1);

    layout->setColumnStretch(0, 1);
    layout->setColumnStretch(1, 0);
    layout->setColumnStretch(2, 0);
    layout->setColumnStretch(3, 0);

    QListWidgetItem *item = new QListWidgetItem();
    itemWidget->setFixedHeight(36);
    item->setSizeHint(QSize(itemWidget->width(), 36));

    item->setData(Qt::UserRole, fileName);
    item->setData(Qt::UserRole + 1, fileType);
    item->setData(Qt::UserRole + 2, fileSize);
    item->setData(Qt::UserRole + 3, modifiedTime);

    fileListWidget->addItem(item);
    fileListWidget->setItemWidget(item, itemWidget);
}

void FileListWidget::updateItemColors()
{
    for (int i = 0; i < fileListWidget->count(); i++) {
        QListWidgetItem *item = fileListWidget->item(i);
        QWidget *widget = fileListWidget->itemWidget(item);

        if (!widget) continue;

        if (i == selectedRow) {
            widget->setStyleSheet(
                "QWidget {"
                "    background-color: #FFF9C4;"
                "    border: 2px solid #FFD54F;"
                "    border-radius: 6px;"
                "    padding: 0px;"
                "}"
                "QLabel {"
                "    background: transparent;"
                "    border: none;"
                "    color: black;"
                "}"
                );
        } else {
            if (i % 2 == 0) {
                widget->setStyleSheet(
                    "QWidget {"
                    "    background-color: #F0F8FF;"
                    "    border: 1px solid #B0E0E6;"
                    "    border-radius: 6px;"
                    "    padding: 0px;"
                    "}"
                    "QLabel {"
                    "    background: transparent;"
                    "    border: none;"
                    "    color: black;"
                    "}"
                    );
            } else {
                widget->setStyleSheet(
                    "QWidget {"
                    "    background-color: #E6F2FF;"
                    "    border: 1px solid #A0D0E0;"
                    "    border-radius: 6px;"
                    "    padding: 0px;"
                    "}"
                    "QLabel {"
                    "    background: transparent;"
                    "    border: none;"
                    "    color: black;"
                    "}"
                    );
            }
        }
    }
}

void FileListWidget::onFileItemClicked(QListWidgetItem *item)
{
    if (!item) return;

    int clickedIndex = fileListWidget->row(item);

    if (selectedRow == clickedIndex) {
        selectedRow = -1;
    } else {
        selectedRow = clickedIndex;
    }

    updateItemColors();

    // 如果在回收站模式，更新按钮状态
    if (m_isRecycleBinMode) {
        updateRecycleBinButtonsState();
    }
}

void FileListWidget::onFileItemDoubleClicked(QListWidgetItem *item)
{
    if (!m_serverAlive) {
        emit logout();
        return;
    }

    if (!item) return;

    QString fileName = item->data(Qt::UserRole).toString();
    QString fileType = item->data(Qt::UserRole + 1).toString();
    qint64 fileSize = item->data(Qt::UserRole + 2).toLongLong();

    qDebug() << "FileListWidget: Double clicked on file:" << fileName
             << "type:" << fileType << "size:" << fileSize << "bytes";

    // 如果是视频文件，使用流式播放
    if (fileType == "video" || fileName.endsWith(".mp4", Qt::CaseInsensitive) ||
        fileName.endsWith(".avi", Qt::CaseInsensitive) ||
        fileName.endsWith(".mkv", Qt::CaseInsensitive) ||
        fileName.endsWith(".mov", Qt::CaseInsensitive) ||
        fileName.endsWith(".wmv", Qt::CaseInsensitive) ||
        fileName.endsWith(".flv", Qt::CaseInsensitive) ||
        fileName.endsWith(".webm", Qt::CaseInsensitive)) {

        qDebug() << "FileListWidget: Using stream for video file";
        onStreamVideo(fileName);
        return;
    }

    // 对于大文件（>100MB），即使不是视频也建议下载
    if (fileSize > 100 * 1024 * 1024) {
        int ret = QMessageBox::question(this, "文件较大",
                                        QString("文件大小: %1 MB\n\n文件较大，是否下载到本地查看？")
                                            .arg(fileSize / (1024.0 * 1024.0), 0, 'f', 2),
                                        QMessageBox::Yes | QMessageBox::No);

        if (ret == QMessageBox::Yes) {
            onDownloadFile();
            return;
        }
    }

    // 其他文件类型，使用原来的预览方式
    QString encodedFileName = QUrl::toPercentEncoding(fileName);
    QString url = QString("/api/preview/%1").arg(QString(encodedFileName));
    sendRequest(url);
}

void FileListWidget::onFileItemRightClicked(const QPoint &pos)
{
    if (!m_serverAlive) {
        emit logout();
        return;
    }

    QListWidgetItem *item = fileListWidget->itemAt(pos);
    if (item) {
        if (selectedRow >= 0) {
            QListWidgetItem *prevItem = fileListWidget->item(selectedRow);
            if (prevItem) {
                prevItem->setSelected(false);
            }
        }

        selectedRow = fileListWidget->row(item);
        item->setSelected(true);
        updateItemColors();

        // 根据当前模式显示不同的右键菜单
        contextMenu->clear();  // 清空菜单

        if (m_isRecycleBinMode) {
            // 回收站模式：显示恢复和永久删除选项
            restoreFromRecycleAction = contextMenu->addAction("恢复文件");
            permanentDeleteFromRecycleAction = contextMenu->addAction("永久删除");

            connect(restoreFromRecycleAction, &QAction::triggered, this, &FileListWidget::onRestoreFile);
            connect(permanentDeleteFromRecycleAction, &QAction::triggered, this, &FileListWidget::onPermanentDeleteFile);
        } else {
            // 普通模式：显示原有选项
            openAction = contextMenu->addAction("在线浏览");
            downloadAction = contextMenu->addAction("下载");

            // 添加分享菜单项
            QAction *shareAction = contextMenu->addAction("分享");

            renameAction = contextMenu->addAction("重命名");
            deleteAction = contextMenu->addAction("删除");

            connect(openAction, &QAction::triggered, this, &FileListWidget::onOpenFile);
            connect(downloadAction, &QAction::triggered, this, &FileListWidget::onDownloadFile);
            connect(shareAction, &QAction::triggered, this, &FileListWidget::onShareFile);
            connect(renameAction, &QAction::triggered, this, &FileListWidget::onRenameFile);
            connect(deleteAction, &QAction::triggered, this, &FileListWidget::onDeleteFile);
        }

        QPoint globalPos = fileListWidget->mapToGlobal(pos);
        contextMenu->exec(globalPos);
    } else {
        if (selectedRow >= 0) {
            selectedRow = -1;
            updateItemColors();
        }
    }
}

void FileListWidget::onOpenFile()
{
    if (!m_serverAlive) {
        emit logout();
        return;
    }

    if (selectedRow >= 0) {
        QListWidgetItem *item = fileListWidget->item(selectedRow);
        QString fileName = item->data(Qt::UserRole).toString();
        QString fileType = item->data(Qt::UserRole + 1).toString();
        qint64 fileSize = item->data(Qt::UserRole + 2).toLongLong();

        qDebug() << "FileListWidget: Open file:" << fileName;
        qDebug() << "FileListWidget: File type:" << fileType;
        qDebug() << "FileListWidget: File size:" << fileSize << "bytes";

        // 检查是否是视频文件
        bool isVideo = (fileType == "video" ||
                        fileName.endsWith(".mp4", Qt::CaseInsensitive) ||
                        fileName.endsWith(".avi", Qt::CaseInsensitive) ||
                        fileName.endsWith(".mkv", Qt::CaseInsensitive) ||
                        fileName.endsWith(".mov", Qt::CaseInsensitive) ||
                        fileName.endsWith(".wmv", Qt::CaseInsensitive) ||
                        fileName.endsWith(".flv", Qt::CaseInsensitive) ||
                        fileName.endsWith(".webm", Qt::CaseInsensitive) ||
                        fileName.endsWith(".m4v", Qt::CaseInsensitive));

        // 如果是视频文件，使用流式播放
        if (isVideo) {
            qDebug() << "FileListWidget: Using stream for video file";
            onStreamVideo(fileName);
            return;
        }

        // 对于大文件（>100MB），提示下载
        if (fileSize > 100 * 1024 * 1024) {
            int ret = QMessageBox::question(this, "文件较大",
                                            QString("文件大小: %1 MB\n\n文件较大，是否下载到本地查看？")
                                                .arg(fileSize / (1024.0 * 1024.0), 0, 'f', 2),
                                            QMessageBox::Yes | QMessageBox::No);

            if (ret == QMessageBox::Yes) {
                onDownloadFile();
                return;
            }
        }

        // 非视频文件，使用原来的预览方式
        QString encodedFileName = QUrl::toPercentEncoding(fileName);
        QString url = QString("/api/preview/%1").arg(QString(encodedFileName));
        sendRequest(url);
    }
}

void FileListWidget::onDownloadFile()
{
    if (!m_serverAlive || selectedRow < 0) return;

    QListWidgetItem *item = fileListWidget->item(selectedRow);
    QString fileName = item->data(Qt::UserRole).toString();

    // 如果已经有下载会话，提示用户
    if (m_downloadSessions.contains(fileName)) {
        QMessageBox::information(this, "提示",
                                 QString("文件 '%1' 正在下载中，请勿重复下载").arg(fileName));
        return;
    }

    QString defaultPath = QDir::homePath() + "/" + fileName;
    QString savePath = QFileDialog::getSaveFileName(this, "保存文件", defaultPath);

    if (!savePath.isEmpty()) {
        // startResumableDownload 内部会检测 .part 文件并询问用户
        startResumableDownload(fileName, savePath);
    }
}

void FileListWidget::onRenameFile()
{
    if (!m_serverAlive) {
        emit logout();
        return;
    }

    if (selectedRow < 0) return;

    QListWidgetItem *item = fileListWidget->item(selectedRow);
    QString oldName = item->data(Qt::UserRole).toString();

    bool ok;
    QString newName = QInputDialog::getText(this, "重命名文件",
                                            "请输入新的文件名:",
                                            QLineEdit::Normal,
                                            oldName, &ok);

    if (ok && !newName.isEmpty() && newName != oldName) {
        qDebug() << "FileListWidget: Renaming file from" << oldName << "to" << newName;

        QJsonObject data;
        data["oldName"] = oldName;
        data["newName"] = newName;

        qDebug() << "FileListWidget: Sending rename request with data:" << data;

        // 使用 PUT 方法发送重命名请求
        sendRequest("/api/rename", data, nullptr, QNetworkAccessManager::PutOperation);
    }
}

void FileListWidget::onDeleteFile()
{
    if (!m_serverAlive) {
        emit logout();
        return;
    }

    if (selectedRow < 0) return;

    QListWidgetItem *item = fileListWidget->item(selectedRow);
    QString fileName = item->data(Qt::UserRole).toString();

    int ret = QMessageBox::question(this, "确认删除",
                                    QString("确定要删除文件 '%1' 吗？").arg(fileName),
                                    QMessageBox::Yes | QMessageBox::No);

    if (ret == QMessageBox::Yes) {
        // **关键：对文件名进行URL编码**
        QString encodedFileName = QUrl::toPercentEncoding(fileName);
        QString urlStr = baseUrl + "/api/delete/" + encodedFileName;

        qDebug() << "Delete URL:" << urlStr;

        // **修复：使用大括号初始化，避免函数声明歧义**
        QUrl url(urlStr);
        QNetworkRequest request(url);

        request.setRawHeader("Authorization", ("Bearer " + authToken).toUtf8());
        request.setRawHeader("Connection", "keep-alive");

        QNetworkReply *reply = networkManager->deleteResource(request);
        reply->setParent(this);

        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            onNetworkReply(reply);
        });
    }
}

void FileListWidget::onUploadClicked()
{
    if (!m_serverAlive) {
        emit logout();
        return;
    }

    QString filePath = QFileDialog::getOpenFileName(this, "选择要上传的文件",
                                                    QDir::homePath());

    if (!filePath.isEmpty()) {
        // 使用断点续传上传
        startResumableUpload(filePath);
    }
}

void FileListWidget::onRefreshClicked()
{
    if (!m_serverAlive) {
        emit logout();
        return;
    }

    // 根据当前模式刷新不同的列表
    if (m_isRecycleBinMode) {
        refreshRecycleBinList();
    } else {
        refreshFileList();
    }
}

void FileListWidget::onLogoutClicked()
{
    qDebug() << "FileListWidget: Logout button clicked";

    // 停止心跳检测
    if (m_heartbeatTimer) {
        m_heartbeatTimer->stop();
        qDebug() << "Heartbeat timer stopped";
    }

    // 重置所有状态
    resetState();

    // 发送登出请求
    QJsonObject data;
    sendRequest("/api/logout", data);

    // 发射退出信号
    emit logout();
}

void FileListWidget::refreshFileList()
{
    if (!m_serverAlive) {
        emit logout();
        return;
    }

    // 确保不在回收站模式时才刷新普通文件列表
    if (!m_isRecycleBinMode) {
        sendRequest("/api/files");
    } else {
        // 如果当前是回收站模式，刷新回收站列表
        refreshRecycleBinList();
    }
}

void FileListWidget::downloadFile(const QString &filename)
{
    // 这个方法不再直接使用，通过 onDownloadFile 处理
    Q_UNUSED(filename);
}

void FileListWidget::uploadFile(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, "错误", "无法打开文件");
        return;
    }

    qint64 fileSize = file.size();
    QString fileName = QFileInfo(filePath).fileName();
    file.close();

    if (m_isUploading) {
        QMessageBox::warning(this, "警告", "当前有文件正在上传，请等待完成");
        return;
    }

    m_isUploading = true;
    m_uploadFilename = fileName;
    m_uploadFilePath = filePath;
    m_uploadTotalSize = fileSize;
    m_uploadSent = 0;

    qDebug() << "Starting upload:" << fileName << "size:" << fileSize;

    // 创建 multipart 上传
    QHttpMultiPart *multiPart = new QHttpMultiPart(QHttpMultiPart::FormDataType);

    QHttpPart filePart;
    filePart.setHeader(QNetworkRequest::ContentDispositionHeader,
                       QVariant("form-data; name=\"file\"; filename=\"" + fileName + "\""));

    QFile *uploadFile = new QFile(filePath);
    if (!uploadFile->open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, "错误", "无法打开文件进行上传");
        cleanupUpload();
        delete multiPart;
        return;
    }

    filePart.setBodyDevice(uploadFile);
    uploadFile->setParent(multiPart); // 确保文件随 multiPart 一起销毁

    multiPart->append(filePart);

    // 发送上传请求
    QUrl url(baseUrl + "/api/upload");
    QNetworkRequest request(url);

    // 添加认证头
    request.setRawHeader("Authorization", ("Bearer " + authToken).toUtf8());
    request.setRawHeader("Connection", "keep-alive");

    // 不需要设置 Content-Type，QHttpMultiPart 会自动设置

    qDebug() << "Upload URL:" << url.toString();
    qDebug() << "Upload filename:" << fileName;

    QNetworkReply *reply = networkManager->post(request, multiPart);
    multiPart->setParent(reply); // 确保 multiPart 随 reply 一起销毁

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        onNetworkReply(reply);
    });

    connect(reply, &QNetworkReply::errorOccurred, this, [this](QNetworkReply::NetworkError error) {
        QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
        qDebug() << "Upload error:" << error << reply->errorString();
        if (m_isUploading) {
            cleanupUpload();
        }
    });

    connect(reply, &QNetworkReply::uploadProgress, this, [this](qint64 bytesSent, qint64 bytesTotal) {
        if (bytesTotal > 0) {
            int progress = (int)((bytesSent * 100) / bytesTotal);
            qDebug() << "Upload progress:" << progress << "%";

            // 可以在这里更新进度条
        }
    });
}

void FileListWidget::cleanupDownload()
{
    qDebug() << "Cleaning up download state";

    m_isDownloading = false;
    m_downloadFilename.clear();
    m_downloadSavePath.clear();
    m_downloadTotalSize = 0;
    m_downloadReceived = 0;

    if (m_downloadFile) {
        if (m_downloadFile->isOpen()) {
            m_downloadFile->close();
        }
        delete m_downloadFile;
        m_downloadFile = nullptr;
    }
}

void FileListWidget::cleanupUpload()
{
    qDebug() << "Cleaning up upload state";

    m_isUploading = false;
    m_uploadFilename.clear();
    m_uploadFilePath.clear();
    m_uploadTotalSize = 0;
    m_uploadSent = 0;

    if (m_uploadFile) {
        if (m_uploadFile->isOpen()) {
            m_uploadFile->close();
        }
        delete m_uploadFile;
        m_uploadFile = nullptr;
    }
}

void FileListWidget::startFileUpload()
{
    // 不再使用分块上传，HTTP自动处理
}

void FileListWidget::sendNextUploadChunk()
{
    // 不再使用分块上传
}

bool FileListWidget::verifyDownloadedFile()
{
    if (m_downloadSavePath.isEmpty() || !QFile::exists(m_downloadSavePath)) {
        qDebug() << "Downloaded file does not exist:" << m_downloadSavePath;
        return false;
    }

    QFileInfo fileInfo(m_downloadSavePath);
    qint64 actualSize = fileInfo.size();

    qDebug() << "Verifying downloaded file:" << m_downloadSavePath
             << ", actual size:" << actualSize << ", expected:" << m_downloadReceived;

    if (actualSize != m_downloadReceived) {
        qDebug() << "Size mismatch: actual" << actualSize << "vs received" << m_downloadReceived;
        return false;
    }

    if (m_downloadFilename.endsWith(".png", Qt::CaseInsensitive) ||
        m_downloadFilename.endsWith(".jpg", Qt::CaseInsensitive) ||
        m_downloadFilename.endsWith(".jpeg", Qt::CaseInsensitive) ||
        m_downloadFilename.endsWith(".bmp", Qt::CaseInsensitive) ||
        m_downloadFilename.endsWith(".gif", Qt::CaseInsensitive)) {

        QImage testImage;
        if (!testImage.load(m_downloadSavePath)) {
            qDebug() << "Downloaded image file is corrupted or cannot be loaded";
            return false;
        }

        qDebug() << "Image file verified, size:" << testImage.size();
    }

    else if (m_downloadFilename.endsWith(".txt", Qt::CaseInsensitive) ||
             m_downloadFilename.endsWith(".log", Qt::CaseInsensitive) ||
             m_downloadFilename.endsWith(".cpp", Qt::CaseInsensitive) ||
             m_downloadFilename.endsWith(".h", Qt::CaseInsensitive)) {

        QFile testFile(m_downloadSavePath);
        if (!testFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
            qDebug() << "Cannot open downloaded text file for verification";
            return false;
        }

        QByteArray firstLine = testFile.readLine();
        testFile.close();

        if (firstLine.isEmpty() && actualSize > 0) {
            qDebug() << "Text file appears to be empty or corrupted";
            return false;
        }
    }

    return true;
}



void FileListWidget::showFileContent(const QString &fileName, const QByteArray &content)
{
    QFileInfo fileInfo(fileName);
    QString suffix = fileInfo.suffix().toLower();

    qDebug() << "FileListWidget: Showing file content for:" << fileName;
    qDebug() << "FileListWidget: File suffix:" << suffix;
    qDebug() << "FileListWidget: Content size:" << content.size() << "bytes";

    // 图片文件 - 使用系统图片查看器
    if (suffix == "png" || suffix == "jpg" || suffix == "jpeg" ||
        suffix == "bmp" || suffix == "gif" || suffix == "webp" ||
        suffix == "tiff" || suffix == "ico" || suffix == "svg") {

        qDebug() << "FileListWidget: Opening image with system viewer";
        openWithSystemViewer(fileName, content);
        return;
    }

    // PDF文件 - 使用系统PDF阅读器
    if (suffix == "pdf") {
        qDebug() << "FileListWidget: Opening PDF with system viewer";
        openWithSystemViewer(fileName, content);
        return;
    }

    // 视频文件 - 使用系统视频播放器
    if (suffix == "mp4" || suffix == "avi" || suffix == "mkv" ||
        suffix == "mov" || suffix == "wmv" || suffix == "flv" ||
        suffix == "webm" || suffix == "m4v") {

        qDebug() << "FileListWidget: Video file detected";

        int ret = QMessageBox::question(this, "播放视频",
                                        QString("文件: %1\n大小: %2 MB\n\n是否使用系统播放器播放？")
                                            .arg(fileName)
                                            .arg(content.size() / (1024.0 * 1024.0), 0, 'f', 2),
                                        QMessageBox::Yes | QMessageBox::No);

        if (ret == QMessageBox::Yes) {
            qDebug() << "FileListWidget: Opening video with system player";
            openWithSystemViewer(fileName, content);
        } else {
            qDebug() << "FileListWidget: Showing video info instead";
            showTextPreview(fileName, content);
        }
        return;
    }

    // 音频文件 - 使用系统音频播放器
    if (suffix == "mp3" || suffix == "wav" || suffix == "flac" ||
        suffix == "aac" || suffix == "ogg" || suffix == "m4a") {

        qDebug() << "FileListWidget: Opening audio with system player";
        openWithSystemViewer(fileName, content);
        return;
    }

    // 其他文件 - 使用原来的预览对话框
    qDebug() << "FileListWidget: Using text preview for other file type";
    showTextPreview(fileName, content);
}

// 使用系统默认程序打开文件
void FileListWidget::openWithSystemViewer(const QString &fileName, const QByteArray &content)
{
    // 创建临时文件
    QString tempPath = QDir::tempPath() + "/" + fileName;
    QFile tempFile(tempPath);

    qDebug() << "FileListWidget: Creating temporary file:" << tempPath;

    // 如果临时文件已存在，先删除
    if (tempFile.exists()) {
        qDebug() << "FileListWidget: Temporary file already exists, removing";
        tempFile.remove();
    }

    if (tempFile.open(QIODevice::WriteOnly)) {
        tempFile.write(content);
        tempFile.flush();  // 确保数据写入磁盘
        tempFile.close();

        qDebug() << "FileListWidget: Temporary file created successfully";
        qDebug() << "FileListWidget: File size:" << tempFile.size() << "bytes";

        // 验证文件是否完整
        QFileInfo checkFile(tempPath);
        if (checkFile.size() != content.size()) {
            qDebug() << "ERROR: File size mismatch!";
            qDebug() << "Expected:" << content.size() << ", Actual:" << checkFile.size();
            QMessageBox::warning(this, "文件错误",
                                 "文件可能已损坏，大小不匹配。");
            return;
        }

        // 对于图片文件，尝试验证
        if (fileName.endsWith(".png", Qt::CaseInsensitive) ||
            fileName.endsWith(".jpg", Qt::CaseInsensitive) ||
            fileName.endsWith(".jpeg", Qt::CaseInsensitive)) {

            QImage testImage(tempPath);
            if (testImage.isNull()) {
                qDebug() << "ERROR: Cannot load image file!";
                QMessageBox::warning(this, "图片错误",
                                     "无法加载图片文件，文件可能已损坏。");
                return;
            }
            qDebug() << "Image verified, size:" << testImage.size();
        }

        // 使用系统默认程序打开文件
        QUrl fileUrl = QUrl::fromLocalFile(tempPath);
        qDebug() << "FileListWidget: Opening URL:" << fileUrl.toString();

        bool success = QDesktopServices::openUrl(fileUrl);

        if (!success) {
            qDebug() << "FileListWidget: Failed to open with system viewer";
            QMessageBox::warning(this, "打开失败",
                                 "无法使用系统默认程序打开文件，将使用内置预览。");
            showTextPreview(fileName, content);
            return;
        }

        qDebug() << "FileListWidget: Successfully opened with system viewer";

        // 延迟删除临时文件（30分钟后）
        QTimer::singleShot(1800000, [tempPath]() {
            if (QFile::exists(tempPath)) {
                QFile::remove(tempPath);
                qDebug() << "FileListWidget: Temporary file removed:" << tempPath;
            }
        });

    } else {
        qDebug() << "FileListWidget: Failed to create temporary file:"
                 << tempFile.errorString();
        QMessageBox::warning(this, "错误",
                             QString("无法创建临时文件: %1\n将使用内置预览。")
                                 .arg(tempFile.errorString()));
        showTextPreview(fileName, content);
    }
}


void FileListWidget::showTextPreview(const QString &fileName, const QByteArray &content)
{
    qDebug() << "FileListWidget: Showing text preview for:" << fileName;

    QDialog *previewDialog = new QDialog(this);
    previewDialog->setWindowTitle("文件预览 - " + fileName);
    previewDialog->resize(900, 700);
    previewDialog->setAttribute(Qt::WA_DeleteOnClose);  // 关闭时自动删除

    QVBoxLayout *layout = new QVBoxLayout(previewDialog);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(10);

    // 顶部信息栏
    QWidget *infoWidget = new QWidget(previewDialog);
    QHBoxLayout *infoLayout = new QHBoxLayout(infoWidget);
    infoLayout->setContentsMargins(0, 0, 0, 0);

    QLabel *titleLabel = new QLabel("文件: " + fileName, infoWidget);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(12);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);

    QLabel *sizeLabel = new QLabel(
        QString("大小: %1 字节 (%2 MB)")
            .arg(content.size())
            .arg(content.size() / (1024.0 * 1024.0), 0, 'f', 2),
        infoWidget);

    infoLayout->addWidget(titleLabel);
    infoLayout->addStretch();
    infoLayout->addWidget(sizeLabel);

    layout->addWidget(infoWidget);

    // 内容显示区域
    QTabWidget *tabWidget = new QTabWidget(previewDialog);

    QFileInfo fileInfo(fileName);
    QString suffix = fileInfo.suffix().toLower();

    // 文本文件显示
    if (suffix == "txt" || suffix == "log" || suffix == "cpp" ||
        suffix == "h" || suffix == "py" || suffix == "java" ||
        suffix == "js" || suffix == "html" || suffix == "css" ||
        suffix == "xml" || suffix == "json" || suffix == "md" ||
        suffix == "c" || suffix == "cs" || suffix == "php" ||
        suffix == "rb" || suffix == "go" || suffix == "rs") {

        QTextEdit *textEdit = new QTextEdit();
        textEdit->setPlainText(QString::fromUtf8(content));
        textEdit->setReadOnly(true);
        textEdit->setFont(QFont("Consolas", 10));

        // 检测是否为代码文件，添加行号显示（简化版）
        if (suffix == "cpp" || suffix == "h" || suffix == "py" ||
            suffix == "java" || suffix == "js" || suffix == "c") {
            textEdit->setStyleSheet(
                "QTextEdit { background-color: #f5f5f5; }"
                );
        }

        tabWidget->addTab(textEdit, "文本内容");
    }
    // 其他文件显示十六进制
    else {
        QTextEdit *hexEdit = new QTextEdit();
        hexEdit->setReadOnly(true);
        hexEdit->setFont(QFont("Consolas", 9));

        QString hexContent;
        int displaySize = qMin(content.size(), 5000);  // 最多显示5000字节

        for (int i = 0; i < displaySize; i += 16) {
            // 地址
            hexContent += QString("%1: ").arg(i, 8, 16, QChar('0')).toUpper();

            // 十六进制
            for (int j = 0; j < 16; j++) {
                if (i + j < displaySize) {
                    hexContent += QString("%1 ").arg((quint8)content[i + j], 2, 16, QChar('0')).toUpper();
                } else {
                    hexContent += "   ";
                }
                if (j == 7) hexContent += " ";  // 中间加一个空格分隔
            }

            hexContent += " |";

            // ASCII
            for (int j = 0; j < 16; j++) {
                if (i + j < displaySize) {
                    char c = content[i + j];
                    hexContent += (c >= 32 && c < 127) ? QChar(c) : '.';
                } else {
                    hexContent += ' ';
                }
            }
            hexContent += "|\n";
        }

        if (content.size() > displaySize) {
            hexContent += QString("\n... 还有 %1 字节未显示 (总共 %2 字节)")
                              .arg(content.size() - displaySize)
                              .arg(content.size());
        }

        hexEdit->setPlainText(hexContent);
        tabWidget->addTab(hexEdit, "十六进制");
    }

    layout->addWidget(tabWidget, 1);

    // 底部按钮
    QHBoxLayout *buttonLayout = new QHBoxLayout();
    QPushButton *closeButton = new QPushButton("关闭", previewDialog);
    QPushButton *downloadButton = new QPushButton("保存到本地", previewDialog);
    QPushButton *openWithButton = new QPushButton("用系统程序打开", previewDialog);

    connect(closeButton, &QPushButton::clicked, previewDialog, &QDialog::accept);

    connect(downloadButton, &QPushButton::clicked, [this, fileName, content, previewDialog]() {
        QString savePath = QFileDialog::getSaveFileName(previewDialog, "保存文件",
                                                        QDir::homePath() + "/" + fileName);
        if (!savePath.isEmpty()) {
            QFile file(savePath);
            if (file.open(QIODevice::WriteOnly)) {
                file.write(content);
                file.close();
                QMessageBox::information(previewDialog, "成功",
                                         QString("文件已保存到:\n%1\n\n大小: %2 字节")
                                             .arg(savePath).arg(content.size()));
            } else {
                QMessageBox::warning(previewDialog, "错误",
                                     QString("无法保存文件: %1").arg(file.errorString()));
            }
        }
    });

    connect(openWithButton, &QPushButton::clicked, [this, fileName, content, previewDialog]() {
        previewDialog->accept();
        openWithSystemViewer(fileName, content);
    });

    buttonLayout->addStretch();
    buttonLayout->addWidget(openWithButton);
    buttonLayout->addWidget(downloadButton);
    buttonLayout->addWidget(closeButton);
    layout->addLayout(buttonLayout);

    previewDialog->exec();
}

void FileListWidget::checkServerAlive()
{
    // 如果已经标记为断开，不要再检查
    if (!m_serverAlive) {
        qDebug() << "Server already marked as down, skipping heartbeat";
        return;
    }

    if (!networkManager || authToken.isEmpty()) {
        qDebug() << "Heartbeat: networkManager or authToken invalid";
        return;
    }

    qDebug() << "FileListWidget: Checking server alive...";

    QNetworkRequest request(QUrl(baseUrl + "/api/files"));
    request.setRawHeader("Authorization", ("Bearer " + authToken).toUtf8());
    request.setTransferTimeout(5000); // 5秒超时，给服务器足够时间

    QNetworkReply *reply = networkManager->get(request);
    reply->setParent(this);

    connect(reply, &QNetworkReply::finished, [this, reply]() {
        if (reply->error() != QNetworkReply::NoError) {
            qDebug() << "Heartbeat failed:" << reply->errorString();

            // 获取HTTP状态码
            int httpCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            qDebug() << "Heartbeat HTTP code:" << httpCode;

            // 如果是401未授权，说明token失效（服务器重启或已登出）
            if (httpCode == 401) {
                qDebug() << "Heartbeat: Unauthorized - token invalid (server may have restarted)";
                m_serverAlive = false;

                if (m_heartbeatTimer) {
                    m_heartbeatTimer->stop();
                    qDebug() << "Heartbeat timer stopped due to unauthorized";
                }

                QMessageBox::warning(this, "会话已过期",
                                     "服务器已重启，您的登录会话已过期，请重新登录。");

                emit logout();
                reply->deleteLater();
                return;
            }

            // 连接被拒绝（服务器未启动）
            if (reply->error() == QNetworkReply::ConnectionRefusedError) {
                qDebug() << "Heartbeat: Connection refused - server is down";
                m_serverAlive = false;

                if (m_heartbeatTimer) {
                    m_heartbeatTimer->stop();
                    qDebug() << "Heartbeat timer stopped due to connection refused";
                }

                QMessageBox::warning(this, "连接断开",
                                     "与服务器的连接已断开，请重新登录。");

                emit logout();
                reply->deleteLater();
                return;
            }

            // 超时错误
            if (reply->error() == QNetworkReply::TimeoutError) {
                qDebug() << "Heartbeat: Timeout - server may be restarting";
                // 超时不立即退出，给服务器重启的时间
                // 继续尝试下一次心跳
                reply->deleteLater();
                return;
            }

            // 其他错误，但还不是最终判定
            qDebug() << "Heartbeat: Other error, will retry";

        } else {
            qDebug() << "Heartbeat: Server is alive";
            // 心跳成功，重置服务器状态（如果之前标记为断开）
            m_serverAlive = true;
        }
        reply->deleteLater();
    });

    // 连接错误信号作为补充
    connect(reply, &QNetworkReply::errorOccurred, this, [this](QNetworkReply::NetworkError error) {
        QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
        if (!reply) return;

        qDebug() << "Heartbeat error occurred:" << error;

        // 如果是401，已经在上面的finished中处理了
        // 这里只处理其他紧急错误
        if (error == QNetworkReply::ConnectionRefusedError) {
            // 已经在finished中处理了
        }
    });
}



void FileListWidget::closeEvent(QCloseEvent *event)
{
    qDebug() << "FileListWidget: Close event triggered";

    // 设置析构标志
    m_isClosing = true;

    // 1. 先停止心跳定时器
    if (m_heartbeatTimer) {
        m_heartbeatTimer->stop();
        disconnect(m_heartbeatTimer, nullptr, this, nullptr);
    }

    // ========== 主动发送登出请求 ==========
    if (!authToken.isEmpty() && networkManager) {
        qDebug() << "FileListWidget: Sending logout request before closing";

        QNetworkRequest request(QUrl(baseUrl + "/api/logout"));
        request.setRawHeader("Authorization", ("Bearer " + authToken).toUtf8());

        QNetworkReply *reply = networkManager->post(request, QByteArray());

        // 使用事件循环等待登出完成（最多等待2秒）
        QEventLoop loop;
        QTimer timeoutTimer;
        timeoutTimer.setSingleShot(true);

        connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        connect(&timeoutTimer, &QTimer::timeout, &loop, &QEventLoop::quit);

        timeoutTimer.start(2000);  // 最多等待2秒
        loop.exec();

        if (reply->error() == QNetworkReply::NoError) {
            qDebug() << "Logout request sent successfully";
        } else {
            qDebug() << "Logout request failed:" << reply->errorString();
        }

        reply->deleteLater();
    }

    // 2. 中止所有网络请求
    auto abortReplies = [this](QNetworkReply*& reply) {
        if (reply) {
            reply->disconnect();
            if (reply->isRunning()) {
                reply->abort();
            }
            reply->deleteLater();
            reply = nullptr;
        }
    };

    // 中止上传
    for (auto &session : m_uploadSessions) {
        abortReplies(session.currentReply);
        if (session.progressTimer) {
            session.progressTimer->stop();
        }
        if (session.file) {
            if (session.file->isOpen()) session.file->close();
            delete session.file;
            session.file = nullptr;
        }
    }

    // 中止下载并保存进度
    for (auto it = m_downloadSessions.begin(); it != m_downloadSessions.end(); ++it) {
        DownloadSession &session = it.value();
        abortReplies(session.currentReply);

        if (session.file) {
            if (session.file->isOpen()) {
                session.file->flush();
                session.file->close();
            }
            delete session.file;
            session.file = nullptr;
        }

        // 保存未完成的下载会话
        if (session.receivedSize < session.totalSize && session.receivedSize > 0) {
            saveDownloadSession(it.key(), session.savePath,
                                session.receivedSize, session.totalSize);
        }
    }

    // 3. 停止视频播放
    stopVideoPlayback();

    // 4. 清理会话
    m_uploadSessions.clear();
    m_downloadSessions.clear();

    // 5. 标记服务器不可用
    m_serverAlive = false;

    // 6. 清空文件列表
    fileListWidget->clear();

    qDebug() << "FileListWidget: Cleanup complete, accepting close event";
    event->accept();
}


void FileListWidget::onStreamVideo(const QString &fileName)
{
    qDebug() << "FileListWidget: Streaming video:" << fileName;

    // 先获取临时令牌
    QString encodedFileName = QUrl::toPercentEncoding(fileName);
    QUrl tokenUrl(baseUrl + "/api/stream/token/" + encodedFileName);

    QNetworkRequest tokenRequest(tokenUrl);
    tokenRequest.setRawHeader("Authorization", ("Bearer " + authToken).toUtf8());
    tokenRequest.setTransferTimeout(10000);

    QNetworkReply *tokenReply = networkManager->get(tokenRequest);
    tokenReply->setParent(this);

    // 显示加载提示
    QMessageBox *loadingMsg = new QMessageBox(this);
    loadingMsg->setWindowTitle("请稍候");
    loadingMsg->setText("正在获取视频流令牌...");
    loadingMsg->setStandardButtons(QMessageBox::NoButton);
    loadingMsg->show();

    connect(tokenReply, &QNetworkReply::finished, this, [this, tokenReply, fileName, loadingMsg]() {
        loadingMsg->close();
        loadingMsg->deleteLater();

        if (tokenReply->error() != QNetworkReply::NoError) {
            qDebug() << "Failed to get stream token:" << tokenReply->errorString();
            QMessageBox::warning(this, "播放错误",
                                 "无法获取视频流令牌: " + tokenReply->errorString());
            tokenReply->deleteLater();
            return;
        }

        QByteArray data = tokenReply->readAll();
        qDebug() << "Token response:" << data;

        QJsonParseError error;
        QJsonDocument doc = QJsonDocument::fromJson(data, &error);

        if (error.error != QJsonParseError::NoError) {
            qDebug() << "JSON parse error:" << error.errorString();
            QMessageBox::warning(this, "播放错误", "服务器响应格式错误");
            tokenReply->deleteLater();
            return;
        }

        QJsonObject obj = doc.object();

        if (obj["code"].toInt() == 200) {
            QJsonObject result = obj["data"].toObject();
            QString token = result["token"].toString();
            QString streamUrl = baseUrl + "/api/stream/" + token;
            int expiresIn = result["expiresIn"].toInt();

            qDebug() << "Stream URL with token:" << streamUrl;
            qDebug() << "Token expires in:" << expiresIn << "seconds";

            // 使用令牌URL播放
            playVideoWithToken(streamUrl, fileName);
        } else {
            QString errorMsg = obj["message"].toString();
            QMessageBox::warning(this, "播放错误", "获取视频流令牌失败: " + errorMsg);
        }

        tokenReply->deleteLater();
    });

    connect(tokenReply, &QNetworkReply::errorOccurred, this, [loadingMsg](QNetworkReply::NetworkError error) {
        loadingMsg->close();
        loadingMsg->deleteLater();
        qDebug() << "Token request error:" << error;
    });
}


void FileListWidget::onVideoPlay()
{
    if (m_mediaPlayer) {
        m_mediaPlayer->play();
    }
}

void FileListWidget::onVideoPause()
{
    if (m_mediaPlayer) {
        m_mediaPlayer->pause();
    }
}

void FileListWidget::onVideoStop()
{
    qDebug() << "FileListWidget: onVideoStop called";

    if (m_videoDialog) {
        m_videoDialog->close();  // 这会触发 finished 信号，进而调用 stopVideoPlayback
    } else {
        stopVideoPlayback();
    }
}

void FileListWidget::onVideoPositionChanged(qint64 position)
{
    if (!m_isSliderPressed && m_currentDuration > 0) {
        int progress = (position * 100) / m_currentDuration;
        m_videoSlider->setValue(progress);

        QTime currentTime((position / 3600000) % 60, (position / 60000) % 60,
                          (position / 1000) % 60, position % 1000);
        QTime totalTime((m_currentDuration / 3600000) % 60, (m_currentDuration / 60000) % 60,
                        (m_currentDuration / 1000) % 60, m_currentDuration % 1000);
        m_timeLabel->setText(currentTime.toString("hh:mm:ss") + " / " + totalTime.toString("hh:mm:ss"));
    }
}

void FileListWidget::onVideoDurationChanged(qint64 duration)
{
    m_currentDuration = duration;
    m_videoSlider->setEnabled(duration > 0);
}

void FileListWidget::onVideoSliderMoved(int position)
{
    if (m_currentDuration > 0) {
        qint64 newPosition = (position * m_currentDuration) / 100;
        m_mediaPlayer->setPosition(newPosition);
    }
}

void FileListWidget::onVideoError(QMediaPlayer::Error error)
{
    qDebug() << "Media player error:" << error << m_mediaPlayer->errorString();
    QMessageBox::warning(this, "播放错误",
                         QString("视频播放出错: %1").arg(m_mediaPlayer->errorString()));
}


void FileListWidget::playVideoWithToken(const QString &streamUrl, const QString &fileName)
{
    qDebug() << "FileListWidget: playVideoWithToken - URL:" << streamUrl;

    // 如果已有播放器，先清理
    if (m_mediaPlayer) {
        m_mediaPlayer->stop();
        delete m_mediaPlayer;
        m_mediaPlayer = nullptr;
    }

    if (m_audioOutput) {
        delete m_audioOutput;
        m_audioOutput = nullptr;
    }

    // 创建播放器组件
    m_mediaPlayer = new QMediaPlayer(this);
    m_audioOutput = new QAudioOutput(this);
    m_mediaPlayer->setAudioOutput(m_audioOutput);

    m_videoWidget = new QVideoWidget();

    // 创建播放对话框
    m_videoDialog = new QDialog(this);
    m_videoDialog->setWindowTitle("视频播放 - " + fileName);
    m_videoDialog->resize(900, 700);
    m_videoDialog->setAttribute(Qt::WA_DeleteOnClose);

    // 连接对话框的关闭事件
    connect(m_videoDialog, &QDialog::finished, this, [this]() {
        qDebug() << "Video dialog closed, stopping player";
        stopVideoPlayback();
    });

    QVBoxLayout *mainLayout = new QVBoxLayout(m_videoDialog);
    mainLayout->setContentsMargins(5, 5, 5, 5);
    mainLayout->setSpacing(5);

    // 视频显示区域
    m_videoWidget->setMinimumSize(880, 500);
    mainLayout->addWidget(m_videoWidget, 1);

    // 控制栏
    QHBoxLayout *controlLayout = new QHBoxLayout();

    // 播放/暂停按钮
    m_playPauseBtn = new QPushButton();
    m_playPauseBtn->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    m_playPauseBtn->setFixedSize(30, 30);

    // 停止按钮
    QPushButton *stopBtn = new QPushButton();
    stopBtn->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
    stopBtn->setFixedSize(30, 30);

    // 全屏按钮（新增）
    QPushButton *fullScreenBtn = new QPushButton();
    fullScreenBtn->setIcon(style()->standardIcon(QStyle::SP_TitleBarMaxButton));
    fullScreenBtn->setFixedSize(30, 30);
    fullScreenBtn->setToolTip("全屏");

    // 进度条
    m_videoSlider = new QSlider(Qt::Horizontal);
    m_videoSlider->setRange(0, 100);
    m_videoSlider->setEnabled(false);

    // 时间标签
    m_timeLabel = new QLabel("00:00 / 00:00");
    m_timeLabel->setFixedWidth(120);

    // 音量控制
    QSlider *volumeSlider = new QSlider(Qt::Horizontal);
    volumeSlider->setRange(0, 100);
    volumeSlider->setValue(50);
    volumeSlider->setFixedWidth(80);

    controlLayout->addWidget(m_playPauseBtn);
    controlLayout->addWidget(stopBtn);
    controlLayout->addWidget(fullScreenBtn);  // 添加全屏按钮
    controlLayout->addWidget(m_videoSlider, 1);
    controlLayout->addWidget(m_timeLabel);
    controlLayout->addWidget(volumeSlider);

    mainLayout->addLayout(controlLayout);

    // 播放/暂停按钮的切换逻辑
    connect(m_playPauseBtn, &QPushButton::clicked, this, [this]() {
        if (!m_mediaPlayer) return;

        if (m_mediaPlayer->playbackState() == QMediaPlayer::PlayingState) {
            m_mediaPlayer->pause();
            m_playPauseBtn->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
            qDebug() << "Video paused";
        } else {
            m_mediaPlayer->play();
            m_playPauseBtn->setIcon(style()->standardIcon(QStyle::SP_MediaPause));
            qDebug() << "Video played";
        }
    });

    // 停止按钮
    connect(stopBtn, &QPushButton::clicked, this, &FileListWidget::onVideoStop);

    // ============ 全屏按钮功能 ============
    connect(fullScreenBtn, &QPushButton::clicked, this, [this, fullScreenBtn]() {
        if (!m_videoDialog) return;

        if (m_videoDialog->isFullScreen()) {
            // 退出全屏
            m_videoDialog->showNormal();
            fullScreenBtn->setIcon(style()->standardIcon(QStyle::SP_TitleBarMaxButton));
            fullScreenBtn->setToolTip("全屏");

            // 恢复窗口大小
            m_videoDialog->resize(900, 700);

            // 显示控制栏（如果之前隐藏了）
            QLayout *layout = m_videoDialog->layout();
            if (layout && layout->count() > 1) {
                QLayoutItem *item = layout->itemAt(1);
                if (item && item->layout()) {
                    item->layout()->setEnabled(true);
                }
            }
        } else {
            // 进入全屏
            m_videoDialog->showFullScreen();
            fullScreenBtn->setIcon(style()->standardIcon(QStyle::SP_TitleBarCloseButton));
            fullScreenBtn->setToolTip("退出全屏");


            // 这里保持控制栏可见
        }
    });
    // ============================================

    // 音量控制
    connect(volumeSlider, &QSlider::valueChanged, this, [this](int value) {
        if (m_audioOutput) {
            m_audioOutput->setVolume(value / 100.0);
        }
    });

    connect(m_videoSlider, &QSlider::sliderPressed, [this]() {
        m_isSliderPressed = true;
    });

    connect(m_videoSlider, &QSlider::sliderReleased, [this]() {
        m_isSliderPressed = false;
        if (m_mediaPlayer && m_currentDuration > 0) {
            qint64 newPosition = (m_videoSlider->value() * m_currentDuration) / 100;
            m_mediaPlayer->setPosition(newPosition);
        }
    });

    connect(m_videoSlider, &QSlider::valueChanged, [this](int value) {
        if (m_isSliderPressed && m_currentDuration > 0) {
            qint64 position = (value * m_currentDuration) / 100;
            QTime currentTime((position / 3600000) % 60, (position / 60000) % 60,
                              (position / 1000) % 60, position % 1000);
            QTime totalTime((m_currentDuration / 3600000) % 60, (m_currentDuration / 60000) % 60,
                            (m_currentDuration / 1000) % 60, m_currentDuration % 1000);
            m_timeLabel->setText(currentTime.toString("hh:mm:ss") + " / " + totalTime.toString("hh:mm:ss"));
        }
    });

    // 播放器信号
    connect(m_mediaPlayer, &QMediaPlayer::positionChanged, this, &FileListWidget::onVideoPositionChanged);
    connect(m_mediaPlayer, &QMediaPlayer::durationChanged, this, &FileListWidget::onVideoDurationChanged);

    // 播放状态变化时更新按钮图标
    connect(m_mediaPlayer, &QMediaPlayer::playbackStateChanged, this, [this]() {
        if (m_mediaPlayer->playbackState() == QMediaPlayer::PlayingState) {
            m_playPauseBtn->setIcon(style()->standardIcon(QStyle::SP_MediaPause));
        } else {
            m_playPauseBtn->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
        }
    });

    connect(m_mediaPlayer, &QMediaPlayer::errorOccurred, this, &FileListWidget::onVideoError);

    // 设置视频输出
    m_mediaPlayer->setVideoOutput(m_videoWidget);

    // 设置媒体源并开始播放
    m_mediaPlayer->setSource(QUrl(streamUrl));
    m_mediaPlayer->play();

    // 显示对话框
    m_videoDialog->show();
}


void FileListWidget::stopVideoPlayback()
{
    qDebug() << "FileListWidget: Stopping video playback";

    if (m_mediaPlayer) {
        // 断开所有信号连接，防止在停止过程中触发事件
        m_mediaPlayer->disconnect();
        m_mediaPlayer->stop();

        // 清空源
        m_mediaPlayer->setSource(QUrl());

        // 删除播放器（使用 deleteLater 确保安全）
        m_mediaPlayer->deleteLater();
        m_mediaPlayer = nullptr;
    }

    if (m_audioOutput) {
        m_audioOutput->deleteLater();
        m_audioOutput = nullptr;
    }

    if (m_videoWidget) {
        m_videoWidget->deleteLater();
        m_videoWidget = nullptr;
    }

    // 重置相关变量
    m_currentDuration = 0;
    m_isSliderPressed = false;

    qDebug() << "FileListWidget: Video playback stopped";
}



void FileListWidget::startResumableUpload(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, "错误", "无法打开文件");
        return;
    }

    qint64 fileSize = file.size();
    QString fileName = QFileInfo(filePath).fileName();  // 获取原始文件名
    file.close();

    qDebug() << "Starting resumable upload for file:" << fileName << "size:" << fileSize;

    // 不预先生成会话ID，让服务器返回
    QString tempSessionId = "temp_" + QUuid::createUuid().toString().remove('-').remove('{').remove('}');

    // 创建上传会话，保存原始文件名
    UploadSession session;
    session.sessionId = tempSessionId;
    session.filename = fileName;  // 保存原始文件名
    session.filePath = filePath;
    session.totalSize = fileSize;
    session.receivedSize = 0;
    session.isPaused = false;
    session.isActive = true;
    session.file = new QFile(filePath);
    session.currentReply = nullptr;
    session.progressTimer = new QTimer(this);

    m_uploadSessions[tempSessionId] = session;
    m_currentSessionId = tempSessionId;

    // 显示进度条
    uploadProgressBar->setRange(0, 100);
    uploadProgressBar->setValue(0);
    uploadProgressBar->show();
    pauseUploadBtn->show();
    resumeUploadBtn->hide();

    // 连接进度定时器
    connect(session.progressTimer, &QTimer::timeout, [this, tempSessionId]() {
        updateUploadProgress(tempSessionId);
    });
    session.progressTimer->start(1000);

    // 开始上传第一个块
    uploadNextChunk(tempSessionId);
}


void FileListWidget::uploadNextChunk(const QString &sessionId)
{
    if (!m_uploadSessions.contains(sessionId)) return;

    UploadSession &session = m_uploadSessions[sessionId];

    if (session.isPaused || !session.isActive) return;

    // 检查文件是否有效
    if (!session.file) {
        qDebug() << "Upload file is null for session:" << sessionId;
        return;
    }

    // 文件首次打开或需要重新打开
    if (!session.file->isOpen()) {
        if (!session.file->open(QIODevice::ReadOnly)) {
            QString errorMsg = QString("无法打开文件进行上传: %1").arg(session.file->errorString());
            qDebug() << errorMsg;
            QMessageBox::warning(this, "错误", errorMsg);
            return;
        }
        qDebug() << "File opened for upload, current size:" << session.file->size();
    }

    // 定位到已接收的位置
    if (!session.file->seek(session.receivedSize)) {
        qDebug() << "Failed to seek in file at position:" << session.receivedSize;
        session.file->close();
        return;
    }

    // 读取下一个块（保持1MB）
    const qint64 CHUNK_SIZE = 1024 * 1024; // 1MB
    qint64 bytesToRead = qMin(CHUNK_SIZE, session.totalSize - session.receivedSize);

    // 如果剩余大小小于块大小，读取剩余部分
    if (bytesToRead <= 0) {
        qDebug() << "No more data to read for session:" << sessionId;
        return;
    }

    QByteArray chunkData = session.file->read(bytesToRead);

    // 检查读取是否成功
    if (chunkData.size() != bytesToRead) {
        qDebug() << "Failed to read complete chunk, read:" << chunkData.size()
                 << "expected:" << bytesToRead;
        // 不关闭文件，可能只是临时错误
        return;
    }

    // 不关闭文件，保持打开状态以提高性能
    // session.file->close(); // 已移除这行

    qDebug() << "Prepared chunk for upload - session:" << sessionId
             << "position:" << session.receivedSize
             << "size:" << chunkData.size() << "bytes"
             << "total:" << session.totalSize
             << "progress:" << (session.receivedSize * 100 / session.totalSize) << "%";

    // 创建请求
    QUrl url(baseUrl + "/api/upload");
    QNetworkRequest request(url);
    request.setRawHeader("Authorization", ("Bearer " + authToken).toUtf8());
    request.setTransferTimeout(30000); // 30秒超时

    // 第一次上传使用 multipart/form-data 格式
    if (session.receivedSize == 0) {
        // 第一次上传，使用 multipart/form-data 传递文件名
        QHttpMultiPart *multiPart = new QHttpMultiPart(QHttpMultiPart::FormDataType);

        QHttpPart filePart;
        filePart.setHeader(QNetworkRequest::ContentTypeHeader, QVariant("application/octet-stream"));
        filePart.setHeader(QNetworkRequest::ContentDispositionHeader,
                           QVariant("form-data; name=\"file\"; filename=\"" + session.filename + "\""));
        filePart.setBody(chunkData);
        multiPart->append(filePart);

        // 添加文件总大小头，让服务器知道完整文件大小
        request.setRawHeader("X-File-Size", QString::number(session.totalSize).toUtf8());

        QNetworkReply *reply = networkManager->post(request, multiPart);
        multiPart->setParent(reply);
        session.currentReply = reply;

        qDebug() << "First upload chunk - using multipart, filename:" << session.filename
                 << "total size:" << session.totalSize << "bytes";
    } else {
        // 续传，使用 application/octet-stream 并带会话信息
        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/octet-stream");
        request.setRawHeader("X-Session-Id", sessionId.toUtf8());
        request.setRawHeader("Content-Range",
                             QString("bytes %1-%2/%3")
                                 .arg(session.receivedSize)
                                 .arg(session.receivedSize + chunkData.size() - 1)
                                 .arg(session.totalSize).toUtf8());

        QNetworkReply *reply = networkManager->post(request, chunkData);
        session.currentReply = reply;

        qDebug() << "Resume upload - session:" << sessionId
                 << "range:" << session.receivedSize << "-"
                 << session.receivedSize + chunkData.size() - 1
                 << "total:" << session.totalSize;
    }

    // 连接请求完成信号
    connect(session.currentReply, &QNetworkReply::finished, [this, sessionId]() {
        if (m_uploadSessions.contains(sessionId)) {
            UploadSession &s = m_uploadSessions[sessionId];
            if (s.currentReply) {
                handleUploadChunkReply(s.currentReply, sessionId);
            }
        }
    });

    // 上传进度监控，实时更新进度条并显示文件大小
    connect(session.currentReply, &QNetworkReply::uploadProgress, [this, sessionId](qint64 bytesSent, qint64 bytesTotal) {
        Q_UNUSED(bytesTotal);
        if (!m_uploadSessions.contains(sessionId)) return;

        UploadSession &session = m_uploadSessions[sessionId];

        // 实时更新进度条
        qint64 currentTotal = session.receivedSize + bytesSent;
        int currentProgress = (currentTotal * 100) / session.totalSize;
        uploadProgressBar->setValue(currentProgress);

        // 更新进度条文本，显示已上传/总大小
        QString progressText = QString("%1% (%2 MB / %3 MB)")
                                   .arg(currentProgress)
                                   .arg(currentTotal / (1024.0 * 1024.0), 0, 'f', 2)
                                   .arg(session.totalSize / (1024.0 * 1024.0), 0, 'f', 2);
        uploadProgressBar->setFormat(progressText);

        // 速度监控
        static QMap<QString, qint64> lastSpeedCheck;
        static QMap<QString, qint64> lastBytesSent;

        qint64 now = QDateTime::currentMSecsSinceEpoch();

        if (lastSpeedCheck.contains(sessionId) && lastBytesSent.contains(sessionId)) {
            qint64 timeDiff = now - lastSpeedCheck[sessionId];
            qint64 bytesDiff = bytesSent - lastBytesSent[sessionId];

            if (timeDiff >= 1000) { // 每秒计算一次
                double speed = bytesDiff * 1000.0 / timeDiff; // 字节/秒
                qDebug() << "Upload speed for session" << sessionId << ":"
                         << QString::number(speed / 1024.0, 'f', 2) << "KB/s";

                lastSpeedCheck[sessionId] = now;
                lastBytesSent[sessionId] = bytesSent;
            }
        } else {
            lastSpeedCheck[sessionId] = now;
            lastBytesSent[sessionId] = bytesSent;
        }
    });

    // 连接错误处理
    connect(session.currentReply, &QNetworkReply::errorOccurred, [this, sessionId](QNetworkReply::NetworkError error) {
        qDebug() << "Upload error for session" << sessionId << ":" << error;
        // 错误处理在 handleUploadChunkReply 中完成
    });
}

void FileListWidget::handleUploadChunkReply(QNetworkReply *reply, const QString &sessionId)
{
    reply->deleteLater();

    if (!m_uploadSessions.contains(sessionId)) {
        qDebug() << "Upload session not found:" << sessionId;
        return;
    }

    UploadSession &session = m_uploadSessions[sessionId];
    session.currentReply = nullptr;

    if (reply->error() != QNetworkReply::NoError) {
        qDebug() << "Upload chunk error:" << reply->errorString();
        qDebug() << "HTTP status code:" << reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

        // 检查是否是位置不匹配错误 (409 Conflict)
        if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 409) {
            // 从服务器获取当前已接收大小
            QByteArray responseData = reply->readAll();
            qDebug() << "Error response data:" << responseData;

            QJsonParseError error;
            QJsonDocument doc = QJsonDocument::fromJson(responseData, &error);

            if (error.error == QJsonParseError::NoError && doc.isObject()) {
                QJsonObject obj = doc.object();
                if (obj.contains("data")) {
                    QJsonObject data = obj["data"].toObject();
                    qint64 serverReceived = data["receivedSize"].toVariant().toLongLong();
                    if (serverReceived > 0) {
                        session.receivedSize = serverReceived;
                        qDebug() << "Updated received size from server:" << serverReceived;

                        // 更新进度条
                        int progress = (session.receivedSize * 100) / session.totalSize;
                        uploadProgressBar->setValue(progress);

                        // **更新进度条文本**
                        QString progressText = QString("%1% (%2 MB / %3 MB)")
                                                   .arg(progress)
                                                   .arg(session.receivedSize / (1024.0 * 1024.0), 0, 'f', 2)
                                                   .arg(session.totalSize / (1024.0 * 1024.0), 0, 'f', 2);
                        uploadProgressBar->setFormat(progressText);
                    }
                }
            }
        }

        // 如果不是暂停状态，尝试重试
        if (!session.isPaused) {
            qDebug() << "Retrying upload chunk in 2 seconds...";
            QTimer::singleShot(2000, [this, sessionId]() {
                uploadNextChunk(sessionId);
            });
        }
        return;
    }

    // 解析响应
    QByteArray data = reply->readAll();
    qDebug() << "Upload response:" << data;

    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);

    if (error.error != QJsonParseError::NoError) {
        qDebug() << "JSON parse error:" << error.errorString();
        return;
    }

    if (!doc.isObject()) {
        qDebug() << "Response is not a JSON object";
        return;
    }

    QJsonObject obj = doc.object();
    if (obj["code"].toInt() != 200) {
        qDebug() << "Server returned error code:" << obj["code"].toInt() << "message:" << obj["message"].toString();
        return;
    }

    QJsonObject result = obj["data"].toObject();

    // 检查是否有新的会话ID（第一次上传时返回）
    if (result.contains("sessionId") && result["sessionId"].toString() != sessionId) {
        QString newSessionId = result["sessionId"].toString();
        qDebug() << "Received new session ID:" << newSessionId;

        // 从响应中获取原始文件名**
        QString originalFilename = result["filename"].toString();
        qDebug() << "Original filename from server:" << originalFilename;

        // 创建更新后的会话，保留原始文件名
        UploadSession updatedSession = session;
        if (!originalFilename.isEmpty() && originalFilename != "uploaded_file.dat") {
            updatedSession.filename = originalFilename;
            qDebug() << "Updated filename to:" << originalFilename;
        }

        // 更新会话ID
        m_uploadSessions[newSessionId] = updatedSession;
        m_uploadSessions.remove(sessionId);
        m_currentSessionId = newSessionId;

        // 获取新会话的引用
        UploadSession &newSession = m_uploadSessions[newSessionId];

        // 更新已接收大小
        if (result.contains("receivedSize")) {
            qint64 received = result["receivedSize"].toVariant().toLongLong();
            newSession.receivedSize = received;
            qDebug() << "Updated received size:" << received;
        } else if (result.contains("received")) {
            qint64 received = result["received"].toVariant().toLongLong();
            newSession.receivedSize = received;
            qDebug() << "Updated received size:" << received;
        }

        // 更新总大小（如果有）
        if (result.contains("total")) {
            qint64 total = result["total"].toVariant().toLongLong();
            if (total > newSession.totalSize) {
                newSession.totalSize = total;
                qDebug() << "Updated total size:" << total;
            }
        }

        // 检查 complete 标志
        bool complete = false;
        if (result.contains("complete")) {
            complete = result["complete"].toBool();
        }

        // 更新进度条
        int progress = (newSession.receivedSize * 100) / newSession.totalSize;
        uploadProgressBar->setValue(progress);

        // 显示文件大小
        QString progressText = QString("%1% (%2 MB / %3 MB)")
                                   .arg(progress)
                                   .arg(newSession.receivedSize / (1024.0 * 1024.0), 0, 'f', 2)
                                   .arg(newSession.totalSize / (1024.0 * 1024.0), 0, 'f', 2);
        uploadProgressBar->setFormat(progressText);

        qDebug() << "Upload progress:" << progress << "%"
                 << "(" << newSession.receivedSize << "/" << newSession.totalSize << ")"
                 << "complete:" << complete;

        if (complete) {
            // 上传完成
            qDebug() << "Upload completed for file:" << newSession.filename;

            newSession.isActive = false;
            if (newSession.progressTimer) {
                newSession.progressTimer->stop();
            }

            // 关闭并清理文件
            if (newSession.file && newSession.file->isOpen()) {
                newSession.file->close();
            }

            uploadProgressBar->hide();
            pauseUploadBtn->hide();
            resumeUploadBtn->hide();

            QMessageBox::information(this, "上传完成",
                                     QString("文件 %1 上传成功\n大小: %2 MB")
                                         .arg(newSession.filename)
                                         .arg(newSession.totalSize / (1024.0 * 1024.0), 0, 'f', 2));

            m_uploadSessions.remove(newSessionId);
            refreshFileList();
        } else {
            // 继续上传下一块
            qDebug() << "Continuing upload for next chunk...";
            uploadNextChunk(newSessionId);
        }
    }
    else if (result.contains("received")) {
        // 续传响应
        qint64 received = result["received"].toVariant().toLongLong();
        session.receivedSize = received;

        // 如果响应中有文件名，更新会话中的文件名
        if (result.contains("filename")) {
            QString respFilename = result["filename"].toString();
            if (!respFilename.isEmpty() && respFilename != "uploaded_file.dat") {
                session.filename = respFilename;
                qDebug() << "Updated filename from server:" << respFilename;
            }
        }

        // 更新总大小（如果有）
        if (result.contains("total")) {
            qint64 total = result["total"].toVariant().toLongLong();
            if (total > session.totalSize) {
                session.totalSize = total;
                qDebug() << "Updated total size:" << total;
            }
        }

        // 检查 complete 标志
        bool complete = false;
        if (result.contains("complete")) {
            complete = result["complete"].toBool();
        }

        // 更新进度条
        int progress = (session.receivedSize * 100) / session.totalSize;
        uploadProgressBar->setValue(progress);

        // 显示文件大小
        QString progressText = QString("%1% (%2 MB / %3 MB)")
                                   .arg(progress)
                                   .arg(session.receivedSize / (1024.0 * 1024.0), 0, 'f', 2)
                                   .arg(session.totalSize / (1024.0 * 1024.0), 0, 'f', 2);
        uploadProgressBar->setFormat(progressText);

        qDebug() << "Upload progress:" << progress << "%"
                 << "(" << session.receivedSize << "/" << session.totalSize << ")"
                 << "complete:" << complete;

        if (complete) {
            // 上传完成
            qDebug() << "Upload completed for file:" << session.filename;

            session.isActive = false;
            if (session.progressTimer) {
                session.progressTimer->stop();
            }

            // 关闭并清理文件
            if (session.file && session.file->isOpen()) {
                session.file->close();
            }

            uploadProgressBar->hide();
            pauseUploadBtn->hide();
            resumeUploadBtn->hide();

            QMessageBox::information(this, "上传完成",
                                     QString("文件 %1 上传成功\n大小: %2 MB")
                                         .arg(session.filename)
                                         .arg(session.totalSize / (1024.0 * 1024.0), 0, 'f', 2));

            m_uploadSessions.remove(sessionId);
            refreshFileList();
        } else {
            // 继续上传下一块
            qDebug() << "Continuing upload for next chunk...";
            uploadNextChunk(sessionId);
        }
    } else {
        qDebug() << "Unexpected response format:" << result.keys();
    }
}

void FileListWidget::pauseUpload(const QString &sessionId)
{
    if (!m_uploadSessions.contains(sessionId)) return;

    UploadSession &session = m_uploadSessions[sessionId];
    session.isPaused = true;

    if (session.currentReply) {
        session.currentReply->abort();
        session.currentReply = nullptr;
    }

    // 通知服务器暂停
    QUrl url(baseUrl + "/api/upload/pause/" + sessionId);
    QNetworkRequest request(url);
    request.setRawHeader("Authorization", ("Bearer " + authToken).toUtf8());
    networkManager->post(request, QByteArray());

    pauseUploadBtn->hide();
    resumeUploadBtn->show();
}

void FileListWidget::resumeUpload(const QString &sessionId)
{
    if (!m_uploadSessions.contains(sessionId)) return;

    UploadSession &session = m_uploadSessions[sessionId];
    session.isPaused = false;

    pauseUploadBtn->show();
    resumeUploadBtn->hide();

    // 继续上传
    uploadNextChunk(sessionId);
}

void FileListWidget::updateUploadProgress(const QString &sessionId)
{
    if (!m_uploadSessions.contains(sessionId)) return;

    // 可以从服务器查询最新进度
    // UploadSession &session = m_uploadSessions[sessionId]; // 这行可以注释掉或删除

    QUrl url(baseUrl + "/api/upload/progress/" + sessionId);
    QNetworkRequest request(url);
    request.setRawHeader("Authorization", ("Bearer " + authToken).toUtf8());

    QNetworkReply *reply = networkManager->get(request);
    connect(reply, &QNetworkReply::finished, [this, reply, sessionId]() {
        if (reply->error() == QNetworkReply::NoError) {
            QByteArray data = reply->readAll();
            QJsonDocument doc = QJsonDocument::fromJson(data);
            if (doc.isObject()) {
                QJsonObject obj = doc.object();
                if (obj["code"].toInt() == 200) {
                    QJsonObject result = obj["data"].toObject();
                    qint64 received = result["receivedSize"].toVariant().toLongLong();
                    qint64 total = result["totalSize"].toVariant().toLongLong();

                    if (m_uploadSessions.contains(sessionId)) {
                        m_uploadSessions[sessionId].receivedSize = received;
                        int progress = (received * 100) / total;
                        uploadProgressBar->setValue(progress);

                        // 文件大小显示
                        QString progressText = QString("%1% (%2 MB / %3 MB)")
                                                   .arg(progress)
                                                   .arg(received / (1024.0 * 1024.0), 0, 'f', 2)
                                                   .arg(total / (1024.0 * 1024.0), 0, 'f', 2);
                        uploadProgressBar->setFormat(progressText);
                    }
                }
            }
        }
        reply->deleteLater();
    });
}

void FileListWidget::startResumableDownload(const QString &fileName, const QString &savePath)
{
    // 检查是否已经有下载会话（包括自动恢复的）
    if (m_downloadSessions.contains(fileName)) {
        qDebug() << "[Download] Download already in progress for:" << fileName;
        QMessageBox::information(this, "提示",
                                 QString("文件 '%1' 正在下载中，请勿重复操作").arg(fileName));
        return;
    }

    QString partialPath = savePath + ".part";
    qint64 existingSize = 0;
    bool needResume = false;

    // 检查是否有未完成的 .part 文件
    if (QFile::exists(partialPath)) {
        QFileInfo partInfo(partialPath);
        existingSize = partInfo.size();

        if (existingSize > 0) {
            needResume = true;
            int ret = QMessageBox::question(this, "发现未完成的下载",
                                            QString("文件 '%1' 已有 %2 MB 的下载数据，是否继续下载？")
                                                .arg(fileName)
                                                .arg(existingSize / (1024.0 * 1024.0), 0, 'f', 2),
                                            QMessageBox::Yes | QMessageBox::No);

            if (ret == QMessageBox::No) {
                QFile::remove(partialPath);
                existingSize = 0;
                needResume = false;
            }
        }
    }

    // 获取文件总大小
    QListWidgetItem *item = fileListWidget->item(selectedRow);
    if (!item) return;
    qint64 fileSize = item->data(Qt::UserRole + 2).toLongLong();

    // 打开文件
    QFile *file = new QFile(partialPath);
    QIODevice::OpenMode mode = (existingSize > 0) ? QIODevice::Append : QIODevice::WriteOnly;

    if (!file->open(mode)) {
        QMessageBox::warning(this, "错误", QString("无法创建文件: %1").arg(file->errorString()));
        delete file;
        return;
    }

    // 创建下载会话
    DownloadSession session;
    session.filename = fileName;
    session.savePath = savePath;
    session.totalSize = fileSize;
    session.receivedSize = existingSize;
    session.isPaused = false;
    session.isActive = true;
    session.currentReply = nullptr;
    session.file = file;

    m_downloadSessions[fileName] = session;




    //  保存会话信息到本地
    saveDownloadSession(fileName, savePath, existingSize, fileSize);
    qDebug() << "[Download] Session saved to:" << getSessionsFilePath();

    // 显示进度条...
    downloadProgressBar->setRange(0, 100);
    int progress = (existingSize * 100) / fileSize;
    downloadProgressBar->setValue(progress);
    downloadProgressBar->setFormat(QString("%1% (%2 MB / %3 MB)")
                                       .arg(progress)
                                       .arg(existingSize / (1024.0 * 1024.0), 0, 'f', 2)
                                       .arg(fileSize / (1024.0 * 1024.0), 0, 'f', 2));
    downloadProgressBar->show();
    pauseDownloadBtn->show();
    resumeDownloadBtn->hide();

    // 开始下载
    downloadNextRange(fileName);
}

void FileListWidget::downloadNextRange(const QString &fileName)
{
    if (!m_downloadSessions.contains(fileName)) return;

    DownloadSession &session = m_downloadSessions[fileName];

    // 检查是否暂停或未激活
    if (session.isPaused || !session.isActive) return;

    // 检查文件是否有效
    if (!session.file) {
        qDebug() << "Download file is null for" << fileName;
        return;
    }

    if (!session.file->isOpen()) {
        qDebug() << "Download file is not open for" << fileName;
        return;
    }

    // 检查是否已经下载完成
    if (session.receivedSize >= session.totalSize) {
        qDebug() << "Download already completed for" << fileName;
        handleDownloadCompletion(fileName);
        return;
    }

    // 计算下一个要下载的区间
    qint64 start = session.receivedSize;
    qint64 end = qMin(start + DOWNLOAD_CHUNK_SIZE - 1, session.totalSize - 1);

    // 确保不超过文件大小
    if (start > session.totalSize - 1) {
        qDebug() << "Invalid start position:" << start << "for file size:" << session.totalSize;
        return;
    }

    // 每10个块输出一次日志
    static QMap<QString, int> blockCounter;
    blockCounter[fileName]++;
    if (blockCounter[fileName] % 10 == 1) {
        int progress = (session.receivedSize * 100) / session.totalSize;
        qDebug() << "Downloading" << fileName << "progress:" << progress << "%";
    }

    QString encodedFileName = QUrl::toPercentEncoding(fileName);
    QUrl url(baseUrl + "/api/download/" + encodedFileName);

    QNetworkRequest request(url);
    request.setRawHeader("Authorization", ("Bearer " + authToken).toUtf8());
    request.setRawHeader("Range", QString("bytes=%1-%2").arg(start).arg(end).toUtf8());
    request.setTransferTimeout(30000); // 30秒超时

    // 如果之前有未完成的请求，先清理
    if (session.currentReply) {
        session.currentReply->disconnect();
        session.currentReply->abort();
        session.currentReply->deleteLater();
        session.currentReply = nullptr;
    }

    QNetworkReply *reply = networkManager->get(request);
    session.currentReply = reply;

    // 用于累积数据的缓冲区
    QByteArray *buffer = new QByteArray();

    // readyRead 连接
    connect(reply, &QNetworkReply::readyRead, [this, reply, fileName, buffer]() {
        if (!m_downloadSessions.contains(fileName)) {
            reply->abort();
            return;
        }

        DownloadSession &session = m_downloadSessions[fileName];
        if (session.isPaused) {
            reply->abort();
            return;
        }

        // 累积数据
        buffer->append(reply->readAll());
    });

    // finished 连接
    connect(reply, &QNetworkReply::finished, [this, reply, fileName, buffer]() {
        // 先标记回复已完成
        reply->deleteLater();

        if (!m_downloadSessions.contains(fileName)) {
            delete buffer;
            return;
        }

        DownloadSession &session = m_downloadSessions[fileName];
        session.currentReply = nullptr;

        // 如果已暂停，不处理这个回复
        if (session.isPaused) {
            delete buffer;
            return;
        }

        if (reply->error() != QNetworkReply::NoError) {
            // 如果是用户取消的操作，不重试
            if (reply->error() == QNetworkReply::OperationCanceledError) {
                qDebug() << "Download cancelled for" << fileName;
                delete buffer;
                return;
            }

            qDebug() << "Download error for" << fileName << ":" << reply->errorString();
            delete buffer;

            // 如果不是暂停状态，稍后重试
            if (!session.isPaused) {
                QTimer::singleShot(3000, [this, fileName]() {
                    if (m_downloadSessions.contains(fileName) &&
                        !m_downloadSessions[fileName].isPaused) {
                        downloadNextRange(fileName);
                    }
                });
            }
            return;
        }

        // 检查HTTP状态码
        int httpCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (httpCode != 200 && httpCode != 206) {
            qDebug() << "Unexpected HTTP status code for" << fileName << ":" << httpCode;
            delete buffer;

            if (!session.isPaused) {
                QTimer::singleShot(3000, [this, fileName]() {
                    if (m_downloadSessions.contains(fileName) &&
                        !m_downloadSessions[fileName].isPaused) {
                        downloadNextRange(fileName);
                    }
                });
            }
            return;
        }

        // 写入数据
        if (session.file && session.file->isOpen()) {
            qint64 bytesWritten = session.file->write(*buffer);
            if (bytesWritten == buffer->size()) {
                session.receivedSize += bytesWritten;
                session.file->flush();

                // 更新进度
                updateDownloadProgress(fileName);

                // 检查是否下载完成
                if (session.receivedSize >= session.totalSize) {
                    handleDownloadCompletion(fileName);
                } else if (!session.isPaused) {
                    // 继续下载下一块
                    downloadNextRange(fileName);
                }
            } else {
                qDebug() << "Failed to write all data, wrote:" << bytesWritten
                         << "expected:" << buffer->size();
                delete buffer;

                if (!session.isPaused) {
                    QTimer::singleShot(3000, [this, fileName]() {
                        if (m_downloadSessions.contains(fileName) &&
                            !m_downloadSessions[fileName].isPaused) {
                            downloadNextRange(fileName);
                        }
                    });
                }
            }
        } else {
            qDebug() << "File is not open for writing" << fileName;
            delete buffer;
        }
    });

    // errorOccurred 连接
    connect(reply, &QNetworkReply::errorOccurred, [this, reply, fileName, buffer](QNetworkReply::NetworkError error) {
        // 避免重复处理
        reply->disconnect();

        if (error == QNetworkReply::OperationCanceledError) {
            qDebug() << "Download cancelled for" << fileName;
        } else {
            qDebug() << "Download error for" << fileName << ":" << reply->errorString();
        }

        delete buffer;
    });

    // 下载进度连接
    connect(reply, &QNetworkReply::downloadProgress, [this, fileName](qint64 bytesReceived, qint64 bytesTotal) {
        Q_UNUSED(bytesTotal);
        if (!m_downloadSessions.contains(fileName)) return;

        DownloadSession &session = m_downloadSessions[fileName];
        if (session.isPaused) return;

        // 每接收 5MB 更新一次日志
        static QMap<QString, qint64> lastLoggedSize;
        qint64 currentTotal = session.receivedSize + bytesReceived;

        if (!lastLoggedSize.contains(fileName) ||
            currentTotal - lastLoggedSize[fileName] >= 5 * 1024 * 1024) {
            int progress = (currentTotal * 100) / session.totalSize;
            qDebug() << "Download progress for" << fileName << ":"
                     << progress << "%";
            lastLoggedSize[fileName] = currentTotal;
        }

        // 更新进度条
        int progress = (currentTotal * 100) / session.totalSize;
        downloadProgressBar->setValue(progress);

        QString progressText = QString("%1% (%2 MB / %3 MB)")
                                   .arg(progress)
                                   .arg(currentTotal / (1024.0 * 1024.0), 0, 'f', 2)
                                   .arg(session.totalSize / (1024.0 * 1024.0), 0, 'f', 2);
        downloadProgressBar->setFormat(progressText);
    });
}

void FileListWidget::handleDownloadRangeReply(QNetworkReply *reply, const QString &fileName, QByteArray *buffer)
{
    reply->deleteLater();

    if (!m_downloadSessions.contains(fileName)) {
        delete buffer;
        return;
    }

    DownloadSession &session = m_downloadSessions[fileName];
    session.currentReply = nullptr;

    if (reply->error() != QNetworkReply::NoError) {
        qDebug() << "Download range finished with error:" << reply->errorString();
        delete buffer;

        // 如果不是暂停状态，稍后重试
        if (!session.isPaused) {
            qDebug() << "Will retry download in 3 seconds...";
            QTimer::singleShot(3000, [this, fileName]() {
                if (m_downloadSessions.contains(fileName)) {
                    downloadNextRange(fileName);
                }
            });
        }
        return;
    }

    // 检查HTTP状态码
    int httpCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (httpCode != 200 && httpCode != 206) {
        qDebug() << "Unexpected HTTP status code:" << httpCode;
        delete buffer;

        if (!session.isPaused) {
            QTimer::singleShot(3000, [this, fileName]() {
                if (m_downloadSessions.contains(fileName)) {
                    downloadNextRange(fileName);
                }
            });
        }
        return;
    }

    // 写入数据
    if (session.file && session.file->isOpen()) {
        qint64 bytesWritten = session.file->write(*buffer);
        if (bytesWritten != buffer->size()) {
            qDebug() << "Failed to write all data to file, wrote:" << bytesWritten
                     << "expected:" << buffer->size();
        } else {
            session.receivedSize += bytesWritten;
            session.file->flush(); // 确保数据写入磁盘
        }
    }

    delete buffer;

    // 更新进度
    updateDownloadProgress(fileName);

    // 检查是否下载完成
    if (session.receivedSize >= session.totalSize) {
        handleDownloadCompletion(fileName);
    } else {
        // 继续下载下一块
        downloadNextRange(fileName);
    }
}

void FileListWidget::pauseDownload(const QString &fileName)
{
    if (!m_downloadSessions.contains(fileName)) return;

    DownloadSession &session = m_downloadSessions[fileName];
    session.isPaused = true;

    if (session.currentReply) {
        session.currentReply->abort();
        session.currentReply = nullptr;
    }

    //更新保存的进度
    saveDownloadSession(fileName, session.savePath, session.receivedSize, session.totalSize);

    // 更新UI...
    pauseDownloadBtn->hide();
    resumeDownloadBtn->show();
}

void FileListWidget::resumeDownload(const QString &fileName)
{
    if (!m_downloadSessions.contains(fileName)) return;

    DownloadSession &session = m_downloadSessions[fileName];
    session.isPaused = false;

    // 确保文件是打开的
    if (!session.file || !session.file->isOpen()) {
        QString partialPath = session.savePath + ".part";
        session.file = new QFile(partialPath);
        if (!session.file->open(QIODevice::Append)) {
            QMessageBox::warning(this, "错误", QString("无法打开文件: %1").arg(session.file->errorString()));
            return;
        }
    }

    // 更新UI...
    pauseDownloadBtn->show();
    resumeDownloadBtn->hide();

    // 继续下载
    downloadNextRange(fileName);
}


void FileListWidget::onPauseUploadClicked()
{
    if (!m_currentSessionId.isEmpty()) {
        pauseUpload(m_currentSessionId);
    }
}

void FileListWidget::onResumeUploadClicked()
{
    if (!m_currentSessionId.isEmpty()) {
        resumeUpload(m_currentSessionId);
    }
}

void FileListWidget::onPauseDownloadClicked()
{
    if (selectedRow >= 0) {
        QListWidgetItem *item = fileListWidget->item(selectedRow);
        QString fileName = item->data(Qt::UserRole).toString();
        pauseDownload(fileName);
    }
}

void FileListWidget::onResumeDownloadClicked()
{
    if (selectedRow >= 0) {
        QListWidgetItem *item = fileListWidget->item(selectedRow);
        QString fileName = item->data(Qt::UserRole).toString();
        resumeDownload(fileName);
    }
}

void FileListWidget::updateDownloadProgress(const QString &fileName)
{
    if (!m_downloadSessions.contains(fileName)) return;

    DownloadSession &session = m_downloadSessions[fileName];

    if (session.totalSize > 0) {
        int progress = (session.receivedSize * 100) / session.totalSize;
        downloadProgressBar->setValue(progress);

        // 更新进度条提示文本
        QString progressText = QString("%1% (%2 MB / %3 MB)")
                                   .arg(progress)
                                   .arg(session.receivedSize / (1024.0 * 1024.0), 0, 'f', 2)
                                   .arg(session.totalSize / (1024.0 * 1024.0), 0, 'f', 2);
        downloadProgressBar->setFormat(progressText);
    }

    qDebug() << "Download progress for" << fileName << ":"
             << session.receivedSize << "/" << session.totalSize;
}


void FileListWidget::handleDownloadCompletion(const QString &fileName)
{
    if (!m_downloadSessions.contains(fileName)) return;

    DownloadSession &session = m_downloadSessions[fileName];

    qDebug() << "[Download] Download completed for file:" << fileName;
    qDebug() << "[Download] Received:" << session.receivedSize << "Total:" << session.totalSize;

    // 中止任何正在进行的请求
    if (session.currentReply) {
        session.currentReply->disconnect();
        session.currentReply->abort();
        session.currentReply->deleteLater();
        session.currentReply = nullptr;
    }

    // 关闭文件
    if (session.file) {
        if (session.file->isOpen()) {
            session.file->flush();
            session.file->close();
        }
        delete session.file;
        session.file = nullptr;
    }

    // 重命名文件（移除.part后缀）
    QString finalPath = session.savePath;
    QString partialPath = session.savePath + ".part";

    if (QFile::exists(partialPath)) {
        // 删除已存在的目标文件
        if (QFile::exists(finalPath)) {
            QFile::remove(finalPath);
        }

        // 重命名
        if (QFile::rename(partialPath, finalPath)) {
            qDebug() << "[Download] File renamed from" << partialPath << "to" << finalPath;
        } else {
            qDebug() << "[Download] Failed to rename file from" << partialPath << "to" << finalPath;
        }
    }

    //删除保存的会话信息（从本地配置文件中删除）
    removeDownloadSession(fileName);

    // 隐藏进度条和按钮
    downloadProgressBar->hide();
    pauseDownloadBtn->hide();
    resumeDownloadBtn->hide();

    // 重置进度条
    downloadProgressBar->setValue(0);

    QMessageBox::information(this, "下载完成",
                             QString("文件 '%1' 下载成功\n保存路径: %2\n大小: %3 MB")
                                 .arg(fileName)
                                 .arg(finalPath)
                                 .arg(session.totalSize / (1024.0 * 1024.0), 0, 'f', 2));

    // 从会话中移除
    m_downloadSessions.remove(fileName);
}

bool FileListWidget::verifyDownloadedFile(const QString &fileName, const QString &filePath)
{
    if (!QFile::exists(filePath)) {
        qDebug() << "Downloaded file does not exist:" << filePath;
        return false;
    }

    QFileInfo fileInfo(filePath);
    qint64 actualSize = fileInfo.size();

    // 从会话中获取预期大小
    if (!m_downloadSessions.contains(fileName)) {
        // 如果会话已移除，使用文件系统大小
        qDebug() << "Download session not found for verification, using file system size";
        return actualSize > 0;
    }

    qint64 expectedSize = m_downloadSessions[fileName].totalSize;

    qDebug() << "Verifying downloaded file:" << filePath
             << ", actual size:" << actualSize << ", expected:" << expectedSize;

    if (actualSize != expectedSize) {
        qDebug() << "Size mismatch: actual" << actualSize << "vs expected" << expectedSize;
        return false;
    }

    // 对于特定类型的文件，可以进一步验证
    QString ext = QFileInfo(fileName).suffix().toLower();

    // 图片文件验证
    if (ext == "png" || ext == "jpg" || ext == "jpeg" || ext == "bmp" || ext == "gif") {
        QImage testImage;
        if (!testImage.load(filePath)) {
            qDebug() << "Downloaded image file is corrupted or cannot be loaded";
            return false;
        }
        qDebug() << "Image file verified, size:" << testImage.size();
    }

    // 视频文件基本验证（检查文件头）
    else if (ext == "mp4" || ext == "avi" || ext == "mkv" || ext == "mov") {
        QFile file(filePath);
        if (file.open(QIODevice::ReadOnly)) {
            QByteArray header = file.read(16); // 读取文件头
            file.close();

            // MP4文件通常以"ftyp"开头
            if (ext == "mp4" && !header.contains("ftyp")) {
                qDebug() << "MP4 file may be corrupted - missing ftyp header";
                // 不返回false，因为可能仍然可以播放
            }
        }
    }

    return true;
}


// 获取会话保存文件路径
QString FileListWidget::getSessionsFilePath()
{
    QString configDir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    QDir dir(configDir);
    if (!dir.exists()) {
        dir.mkpath(".");
    }
    return configDir + "/download_sessions.ini";
}

// 保存下载会话到本地文件
void FileListWidget::saveDownloadSession(const QString &fileName,
                                         const QString &savePath,
                                         qint64 receivedSize,
                                         qint64 totalSize)
{
    QSettings settings(getSessionsFilePath(), QSettings::IniFormat);

    settings.beginGroup(fileName);
    settings.setValue("savePath", savePath);
    settings.setValue("receivedSize", receivedSize);
    settings.setValue("totalSize", totalSize);
    settings.setValue("lastUpdate", QDateTime::currentDateTime().toString());
    settings.endGroup();

    qDebug() << "[Session] Saved download session:" << fileName << "->" << savePath;
}

// 加载所有保存的下载会话
void FileListWidget::loadDownloadSessions()
{
    QSettings settings(getSessionsFilePath(), QSettings::IniFormat);

    QStringList groups = settings.childGroups();
    qDebug() << "[Session] Loading" << groups.size() << "saved download sessions";

    for (const QString &fileName : groups) {
        settings.beginGroup(fileName);
        QString savePath = settings.value("savePath").toString();
        qint64 receivedSize = settings.value("receivedSize").toLongLong();
        qint64 totalSize = settings.value("totalSize").toLongLong();
        settings.endGroup();

        // 检查 .part 文件是否还存在
        QString partialPath = savePath + ".part";
        if (QFile::exists(partialPath)) {
            QFileInfo partInfo(partialPath);
            qint64 actualSize = partInfo.size();

            // 验证文件大小是否匹配
            if (actualSize == receivedSize) {
                m_savedDownloadPaths[fileName] = savePath;
                qDebug() << "[Session] Loaded session:" << fileName
                         << "progress:" << (receivedSize * 100 / totalSize) << "%";
            } else {
                qDebug() << "[Session] Session mismatch for:" << fileName
                         << "expected:" << receivedSize << "actual:" << actualSize;
            }
        } else {
            qDebug() << "[Session] Partial file missing for:" << fileName;
        }
    }
}

// 删除保存的下载会话
void FileListWidget::removeDownloadSession(const QString &fileName)
{
    QSettings settings(getSessionsFilePath(), QSettings::IniFormat);
    settings.remove(fileName);
    m_savedDownloadPaths.remove(fileName);
    qDebug() << "[Session] Removed download session:" << fileName;
}



void FileListWidget::autoResumePendingDownloads()
{
    qDebug() << "[AutoResume] Scanning for pending downloads from saved sessions...";
    qDebug() << "[AutoResume] Saved sessions count:" << m_savedDownloadPaths.size();

    if (m_savedDownloadPaths.isEmpty()) {
        qDebug() << "[AutoResume] No saved download sessions";
        return;
    }

    // 打印所有保存的会话
    for (auto it = m_savedDownloadPaths.begin(); it != m_savedDownloadPaths.end(); ++it) {
        qDebug() << "[AutoResume] Saved session - File:" << it.key() << "Path:" << it.value();
    }

    // 等待文件列表加载完成
    if (fileListWidget->count() == 0) {
        qDebug() << "[AutoResume] File list not ready (count=0), will retry in 1 second";
        QTimer::singleShot(1000, this, [this]() {
            autoResumePendingDownloads();
        });
        return;
    }

    qDebug() << "[AutoResume] File list ready, count:" << fileListWidget->count();

    // 构建文件列表映射（文件名 -> 文件大小）
    QMap<QString, qint64> serverFileSizes;
    for (int i = 0; i < fileListWidget->count(); i++) {
        QListWidgetItem *item = fileListWidget->item(i);
        if (item) {
            QString fileName = item->data(Qt::UserRole).toString();
            qint64 fileSize = item->data(Qt::UserRole + 2).toLongLong();
            serverFileSizes[fileName] = fileSize;
            qDebug() << "[AutoResume] Server file:" << fileName << "size:" << fileSize;
        }
    }

    // 遍历保存的会话
    int resumedCount = 0;
    QList<QString> sessionsToRemove;

    for (auto it = m_savedDownloadPaths.begin(); it != m_savedDownloadPaths.end(); ++it) {
        QString fileName = it.key();
        QString savePath = it.value();

        qDebug() << "[AutoResume] Checking pending download:" << fileName;

        // 检查文件是否还在服务器上
        if (!serverFileSizes.contains(fileName)) {
            qDebug() << "[AutoResume] File no longer on server:" << fileName;
            sessionsToRemove.append(fileName);
            continue;
        }

        qint64 totalSize = serverFileSizes[fileName];
        QString partialPath = savePath + ".part";

        // 检查 .part 文件是否存在
        if (!QFile::exists(partialPath)) {
            qDebug() << "[AutoResume] Partial file missing:" << partialPath;
            sessionsToRemove.append(fileName);
            continue;
        }

        QFileInfo partInfo(partialPath);
        qint64 receivedSize = partInfo.size();

        qDebug() << "[AutoResume] File:" << fileName
                 << "received:" << receivedSize
                 << "total:" << totalSize;

        if (receivedSize >= totalSize) {
            // 已经完成，重命名
            qDebug() << "[AutoResume] File already complete, renaming:" << fileName;
            if (QFile::exists(savePath)) {
                QFile::remove(savePath);
            }
            if (QFile::rename(partialPath, savePath)) {
                qDebug() << "[AutoResume] Renamed successfully:" << savePath;
            }
            sessionsToRemove.append(fileName);
            continue;
        }

        if (receivedSize > 0 && receivedSize < totalSize) {
            qDebug() << "[AutoResume] Auto-resuming download:" << fileName
                     << "from" << (receivedSize * 100 / totalSize) << "%";

            //  直接自动恢复，不询问用户
            autoResumeDownload(fileName, savePath, receivedSize, totalSize);
            resumedCount++;
        }
    }

    // 清理无效的会话
    for (const QString &fileName : sessionsToRemove) {
        removeDownloadSession(fileName);
    }

    qDebug() << "[AutoResume] Auto-resumed" << resumedCount << "downloads";
}

void FileListWidget::autoResumeDownload(const QString &fileName,
                                        const QString &savePath,
                                        qint64 receivedSize,
                                        qint64 totalSize)
{
    qDebug() << "[AutoResume] Creating download session for:" << fileName;
    qDebug() << "[AutoResume] Save path:" << savePath;
    qDebug() << "[AutoResume] Progress:" << receivedSize << "/" << totalSize;

    // 检查是否已经有下载会话
    if (m_downloadSessions.contains(fileName)) {
        qDebug() << "[AutoResume] Download already active for:" << fileName;
        return;
    }

    QString partialPath = savePath + ".part";

    // 验证 .part 文件
    if (!QFile::exists(partialPath)) {
        qDebug() << "[AutoResume] Partial file not found:" << partialPath;
        return;
    }

    // 打开文件（追加模式）
    QFile *file = new QFile(partialPath);
    if (!file->open(QIODevice::Append)) {
        qDebug() << "[AutoResume] Failed to open file:" << file->errorString();
        delete file;
        return;
    }

    // 创建下载会话
    DownloadSession session;
    session.filename = fileName;
    session.savePath = savePath;
    session.totalSize = totalSize;
    session.receivedSize = receivedSize;
    session.isPaused = false;
    session.isActive = true;
    session.currentReply = nullptr;
    session.file = file;

    m_downloadSessions[fileName] = session;

    // 显示进度条
    downloadProgressBar->setRange(0, 100);
    int progress = (receivedSize * 100) / totalSize;
    downloadProgressBar->setValue(progress);
    downloadProgressBar->setFormat(QString("%1% (%2 MB / %3 MB)")
                                       .arg(progress)
                                       .arg(receivedSize / (1024.0 * 1024.0), 0, 'f', 2)
                                       .arg(totalSize / (1024.0 * 1024.0), 0, 'f', 2));
    downloadProgressBar->show();
    pauseDownloadBtn->show();
    resumeDownloadBtn->hide();


    qDebug() << "[AutoResume] Resuming download:" << fileName
             << "from" << progress << "%";

    //  直接开始下载，不需要用户点击任何按钮
    downloadNextRange(fileName);
}


//  检查并恢复下载（供外部调用）
void FileListWidget::checkAndResumeDownloads()
{
    qDebug() << "[AutoResume] checkAndResumeDownloads called";

    // 加载保存的会话
    loadDownloadSessions();

    if (m_savedDownloadPaths.isEmpty()) {
        qDebug() << "[AutoResume] No saved sessions to resume";
        return;
    }

    // 执行自动恢复
    performAutoResume();
}

// 执行自动恢复
void FileListWidget::performAutoResume()
{
    qDebug() << "[AutoResume] performAutoResume called, saved sessions:" << m_savedDownloadPaths.size();

    if (m_savedDownloadPaths.isEmpty()) {
        return;
    }

    // 构建服务器文件列表映射
    QMap<QString, qint64> serverFiles;
    for (int i = 0; i < fileListWidget->count(); i++) {
        QListWidgetItem *item = fileListWidget->item(i);
        if (item) {
            QString name = item->data(Qt::UserRole).toString();
            qint64 size = item->data(Qt::UserRole + 2).toLongLong();
            serverFiles[name] = size;
            qDebug() << "[AutoResume] Server file:" << name << "size:" << size;
        }
    }

    // 遍历保存的会话
    for (auto it = m_savedDownloadPaths.begin(); it != m_savedDownloadPaths.end(); ++it) {
        QString fileName = it.key();
        QString savePath = it.value();
        QString partialPath = savePath + ".part";

        // 检查 .part 文件是否存在
        if (!QFile::exists(partialPath)) {
            qDebug() << "[AutoResume] No partial file for:" << fileName;
            removeDownloadSession(fileName);
            continue;
        }

        // 检查服务器上是否有这个文件
        if (!serverFiles.contains(fileName)) {
            qDebug() << "[AutoResume] File not on server:" << fileName;
            removeDownloadSession(fileName);
            continue;
        }

        QFileInfo partInfo(partialPath);
        qint64 receivedSize = partInfo.size();
        qint64 totalSize = serverFiles[fileName];

        qDebug() << "[AutoResume] Found pending:" << fileName
                 << "received:" << receivedSize << "/" << totalSize;

        if (receivedSize >= totalSize) {
            // 已完成，重命名文件
            qDebug() << "[AutoResume] Download already complete, renaming...";
            if (QFile::exists(savePath)) {
                QFile::remove(savePath);
            }
            QFile::rename(partialPath, savePath);
            removeDownloadSession(fileName);
            continue;
        }

        if (receivedSize > 0 && receivedSize < totalSize) {
            // 直接自动恢复，不弹窗，不需要用户点击
            qDebug() << "[AutoResume] Auto-resuming:" << fileName;

            // 创建下载会话
            if (!m_downloadSessions.contains(fileName)) {
                QFile *file = new QFile(partialPath);
                if (file->open(QIODevice::Append)) {
                    DownloadSession session;
                    session.filename = fileName;
                    session.savePath = savePath;
                    session.totalSize = totalSize;
                    session.receivedSize = receivedSize;
                    session.isPaused = false;
                    session.isActive = true;
                    session.currentReply = nullptr;
                    session.file = file;

                    m_downloadSessions[fileName] = session;

                    // 显示进度条
                    downloadProgressBar->setRange(0, 100);
                    int progress = (receivedSize * 100) / totalSize;
                    downloadProgressBar->setValue(progress);
                    downloadProgressBar->setFormat(QString("%1% (%2 MB / %3 MB)")
                                                       .arg(progress)
                                                       .arg(receivedSize / (1024.0 * 1024.0), 0, 'f', 2)
                                                       .arg(totalSize / (1024.0 * 1024.0), 0, 'f', 2));
                    downloadProgressBar->show();
                    pauseDownloadBtn->show();
                    resumeDownloadBtn->hide();

                    // 直接开始下载，不需要用户点击恢复按钮
                    downloadNextRange(fileName);


                    QMessageBox::information(this, "自动恢复下载",
                                             QString("检测到未完成的下载：%1\n已自动继续下载").arg(fileName));
                } else {
                    delete file;
                }
            }
        }
    }
}



// 在 FileListWidget.cpp 中添加以下函数

void FileListWidget::onRecycleBinClicked()
{
    qDebug() << "FileListWidget: Switching to recycle bin mode";
    m_isRecycleBinMode = true;

    // 隐藏上传按钮（回收站模式下不能上传）
    uploadButton->hide();

    // 确保回收站UI已创建（只创建一次）
    setupRecycleBinUI();

    // 显示回收站专用按钮容器
    if (m_recycleBinButtonContainer) {
        m_recycleBinButtonContainer->show();
    }

    // 修改回收站按钮文字和功能
    recycleBinButton->setText("返回文件列表");
    recycleBinButton->disconnect();
    connect(recycleBinButton, &QPushButton::clicked, this, &FileListWidget::onBackToFilesClicked);

    // 刷新回收站列表
    refreshRecycleBinList();
}

void FileListWidget::onBackToFilesClicked()
{
    qDebug() << "FileListWidget: Switching back to file list mode";
    m_isRecycleBinMode = false;

    // 显示上传按钮
    uploadButton->show();

    // 隐藏回收站专用按钮容器
    if (m_recycleBinButtonContainer) {
        m_recycleBinButtonContainer->hide();
    }

    // 隐藏回收站信息标签
    if (recycleBinInfoLabel) {
        recycleBinInfoLabel->hide();
    }

    // 恢复回收站按钮文字和功能
    recycleBinButton->setText("回收站");
    recycleBinButton->disconnect();
    connect(recycleBinButton, &QPushButton::clicked, this, &FileListWidget::onRecycleBinClicked);

    // 刷新普通文件列表
    refreshFileList();
}

void FileListWidget::refreshRecycleBinList()
{
    if (!m_serverAlive) {
        emit logout();
        return;
    }

    qDebug() << "FileListWidget: Refreshing recycle bin list";

    // 发送请求获取回收站文件列表
    QUrl url(baseUrl + "/api/recyclebin");
    QNetworkRequest request(url);
    request.setRawHeader("Authorization", ("Bearer " + authToken).toUtf8());
    request.setTransferTimeout(10000);

    QNetworkReply *reply = networkManager->get(request);
    reply->setParent(this);

    connect(reply, &QNetworkReply::finished, [this, reply]() {
        if (reply->error() != QNetworkReply::NoError) {
            qDebug() << "Failed to get recycle bin list:" << reply->errorString();
            reply->deleteLater();
            return;
        }

        QByteArray data = reply->readAll();
        QJsonParseError error;
        QJsonDocument doc = QJsonDocument::fromJson(data, &error);

        if (error.error != QJsonParseError::NoError) {
            qDebug() << "JSON parse error:" << error.errorString();
            reply->deleteLater();
            return;
        }

        QJsonObject obj = doc.object();
        if (obj["code"].toInt() == 200) {
            QJsonObject result = obj["data"].toObject();
            displayRecycleBinFiles(result);
        }

        reply->deleteLater();
    });
}

void FileListWidget::displayRecycleBinFiles(const QJsonObject &data)
{
    fileListWidget->clear();
    selectedRow = -1;
    m_recycleBinFiles.clear();  // 清空之前的列表

    QJsonArray files = data["files"].toArray();
    int count = data["count"].toInt();

    qDebug() << "Recycle bin has" << count << "files";

    // 创建信息标签（如果还没有创建）
    if (!recycleBinInfoLabel) {
        recycleBinInfoLabel = new QLabel(this);
        recycleBinInfoLabel->setAlignment(Qt::AlignCenter);
        recycleBinInfoLabel->setStyleSheet("color: #FF6600; font-weight: bold; padding: 5px;");

        // 插入到文件列表上方
        QVBoxLayout *mainLayout = qobject_cast<QVBoxLayout*>(this->layout());
        if (mainLayout) {
            mainLayout->insertWidget(2, recycleBinInfoLabel);
        }
    }

    recycleBinInfoLabel->setText(QString("回收站 - 共 %1 个已删除文件").arg(count));
    recycleBinInfoLabel->show();

    // 移除这行，按钮容器在 onRecycleBinClicked 中显示即可
    // setupRecycleBinUI();  // 删除这行

    // 显示回收站中的文件
    for (const QJsonValue &fileValue : files) {
        if (!fileValue.isObject()) continue;

        QJsonObject fileObj = fileValue.toObject();
        QString recycledName = fileObj["name"].toString();
        QString originalName = fileObj["originalName"].toString();
        qint64 fileSize = fileObj["size"].toVariant().toLongLong();
        QString deletedTimeStr = fileObj["deletedTime"].toString();
        QDateTime deletedTime = QDateTime::fromString(deletedTimeStr, Qt::ISODate);

        // 添加文件项
        addRecycleBinItem(recycledName, originalName, fileSize, deletedTime);

        // 存储映射关系
        m_recycleBinFiles.append(recycledName);
    }

    updateItemColors();
}

void FileListWidget::addRecycleBinItem(const QString &recycledName, const QString &originalName,
                                       qint64 fileSize, const QDateTime &deletedTime)
{
    QWidget *itemWidget = new QWidget();

    if (fileListWidget->count() % 2 == 0) {
        itemWidget->setStyleSheet(
            "QWidget {"
            "    background-color: #FFF0F0;"      // 浅红色背景（区别于普通文件）
            "    border: 1px solid #E6B0B0;"
            "    border-radius: 6px;"
            "    padding: 0px;"
            "}"
            "QLabel {"
            "    background: transparent;"
            "    border: none;"
            "    color: black;"
            "}"
            );
    } else {
        itemWidget->setStyleSheet(
            "QWidget {"
            "    background-color: #FFE6E6;"      // 稍深的浅红色
            "    border: 1px solid #D0A0A0;"
            "    border-radius: 6px;"
            "    padding: 0px;"
            "}"
            "QLabel {"
            "    background: transparent;"
            "    border: none;"
            "    color: black;"
            "}"
            );
    }

    QGridLayout *layout = new QGridLayout(itemWidget);
    layout->setContentsMargins(12, 8, 12, 8);
    layout->setHorizontalSpacing(15);
    layout->setVerticalSpacing(0);

    // 文件名标签（显示原始文件名）
    QLabel *nameLabel = new QLabel(originalName);
    QFont nameFont("Microsoft YaHei", 9, QFont::Bold);
    nameLabel->setFont(nameFont);
    nameLabel->setStyleSheet("color: #CC0000;");  // 红色文字
    nameLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    // 删除时间标签
    QLabel *dateLabel = new QLabel("删除时间: " + deletedTime.toString("yyyy/MM/dd hh:mm:ss"));
    QFont dateFont("Microsoft YaHei", 8);
    dateLabel->setFont(dateFont);
    dateLabel->setStyleSheet("color: #666666;");
    dateLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    dateLabel->setFixedWidth(180);

    // 文件类型标签
    QLabel *typeLabel = new QLabel("已删除");
    QFont typeFont("Microsoft YaHei", 9);
    typeLabel->setFont(typeFont);
    typeLabel->setStyleSheet("color: #CC6600; font-weight: bold;");
    typeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    typeLabel->setFixedWidth(60);

    // 文件大小标签
    QString sizeText;
    if (fileSize < 1024) {
        sizeText = QString("%1 B").arg(fileSize);
    } else if (fileSize < 1024 * 1024) {
        sizeText = QString("%1 KB").arg(fileSize / 1024.0, 0, 'f', 1);
    } else {
        sizeText = QString("%1 MB").arg(fileSize / (1024.0 * 1024.0), 0, 'f', 1);
    }

    QLabel *sizeLabel = new QLabel(sizeText);
    QFont sizeFont("Microsoft YaHei", 9);
    sizeLabel->setFont(sizeFont);
    sizeLabel->setStyleSheet("color: #333333;");
    sizeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    sizeLabel->setFixedWidth(80);

    layout->addWidget(nameLabel, 0, 0, 1, 1);
    layout->addWidget(dateLabel, 0, 1, 1, 1);
    layout->addWidget(typeLabel, 0, 2, 1, 1);
    layout->addWidget(sizeLabel, 0, 3, 1, 1);

    layout->setColumnStretch(0, 1);
    layout->setColumnStretch(1, 0);
    layout->setColumnStretch(2, 0);
    layout->setColumnStretch(3, 0);

    QListWidgetItem *item = new QListWidgetItem();
    itemWidget->setFixedHeight(36);
    item->setSizeHint(QSize(itemWidget->width(), 36));

    // 存储回收站文件名（带时间戳的）和原始文件名
    item->setData(Qt::UserRole, recycledName);      // 回收站中的文件名
    item->setData(Qt::UserRole + 1, originalName);  // 原始文件名
    item->setData(Qt::UserRole + 2, fileSize);
    item->setData(Qt::UserRole + 3, deletedTime);

    fileListWidget->addItem(item);
    fileListWidget->setItemWidget(item, itemWidget);
}

void FileListWidget::setupRecycleBinUI()
{
    // 如果已经创建过，直接返回，不再重复创建
    if (m_recycleBinButtonContainer) return;

    QVBoxLayout *mainLayout = qobject_cast<QVBoxLayout*>(this->layout());
    if (!mainLayout) return;

    // 创建按钮容器
    QWidget *buttonContainer = new QWidget(this);
    buttonContainer->setObjectName("RecycleBinButtonContainer");
    QHBoxLayout *buttonContainerLayout = new QHBoxLayout(buttonContainer);
    buttonContainerLayout->setSpacing(10);
    buttonContainerLayout->setContentsMargins(0, 5, 0, 5);

    // 创建回收站专用按钮（不再需要 backToFilesButton，因为底部已经有返回按钮）
    restoreFileButton = new QPushButton("恢复选中文件", this);
    restoreAllButton = new QPushButton("恢复所有文件", this);
    permanentDeleteButton = new QPushButton("永久删除选中文件", this);
    emptyRecycleBinButton = new QPushButton("清空回收站", this);

    QString recycleButtonStyle =
        "QPushButton {"
        "    background-color: #F0F0F0;"
        "    border: 1px solid #CCCCCC;"
        "    border-radius: 3px;"
        "    padding: 8px 15px;"
        "    color: black;"
        "    font-weight: bold;"
        "    font-family: 'Microsoft YaHei';"
        "    font-size: 11px;"
        "}"
        "QPushButton:hover {"
        "    background-color: #E0E0E0;"
        "}"
        "QPushButton:pressed {"
        "    background-color: #D0D0D0;"
        "}";

    restoreFileButton->setStyleSheet(recycleButtonStyle);
    restoreAllButton->setStyleSheet(recycleButtonStyle);
    permanentDeleteButton->setStyleSheet(recycleButtonStyle);
    emptyRecycleBinButton->setStyleSheet(recycleButtonStyle);

    // 设置默认禁用状态
    restoreFileButton->setEnabled(false);
    permanentDeleteButton->setEnabled(false);

    buttonContainerLayout->addStretch();
    buttonContainerLayout->addWidget(restoreFileButton);
    buttonContainerLayout->addWidget(restoreAllButton);
    buttonContainerLayout->addWidget(permanentDeleteButton);
    buttonContainerLayout->addWidget(emptyRecycleBinButton);
    buttonContainerLayout->addStretch();

    // 找到底部按钮区域的位置，插入在其上方
    int buttonIndex = -1;
    for (int i = 0; i < mainLayout->count(); i++) {
        QLayoutItem *item = mainLayout->itemAt(i);
        if (item && item->layout()) {
            QHBoxLayout *hLayout = qobject_cast<QHBoxLayout*>(item->layout());
            if (hLayout && hLayout->count() > 0) {
                QWidget *widget = hLayout->itemAt(0)->widget();
                if (widget == refreshButton) {
                    buttonIndex = i;
                    break;
                }
            }
        }
    }

    if (buttonIndex != -1) {
        mainLayout->insertWidget(buttonIndex, buttonContainer);
    } else {
        mainLayout->addWidget(buttonContainer);
    }

    // 连接信号槽（不再连接 backToFilesButton）
    connect(restoreFileButton, &QPushButton::clicked, this, &FileListWidget::onRestoreFile);
    connect(restoreAllButton, &QPushButton::clicked, this, &FileListWidget::onRestoreAllFiles);
    connect(permanentDeleteButton, &QPushButton::clicked, this, &FileListWidget::onPermanentDeleteFile);
    connect(emptyRecycleBinButton, &QPushButton::clicked, this, &FileListWidget::onEmptyRecycleBin);

    // 默认隐藏按钮容器
    buttonContainer->hide();

    // 保存按钮容器
    m_recycleBinButtonContainer = buttonContainer;
}

void FileListWidget::updateRecycleBinButtonsState()
{
    if (!m_isRecycleBinMode) return;

    bool hasSelection = (selectedRow >= 0 && selectedRow < fileListWidget->count());
    restoreFileButton->setEnabled(hasSelection);
    permanentDeleteButton->setEnabled(hasSelection);
}

void FileListWidget::onRestoreFile()
{
    if (selectedRow < 0) return;

    QListWidgetItem *item = fileListWidget->item(selectedRow);
    QString recycledName = item->data(Qt::UserRole).toString();
    QString originalName = item->data(Qt::UserRole + 1).toString();

    int ret = QMessageBox::question(this, "确认恢复",
                                    QString("确定要从回收站恢复文件 '%1' 吗？").arg(originalName),
                                    QMessageBox::Yes | QMessageBox::No);

    if (ret == QMessageBox::Yes) {
        QString encodedName = QUrl::toPercentEncoding(recycledName);
        QUrl url(baseUrl + "/api/recyclebin/restore/" + encodedName);
        QNetworkRequest request(url);
        request.setRawHeader("Authorization", ("Bearer " + authToken).toUtf8());

        QNetworkReply *reply = networkManager->post(request, QByteArray());
        reply->setParent(this);

        connect(reply, &QNetworkReply::finished, [this, reply, originalName]() {
            if (reply->error() == QNetworkReply::NoError) {
                QByteArray data = reply->readAll();
                QJsonDocument doc = QJsonDocument::fromJson(data);
                if (doc.isObject() && doc.object()["code"].toInt() == 200) {
                    QMessageBox::information(this, "恢复成功", QString("文件 '%1' 已从回收站恢复").arg(originalName));
                    refreshRecycleBinList();  // 刷新回收站列表

                    // 如果不在回收站模式，也刷新文件列表
                    if (!m_isRecycleBinMode) {
                        refreshFileList();
                    }
                } else {
                    QMessageBox::warning(this, "恢复失败", "无法恢复文件");
                }
            } else {
                QMessageBox::warning(this, "恢复失败", reply->errorString());
            }
            reply->deleteLater();
        });
    }
}

void FileListWidget::onRestoreAllFiles()
{
    if (m_recycleBinFiles.isEmpty()) {
        QMessageBox::information(this, "提示", "回收站中没有文件");
        return;
    }

    int ret = QMessageBox::question(this, "确认恢复",
                                    QString("确定要恢复回收站中的所有 %1 个文件吗？").arg(m_recycleBinFiles.size()),
                                    QMessageBox::Yes | QMessageBox::No);

    if (ret == QMessageBox::Yes) {
        QUrl url(baseUrl + "/api/recyclebin/restore/all");
        QNetworkRequest request(url);
        request.setRawHeader("Authorization", ("Bearer " + authToken).toUtf8());

        QNetworkReply *reply = networkManager->post(request, QByteArray());
        reply->setParent(this);

        connect(reply, &QNetworkReply::finished, [this, reply]() {
            if (reply->error() == QNetworkReply::NoError) {
                QByteArray data = reply->readAll();
                QJsonDocument doc = QJsonDocument::fromJson(data);
                if (doc.isObject() && doc.object()["code"].toInt() == 200) {
                    QJsonObject result = doc.object()["data"].toObject();
                    int restored = result["restored"].toInt();
                    int failed = result["failed"].toInt();

                    QMessageBox::information(this, "恢复完成",
                                             QString("恢复完成\n成功: %1 个文件\n失败: %2 个文件")
                                                 .arg(restored).arg(failed));
                    refreshRecycleBinList();
                    if (!m_isRecycleBinMode) {
                        refreshFileList();
                    }
                } else {
                    QMessageBox::warning(this, "恢复失败", "无法恢复文件");
                }
            } else {
                QMessageBox::warning(this, "恢复失败", reply->errorString());
            }
            reply->deleteLater();
        });
    }
}

void FileListWidget::onPermanentDeleteFile()
{
    if (selectedRow < 0) return;

    QListWidgetItem *item = fileListWidget->item(selectedRow);
    QString recycledName = item->data(Qt::UserRole).toString();
    QString originalName = item->data(Qt::UserRole + 1).toString();

    int ret = QMessageBox::question(this, "确认永久删除",
                                    QString("确定要永久删除文件 '%1' 吗？\n此操作不可恢复！").arg(originalName),
                                    QMessageBox::Yes | QMessageBox::No);

    if (ret == QMessageBox::Yes) {
        QString encodedName = QUrl::toPercentEncoding(recycledName);
        QUrl url(baseUrl + "/api/recyclebin/permanent/" + encodedName);
        QNetworkRequest request(url);
        request.setRawHeader("Authorization", ("Bearer " + authToken).toUtf8());

        QNetworkReply *reply = networkManager->deleteResource(request);
        reply->setParent(this);

        connect(reply, &QNetworkReply::finished, [this, reply, originalName]() {
            if (reply->error() == QNetworkReply::NoError) {
                QByteArray data = reply->readAll();
                QJsonDocument doc = QJsonDocument::fromJson(data);
                if (doc.isObject() && doc.object()["code"].toInt() == 200) {
                    QMessageBox::information(this, "删除成功", QString("文件 '%1' 已永久删除").arg(originalName));
                    refreshRecycleBinList();
                } else {
                    QMessageBox::warning(this, "删除失败", "无法删除文件");
                }
            } else {
                QMessageBox::warning(this, "删除失败", reply->errorString());
            }
            reply->deleteLater();
        });
    }
}

void FileListWidget::onEmptyRecycleBin()
{
    if (m_recycleBinFiles.isEmpty()) {
        QMessageBox::information(this, "提示", "回收站已经是空的");
        return;
    }

    int ret = QMessageBox::question(this, "确认清空",
                                    QString("确定要清空回收站中的所有 %1 个文件吗？\n此操作不可恢复！").arg(m_recycleBinFiles.size()),
                                    QMessageBox::Yes | QMessageBox::No);

    if (ret == QMessageBox::Yes) {
        QUrl url(baseUrl + "/api/recyclebin/empty");
        QNetworkRequest request(url);
        request.setRawHeader("Authorization", ("Bearer " + authToken).toUtf8());

        QNetworkReply *reply = networkManager->deleteResource(request);
        reply->setParent(this);

        connect(reply, &QNetworkReply::finished, [this, reply]() {
            if (reply->error() == QNetworkReply::NoError) {
                QByteArray data = reply->readAll();
                QJsonDocument doc = QJsonDocument::fromJson(data);
                if (doc.isObject() && doc.object()["code"].toInt() == 200) {
                    QMessageBox::information(this, "清空成功", "回收站已清空");
                    refreshRecycleBinList();
                } else {
                    QMessageBox::warning(this, "清空失败", "无法清空回收站");
                }
            } else {
                QMessageBox::warning(this, "清空失败", reply->errorString());
            }
            reply->deleteLater();
        });
    }
}


void FileListWidget::resetState()
{
    qDebug() << "FileListWidget: Resetting state";

    // 重置回收站模式状态
    if (m_isRecycleBinMode) {
        m_isRecycleBinMode = false;

        // 恢复按钮文字和功能
        recycleBinButton->setText("回收站");
        recycleBinButton->disconnect();
        connect(recycleBinButton, &QPushButton::clicked, this, &FileListWidget::onRecycleBinClicked);

        // 显示上传按钮
        uploadButton->show();

        // 隐藏回收站专用按钮容器
        if (m_recycleBinButtonContainer) {
            m_recycleBinButtonContainer->hide();
        }

        // 隐藏回收站信息标签
        if (recycleBinInfoLabel) {
            recycleBinInfoLabel->hide();
        }
    }

    // 清空文件列表
    fileListWidget->clear();
    selectedRow = -1;

    // 清空回收站文件列表缓存
    m_recycleBinFiles.clear();

    // 重置服务器状态标志
    m_serverAlive = true;
}


// ============ 分享下载断点续传实现 ============

void FileListWidget::onDownloadByShareCode()
{
    bool ok;
    QString shareCode = QInputDialog::getText(this, "分享码下载",
                                              "请输入分享码（6位字母数字组合）:\n"
                                              "例如: a1b2c3",
                                              QLineEdit::Normal,
                                              "", &ok);

    if (ok && !shareCode.isEmpty()) {
        shareCode = shareCode.trimmed().left(6);
        shareCode.remove(QRegularExpression("[^A-Za-z0-9]"));

        if (shareCode.isEmpty()) {
            QMessageBox::warning(this, "输入错误", "请输入有效的分享码");
            return;
        }

        startShareDownload(shareCode);
    }
}

void FileListWidget::startShareDownload(const QString &shareCode)
{
    // 检查是否已在下载中
    if (m_shareDownloadSessions.contains(shareCode)) {
        QMessageBox::information(this, "提示",
                                 QString("分享码 %1 正在下载中").arg(shareCode));
        return;
    }

    // 检查是否有保存的会话（断点续传）
    QSettings settings(getShareSessionsFilePath(), QSettings::IniFormat);
    settings.beginGroup(shareCode);
    QString savedSavePath = settings.value("savePath").toString();
    qint64 savedReceivedSize = settings.value("receivedSize").toLongLong();
    qint64 savedTotalSize = settings.value("totalSize").toLongLong();
    settings.endGroup();

    // 显示等待提示
    QMessageBox *waitMsg = new QMessageBox(this);
    waitMsg->setWindowTitle("请稍候");
    waitMsg->setText("正在获取文件信息...");
    waitMsg->setStandardButtons(QMessageBox::NoButton);
    waitMsg->show();

    // 使用 GET 请求 + Range 头
    QUrl infoUrl(baseUrl + "/api/share/" + shareCode);
    QNetworkRequest infoRequest(infoUrl);
    infoRequest.setRawHeader("Range", "bytes=0-0");  // 只请求第一个字节
    infoRequest.setTransferTimeout(10000);

    QNetworkReply *infoReply = networkManager->get(infoRequest);
    infoReply->setParent(this);

    connect(infoReply, &QNetworkReply::finished, [this, infoReply, waitMsg, shareCode,
                                                  savedSavePath, savedReceivedSize, savedTotalSize]() {
        waitMsg->accept();
        waitMsg->deleteLater();

        if (infoReply->error() != QNetworkReply::NoError) {
            QMessageBox::warning(this, "错误",
                                 QString("获取分享信息失败: %1").arg(infoReply->errorString()));
            infoReply->deleteLater();
            return;
        }

        // ========== 从 rawHeader 获取文件名，支持中文 ==========
        QString fileName = "分享文件";

        // 从 raw header 获取 Content-Disposition
        QByteArray contentDispositionRaw = infoReply->rawHeader("Content-Disposition");

        qDebug() << "[ShareDownload] Raw Content-Disposition:" << contentDispositionRaw;

        // 解析 filename 部分
        // 格式: attachment; filename="中文.txt"
        int filenamePos = contentDispositionRaw.indexOf("filename=\"");
        if (filenamePos != -1) {
            int startPos = filenamePos + 10; // "filename=\"" 的长度
            int endPos = contentDispositionRaw.indexOf("\"", startPos);
            if (endPos != -1) {
                QByteArray encodedFileName = contentDispositionRaw.mid(startPos, endPos - startPos);
                // 尝试 UTF-8 解码
                fileName = QString::fromUtf8(encodedFileName);
                if (fileName.isEmpty() || fileName.contains('?')) {
                    // 如果 UTF-8 解码失败，尝试本地编码
                    fileName = QString::fromLocal8Bit(encodedFileName);
                }
                qDebug() << "[ShareDownload] Parsed filename:" << fileName;
            }
        }

        // 如果还是没获取到，尝试从 URL 获取
        if (fileName == "分享文件" || fileName.isEmpty()) {
            QUrl url = infoReply->url();
            QString path = url.path();
            int lastSlash = path.lastIndexOf('/');
            if (lastSlash >= 0 && lastSlash + 1 < path.length()) {
                fileName = path.mid(lastSlash + 1);
                qDebug() << "[ShareDownload] Filename from URL:" << fileName;
            }
        }
        // ==========================================================

        // 获取文件大小（从 Content-Range 头解析）
        qint64 fileSize = 0;
        QByteArray contentRangeHeader = infoReply->rawHeader("Content-Range");
        QString contentRange = QString::fromUtf8(contentRangeHeader);

        if (!contentRange.isEmpty()) {
            // Content-Range 格式: bytes 0-0/12345
            QRegularExpression rangeRegex("bytes \\d+-\\d+/(\\d+)");
            QRegularExpressionMatch rangeMatch = rangeRegex.match(contentRange);
            if (rangeMatch.hasMatch()) {
                fileSize = rangeMatch.captured(1).toLongLong();
            }
        }

        // 如果 Content-Range 没有返回大小，尝试从 Content-Length 获取
        if (fileSize == 0) {
            fileSize = infoReply->header(QNetworkRequest::ContentLengthHeader).toLongLong();
        }

        // 如果还是0，使用保存的会话中的大小
        if (fileSize == 0 && savedTotalSize > 0) {
            fileSize = savedTotalSize;
        }

        infoReply->deleteLater();

        // 选择保存路径
        QString savePath;
        if (!savedSavePath.isEmpty() && QFile::exists(savedSavePath + ".part")) {
            // 有未完成的下载，询问是否继续
            int ret = QMessageBox::question(this, "发现未完成的下载",
                                            QString("发现分享码 %1 有未完成的下载 (已完成 %2 MB / %3 MB)\n"
                                                    "是否继续下载？")
                                                .arg(shareCode)
                                                .arg(savedReceivedSize / (1024.0 * 1024.0), 0, 'f', 2)
                                                .arg(savedTotalSize / (1024.0 * 1024.0), 0, 'f', 2),
                                            QMessageBox::Yes | QMessageBox::No);
            if (ret == QMessageBox::Yes) {
                savePath = savedSavePath;
                // 直接恢复下载
                resumeShareDownload(shareCode);
                return;
            } else {
                // 删除旧的 .part 文件
                QFile::remove(savedSavePath + ".part");
                removeShareDownloadSession(shareCode);
            }
        }

        // 没有保存的会话或用户选择重新下载
        QString defaultPath = QDir::homePath() + "/" + fileName;
        savePath = QFileDialog::getSaveFileName(this, "保存分享文件", defaultPath);

        if (savePath.isEmpty()) {
            return;  // 用户取消
        }

        // 创建下载会话
        ShareDownloadSession session;
        session.shareCode = shareCode;
        session.fileName = fileName;
        session.savePath = savePath;
        session.totalSize = fileSize;
        session.receivedSize = 0;
        session.isPaused = false;
        session.isActive = true;
        session.currentReply = nullptr;

        // 打开文件（写入模式）
        QString partialPath = savePath + ".part";
        session.file = new QFile(partialPath);
        if (!session.file->open(QIODevice::WriteOnly)) {
            QMessageBox::warning(this, "错误", QString("无法创建文件: %1").arg(session.file->errorString()));
            delete session.file;
            return;
        }

        m_shareDownloadSessions[shareCode] = session;
        m_currentShareCode = shareCode;

        // 显示进度条
        m_shareDownloadProgressBar->setRange(0, 100);
        m_shareDownloadProgressBar->setValue(0);
        m_shareDownloadProgressBar->show();
        m_pauseShareDownloadBtn->show();
        m_resumeShareDownloadBtn->hide();

        // 开始下载第一块
        downloadShareNextRange(shareCode);
    });
}

void FileListWidget::downloadShareNextRange(const QString &shareCode)
{
    if (!m_shareDownloadSessions.contains(shareCode)) return;

    ShareDownloadSession &session = m_shareDownloadSessions[shareCode];

    if (session.isPaused || !session.isActive) return;

    if (!session.file || !session.file->isOpen()) {
        qDebug() << "Share download file not open for:" << shareCode;
        return;
    }

    if (session.receivedSize >= session.totalSize && session.totalSize > 0) {
        handleShareDownloadCompletion(shareCode);
        return;
    }

    // 计算下一个块（1MB）
    const qint64 CHUNK_SIZE = 1024 * 1024;
    qint64 start = session.receivedSize;
    qint64 end = qMin(start + CHUNK_SIZE - 1, session.totalSize - 1);

    if (start > session.totalSize - 1 && session.totalSize > 0) {
        handleShareDownloadCompletion(shareCode);
        return;
    }

    QUrl url(baseUrl + "/api/share/" + shareCode);
    QNetworkRequest request(url);
    request.setRawHeader("Range", QString("bytes=%1-%2").arg(start).arg(end).toUtf8());
    request.setTransferTimeout(30000);

    if (session.currentReply) {
        session.currentReply->disconnect();
        session.currentReply->abort();
        session.currentReply->deleteLater();
        session.currentReply = nullptr;
    }

    QNetworkReply *reply = networkManager->get(request);
    session.currentReply = reply;

    // 用于累积数据的缓冲区
    QByteArray *buffer = new QByteArray();

    connect(reply, &QNetworkReply::readyRead, [this, reply, shareCode, buffer]() {
        if (!m_shareDownloadSessions.contains(shareCode)) {
            reply->abort();
            delete buffer;
            return;
        }

        ShareDownloadSession &session = m_shareDownloadSessions[shareCode];
        if (session.isPaused) {
            reply->abort();
            delete buffer;
            return;
        }

        buffer->append(reply->readAll());
    });

    connect(reply, &QNetworkReply::finished, [this, reply, shareCode, buffer]() {
        reply->deleteLater();

        if (!m_shareDownloadSessions.contains(shareCode)) {
            delete buffer;
            return;
        }

        ShareDownloadSession &session = m_shareDownloadSessions[shareCode];
        session.currentReply = nullptr;

        if (session.isPaused) {
            delete buffer;
            return;
        }

        if (reply->error() != QNetworkReply::NoError) {
            if (reply->error() == QNetworkReply::OperationCanceledError) {
                delete buffer;
                return;
            }

            qDebug() << "Share download error:" << reply->errorString();
            delete buffer;

            if (!session.isPaused) {
                QTimer::singleShot(3000, [this, shareCode]() {
                    if (m_shareDownloadSessions.contains(shareCode) &&
                        !m_shareDownloadSessions[shareCode].isPaused) {
                        downloadShareNextRange(shareCode);
                    }
                });
            }
            return;
        }

        // 写入数据
        if (session.file && session.file->isOpen()) {
            qint64 bytesWritten = session.file->write(*buffer);
            if (bytesWritten == buffer->size()) {
                session.receivedSize += bytesWritten;
                session.file->flush();

                // 保存进度到本地
                saveShareDownloadSession(shareCode, session.savePath,
                                         session.receivedSize, session.totalSize);

                // 更新进度条
                updateShareDownloadProgress(shareCode);

                if (session.receivedSize >= session.totalSize) {
                    handleShareDownloadCompletion(shareCode);
                } else if (!session.isPaused) {
                    downloadShareNextRange(shareCode);
                }
            } else {
                qDebug() << "Failed to write all data, wrote:" << bytesWritten;
                delete buffer;

                if (!session.isPaused) {
                    QTimer::singleShot(3000, [this, shareCode]() {
                        if (m_shareDownloadSessions.contains(shareCode) &&
                            !m_shareDownloadSessions[shareCode].isPaused) {
                            downloadShareNextRange(shareCode);
                        }
                    });
                }
            }
        }

        delete buffer;
    });

    connect(reply, &QNetworkReply::downloadProgress, [this, shareCode](qint64 bytesReceived, qint64 bytesTotal) {
        Q_UNUSED(bytesTotal);
        if (!m_shareDownloadSessions.contains(shareCode)) return;

        ShareDownloadSession &session = m_shareDownloadSessions[shareCode];
        if (session.isPaused) return;

        qint64 currentTotal = session.receivedSize + bytesReceived;
        if (session.totalSize > 0) {
            int progress = (currentTotal * 100) / session.totalSize;
            m_shareDownloadProgressBar->setValue(progress);

            QString progressText = QString("%1% (%2 MB / %3 MB)")
                                       .arg(progress)
                                       .arg(currentTotal / (1024.0 * 1024.0), 0, 'f', 2)
                                       .arg(session.totalSize / (1024.0 * 1024.0), 0, 'f', 2);
            m_shareDownloadProgressBar->setFormat(progressText);
        }
    });
}

void FileListWidget::pauseShareDownload(const QString &shareCode)
{
    if (!m_shareDownloadSessions.contains(shareCode)) return;

    ShareDownloadSession &session = m_shareDownloadSessions[shareCode];
    session.isPaused = true;

    if (session.currentReply) {
        session.currentReply->abort();
        session.currentReply = nullptr;
    }

    // 保存进度
    saveShareDownloadSession(shareCode, session.savePath,
                             session.receivedSize, session.totalSize);

    m_pauseShareDownloadBtn->hide();
    m_resumeShareDownloadBtn->show();
}

void FileListWidget::resumeShareDownload(const QString &shareCode)
{
    if (!m_shareDownloadSessions.contains(shareCode)) return;

    ShareDownloadSession &session = m_shareDownloadSessions[shareCode];
    session.isPaused = false;

    // 确保文件以追加模式打开
    if (!session.file || !session.file->isOpen()) {
        QString partialPath = session.savePath + ".part";
        session.file = new QFile(partialPath);
        if (!session.file->open(QIODevice::Append)) {
            QMessageBox::warning(this, "错误",
                                 QString("无法打开文件: %1").arg(session.file->errorString()));
            return;
        }
    }

    // 从保存的进度中恢复总大小（如果还没有）
    if (session.totalSize == 0) {
        QSettings settings(getShareSessionsFilePath(), QSettings::IniFormat);
        settings.beginGroup(shareCode);
        session.totalSize = settings.value("totalSize").toLongLong();
        settings.endGroup();
    }

    m_pauseShareDownloadBtn->show();
    m_resumeShareDownloadBtn->hide();

    // 继续下载
    downloadShareNextRange(shareCode);
}

void FileListWidget::updateShareDownloadProgress(const QString &shareCode)
{
    if (!m_shareDownloadSessions.contains(shareCode)) return;

    ShareDownloadSession &session = m_shareDownloadSessions[shareCode];

    if (session.totalSize > 0) {
        int progress = (session.receivedSize * 100) / session.totalSize;
        m_shareDownloadProgressBar->setValue(progress);

        QString progressText = QString("%1% (%2 MB / %3 MB)")
                                   .arg(progress)
                                   .arg(session.receivedSize / (1024.0 * 1024.0), 0, 'f', 2)
                                   .arg(session.totalSize / (1024.0 * 1024.0), 0, 'f', 2);
        m_shareDownloadProgressBar->setFormat(progressText);
    }
}

void FileListWidget::handleShareDownloadCompletion(const QString &shareCode)
{
    if (!m_shareDownloadSessions.contains(shareCode)) return;

    ShareDownloadSession &session = m_shareDownloadSessions[shareCode];

    qDebug() << "Share download completed for code:" << shareCode;

    // 关闭文件
    if (session.file) {
        if (session.file->isOpen()) {
            session.file->flush();
            session.file->close();
        }
        delete session.file;
        session.file = nullptr;
    }

    // 重命名 .part 文件
    QString partialPath = session.savePath + ".part";
    QString finalPath = session.savePath;

    if (QFile::exists(partialPath)) {
        if (QFile::exists(finalPath)) {
            QFile::remove(finalPath);
        }
        QFile::rename(partialPath, finalPath);
    }

    // 删除保存的会话
    removeShareDownloadSession(shareCode);

    // 隐藏进度条
    m_shareDownloadProgressBar->hide();
    m_pauseShareDownloadBtn->hide();
    m_resumeShareDownloadBtn->hide();
    m_shareDownloadProgressBar->setValue(0);

    QMessageBox::information(this, "下载完成",
                             QString("分享文件已保存到:\n%1\n大小: %2 MB")
                                 .arg(finalPath)
                                 .arg(session.totalSize / (1024.0 * 1024.0), 0, 'f', 2));

    m_shareDownloadSessions.remove(shareCode);
}

// 会话持久化方法
QString FileListWidget::getShareSessionsFilePath()
{
    QString configDir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    QDir dir(configDir);
    if (!dir.exists()) {
        dir.mkpath(".");
    }
    return configDir + "/share_download_sessions.ini";
}

void FileListWidget::saveShareDownloadSession(const QString &shareCode, const QString &savePath,
                                              qint64 receivedSize, qint64 totalSize)
{
    QSettings settings(getShareSessionsFilePath(), QSettings::IniFormat);

    settings.beginGroup(shareCode);
    settings.setValue("savePath", savePath);
    settings.setValue("receivedSize", receivedSize);
    settings.setValue("totalSize", totalSize);
    settings.setValue("lastUpdate", QDateTime::currentDateTime().toString());
    settings.endGroup();


}

void FileListWidget::loadShareDownloadSessions()
{
    QSettings settings(getShareSessionsFilePath(), QSettings::IniFormat);

    QStringList groups = settings.childGroups();


    for (const QString &shareCode : groups) {
        settings.beginGroup(shareCode);
        QString savePath = settings.value("savePath").toString();
        qint64 receivedSize = settings.value("receivedSize").toLongLong();
        qint64 totalSize = settings.value("totalSize").toLongLong();
        settings.endGroup();

        QString partialPath = savePath + ".part";
        if (QFile::exists(partialPath)) {
            QFileInfo partInfo(partialPath);
            if (partInfo.size() == receivedSize && receivedSize < totalSize && receivedSize > 0) {


                // 在 lambda 中捕获需要的变量，partialPath 在 lambda 内部重新构造
                QTimer::singleShot(2000, [this, shareCode, savePath, receivedSize, totalSize]() {
                    // 检查是否已经有活跃的会话
                    if (m_shareDownloadSessions.contains(shareCode)) {
                        return;
                    }

                    // 在 lambda 内部重新构造 partialPath
                    QString localPartialPath = savePath + ".part";

                    // 再次确认文件存在
                    if (!QFile::exists(localPartialPath)) {
                        removeShareDownloadSession(shareCode);
                        return;
                    }

                    QFileInfo partInfo(localPartialPath);
                    if (partInfo.size() != receivedSize) {
                        // 文件大小不匹配，删除无效的会话
                        QFile::remove(localPartialPath);
                        removeShareDownloadSession(shareCode);
                        return;
                    }

                    // 询问用户是否继续
                    int ret = QMessageBox::question(this, "发现未完成的分享下载",
                                                    QString("发现分享码 %1 有未完成的下载 (已完成 %2 MB / %3 MB)\n"
                                                            "是否继续下载？")
                                                        .arg(shareCode)
                                                        .arg(receivedSize / (1024.0 * 1024.0), 0, 'f', 2)
                                                        .arg(totalSize / (1024.0 * 1024.0), 0, 'f', 2),
                                                    QMessageBox::Yes | QMessageBox::No);

                    if (ret == QMessageBox::Yes) {
                        // 创建会话并恢复
                        ShareDownloadSession session;
                        session.shareCode = shareCode;
                        session.savePath = savePath;
                        session.totalSize = totalSize;
                        session.receivedSize = receivedSize;
                        session.isPaused = false;
                        session.isActive = true;
                        session.currentReply = nullptr;

                        // 打开文件（追加模式）
                        session.file = new QFile(localPartialPath);
                        if (session.file->open(QIODevice::Append)) {
                            m_shareDownloadSessions[shareCode] = session;
                            m_currentShareCode = shareCode;

                            // 显示进度条
                            m_shareDownloadProgressBar->setRange(0, 100);
                            int progress = (receivedSize * 100) / totalSize;
                            m_shareDownloadProgressBar->setValue(progress);
                            m_shareDownloadProgressBar->setFormat(QString("%1% (%2 MB / %3 MB)")
                                                                      .arg(progress)
                                                                      .arg(receivedSize / (1024.0 * 1024.0), 0, 'f', 2)
                                                                      .arg(totalSize / (1024.0 * 1024.0), 0, 'f', 2));
                            m_shareDownloadProgressBar->show();
                            m_pauseShareDownloadBtn->show();
                            m_resumeShareDownloadBtn->hide();

                            // 继续下载
                            resumeShareDownload(shareCode);
                        } else {
                            QMessageBox::warning(this, "错误",
                                                 QString("无法打开文件: %1").arg(session.file->errorString()));
                            delete session.file;
                            removeShareDownloadSession(shareCode);
                        }
                    } else {
                        // 用户选择不继续，删除 .part 文件和会话
                        QFile::remove(localPartialPath);
                        removeShareDownloadSession(shareCode);
                    }
                });
            } else if (receivedSize >= totalSize && totalSize > 0) {
                // 下载已完成但文件可能没有重命名
                QString finalPath = savePath;
                if (QFile::exists(partialPath) && !QFile::exists(finalPath)) {
                    QFile::rename(partialPath, finalPath);
                    qDebug() << "[ShareDownload] Renamed completed file:" << finalPath;
                }
                removeShareDownloadSession(shareCode);
            } else {
                // 无效的会话，清理
                QFile::remove(partialPath);
                removeShareDownloadSession(shareCode);
            }
        } else {
            // .part 文件不存在，删除无效的会话记录
            removeShareDownloadSession(shareCode);
        }
    }
}

void FileListWidget::removeShareDownloadSession(const QString &shareCode)
{
    QSettings settings(getShareSessionsFilePath(), QSettings::IniFormat);
    settings.remove(shareCode);
    qDebug() << "[ShareDownload] Removed session:" << shareCode;
}

// 按钮槽函数
void FileListWidget::onPauseShareDownload()
{
    if (!m_currentShareCode.isEmpty() && m_shareDownloadSessions.contains(m_currentShareCode)) {
        pauseShareDownload(m_currentShareCode);
    }
}

void FileListWidget::onResumeShareDownload()
{
    if (!m_currentShareCode.isEmpty() && m_shareDownloadSessions.contains(m_currentShareCode)) {
        resumeShareDownload(m_currentShareCode);
    }
}



// ============ 分享功能实现 ============

void FileListWidget::onShareFile()
{
    if (!m_serverAlive) {
        emit logout();
        return;
    }

    if (selectedRow < 0) return;

    QListWidgetItem *item = fileListWidget->item(selectedRow);
    QString fileName = item->data(Qt::UserRole).toString();

    qDebug() << "FileListWidget: Sharing file:" << fileName;

    requestCreateShare(fileName);
}

void FileListWidget::requestCreateShare(const QString &fileName)
{
    if (!networkManager) {
        QMessageBox::warning(this, "错误", "未连接到服务器");
        return;
    }

    QJsonObject data;
    data["fileName"] = fileName;

    QUrl url(baseUrl + "/api/share/create");
    QNetworkRequest request(url);
    request.setRawHeader("Authorization", ("Bearer " + authToken).toUtf8());
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setTransferTimeout(10000);

    qDebug() << "FileListWidget: Sending share create request for:" << fileName;

    QNetworkReply *reply = networkManager->post(request, QJsonDocument(data).toJson());
    reply->setParent(this);

    connect(reply, &QNetworkReply::finished, [this, reply, fileName]() {
        if (reply->error() != QNetworkReply::NoError) {
            qDebug() << "Share create error:" << reply->errorString();
            QMessageBox::warning(this, "分享失败",
                                 QString("创建分享失败: %1").arg(reply->errorString()));
            reply->deleteLater();
            return;
        }

        QByteArray responseData = reply->readAll();
        qDebug() << "Share create response:" << responseData;

        QJsonParseError error;
        QJsonDocument doc = QJsonDocument::fromJson(responseData, &error);

        if (error.error != QJsonParseError::NoError) {
            qDebug() << "JSON parse error:" << error.errorString();
            QMessageBox::warning(this, "分享失败", "服务器响应格式错误");
            reply->deleteLater();
            return;
        }

        QJsonObject obj = doc.object();
        if (obj["code"].toInt() != 200) {
            QString message = obj["message"].toString();
            QMessageBox::warning(this, "分享失败", message);
            reply->deleteLater();
            return;
        }

        QJsonObject result = obj["data"].toObject();
        QString shareUrl = result["shareUrl"].toString();
        QString shareCode = result["shareCode"].toString();

        qDebug() << "Share created - code:" << shareCode << "url:" << shareUrl;

        // 复制链接到剪贴板
        QApplication::clipboard()->setText(shareUrl);

        QMessageBox::information(this, "分享成功",
                                 QString("分享链接已复制到剪贴板\n\n链接: %1\n\n"
                                         "分享码: %2\n"
                                         "其他人可以通过此链接下载文件。")
                                     .arg(shareUrl).arg(shareCode));

        reply->deleteLater();
    });
}



void FileListWidget::onViewMyShares()
{
    if (!m_serverAlive) {
        emit logout();
        return;
    }

    qDebug() << "FileListWidget: Viewing my shares";
    requestGetShareList();
}

void FileListWidget::requestGetShareList()
{
    if (!networkManager) {
        QMessageBox::warning(this, "错误", "未连接到服务器");
        return;
    }

    QUrl url(baseUrl + "/api/share/list");
    QNetworkRequest request(url);
    request.setRawHeader("Authorization", ("Bearer " + authToken).toUtf8());
    request.setTransferTimeout(10000);

    QNetworkReply *reply = networkManager->get(request);
    reply->setParent(this);

    connect(reply, &QNetworkReply::finished, [this, reply]() {
        if (reply->error() != QNetworkReply::NoError) {
            qDebug() << "Get share list error:" << reply->errorString();
            reply->deleteLater();
            return;
        }

        QByteArray responseData = reply->readAll();
        QJsonParseError error;
        QJsonDocument doc = QJsonDocument::fromJson(responseData, &error);

        if (error.error != QJsonParseError::NoError) {
            qDebug() << "JSON parse error:" << error.errorString();
            reply->deleteLater();
            return;
        }

        QJsonObject obj = doc.object();
        if (obj["code"].toInt() == 200) {
            QJsonObject data = obj["data"].toObject();
            QJsonArray shares = data["shares"].toArray();
            showShareListDialog(shares);
        } else {
            QMessageBox::warning(this, "获取失败", obj["message"].toString());
        }

        reply->deleteLater();
    });
}

void FileListWidget::showShareListDialog(const QJsonArray &shares)
{
    QDialog dialog(this);
    dialog.setWindowTitle("我的分享");
    dialog.resize(500, 400);

    QVBoxLayout *layout = new QVBoxLayout(&dialog);

    QListWidget *listWidget = new QListWidget();

    for (const QJsonValue &val : shares) {
        QJsonObject obj = val.toObject();
        QString text = QString("%1  (分享码: %2)")
                           .arg(obj["fileName"].toString())
                           .arg(obj["shareCode"].toString());
        QListWidgetItem *item = new QListWidgetItem(text);
        item->setData(Qt::UserRole, obj["shareCode"].toString());
        listWidget->addItem(item);
    }

    QHBoxLayout *btnLayout = new QHBoxLayout();
    QPushButton *cancelBtn = new QPushButton("取消分享");
    QPushButton *closeBtn = new QPushButton("关闭");

    btnLayout->addStretch();
    btnLayout->addWidget(cancelBtn);
    btnLayout->addWidget(closeBtn);

    layout->addWidget(listWidget);
    layout->addLayout(btnLayout);

    connect(closeBtn, &QPushButton::clicked, &dialog, &QDialog::accept);
    connect(cancelBtn, &QPushButton::clicked, [&]() {
        QListWidgetItem *item = listWidget->currentItem();
        if (item) {
            QString shareCode = item->data(Qt::UserRole).toString();
            requestCancelShare(shareCode);
            dialog.accept();
        } else {
            QMessageBox::warning(&dialog, "提示", "请先选择要取消的分享");
        }
    });

    dialog.exec();
}

void FileListWidget::requestCancelShare(const QString &shareCode)
{
    if (!networkManager) return;

    QUrl url(baseUrl + "/api/share/" + shareCode);
    QNetworkRequest request(url);
    request.setRawHeader("Authorization", ("Bearer " + authToken).toUtf8());

    QNetworkReply *reply = networkManager->deleteResource(request);
    reply->setParent(this);

    connect(reply, &QNetworkReply::finished, [reply]() {
        if (reply->error() == QNetworkReply::NoError) {
            QMessageBox::information(nullptr, "成功", "分享已取消");
        }
        reply->deleteLater();
    });
}
