// SPDX-License-Identifier: GPL-3.0-or-later
#include "nookstop_updater.h"
#include "nookstop_json.h"
#include <curl/curl.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <unistd.h>
#ifdef __SWITCH__
#include <switch.h>
#else
#include <openssl/evp.h>   // host tests only
#endif

// Host tests replace this to simulate a failing SD card.
#ifndef NOOK_UPDATE_RENAME
#define NOOK_UPDATE_RENAME rename
#endif

namespace nook_update {

static const uint64_t MIN_SIZE = 0x4000, MAX_SIZE = 64u * 1024 * 1024;
static const uint64_t SPARE = 8u * 1024 * 1024;           // free space to leave beyond the download
static const char *const ASSET_NAME = "NookStop.nro";

bool versionParts(const char *text, unsigned out[3])
{
    out[0] = out[1] = out[2] = 0;
    const char *p = text && text[0] == 'v' ? text + 1 : text;
    if (!p || !*p) return false;
    for (int part = 0; part < 3; ++part) {
        if (*p < '0' || *p > '9') return false;
        unsigned value = 0; int digits = 0;
        while (*p >= '0' && *p <= '9') {
            if (++digits > 5) return false;
            value = value * 10u + (unsigned)(*p++ - '0');
        }
        out[part] = value;
        if (!*p) return true;
        if (*p++ != '.' || part == 2) return false;
    }
    return false;
}

int versionCompare(const unsigned a[3], const unsigned b[3])
{
    for (int i = 0; i < 3; ++i) if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
    return 0;
}

bool parseReleases(const std::string &json, const char *owner, const char *repo, Release &out)
{
    using nook_json::Value;
    Value root;
    if (!nook_json::Parser(json).parse(root) || root.kind != Value::Array) return false;
    const Value *rel = nullptr;
    for (const Value &v : root.elements) {
        const Value *draft = v.member("draft");
        if (v.kind == Value::Object && !(draft && draft->boolean)) { rel = &v; break; }
    }
    if (!rel) return false;
    out = Release();
    out.tag = rel->stringMember("tag_name");
    out.page = rel->stringMember("html_url");
    for (char c : rel->stringMember("body")) if (c != '\r') out.notes += c;
    if (out.tag.empty() || out.page.empty()) return false;

    unsigned parts[3];
    if (!versionParts(out.tag.c_str(), parts)) { out.problem = "The release tag is not a version number."; return true; }
    out.problem = "This release has no NookStop.nro file attached.";
    const Value *assets = rel->member("assets");
    if (!assets || assets->kind != Value::Array) return true;
    for (const Value &a : assets->elements) {
        if (a.stringMember("name") != ASSET_NAME || a.stringMember("state") != "uploaded") continue;
        const Value *size = a.member("size");
        if (!size || size->kind != Value::Number || size->number < MIN_SIZE || size->number > MAX_SIZE ||
            size->number != (double)(uint64_t)size->number) {
            out.problem = "The release file has an unexpected size."; return true;
        }
        const std::string digest = a.stringMember("digest");
        if (digest.size() != 71 || digest.compare(0, 7, "sha256:") != 0 ||
            digest.find_first_not_of("0123456789abcdef", 7) != std::string::npos) {
            out.problem = "GitHub published no SHA-256 for the file, so it cannot be verified."; return true;
        }
        out.size = (uint64_t)size->number;
        out.sha256 = digest.substr(7);
        out.url = std::string("https://github.com/") + owner + "/" + repo + "/releases/download/" + out.tag + "/" + ASSET_NAME;
        out.problem.clear();
        return true;
    }
    return true;
}

bool targetOk(const std::string &t)
{
    struct stat st;
    return t.size() > 4 && t.size() < 700 && t.compare(0, 6, "sdmc:/") == 0 &&
           t.compare(t.size() - 4, 4, ".nro") == 0 && stat(t.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

static bool sha256File(const std::string &path, std::string &hex, uint64_t &size)
{
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return false;
    static unsigned char buf[64 * 1024];
    unsigned char hash[32];
#ifdef __SWITCH__
    Sha256Context c; sha256ContextCreate(&c);
#else
    EVP_MD_CTX *c = EVP_MD_CTX_new();
    if (!c || EVP_DigestInit_ex(c,EVP_sha256(),nullptr)!=1) {
        EVP_MD_CTX_free(c); fclose(f); return false;
    }
#endif
    size_t n; size = 0;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        size += n;
#ifdef __SWITCH__
        sha256ContextUpdate(&c, buf, n);
#else
        if (EVP_DigestUpdate(c,buf,n)!=1) { EVP_MD_CTX_free(c); fclose(f); return false; }
#endif
    }
    const bool readOk = !ferror(f);
    const bool closeOk = fclose(f) == 0;
    const bool ok = readOk && closeOk;
#ifdef __SWITCH__
    sha256ContextGetHash(&c, hash);
#else
    unsigned bytes=0;
    const bool complete = EVP_DigestFinal_ex(c,hash,&bytes)==1 && bytes==sizeof(hash);
    EVP_MD_CTX_free(c);
    if (!complete) return false;
#endif
    hex.clear();
    for (unsigned char b : hash) { char two[3]; snprintf(two, sizeof(two), "%02x", b); hex += two; }
    return ok;
}

static bool readAt(FILE *f, uint64_t at, void *out, size_t n)
{
    return fseek(f, (long)at, SEEK_SET) == 0 && fread(out, 1, n, f) == n;
}

// The file must be an NRO whose own metadata says it is NookStop, in the version the release tag promises.
// All fields are little-endian, like both the Switch and the test host.
static bool nroMatches(const std::string &path, const std::string &tag)
{
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return false;
    char magic[4], asset[4], name[16] = {0}, version[17] = {0};
    uint32_t nroSize = 0;
    uint64_t nacpOffset = 0, nacpSize = 0;
    bool ok = readAt(f, 0x10, magic, 4) && !memcmp(magic, "NRO0", 4) &&
              readAt(f, 0x18, &nroSize, 4) && nroSize >= 0x80 && nroSize < MAX_SIZE &&
              readAt(f, nroSize, asset, 4) && !memcmp(asset, "ASET", 4) &&
              readAt(f, (uint64_t)nroSize + 0x18, &nacpOffset, 8) && readAt(f, (uint64_t)nroSize + 0x20, &nacpSize, 8) &&
              nacpSize == 0x4000 && nacpOffset >= 0x38 && nacpOffset < MAX_SIZE &&
              fseek(f,0,SEEK_END)==0 && ftell(f)>=(long)(nroSize+nacpOffset+nacpSize) &&
              readAt(f, nroSize + nacpOffset, name, sizeof(name) - 1) &&
              readAt(f, nroSize + nacpOffset + 0x3060, version, 16);
    fclose(f);
    unsigned a[3], b[3];
    return ok && !strcmp(name, "NookStop") && versionParts(version, a) && versionParts(tag.c_str(), b) &&
           versionCompare(a, b) == 0;
}

bool verifyFile(const std::string &path, const Release &r, std::string &error)
{
    std::string hex; uint64_t size = 0;
    if (r.sha256.size() != 64 || !sha256File(path, hex, size)) { error = "The downloaded file could not be read back."; return false; }
    if (size != r.size) { error = "The download is incomplete."; return false; }
    if (hex != r.sha256) { error = "The download is corrupted: its SHA-256 does not match the release."; return false; }
    if (!nroMatches(path, r.tag)) { error = "The file is not NookStop " + r.tag + "."; return false; }
    return true;
}

struct Transfer { FILE *file; uint64_t done, total; ProgressFn fn; void *user; bool writeFailed, tooBig, cancelled; };

static size_t writeData(char *p, size_t size, size_t n, void *user)
{
    Transfer *t = (Transfer *)user;
    if (n && size > (size_t)-1 / n) { t->tooBig = true; return 0; }
    const size_t bytes = size * n;
    if (t->done > t->total || (uint64_t)bytes > t->total - t->done) { t->tooBig = true; return 0; }
    if (fwrite(p, 1, bytes, t->file) != bytes) { t->writeFailed = true; return 0; }
    t->done += bytes;
    return bytes;
}

static int tick(void *user, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
{
    Transfer *t = (Transfer *)user;
    if (t->fn && !t->fn(t->done, t->total, t->user)) t->cancelled = true;
    return t->cancelled ? 1 : 0;
}

// GitHub redirects release downloads to its own file hosts; nothing else is accepted.
static bool trustedSource(const char *url, const std::string &original)
{
    if (!url) return false;
    return original == url || !strncmp(url, "https://release-assets.githubusercontent.com/", 45) ||
           !strncmp(url, "https://objects.githubusercontent.com/", 38);
}

static bool fetchToFile(const Release &r, const std::string &path, ProgressFn fn, void *user, std::string &error)
{
    Transfer t = { fopen(path.c_str(), "wb"), 0, r.size, fn, user, false, false, false };
    if (!t.file) { error = "Could not create the download file on the SD card."; return false; }
    CURL *curl = curl_easy_init();
    if (!curl) { fclose(t.file); error = "Could not start the download."; return false; }
    curl_easy_setopt(curl, CURLOPT_URL, r.url.c_str());
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "NookStop-Updater");
#if LIBCURL_VERSION_NUM >= 0x075500
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "https");
    curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS_STR, "https");
#else
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS, (long)CURLPROTO_HTTPS);
    curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS, (long)CURLPROTO_HTTPS);
