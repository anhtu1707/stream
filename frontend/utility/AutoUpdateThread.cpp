#include "AutoUpdateThread.hpp"

#include <OBSApp.hpp>
#include <qt-wrappers.hpp>

#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDesktopServices>
#include <QUrl>
#include <QEventLoop>

#include "moc_AutoUpdateThread.cpp"

/* ------------------------------------------------------------------------ */

#define GITHUB_API_URL "https://api.github.com/repos/anhtu1707/stream/releases/latest"
#define CURRENT_VERSION "1.0.0"

/* ------------------------------------------------------------------------ */

void AutoUpdateThread::infoMsg(const QString &title, const QString &text)
{
	OBSMessageBox::information(App()->GetMainWindow(), title, text);
}

void AutoUpdateThread::info(const QString &title, const QString &text)
{
	QMetaObject::invokeMethod(this, "infoMsg", Qt::BlockingQueuedConnection, Q_ARG(QString, title),
				  Q_ARG(QString, text));
}

/* ------------------------------------------------------------------------ */

static bool CompareVersions(const QString &remoteTag, bool *updateAvailable)
{
	QString remote = remoteTag;
	if (remote.startsWith("v") || remote.startsWith("V"))
		remote = remote.mid(1);

	QString current = CURRENT_VERSION;

	QStringList remoteParts = remote.split(".");
	QStringList currentParts = current.split(".");

	for (int i = 0; i < 3; i++) {
		int r = (i < remoteParts.size()) ? remoteParts[i].toInt() : 0;
		int c = (i < currentParts.size()) ? currentParts[i].toInt() : 0;

		if (r > c) {
			*updateAvailable = true;
			return true;
		} else if (r < c) {
			*updateAvailable = false;
			return true;
		}
	}

	*updateAvailable = false;
	return true;
}

/* ------------------------------------------------------------------------ */

void AutoUpdateThread::run()
try {
	struct FinishedTrigger {
		inline ~FinishedTrigger() { QMetaObject::invokeMethod(App()->GetMainWindow(), "updateCheckFinished"); }
	} finishedTrigger;

	/* ----------------------------------- *
	 * fetch latest release from GitHub    */

	QNetworkAccessManager manager;
	QNetworkRequest request;
	request.setUrl(QUrl(GITHUB_API_URL));
	request.setRawHeader("Accept", "application/vnd.github.v3+json");
	request.setRawHeader("User-Agent", "OBS-Studio-Custom-Updater");

	QEventLoop loop;
	QNetworkReply *reply = manager.get(request);
	QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
	loop.exec();

	if (reply->error() != QNetworkReply::NoError) {
		if (manualUpdate)
			info(QTStr("Updater.FailedToLaunch"),
			     QString("Failed to check for updates: %1").arg(reply->errorString()));
		reply->deleteLater();
		return;
	}

	QByteArray responseData = reply->readAll();
	reply->deleteLater();

	/* ----------------------------------- *
	 * parse GitHub API response           */

	QJsonDocument doc = QJsonDocument::fromJson(responseData);
	if (!doc.isObject()) {
		if (manualUpdate)
			info(QTStr("Updater.FailedToLaunch"), "Failed to parse update response.");
		return;
	}

	QJsonObject root = doc.object();
	QString tagName = root["tag_name"].toString();
	QString releaseName = root["name"].toString();
	QString releaseBody = root["body"].toString();
	QString htmlUrl = root["html_url"].toString();

	/* Get download URL from assets */
	QString downloadUrl = htmlUrl;
	QJsonArray assets = root["assets"].toArray();
	for (const QJsonValue &val : assets) {
		QJsonObject asset = val.toObject();
		QString assetName = asset["name"].toString();
		if (assetName.endsWith(".exe") || assetName.endsWith(".zip")) {
			downloadUrl = asset["browser_download_url"].toString();
			break;
		}
	}

	if (tagName.isEmpty()) {
		if (manualUpdate)
			info(QTStr("Updater.FailedToLaunch"), "Could not determine latest version.");
		return;
	}

	/* ----------------------------------- *
	 * compare versions                    */

	bool updateAvailable = false;
	if (!CompareVersions(tagName, &updateAvailable))
		return;

	if (!updateAvailable) {
		if (manualUpdate)
			info(QTStr("Updater.NoUpdatesAvailable.Title"), QTStr("Updater.NoUpdatesAvailable.Text"));
		return;
	}

	/* ----------------------------------- *
	 * show update dialog                  */

	QString updateText = QString("<h3>%1 %2</h3><p>%3</p>").arg(
		"Phiên bản mới:", tagName, releaseBody.left(500));

	QMetaObject::invokeMethod(
		App()->GetMainWindow(),
		[updateText, downloadUrl]() {
			QMessageBox::StandardButton btn = OBSMessageBox::question(
				App()->GetMainWindow(),
				"Cập nhật mới",
				updateText + "\n\nBạn có muốn tải về không?",
				QMessageBox::Yes | QMessageBox::No);

			if (btn == QMessageBox::Yes) {
				QDesktopServices::openUrl(QUrl(downloadUrl));
			}
		},
		Qt::BlockingQueuedConnection);

} catch (...) {
	blog(LOG_WARNING, "%s: Unknown error occurred during update check", __FUNCTION__);
}
