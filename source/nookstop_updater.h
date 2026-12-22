// NookStop self-updater: release parsing, download, verification and replacement. No UI code in here.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace nook_update {

struct Release {
    std::string tag, page, notes;
    std::string url;       // built from the official repository and the tag, never taken from the reply
    std::string sha256;    // 64 lower-case hex characters, from GitHub's asset digest
    uint64_t size = 0;
    std::string problem;   // why this release cannot be installed automatically (empty = it can)
};

// `json` is the /releases list. Fills `out` from the newest published release, prereleases included.
bool parseReleases(const std::string &json, const char *owner, const char *repo, Release &out);
bool versionParts(const char *text, unsigned out[3]);
int  versionCompare(const unsigned a[3], const unsigned b[3]);

// Return false from the callback to cancel.
typedef bool (*ProgressFn)(uint64_t done, uint64_t total, void *user);

// `target` is the running NRO (argv[0]). Files used: target.new (staging) and target.bak (previous version).
bool targetOk(const std::string &target);
// Downloads to target.new and verifies it. On failure the staging file is removed and `target` is untouched.
bool downloadAndVerify(const Release &r, const std::string &target, ProgressFn progress, void *user, std::string &error);
// Swaps the verified staging file into place, keeping target.bak. Restores the old file if anything fails.
bool install(const Release &r, const std::string &target, std::string &error);
bool verifyFile(const std::string &path, const Release &r, std::string &error);

} // namespace nook_update
