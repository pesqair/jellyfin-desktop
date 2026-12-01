#ifndef ACCESSHEADERS_H
#define ACCESSHEADERS_H

#include <QString>
#include <QUrl>

class QNetworkRequest;
class QObject;
class QWebEngineUrlRequestInterceptor;

// Cloudflare Access service-token support.
//
// A server published behind Cloudflare Access only answers requests that carry
// an Access session, which a native client has no way to obtain. Access also
// accepts a service token sent as two request headers. When the file
// "cloudflare-access.json" exists in the global data directory, every request
// this app makes to the configured host carries those headers: the web view,
// the connectivity checks, album art and mpv's own HTTP requests.
//
//   { "host": "jellyfin.example.com",
//     "clientId": "<id>.access",
//     "clientSecret": "<secret>" }
//
// The headers are only ever sent to that exact host, over https.
namespace AccessHeaders
{
  // Read the configuration. Safe to call more than once; only the first call reads the file.
  void load();
  QString configPath();

  bool appliesTo(const QUrl& url);

  // Add the headers to a Qt network request, if it goes to the configured host.
  void apply(QNetworkRequest& request);

  // Value for mpv's "http-header-fields" option, or an empty string.
  QString mpvHeaderFields(const QUrl& url);

  // Interceptor for the web view's profile; nullptr when not configured.
  QWebEngineUrlRequestInterceptor* createInterceptor(QObject* parent);
}

#endif // ACCESSHEADERS_H
