#ifndef LOGINWIDGET_H
#define LOGINWIDGET_H

#include <QWidget>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QLineEdit>
#include <QLabel>
#include <QRadioButton>
#include <QButtonGroup>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QJsonObject>
#include <QJsonDocument>

class LoginWidget : public QWidget
{
    Q_OBJECT

public:
    explicit LoginWidget(QWidget *parent = nullptr);
    void setNetworkManager(QNetworkAccessManager *manager, const QString &baseUrl);
    void resetState();

signals:
    void loginSuccessful(const QString &username, const QString &account, const QString &token);  // 确保有这个信号
    void registerSuccessful(const QString &username, const QString &account);
    void returnToConnection();

private slots:
    void onLoginClicked();
    void onRegisterClicked();
    void onReturnClicked();
    void onNetworkReply(QNetworkReply *reply);

private:
    void setupUI();
    void updateMode();
    void sendRequest(const QString &endpoint, const QJsonObject &data);

    QNetworkAccessManager *networkManager;
    QString baseUrl;

    QRadioButton *loginRadio;
    QRadioButton *registerRadio;
    QButtonGroup *modeGroup;

    QLineEdit *accountEdit;
    QLineEdit *usernameEdit;
    QLineEdit *passwordEdit;
    QLineEdit *confirmPasswordEdit;

    QPushButton *actionButton;
    QPushButton *returnButton;
    QLabel *statusLabel;

    bool isLoginMode;
};

#endif // LOGINWIDGET_H
