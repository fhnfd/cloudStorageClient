#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include <QMessageBox>
#include <QDebug>
#include "loginwidget.h"
#include "filelistwidget.h"
#include <QCloseEvent>
#include <QMenuBar>
#include <QAction>

// 初始化静态成员
int MainWindow::windowCount = 0;


class LoginWindow : public QMainWindow
{
public:
    LoginWindow(const QString &baseUrl, QNetworkAccessManager *manager, QWidget *parent = nullptr)
        : QMainWindow(parent)
    {
        setWindowTitle("网盘客户端 - 登录");
        resize(900, 600);

        // 设置白色背景
        setAutoFillBackground(true);
        QPalette palette = this->palette();
        palette.setColor(QPalette::Window, Qt::white);
        setPalette(palette);

        // 创建堆叠窗口
        QStackedWidget *stackedWidget = new QStackedWidget(this);
        setCentralWidget(stackedWidget);

        // 创建登录界面和文件列表界面
        LoginWidget *loginWidget = new LoginWidget();
        FileListWidget *fileListWidget = new FileListWidget();

        stackedWidget->addWidget(loginWidget);
        stackedWidget->addWidget(fileListWidget);

        // 设置网络管理器
        loginWidget->setNetworkManager(manager, baseUrl);

        // 连接登录成功信号
        connect(loginWidget, &LoginWidget::loginSuccessful,
                [this, stackedWidget, loginWidget, fileListWidget, manager, baseUrl]
                (const QString &username, const QString &account, const QString &token) {
                    qDebug() << "LoginWindow: Login successful";

                    // 设置文件列表界面
                    fileListWidget->setUserInfo(username, account);
                    fileListWidget->setNetworkManager(manager, baseUrl, token);

                    // 切换到文件列表界面
                    stackedWidget->setCurrentWidget(fileListWidget);
                });

        // 连接返回连接界面信号
        connect(loginWidget, &LoginWidget::returnToConnection,
                [this]() {
                    qDebug() << "LoginWindow: Return to connection";
                    this->close();
                });

        // 连接登出信号
        connect(fileListWidget, &FileListWidget::logout,
                [this, stackedWidget, loginWidget]() {
                    qDebug() << "LoginWindow: Logout";
                    loginWidget->resetState();
                    stackedWidget->setCurrentWidget(loginWidget);
                });

        // 初始显示登录界面
        stackedWidget->setCurrentWidget(loginWidget);

        // 确保窗口关闭时能触发 FileListWidget 的 closeEvent
        setAttribute(Qt::WA_DeleteOnClose);
    }

protected:
    void closeEvent(QCloseEvent *event)
    {
        qDebug() << "LoginWindow: Close event triggered";

        // 先关闭 FileListWidget（如果存在），确保它发送登出请求
        QStackedWidget *stackedWidget = findChild<QStackedWidget*>();
        if (stackedWidget) {
            FileListWidget *fileListWidget = stackedWidget->findChild<FileListWidget*>();
            if (fileListWidget && fileListWidget->isVisible()) {
                qDebug() << "LoginWindow: Closing FileListWidget first";
                fileListWidget->close();  // 这会触发上面的 closeEvent
            }
        }

        event->accept();
    }
};

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , networkManager(nullptr)
{
    ui->setupUi(this);

    // 增加窗口计数（主窗口）
    windowCount++;
    qDebug() << "MainWindow created. Total windows:" << windowCount;

    // 设置窗口属性
    this->setWindowTitle("网盘连接器");
    this->resize(500, 400);

    // 设置白色背景
    this->setAutoFillBackground(true);
    QPalette palette = this->palette();
    palette.setColor(QPalette::Window, Qt::white);
    this->setPalette(palette);

    setupUI();
    setupConnections();
}

MainWindow::~MainWindow()
{
    windowCount--;
    qDebug() << "MainWindow destroyed. Remaining windows:" << windowCount;

    cleanupNetwork();
    delete ui;
}


void MainWindow::createNewLoginWindow(const QString &baseUrl)
{
    // 创建新的网络管理器
    QNetworkAccessManager *newManager = new QNetworkAccessManager();
    newManager->setTransferTimeout(30000);

    // 创建新的登录窗口
    LoginWindow *loginWindow = new LoginWindow(baseUrl, newManager);
    loginWindow->setAttribute(Qt::WA_DeleteOnClose);
    loginWindow->show();

    // 窗口数量增加
    windowCount++;
    qDebug() << "New LoginWindow created. Total windows:" << windowCount;

    // 使用普通函数指针连接，不使用 lambda 捕获 this
    connect(loginWindow, &QMainWindow::destroyed, this, &MainWindow::onLoginWindowDestroyed);
}

// 处理登录窗口销毁的槽函数
void MainWindow::onLoginWindowDestroyed()
{
    windowCount--;
    qDebug() << "LoginWindow destroyed. Remaining windows:" << windowCount;

    // 如果是最后一个窗口，退出程序
    if (windowCount <= 0) {
        qDebug() << "Last window closed, application will exit";
        QApplication::quit();
    }
}

void MainWindow::cleanupNetwork()
{
    if (networkManager) {
        networkManager->deleteLater();
        networkManager = nullptr;
    }
}

void MainWindow::setupUI()
{
    // 直接使用连接界面作为中央部件
    connectionWidget = new ConnectionWidget(this);
    setCentralWidget(connectionWidget);
}

void MainWindow::setupConnections()
{
    qDebug() << "MainWindow: Setting up connections";

    // 连接请求信号 - 每次点击连接都创建新窗口
    connect(connectionWidget, &ConnectionWidget::connectRequested,
            [this](const QString& ip, quint16 port) {
                qDebug() << "MainWindow: Connect requested to" << ip << ":" << port;

                // 构建基础URL
                QString baseUrl = QString("http://%1:%2").arg(ip).arg(port);

                // 创建新的登录窗口
                createNewLoginWindow(baseUrl);

                // 重置连接界面状态，以便下次连接
                connectionWidget->resetState();
            });

    // 连接超时信号
    connect(connectionWidget, &ConnectionWidget::connectionTimeout,
            [this]() {
                qDebug() << "MainWindow: Connection timeout";
                connectionWidget->resetState();
            });
}

void MainWindow::onNetworkError(QNetworkReply::NetworkError error)
{
    Q_UNUSED(error);
    QString errorMsg = networkManager ? "网络连接错误" : "未知错误";
    qDebug() << "MainWindow: Network error:" << errorMsg;

    QMessageBox::warning(this, "连接错误",
                         QString("与服务器的连接失败:\n%1").arg(errorMsg));

    connectionWidget->resetState();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    qDebug() << "MainWindow: Close event triggered";

    event->accept();

    // 如果是最后一个窗口，退出程序
    if (windowCount <= 1) {
        qDebug() << "Last window closed, application will exit";
        QApplication::quit();
    }
}
