#include "AccessHeaders.h"

#include <QByteArray>
#include <QDebug>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QtWebEngineCore/QWebEngineUrlRequestInfo>
#include <QtWebEngineCore/QWebEngineUrlRequestInterceptor>

#include "shared/Paths.h"

namespace
{
  const QByteArray kIdHeader = "CF-Access-Client-Id";
  const QByteArray kSecretHeader = "CF-Access-Client-Secret";

  bool g_loaded = false;
  QString g_host;
  QByteArray g_clientId;
  QByteArray g_clientSecret;

  // Header values end up in an HTTP request and in an mpv option string, so
  // accept only the plain characters service tokens are made of.
  bool isPlainToken(const QString& value)
  {
    static const QRegularExpression re(QStringLiteral("^[A-Za-z0-9._-]{8,256}$"));
    return re.match(value).hasMatch();
  }

  class Interceptor : public QWebEngineUrlRequestInterceptor
  {
  public:
    explicit Interceptor(QObject* parent) : QWebEngineUrlRequestInterceptor(parent) {}

    void interceptRequest(QWebEngineUrlRequestInfo& info) override
    {
      if (!AccessHeaders::appliesTo(info.requestUrl()))
        return;
      info.setHttpHeader(kIdHeader, g_clientId);
      info.setHttpHeader(kSecretHeader, g_clientSecret);
    }
  };
}

QString AccessHeaders::configPath()
{
  return Paths::globalDataDir("cloudflare-access.json");
}

void AccessHeaders::load()
{
  if (g_loaded)
    return;
  g_loaded = true;

  QFile file(configPath());
  if (!file.exists())
  {
    qInfo() << "Cloudflare Access: not configured (no" << configPath() << ")";
    return;
  }
  if (!file.open(QIODevice::ReadOnly))
  {
    qWarning() << "Cloudflare Access: cannot read" << configPath();
    return;
  }

  QJsonParseError error;
  const QJsonObject config = QJsonDocument::fromJson(file.readAll(), &error).object();
  if (error.error != QJsonParseError::NoError)
  {
    qWarning() << "Cloudflare Access:" << configPath() << "is not valid JSON:" << error.errorString();
    return;
  }

  // Accept a bare host name or a pasted URL.
  QString host = config.value("host").toString().trimmed().toLower();
  if (host.contains("://"))
    host = QUrl(host).host().toLower();
  const QString id = config.value("clientId").toString().trimmed();
  const QString secret = config.value("clientSecret").toString().trimmed();

  if (host.isEmpty() || !isPlainToken(id) || !isPlainToken(secret))
  {
    qWarning() << "Cloudflare Access:" << configPath()
               << "needs \"host\", \"clientId\" and \"clientSecret\"; ignoring it";
    return;
  }

  g_host = host;
  g_clientId = id.toLatin1();
  g_clientSecret = secret.toLatin1();
  qInfo() << "Cloudflare Access: sending the service token to" << g_host;   // never log the token
}

bool AccessHeaders::appliesTo(const QUrl& url)
{
  if (g_host.isEmpty())
    return false;
  const QString scheme = url.scheme().toLower();
  return (scheme == "https" || scheme == "wss") && url.host().toLower() == g_host;
}

void AccessHeaders::apply(QNetworkRequest& request)
{
  if (!appliesTo(request.url()))
    return;
  request.setRawHeader(kIdHeader, g_clientId);
  request.setRawHeader(kSecretHeader, g_clientSecret);
}

QString AccessHeaders::mpvHeaderFields(const QUrl& url)
{
  if (!appliesTo(url))
    return QString();
  return QString::fromLatin1(kIdHeader + ": " + g_clientId + "," + kSecretHeader + ": " + g_clientSecret);
}

QWebEngineUrlRequestInterceptor* AccessHeaders::createInterceptor(QObject* parent)
{
  if (g_host.isEmpty())
    return nullptr;
  return new Interceptor(parent);
}
