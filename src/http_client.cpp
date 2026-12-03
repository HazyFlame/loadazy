// http_client.cpp - WinHTTP based request sender
#include "http_client.h"

#include <windows.h>
#include <winhttp.h>

#include <chrono>
#include <cstdio>
#include <vector>

#pragma comment(lib, "winhttp.lib")

using Clock = std::chrono::steady_clock;

static double ms_since(Clock::time_point a) {
  return std::chrono::duration<double, std::milli>(Clock::now() - a).count();
}

static std::wstring to_wide(const std::string &s) {
  if (s.empty()) return std::wstring();
  int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
  if (n <= 0) return std::wstring();
  std::wstring w((size_t)n, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
  return w;
}

static std::string win_error(DWORD code) {
  char buf[512];
  buf[0] = 0;
  FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code,
                 0, buf, sizeof(buf) - 1, nullptr);
  std::string s(buf);
  while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ')) s.pop_back();
  char suffix[48];
  std::snprintf(suffix, sizeof(suffix), " (win32 %lu)", (unsigned long)code);
  return s.empty() ? std::string("request failed") + suffix : s + suffix;
}

bool parse_url(const std::string &raw, UrlParts &out, std::string &err) {
  auto trim = [](const std::string &s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return std::string();
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
  };

  std::string u = trim(raw);
  if (u.empty()) {
    err = "URL is empty";
    return false;
  }
  if (u.find("://") == std::string::npos) u = "http://" + u;

  bool https = false;
  if (u.rfind("https://", 0) == 0) {
    https = true;
    u = u.substr(8);
  } else if (u.rfind("http://", 0) == 0) {
    u = u.substr(7);
  } else {
    err = "only http:// and https:// are supported";
    return false;
  }

  size_t hash = u.find('#');
  if (hash != std::string::npos) u = u.substr(0, hash);

  size_t slash = u.find('/');
  std::string hostport = (slash == std::string::npos) ? u : u.substr(0, slash);
  std::string path = (slash == std::string::npos) ? "/" : u.substr(slash);
  if (path.empty()) path = "/";

  int port = https ? 443 : 80;
  size_t colon = hostport.rfind(':');
  if (colon != std::string::npos) {
    std::string ps = hostport.substr(colon + 1);
    if (!ps.empty() && ps.find_first_not_of("0123456789") == std::string::npos) {
      port = std::atoi(ps.c_str());
      hostport = hostport.substr(0, colon);
    }
  }
  if (hostport.empty()) {
    err = "missing host name";
    return false;
  }
  if (port <= 0 || port > 65535) {
    err = "invalid port";
    return false;
  }

  out.https = https;
  out.host = to_wide(hostport);
  out.path = to_wide(path);
  out.port = port;
  return true;
}

HttpClient::~HttpClient() { close(); }

void HttpClient::open(int timeoutMs) {
  close();
  HINTERNET s = WinHttpOpen(L"LoadPilot/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                            WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  if (!s) {
    s = WinHttpOpen(L"LoadPilot/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  }
  session_ = s;
  if (timeoutMs > 0 && s) WinHttpSetTimeouts(s, timeoutMs, timeoutMs, timeoutMs, timeoutMs);
}

void HttpClient::close() {
  if (connect_) {
    WinHttpCloseHandle((HINTERNET)connect_);
    connect_ = nullptr;
  }
  if (session_) {
    WinHttpCloseHandle((HINTERNET)session_);
    session_ = nullptr;
  }
  connectHost_.clear();
  connectPort_ = 0;
}

HttpResult HttpClient::request(const std::string &method, const std::string &url,
                               const std::string &body, const std::string &contentType,
                               int timeoutMs, bool followRedirects) {
  HttpResult r;
  if (!session_) {
    r.error = "HTTP session not initialized";
    return r;
  }

  UrlParts u;
  std::string perr;
  if (!parse_url(url, u, perr)) {
    r.error = perr;
    return r;
  }

  if (!connect_ || connectHost_ != u.host || connectPort_ != u.port) {
    if (connect_) {
      WinHttpCloseHandle((HINTERNET)connect_);
      connect_ = nullptr;
    }
    connect_ = WinHttpConnect((HINTERNET)session_, u.host.c_str(), (INTERNET_PORT)u.port, 0);
    if (!connect_) {
      r.error = "connect: " + win_error(GetLastError());
      return r;
    }
    connectHost_ = u.host;
    connectPort_ = u.port;
  }

  if (timeoutMs > 0) WinHttpSetTimeouts((HINTERNET)session_, timeoutMs, timeoutMs, timeoutMs, timeoutMs);

  std::wstring verb = to_wide(method.empty() ? "GET" : method);
  HINTERNET req = WinHttpOpenRequest((HINTERNET)connect_, verb.c_str(), u.path.c_str(), nullptr,
                                     WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                     u.https ? WINHTTP_FLAG_SECURE : 0);
  if (!req) {
    r.error = "open request: " + win_error(GetLastError());
    WinHttpCloseHandle((HINTERNET)connect_);
    connect_ = nullptr;
    return r;
  }

  if (!followRedirects) {
    DWORD flags = WINHTTP_DISABLE_REDIRECTS;
    WinHttpSetOption(req, WINHTTP_OPTION_DISABLE_FEATURE, &flags, sizeof(flags));
  }

  std::wstring headers = L"Accept: */*\r\n";
  if (!body.empty() && !contentType.empty())
    headers += L"Content-Type: " + to_wide(contentType) + L"\r\n";

  auto t0 = Clock::now();
  BOOL sent = WinHttpSendRequest(req, headers.c_str(), (DWORD)-1L,
                                 body.empty() ? nullptr : (LPVOID)body.data(), (DWORD)body.size(),
                                 (DWORD)body.size(), 0);
  if (!sent) {
    r.error = "send: " + win_error(GetLastError());
    r.totalMs = ms_since(t0);
    WinHttpCloseHandle(req);
    return r;
  }

  if (!WinHttpReceiveResponse(req, nullptr)) {
    r.error = "receive: " + win_error(GetLastError());
    r.totalMs = ms_since(t0);
    WinHttpCloseHandle(req);
    return r;
  }
  r.ttfbMs = ms_since(t0);

  DWORD code = 0, len = sizeof(code);
  if (WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                          WINHTTP_HEADER_NAME_BY_INDEX, &code, &len, WINHTTP_NO_HEADER_INDEX)) {
    r.status = (int)code;
  }

  std::vector<char> buf(16384);
  for (;;) {
    DWORD got = 0;
    if (!WinHttpReadData(req, buf.data(), (DWORD)buf.size(), &got)) {
      r.error = "read: " + win_error(GetLastError());
      break;
    }
    if (got == 0) break;
    r.bytes += (long long)got;
  }

  r.totalMs = ms_since(t0);
  r.ok = r.status > 0;
  WinHttpCloseHandle(req);
  return r;
}
