#ifndef FILELISTWIDGET_H
#define FILELISTWIDGET_H

#include <QWidget>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QListWidget>
#include <QPushButton>
#include <QLabel>
#include <QMenu>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileDialog>
#include <QMessageBox>
#include <QInputDialog>
#include <QTimer>
#include <QGridLayout>
#include <QDebug>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QHttpMultiPart>
#include <QHttpPart>
#include <QDesktopServices>
#include <QUrl>
#include <QDir>
#include <QImage>
#include <QMediaPlayer>
#include <QVideoWidget>
#include <QAudioOutput>
#include <QMediaMetaData>
#include <QDialog>
#include <QSlider>
#include <QStyle>
#include <QProgressBar>
#include <QStandardPaths>
#include <QSettings>
#include <QClipboard>

class FileListWidget : public QWidget
{
    Q_OBJECT

public:
    explicit FileListWidget(QWidget *parent = nullptr);
    ~FileListWidget();
    void setUserInfo(const QString &username, const QString &account);
    void setNetworkManager(QNetworkAccessManager *manager, const QString &baseUrl, const QString &token);
    void refreshFileList();
    void completeDownload();

    void checkAndResumeDownloads();

    // 设置回收站模式的方法
    void setRecycleBinMode(bool isRecycleBin);
    void refreshRecycleBinList();  // 刷新回收站列表


    void resetState();  // 重置所有状态


signals:
    void logout();

private slots:
    void onUploadClicked();
    void onRefreshClicked();
    void onLogoutClicked();
    void onNetworkReply(QNetworkReply *reply);
    void onErrorOccurred(QNetworkReply::NetworkError error);
    void onFileItemClicked(QListWidgetItem *item);
    void onFileItemDoubleClicked(QListWidgetItem *item);
    void onFileItemRightClicked(const QPoint &pos);
    void onOpenFile();
    void onDownloadFile();
    void onRenameFile();
    void onDeleteFile();
    void checkServerAlive();

    // 视频播放相关槽函数
    void onStreamVideo(const QString &fileName);
    void playVideoWithToken(const QString &streamUrl, const QString &fileName);
    void onVideoPositionChanged(qint64 position);
    void onVideoDurationChanged(qint64 duration);
    void onVideoPlay();
    void onVideoPause();
    void onVideoStop();
    void onVideoSliderMoved(int position);
    void onVideoError(QMediaPlayer::Error error);

    // 断点续传相关槽函数
    void handleUploadChunkReply(QNetworkReply *reply, const QString &sessionId);
    void handleDownloadRangeReply(QNetworkReply *reply, const QString &fileName, QByteArray *buffer);
    void updateUploadProgress(const QString &sessionId);
    void updateDownloadProgress(const QString &fileName);
    void onPauseUploadClicked();
    void onResumeUploadClicked();
    void onPauseDownloadClicked();
    void onResumeDownloadClicked();


    // 回收站相关槽函数
    void onRecycleBinClicked();
    void onBackToFilesClicked();
    void onEmptyRecycleBin();
    void onRestoreFile();           // 恢复选中的文件
    void onRestoreAllFiles();       // 恢复所有文件
    void onPermanentDeleteFile();   // 永久删除选中的文件


    void onDownloadByShareCode();      // 通过分享码下载
    void onPauseShareDownload();       // 暂停分享下载
    void onResumeShareDownload();      // 恢复分享下载

    void onShareFile();              // 分享文件
    void onViewMyShares();           // 查看我的分享（如果还没有）



protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void setupUI();

    void sendRequest(const QString &endpoint,
                     const QJsonObject &data = QJsonObject(),
                     QHttpMultiPart *multiPart = nullptr,
                     QNetworkAccessManager::Operation method = QNetworkAccessManager::PostOperation);

    void parseResponse(QNetworkReply *reply);
    void downloadFile(const QString &filename);
    void uploadFile(const QString &filePath);
    void addFileItem(const QString &fileName, const QString &fileType,
                     qint64 fileSize, const QDateTime &modifiedTime);
    void updateItemColors();
    void showFileContent(const QString &fileName, const QByteArray &content);
    void showTextPreview(const QString &fileName, const QByteArray &content);
    void openWithSystemViewer(const QString &fileName, const QByteArray &content);



    void saveDownloadSession(const QString &fileName, const QString &savePath, qint64 receivedSize, qint64 totalSize);
    void loadDownloadSessions();
    void removeDownloadSession(const QString &fileName);
    QString getSessionsFilePath();
    void autoResumePendingDownloads();
    void autoResumeDownload(const QString &fileName, const QString &savePath,
                            qint64 receivedSize, qint64 totalSize);
    void retryAutoResume(int retryCount);
    void performAutoResume();






    // 下载相关
    bool m_isDownloading;
    QString m_downloadFilename;
    QString m_downloadSavePath;
    qint64 m_downloadTotalSize;
    qint64 m_downloadReceived;
    QFile *m_downloadFile;
    void cleanupDownload();
    bool verifyDownloadedFile();

    // 上传相关
    bool m_isUploading;
    QString m_uploadFilename;
    QString m_uploadFilePath;
    qint64 m_uploadTotalSize;
    qint64 m_uploadSent;
    QFile *m_uploadFile;
    void startFileUpload();
    void sendNextUploadChunk();
    void cleanupUpload();

    // 视频播放相关
    QMediaPlayer *m_mediaPlayer;
    QVideoWidget *m_videoWidget;
    QAudioOutput *m_audioOutput;
    QDialog *m_videoDialog;
    QSlider *m_videoSlider;
    QLabel *m_timeLabel;
    QPushButton *m_playPauseBtn;
    bool m_isSliderPressed;
    qint64 m_currentDuration;
    void stopVideoPlayback();  // 停止视频播放