#endif
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 4L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 512L);   // no total limit: only give up on a stalled link
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 30L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeData);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &t);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, tick);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &t);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    const CURLcode rc = curl_easy_perform(curl);
    long status = 0; char *effective = nullptr;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_easy_getinfo(curl, CURLINFO_EFFECTIVE_URL, &effective);
    const bool trusted = trustedSource(effective, r.url);
    curl_easy_cleanup(curl);
    bool flushed = fflush(t.file) == 0 && fsync(fileno(t.file)) == 0;
    flushed = fclose(t.file) == 0 && flushed;

    if (t.cancelled)                      error = "Download cancelled.";
    else if (t.writeFailed || !flushed)   error = "Writing to the SD card failed. It may be full or faulty.";
    else if (t.tooBig)                    error = "The download is larger than the release says.";
    else if (rc != CURLE_OK) error = std::string("The download failed: ") + curl_easy_strerror(rc);
    else if (status != 200) error = "The download server returned HTTP status " + std::to_string(status) + ".";
    else if (!trusted)                    error = "The download was redirected to an untrusted address.";
    else if (t.done != r.size)            error = "The download is incomplete.";
    else return true;
    return false;
}

bool downloadAndVerify(const Release &r, const std::string &target, ProgressFn progress, void *user, std::string &error)
{
    if (!r.problem.empty() || r.url.empty()) { error = r.problem; return false; }
    if (!targetOk(target)) { error = "NookStop could not find its own file on the SD card."; return false; }
    const std::string staging = target + ".new";
    remove(staging.c_str());                               // left over from an interrupted attempt
    struct statvfs vfs;
    if (statvfs(target.substr(0, target.rfind('/') + 1).c_str(), &vfs) != 0) { error = "Could not check free space on the SD card."; return false; }
    if ((uint64_t)vfs.f_bavail * vfs.f_frsize < r.size + SPARE) { error = "There is not enough free space on the SD card."; return false; }
    if (fetchToFile(r, staging, progress, user, error) && verifyFile(staging, r, error)) return true;
    remove(staging.c_str());
    return false;
}

