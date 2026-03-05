#include "AIChatDock.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTextEdit>
#include <QLineEdit>
#include <QPushButton>
#include <QDateTime>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkRequest>
#include <QtNetwork/QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

#include <OBSApp.hpp>
#include <qt-wrappers.hpp>

AIChatDock::AIChatDock(QWidget *parent) : OBSDock(parent)
{
	setWindowTitle(QTStr("AIChat.Title"));
	setObjectName("aiChatDock");

	QWidget *container = new QWidget(this);
	QVBoxLayout *layout = new QVBoxLayout(container);

	chatHistory = new QTextEdit(this);
	chatHistory->setReadOnly(true);
	chatHistory->setPlaceholderText(QTStr("AIChat.HistoryPlaceholder"));
	
	chatHistory->setStyleSheet("QTextEdit { background-color: #1a1a1a; color: #e0e0e0; border: 1px solid #333; padding: 5px; }");

	QHBoxLayout *inputLayout = new QHBoxLayout();
	userInput = new QLineEdit(this);
	userInput->setPlaceholderText(QTStr("AIChat.UserInputPlaceholder"));
	
	sendButton = new QPushButton(QTStr("AIChat.Send"), this);

	inputLayout->addWidget(userInput);
	inputLayout->addWidget(sendButton);

	layout->addWidget(chatHistory);
	layout->addLayout(inputLayout);

	setWidget(container);

	networkManager = new QNetworkAccessManager(this);

	connect(sendButton, &QPushButton::clicked, this, &AIChatDock::OnSendMessage);
	connect(userInput, &QLineEdit::returnPressed, this, &AIChatDock::OnSendMessage);
}

void AIChatDock::OnSendMessage()
{
	QString text = userInput->text().trimmed();
	if (text.isEmpty())
		return;

	if (currentReply)
		return;

	AddMessage(QTStr("AIChat.UserPrefix"), text);
	userInput->clear();

	const char *apiKey = config_get_string(App()->GetUserConfig(), "AIChat", "ApiKey");
	const char *model = config_get_string(App()->GetUserConfig(), "AIChat", "Model");
	const char *baseUrl = config_get_string(App()->GetUserConfig(), "AIChat", "BaseUrl");

	bool hasApiKey = apiKey && strlen(apiKey) > 0;
	bool hasBaseUrl = baseUrl && strlen(baseUrl) > 0;

	if (!hasApiKey && !hasBaseUrl) {
		AddMessage(QTStr("AIChat.AIPrefix"), "Please configure your API Key or Base URL in Settings -> AI Chat.");
		return;
	}

	QString urlString = hasBaseUrl ? QString(baseUrl) : "https://api.openai.com/v1";
	if (!urlString.endsWith("/chat/completions")) {
		if (!urlString.endsWith("/")) urlString += "/";
		urlString += "chat/completions";
	}

	QNetworkRequest request;
	request.setUrl(QUrl(urlString));
	request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
	if (hasApiKey)
		request.setRawHeader("Authorization", "Bearer " + QByteArray(apiKey));

	QJsonObject root;
	root["model"] = (model && strlen(model) > 0) ? model : "gpt-4o";
	
	QJsonArray messages;

	QJsonObject systemMsg;
	systemMsg["role"] = "system";
	systemMsg["content"] = "Bạn là trợ lý AI hữu ích. Luôn trả lời bằng tiếng Việt.";
	messages.append(systemMsg);

	QJsonObject message;
	message["role"] = "user";
	message["content"] = text;
	messages.append(message);
	root["messages"] = messages;

	QJsonDocument doc(root);
	QByteArray data = doc.toJson();

	currentReply = networkManager->post(request, data);
	connect(currentReply, &QNetworkReply::finished, this, &AIChatDock::OnReplyFinished);
}

void AIChatDock::OnReplyFinished()
{
	if (!currentReply)
		return;

	if (currentReply->error() == QNetworkReply::NoError) {
		QByteArray response = currentReply->readAll();
		QJsonDocument doc = QJsonDocument::fromJson(response);
		QJsonObject root = doc.object();
		QJsonArray choices = root["choices"].toArray();
		if (!choices.isEmpty()) {
			QJsonObject choice = choices[0].toObject();
			QJsonObject message = choice["message"].toObject();
			QString content = message["content"].toString();
			AddMessage(QTStr("AIChat.AIPrefix"), content);
		} else {
			AddMessage(QTStr("AIChat.AIPrefix"), "Error: Unexpected API response format.");
		}
	} else {
		AddMessage(QTStr("AIChat.AIPrefix"), "Error: " + currentReply->errorString());
	}

	currentReply->deleteLater();
	currentReply = nullptr;
}

void AIChatDock::AddMessage(const QString &prefix, const QString &message)
{
	QString timestamp = QDateTime::currentDateTime().toString("HH:mm:ss");
	chatHistory->append(QString("<b>[%1] %2:</b> %3").arg(timestamp, prefix, message));
}