    QNetworkAccessManager *networkManager;
    QString baseUrl;
    QString authToken;

    QString username;
    QString account;

    QLabel *userInfoLabel;
    QListWidget *fileListWidget;
    QPushButton *refreshButton;
    QPushButton *uploadButton;
    QPushButton *logoutButton;

    QMenu *contextMenu;
    QAction *openAction;
    QAction *downloadAction;
    QAction *renameAction;
    QAction *deleteAction;



    // 回收站相关成员
    QWidget *m_recycleBinButtonContainer;  // 按钮容器
    QAction *restoreFromRecycleAction;     // 右键恢复菜单
    QAction *permanentDeleteFromRecycleAction; // 右键永久删除菜单

    int selectedRow;

    QTimer *m_heartbeatTimer;
    bool m_serverAlive;


    // 断点续传相关结构
    struct UploadSession {
        QString sessionId;
        QString filename;
        QString filePath;
        qint64 totalSize;
        qint64 receivedSize;
        bool isPaused;
        bool isActive;
        QFile *file;
        QNetworkReply *currentReply;
        QTimer *progressTimer;
    };

    struct DownloadSession {
        QString filename;
        QString savePath;
        qint64 totalSize;
        qint64 receivedSize;
        bool isPaused;
        bool isActive;
        QFile *file;
        QNetworkReply *currentReply;
    };

    // 分享下载会话（与普通下载类似）
    struct ShareDownloadSession {
        QString shareCode;          // 分享码
        QString fileName;           // 文件名
        QString savePath;           // 保存路径
        qint64 totalSize;           // 文件总大小
        qint64 receivedSize;        // 已接收大小
        bool isPaused;              // 是否暂停
        bool isActive;              // 是否活跃
        QFile *file;                // 文件句柄
        QNetworkReply *currentReply;// 当前请求
    };

    QMap<QString, UploadSession> m_uploadSessions;
    QMap<QString, DownloadSession> m_downloadSessions;
    QString m_currentSessionId;

    QMap<QString, QString> m_savedDownloadPaths;  // fileName -> savePath
    bool m_autoResumeDone;  // 是否已经执行过自动恢复


    // 方法声明
    void startResumableUpload(const QString &filePath);
    void pauseUpload(const QString &sessionId);
    void resumeUpload(const QString &sessionId);
    void uploadNextChunk(const QString &sessionId);
    void startResumableDownload(const QString &fileName, const QString &savePath);
    void pauseDownload(const QString &fileName);
    void resumeDownload(const QString &fileName);
    void downloadNextRange(const QString &fileName);


    // 回收站相关方法
    void setupRecycleBinUI();
    void updateRecycleBinButtonsState();
    void sendRecycleBinRequest(const QString &endpoint, const QJsonObject &data = QJsonObject(),
                               QNetworkAccessManager::Operation method = QNetworkAccessManager::PostOperation);
    void handleRecycleBinResponse(const QJsonObject &data, const QString &message);
    void displayRecycleBinFiles(const QJsonObject &data);
    void addRecycleBinItem(const QString &recycledName, const QString &originalName,
                           qint64 fileSize, const QDateTime &deletedTime);


    // UI 元素
    QPushButton *pauseUploadBtn;
    QPushButton *resumeUploadBtn;
    QPushButton *pauseDownloadBtn;
    QPushButton *resumeDownloadBtn;
    QProgressBar *uploadProgressBar;
    QProgressBar *downloadProgressBar;

    // UI 元素 - 回收站相关
    QPushButton *recycleBinButton;      // 回收站按钮
    QPushButton *emptyRecycleBinButton; // 清空回收站按钮
    QPushButton *restoreFileButton;     // 恢复选中文件按钮
    QPushButton *restoreAllButton;      // 恢复所有文件按钮
    QPushButton *permanentDeleteButton; // 永久删除选中文件按钮


    bool m_isRecycleBinMode;            // 是否处于回收站模式
    QLabel *recycleBinInfoLabel;        // 回收站信息标签
    QStringList m_recycleBinFiles;      // 回收站文件列表（用于存储原始文件名映射）


    // 下载相关常量
    static constexpr qint64 DOWNLOAD_CHUNK_SIZE = 1024 * 1024; // 1MB


    void handleDownloadCompletion(const QString &fileName);
    bool verifyDownloadedFile(const QString &fileName, const QString &filePath);

    std::atomic<bool> m_isClosing{false};  // 添加这个成员变量


    QMap<QString, ShareDownloadSession> m_shareDownloadSessions;  // shareCode -> session
    QString m_currentShareCode;  // 当前正在操作的分享码

    void startShareDownload(const QString &shareCode);
    void pauseShareDownload(const QString &shareCode);
    void resumeShareDownload(const QString &shareCode);
    void downloadShareNextRange(const QString &shareCode);
    void handleShareDownloadReply(QNetworkReply *reply, const QString &shareCode);
    void updateShareDownloadProgress(const QString &shareCode);
    void handleShareDownloadCompletion(const QString &shareCode);
    void saveShareDownloadSession(const QString &shareCode, const QString &savePath,
                                  qint64 receivedSize, qint64 totalSize);
    void loadShareDownloadSessions();
    void removeShareDownloadSession(const QString &shareCode);
    QString getShareSessionsFilePath();


    QProgressBar *m_shareDownloadProgressBar;
    QPushButton *m_pauseShareDownloadBtn;
    QPushButton *m_resumeShareDownloadBtn;


    void requestCreateShare(const QString &fileName);  // 请求创建分享
    void requestGetShareList();                         // 获取分享列表
    void requestCancelShare(const QString &shareCode);  // 取消分享
    void showShareListDialog(const QJsonArray &shares); // 显示分享列表对话框


};

#endif // FILELISTWIDGET_H
