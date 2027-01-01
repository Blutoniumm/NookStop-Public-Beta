// Favourites, recent items, pocket loadouts, backup labels and the friendship lookup. No UI and no libnx here.
// Everything except friendship lives in NookStop's own files, never in the game save.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <sys/stat.h>
#include <unistd.h>
#include <map>
#include <string>
#include <vector>

namespace nook_extra {

// Recover the previous copy left by an interrupted replacement before a caller reads it.
// If the destination exists, it is the committed copy and any leftover .bak is stale.
inline bool recoverFile(const std::string &path)
{
    if (path.empty()) return false;
    const std::string bak = path + ".bak";
    struct stat dst, backup;
    const bool haveDst = stat(path.c_str(), &dst) == 0;
    if (!haveDst && errno != ENOENT) return false;
    const bool haveBak = stat(bak.c_str(), &backup) == 0;
    if (!haveBak && errno != ENOENT) return false;
    if (haveDst && !S_ISREG(dst.st_mode)) return false;
    if (haveBak && !S_ISREG(backup.st_mode)) return false;
    if (!haveBak) return true;
    if (haveDst) return remove(bak.c_str()) == 0;
    return rename(bak.c_str(), path.c_str()) == 0;
}

// Replace a small NookStop-owned data file without deleting its only good copy first.
// The .tmp file is fully written and flushed before the current file is moved to .bak.
// If installation fails, the previous file is restored. A leftover .bak is recovered
// on the next call if the destination is missing (e.g. power loss between renames).
inline bool replaceFile(const std::string &path, const void *data, size_t n)
{
    if (path.empty() || (n && !data)) return false;
    const std::string tmp = path + ".tmp";
    const std::string bak = path + ".bak";
    FILE *f = fopen(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = (!n || fwrite(data, 1, n, f) == n);
    if (ok && fflush(f) != 0) ok = false;
    if (ok && fsync(fileno(f)) != 0) ok = false;
    if (fclose(f) != 0) ok = false;
    if (!ok) { remove(tmp.c_str()); return false; }

    struct stat dst, backup;
    const bool haveDst = stat(path.c_str(), &dst) == 0;
    if (!haveDst && errno != ENOENT) { remove(tmp.c_str()); return false; }
    if (haveDst && !S_ISREG(dst.st_mode)) { remove(tmp.c_str()); return false; }
    const bool haveBak = stat(bak.c_str(), &backup) == 0;
    if (!haveBak && errno != ENOENT) { remove(tmp.c_str()); return false; }
    if (haveBak && !S_ISREG(backup.st_mode)) { remove(tmp.c_str()); return false; }

    // Recover an interrupted previous replacement before starting another one.
    if (!haveDst && haveBak) {
        if (rename(bak.c_str(), path.c_str()) != 0) { remove(tmp.c_str()); return false; }
    } else if (haveDst && haveBak) {
        // Destination is present, so the backup is from a completed replacement.
        if (remove(bak.c_str()) != 0) { remove(tmp.c_str()); return false; }
    }

    if (stat(path.c_str(), &dst) == 0) {
        if (rename(path.c_str(), bak.c_str()) != 0) { remove(tmp.c_str()); return false; }
        if (rename(tmp.c_str(), path.c_str()) == 0) {
            // The new destination is now in place. A stale backup is safe to clean up;
            // if cleanup fails, the next call will recognise and remove it.
            remove(bak.c_str());
            return true;
        }
        // Keep the original if the final rename fails. Do not delete .bak if recovery fails.
        if (rename(bak.c_str(), path.c_str()) != 0) return false;
        remove(tmp.c_str());
        return false;
    }
    if (errno != ENOENT) { remove(tmp.c_str()); return false; }
    if (rename(tmp.c_str(), path.c_str()) == 0) return true;
    remove(tmp.c_str());
    return false;
}

inline std::vector<uint16_t> loadIds(const std::string &path)
{
    recoverFile(path);
    std::vector<uint16_t> v;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return v;
    char line[32];
    while (v.size() < 16384 && fgets(line, sizeof(line), f)) {
        const long id = strtol(line, nullptr, 10);
        if (id > 0 && id < 0xFFFE) v.push_back((uint16_t)id);
    }
    fclose(f);
    return v;
}
inline bool saveIds(const std::string &path, const std::vector<uint16_t> &v)
{
    if (v.size() > 16384) return false;
    std::string s;
    for (uint16_t id : v) s += std::to_string(id) + "\n";
    return replaceFile(path, s.data(), s.size());
}
inline bool hasId(const std::vector<uint16_t> &v, uint16_t id)
{
    for (uint16_t x : v) if (x == id) return true;
    return false;
}
inline void removeId(std::vector<uint16_t> &v, uint16_t id)
{
    for (size_t i = 0; i < v.size(); ++i) if (v[i] == id) { v.erase(v.begin() + i); return; }
}
inline void pushRecent(std::vector<uint16_t> &v, uint16_t id, size_t cap = 30)
{
    removeId(v, id);
    v.insert(v.begin(), id);
    if (v.size() > cap) v.resize(cap);
}

// A loadout is "NKL1", the slot count, then 8 bytes per pocket slot exactly as the save holds them.
inline bool saveLoadout(const std::string &path, const uint8_t *slots, int count)
{
    if (!slots || count < 1 || count > 64) return false;
    std::string s = "NKL1";
    s += (char)count;
    s.append((const char *)slots, (size_t)count * 8);
    return replaceFile(path, s.data(), s.size());
}
inline int loadLoadout(const std::string &path, uint8_t *slots, int max)    // slot count, 0 when absent or damaged
{
    if (!slots || max < 1 || max > 255) return 0;
    recoverFile(path);
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return 0;
    uint8_t head[5], extra, staged[64 * 8];
    int n = 0;
    if (fread(head, 1, 5, f) == 5 && !memcmp(head, "NKL1", 4) && head[4] >= 1 && head[4] <= max &&
        head[4] <= 64 && fread(staged, 8, head[4], f) == head[4] &&
        fread(&extra, 1, 1, f) == 0 && feof(f) && !ferror(f)) n = head[4];
    if (fclose(f) != 0) return 0;
    if (n) memcpy(slots, staged, (size_t)n * 8);
    return n;
}

// "folder<TAB>label" per line. Kept outside the backup folders, so backups themselves are never altered.
inline std::map<std::string, std::string> loadLabels(const std::string &path)
{
    recoverFile(path);
    std::map<std::string, std::string> m;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return m;
    char line[320];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *tab = strchr(line, '\t');
        if (!tab || !tab[1]) continue;
        *tab = 0;
        m[line] = tab + 1;
    }
    fclose(f);
    return m;
}
inline bool setLabel(const std::string &path, const std::string &dir, std::string label)
{
    for (char &c : label) if (c == '\t' || c == '\r' || c == '\n') c = ' ';
    std::map<std::string, std::string> m = loadLabels(path);
    if (label.empty()) m.erase(dir); else m[dir] = label;
    std::string s;
    for (const auto &p : m) s += p.first + "\t" + p.second + "\n";
    return replaceFile(path, s.data(), s.size());
}

// Villager record: 8 player memories of 0x5F0 bytes starting at +4. In each, the player's identity (24 bytes)
// is at +0x1C and friendship is one byte at +0x42. Returns the offset in the record, or -1 for no memory of them.
inline int friendshipOffset(const uint8_t *villager, const uint8_t player[24])
{
    if (!villager || !player) return -1;
    bool blank = true;
    for (int i = 0; i < 24; ++i) if (player[i]) blank = false;
    if (blank) return -1;
    for (int i = 0; i < 8; ++i) {
        const int mem = 4 + i * 0x5F0;
        if (!memcmp(villager + mem + 0x1C, player, 24)) return mem + 0x42;
    }
    return -1;
}

} // namespace nook_extra
