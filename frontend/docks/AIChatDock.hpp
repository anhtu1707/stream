#pragma once

#include "OBSDock.hpp"

class QTextEdit;
class QLineEdit;
class QPushButton;
class QNetworkAccessManager;
class QNetworkReply;

class AIChatDock : public OBSDock {
	Q_OBJECT

public:
	AIChatDock(QWidget *parent = nullptr);

private slots:
	void OnSendMessage();
	void OnReplyFinished();

private:
	QTextEdit *chatHistory;
	QLineEdit *userInput;
	QPushButton *sendButton;
	QNetworkAccessManager *networkManager;
	QNetworkReply *currentReply = nullptr;

	void AddMessage(const QString &prefix, const QString &message);
};
