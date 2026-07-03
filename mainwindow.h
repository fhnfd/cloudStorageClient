#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QStackedWidget>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include "connectionwidget.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();


    void createNewLoginWindow(const QString &baseUrl);

private slots:
    void onNetworkError(QNetworkReply::NetworkError error);
    void onLoginWindowDestroyed();  // 处理登录窗口销毁

private:
    void setupUI();
    void setupConnections();
    void cleanupNetwork();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    Ui::MainWindow *ui;
    ConnectionWidget *connectionWidget;

    QNetworkAccessManager *networkManager;
    QString m_baseUrl;

    // 静态成员：跟踪窗口数量
    static int windowCount;
};

#endif // MAINWINDOW_H
