// http_client.h - minimal HTTP/1.1 client on top of WinHTTP (no 3rd party deps)
#pragma once
#include <string>

struct HttpResult {
  bool ok = false;          // transport level success (HTTP error codes still count as ok)
  int status = 0;           // HTTP status, 0 when the request failed
  double totalMs = 0.0;     // full round trip
  double ttfbMs = 0.0;      // time until response headers
  long long bytes = 0;      // body bytes read
  std::string error;        // transport error text
};

struct UrlParts {
  bool https = false;
  std::wstring host;
  std::wstring path;
  int port = 80;
};

bool parse_url(const std::string &url, UrlParts &out, std::string &err);

class HttpClient {
public:
  HttpClient() = default;
  ~HttpClient();

  void open(int timeoutMs);
  void close();

  HttpResult request(const std::string &method, const std::string &url,
                     const std::string &body, const std::string &contentType,
                     int timeoutMs, bool followRedirects);

private:
  void *session_ = nullptr;
  void *connect_ = nullptr;
  std::wstring connectHost_;
  int connectPort_ = 0;
};