bool install(const Release &r, const std::string &target, std::string &error)
{
    const std::string staging = target + ".new", backup = target + ".bak";
    if (!targetOk(target)) { error = "The installed app could not be found."; return false; }
    if (!verifyFile(staging, r, error)) {
        if (error.empty()) error = "NookStop could not find its own file on the SD card.";
        remove(staging.c_str()); return false;
    }
    // FAT cannot rename over a file. The running file is intact until the first rename succeeds.
    if (remove(backup.c_str()) != 0 && errno != ENOENT) {
        error = "Could not replace the old backup file. Nothing was changed."; remove(staging.c_str()); return false;
    }
    if (NOOK_UPDATE_RENAME(target.c_str(), backup.c_str()) != 0) {
        error = "Could not back up the current NookStop. Nothing was changed."; remove(staging.c_str()); return false;
    }
    if (NOOK_UPDATE_RENAME(staging.c_str(), target.c_str()) == 0) {
        if (verifyFile(target, r, error)) return true;
        remove(target.c_str());
    } else error = "Could not put the new file in place.";
    if (NOOK_UPDATE_RENAME(backup.c_str(), target.c_str()) == 0) {
        remove(staging.c_str());
        error += " Your previous version was restored.";
    } else {
        error += " RESTORE FAILED: on a computer, rename " + backup.substr(backup.rfind('/') + 1) + " to " +
                 target.substr(target.rfind('/') + 1) + ".";
    }
    return false;
}

} // namespace nook_update
