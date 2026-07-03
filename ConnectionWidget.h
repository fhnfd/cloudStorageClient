#ifndef CONNECTIONWIDGET_H
#define CONNECTIONWIDGET_H

#include <QWidget>
#include <QPushButton>
#include <QLineEdit>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QTimer>
#include <QIntValidator>

class ConnectionWidget : public QWidget
{
    Q_OBJECT

public:
    explicit ConnectionWidget(QWidget *parent = nullptr);
    void resetState();

signals:
    void connectRequested(const QString &ip, quint16 port);
    void connectionTimeout();

private slots:
    void onConnectClicked();
    void onTimeout();

private:
    void setupUI();
    void setConnectingState(bool connecting);

    QLineEdit *ipEdit;
    QLineEdit *portEdit;
    QPushButton *connectButton;
    QLabel *statusLabel;
    QTimer *timeoutTimer;
    bool isConnecting;
};

#endif // CONNECTIONWIDGET_H
