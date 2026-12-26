#pragma once
#include "app_version.h"
// Read-only GitHub release metadata check via native WinHTTP (winhttp.dll).
// No PowerShell process, no temporary directories, works from read-only folders.
namespace mg_update {
using HINTERNET = void*;
struct WinHttpApi {
 HMODULE dll = nullptr;
 HINTERNET (WINAPI* open)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD) = nullptr;
 HINTERNET (WINAPI* connect)(HINTERNET, LPCWSTR, WORD, DWORD) = nullptr;
 HINTERNET (WINAPI* openReq)(HINTERNET, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR*, DWORD) = nullptr;
 BOOL (WINAPI* setTimeouts)(HINTERNET, int, int, int, int) = nullptr;
 BOOL (WINAPI* setOption)(HINTERNET, DWORD, LPVOID, DWORD) = nullptr;
 BOOL (WINAPI* sendReq)(HINTERNET, LPCWSTR, DWORD, LPVOID, DWORD, DWORD, DWORD_PTR) = nullptr;
 BOOL (WINAPI* recvResp)(HINTERNET, LPVOID) = nullptr;
 BOOL (WINAPI* queryHeaders)(HINTERNET, DWORD, LPCWSTR, LPVOID, LPDWORD, LPDWORD) = nullptr;
 BOOL (WINAPI* queryData)(HINTERNET, LPDWORD) = nullptr;
 BOOL (WINAPI* readData)(HINTERNET, LPVOID, DWORD, LPDWORD) = nullptr;
 BOOL (WINAPI* closeHandle)(HINTERNET) = nullptr;
 bool load() {
  if (dll) return true;
  dll = LoadLibraryExW(L"winhttp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
  if (!dll) return false;
  auto get = [&](auto& fn, const char* name) { fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(GetProcAddress(dll, name)); return fn != nullptr; };
  return get(open, "WinHttpOpen") && get(connect, "WinHttpConnect") && get(openReq, "WinHttpOpenRequest") &&
   get(setTimeouts, "WinHttpSetTimeouts") && get(setOption, "WinHttpSetOption") &&
   get(sendReq, "WinHttpSendRequest") && get(recvResp, "WinHttpReceiveResponse") &&
   get(queryHeaders, "WinHttpQueryHeaders") && get(queryData, "WinHttpQueryDataAvailable") &&
   get(readData, "WinHttpReadData") && get(closeHandle, "WinHttpCloseHandle");
 }
};
static WinHttpApi http;
static HANDLE worker = nullptr;
static volatile LONG cancelled = 0;
static volatile LONG statusCode = 0; // 0 pending, 1 newer, 2 up-to-date, 3 error
static ULONGLONG started = 0;
static wchar_t latest[18]{};
static std::wstring notes, error;

static bool parseReleaseVersion(const std::string& tag, int& maj, int& min, int& pat) {
 size_t i = 0;
 if (i < tag.size() && tag[i] == 'v') ++i;
 int parts[3]{};
 int count = 0;
 for (int p = 0; p < 3; ++p) {
  int digits = 0;
  while (i < tag.size() && tag[i] >= '0' && tag[i] <= '9') {
   if (++digits > 5) return false;
   parts[p] = parts[p] * 10 + (tag[i++] - '0');
  }
  if (!digits) return false;
  ++count;
  if (i < tag.size() && tag[i] == '.') { if (p == 2) return false; ++i; }
  else break;
 }
 if (count < 2) return false;
 if (i < tag.size()) {
  if (tag[i] != '_' && tag[i] != '-') return false;
  size_t rem = tag.size() - i - 1;
  if (rem < 1 || rem > 80) return false;
  for (size_t k = i + 1; k < tag.size(); ++k) {
   char c = tag[k];
   bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
   if (!ok) return false;
  }
 }
 maj = parts[0]; min = parts[1]; pat = parts[2];
 return true;
}
static std::string jsonExtractString(const std::string& json, const char* key, bool& found) {
 found = false;
 std::string needle = std::string("\"") + key + "\"";
 size_t pos = 0;
 while ((pos = json.find(needle, pos)) != std::string::npos) {
  size_t i = pos + needle.size();
  while (i < json.size() && (json[i] == ' ' || json[i] == '\t' || json[i] == '\r' || json[i] == '\n')) ++i;
  if (i >= json.size() || json[i] != ':') { pos += needle.size(); continue; }
  ++i;
  while (i < json.size() && (json[i] == ' ' || json[i] == '\t' || json[i] == '\r' || json[i] == '\n')) ++i;
  if (i >= json.size()) return {};
  if (json.compare(i, 4, "null") == 0) { found = true; return {}; }
  if (json[i] != '"') { pos += needle.size(); continue; }
  ++i;
  std::string out;
  while (i < json.size() && json[i] != '"') {
   char c = json[i++];
   if (c == '\\' && i < json.size()) {
    char e = json[i++];
    if (e == 'n') out += '\n';
    else if (e == 'r') out += '\r';
    else if (e == 't') out += '\t';
    else if (e == '"' || e == '\\' || e == '/') out += e;
    else if (e == 'u' && i + 4 <= json.size()) {
     unsigned u = 0; bool ok = true;
     for (int k = 0; k < 4; ++k) {
      char h = json[i + k];
      int d = h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h >= 'A' && h <= 'F' ? h - 'A' + 10 : -1;
      if (d < 0) { ok = false; break; }
      u = (u << 4) | (unsigned)d;
     }
     if (ok) {
      i += 4;
      if (u < 0x80) out += (char)u;
      else if (u < 0x800) { out += (char)(0xc0 | (u >> 6)); out += (char)(0x80 | (u & 0x3f)); }
      else { out += (char)(0xe0 | (u >> 12)); out += (char)(0x80 | ((u >> 6) & 0x3f)); out += (char)(0x80 | (u & 0x3f)); }
     }
    }
   } else out += c;
  }
  found = true;
  return out;
 }
 return {};
}
static bool jsonFieldTrue(const std::string& json, const char* key) {
 std::string needle = std::string("\"") + key + "\"";
 size_t pos = json.find(needle);
 if (pos == std::string::npos) return false;
 size_t i = pos + needle.size();
 while (i < json.size() && (json[i] == ' ' || json[i] == '\t' || json[i] == '\r' || json[i] == '\n')) ++i;
 if (i >= json.size() || json[i] != ':') return false;
 ++i;
 while (i < json.size() && (json[i] == ' ' || json[i] == '\t' || json[i] == '\r' || json[i] == '\n')) ++i;
 return json.compare(i, 4, "true") == 0;
}
static std::wstring utf8ToNormalizedWide(const std::string& bytes) {
 if (bytes.empty()) return {};
 int count = MultiByteToWideChar(CP_UTF8, 0, bytes.data(), static_cast<int>(bytes.size()), nullptr, 0);
 if (count <= 0) return {};
 std::wstring w(count, L'\0');
 if (!MultiByteToWideChar(CP_UTF8, 0, bytes.data(), static_cast<int>(bytes.size()), &w[0], count)) return {};
 std::wstring out; out.reserve(w.size() + 32);
 for (wchar_t c : w) { if (c == L'\r' || c == 0) continue; if (c == L'\n') out += L'\r'; out += c; }
 return out;
}
static DWORD WINAPI updateThreadProc(void*) {
 int result = 3;
 std::wstring errText, notesText, latestText;
 try {
  if (!http.load()) { errText = L"WinHTTP unavailable."; }
  else {
   struct InetHandle { HINTERNET h = nullptr; ~InetHandle() { if (h) http.closeHandle(h); } };
   InetHandle session{ http.open(L"miniGestures-Updater", 4 /*WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY*/, nullptr, nullptr, 0) };
   if (!session.h) session.h = http.open(L"miniGestures-Updater", 0 /*WINHTTP_ACCESS_TYPE_DEFAULT_PROXY*/, nullptr, nullptr, 0);
   if (!session.h) { errText = L"WinHttpOpen failed (" + std::to_wstring(GetLastError()) + L")."; }
   else {
    http.setTimeouts(session.h, 15000, 15000, 15000, 20000);
    DWORD protocols = 0x00000800 | 0x00002000; // TLS 1.2 | TLS 1.3
    http.setOption(session.h, 84 /*WINHTTP_OPTION_SECURE_PROTOCOLS*/, &protocols, sizeof(protocols));
    InetHandle conn{ http.connect(session.h, L"api.github.com", 443, 0) };
    InetHandle req{ conn.h ? http.openReq(conn.h, L"GET", L"/repos/iamfromreallife/miniGestures/releases/latest", nullptr, nullptr, nullptr, 0x00800000 /*WINHTTP_FLAG_SECURE*/) : nullptr };
    if (!req.h) { errText = L"WinHttpOpenRequest failed (" + std::to_wstring(GetLastError()) + L")."; }
    else {
     const wchar_t* hdr = L"Accept: application/vnd.github+json\r\n";
     if (!http.sendReq(req.h, hdr, static_cast<DWORD>(-1), nullptr, 0, 0, 0) || !http.recvResp(req.h, nullptr)) {
      errText = L"Network request failed (" + std::to_wstring(GetLastError()) + L").";
     } else {
      DWORD httpStatus = 0, sz = sizeof(httpStatus);
      http.queryHeaders(req.h, 0x20000000 | 19 /*WINHTTP_QUERY_FLAG_NUMBER|WINHTTP_QUERY_STATUS_CODE*/, nullptr, &httpStatus, &sz, nullptr);
      if (httpStatus != 200) {
       errText = L"GitHub API returned HTTP " + std::to_wstring(httpStatus) + L".";
      } else {
       std::string body; body.reserve(8192);
       DWORD avail = 0;
       while (!InterlockedExchangeAdd(&cancelled, 0) && http.queryData(req.h, &avail) && avail > 0) {
        if (body.size() > 512 * 1024) break;
        size_t oldSize = body.size();
        body.resize(oldSize + avail);
        DWORD read = 0;
        if (!http.readData(req.h, &body[oldSize], avail, &read)) { body.resize(oldSize); break; }
        body.resize(oldSize + read);
       }
       if (!InterlockedExchangeAdd(&cancelled, 0)) {
        if (jsonFieldTrue(body, "draft") || jsonFieldTrue(body, "prerelease")) {
         errText = L"Not a stable release.";
        } else {
         bool hasTag = false;
         std::string tag = jsonExtractString(body, "tag_name", hasTag);
         int maj = 0, min = 0, pat = 0;
         if (!hasTag || !parseReleaseVersion(tag, maj, min, pat)) {
          errText = L"Invalid stable release tag.";
         } else {
          latestText = std::to_wstring(maj) + L"." + std::to_wstring(min) + L"." + std::to_wstring(pat);
          bool newer = (maj > MG_VERSION_MAJOR) ||
           (maj == MG_VERSION_MAJOR && min > MG_VERSION_MINOR) ||
           (maj == MG_VERSION_MAJOR && min == MG_VERSION_MINOR && pat > MG_VERSION_PATCH);
          if (!newer) {
           result = 2;
          } else {
           bool hasBody = false;
           std::string rawNotes = jsonExtractString(body, "body", hasBody);
           if (rawNotes.size() > 60000) { rawNotes.resize(60000); rawNotes += "\n[Release notes truncated]"; }
           notesText = utf8ToNormalizedWide(rawNotes);
           result = 1;
          }
         }
        }
       }
      }
     }
    }
   }
  }
 } catch (...) { errText = L"Unexpected update check error."; result = 3; }
 if (!InterlockedExchangeAdd(&cancelled, 0)) {
  if (!latestText.empty() && latestText.size() < 18) {
   for (size_t i = 0; i < latestText.size(); ++i) latest[i] = latestText[i];
   latest[latestText.size()] = 0;
  }
  notes = std::move(notesText);
  error = std::move(errText);
  InterlockedExchange(&statusCode, result);
 }
 return 0;
}
static bool start(const std::wstring&) {
 if (worker) return false;
 latest[0] = 0; notes.clear(); error.clear();
 InterlockedExchange(&cancelled, 0);
 InterlockedExchange(&statusCode, 0);
 worker = CreateThread(nullptr, 0, updateThreadProc, nullptr, 0, nullptr);
 if (!worker) { error = L"Could not start update worker."; return false; }
 started = GetTickCount64();
 return true;
}
// 0 pending, 1 newer release, 2 up to date, 3 error.
static int poll() {
 if (!worker) return 3;
 DWORD wait = WaitForSingleObject(worker, 0);
 if (wait == WAIT_TIMEOUT) {
  if (GetTickCount64() - started < 45000) return 0;
  InterlockedExchange(&cancelled, 1);
  error = L"Update request timed out.";
  CloseHandle(worker); worker = nullptr;
  return 3;
 }
 CloseHandle(worker); worker = nullptr;
 int r = static_cast<int>(InterlockedExchangeAdd(&statusCode, 0));
 return r ? r : 3;
}
static void cancel() {
 InterlockedExchange(&cancelled, 1);
 if (worker) {
  WaitForSingleObject(worker, 2000);
  CloseHandle(worker); worker = nullptr;
 }
}
}
