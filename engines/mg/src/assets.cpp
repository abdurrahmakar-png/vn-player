#include "assets.h"

#include <dirent.h>
#include <sys/stat.h>

#include <sstream>

#include "util.h"

namespace mg {

Assets::Assets(std::string root) : root_(std::move(root)) {
    while (root_.size() > 1 && root_.back() == '/') root_.pop_back();
}

Assets::Dir& Assets::dir(const std::string& realPath) {
    Dir& d = cache_[realPath];
    if (d.loaded) return d;
    d.loaded = true;
    if (DIR* h = opendir(realPath.c_str())) {
        while (dirent* e = readdir(h)) {
            std::string n = e->d_name;
            if (n == "." || n == "..") continue;
            std::string l = lower(n);
            d.entries.emplace(l, n);
            bool isDir = e->d_type == DT_DIR;
            if (e->d_type == DT_UNKNOWN || e->d_type == DT_LNK) {
                struct stat st;
                isDir = stat((realPath + "/" + n).c_str(), &st) == 0 && S_ISDIR(st.st_mode);
            }
            if (isDir) d.dirs.insert(l);
        }
        closedir(h);
    }
    return d;
}

std::string Assets::find(const std::string& relative) {
    std::string key = lower(relative);
    for (auto& c : key) if (c == '\\') c = '/';
    auto hit = found_.find(key);
    if (hit != found_.end()) return hit->second;

    std::string path = root_;
    std::stringstream ss(key);
    std::string part;
    std::vector<std::string> parts;
    while (std::getline(ss, part, '/')) if (!part.empty()) parts.push_back(part);
    for (size_t i = 0; i < parts.size(); i++) {
        Dir& d = dir(path);
        auto it = d.entries.find(parts[i]);
        if (it == d.entries.end()) { found_[key] = ""; return ""; }
        bool last = i + 1 == parts.size();
        if (!last && !d.dirs.count(parts[i])) { found_[key] = ""; return ""; }
        if (last && d.dirs.count(parts[i])) { found_[key] = ""; return ""; }
        path += "/" + it->second;
    }
    found_[key] = path;
    return path;
}

std::vector<std::string> Assets::listFiles(const std::string& relativeDir) {
    std::string path = root_;
    if (!relativeDir.empty()) {
        // Resolve the directory case-insensitively.
        std::stringstream ss(lower(relativeDir));
        std::string part;
        while (std::getline(ss, part, '/')) {
            if (part.empty()) continue;
            Dir& d = dir(path);
            auto it = d.entries.find(part);
            if (it == d.entries.end() || !d.dirs.count(part)) return {};
            path += "/" + it->second;
        }
    }
    std::vector<std::string> out;
    Dir& d = dir(path);
    for (auto& [l, real] : d.entries)
        if (!d.dirs.count(l)) out.push_back(real);
    return out;
}

std::string Assets::findImage(const std::string& name, bool japanese) {
    std::string folders = "CG";
    if (!artsets.empty()) folders = artsets[std::min<size_t>(std::max(artset, 0), artsets.size() - 1)].folders;
    std::stringstream ss(folders);
    std::string folder;
    std::vector<std::string> list;
    while (std::getline(ss, folder, ':')) if (!folder.empty()) list.push_back(folder);
    if (std::find(list.begin(), list.end(), "CG") == list.end()) list.push_back("CG");
    for (auto& f : list) {
        if (japanese) {
            std::string p = find(f + "/" + name + "_j.png");
            if (!p.empty()) return p;
        }
        std::string p = find(f + "/" + name + ".png");
        if (!p.empty()) return p;
    }
    missing.insert("image:" + lower(name));
    return "";
}

std::string Assets::findAudio(const std::string& folders, const std::string& name) {
    std::stringstream ss(folders);
    std::string folder;
    while (std::getline(ss, folder, ':')) {
        if (folder.empty()) continue;
        std::string p = find(folder + "/" + name + ".ogg");
        if (!p.empty()) return p;
    }
    missing.insert("audio:" + lower(folders + "/" + name));
    return "";
}

} // namespace mg
